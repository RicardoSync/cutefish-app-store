#include "controller/tienda_controller.h"

#include <chrono>

#include "ui/icon.h"
#include "util/texto.h"

using namespace cutefish;

const std::vector<CategoriaDto>& TiendaController::categorias()
{
    static const std::vector<CategoriaDto> lista {
        {"game", "Juegos", "as-juegos", ui::accent::red},
        {"audiovideo", "Audio y video", "as-multimedia", ui::accent::pink},
        {"graphics", "Gráficos", "as-graficos", ui::accent::orange},
        {"network", "Internet", "as-internet", ui::accent::blue},
        {"office", "Oficina", "as-oficina", ui::accent::green},
        {"development", "Desarrollo", "as-desarrollo", ui::accent::purple},
        {"education", "Educación", "as-educacion", ui::accent::blue},
        {"science", "Ciencia", "as-ciencia", ui::accent::green},
        {"healthfitness", "Salud y ejercicio", "as-salud", ui::accent::red},
        {"utility", "Utilidades", "as-utilidades", ui::accent::orange},
        {"system", "Sistema", "as-sistema", ui::accent::grey},
    };
    return lista;
}

TiendaController::TiendaController(CatalogoDao& catalogo, BibliotecaController& biblioteca, DockDao& dock,
                                   AvisoDao& avisos, componentes::PedirImagen imagenes, const std::string& usuario)
    : m_catalogo(catalogo)
    , m_biblioteca(biblioteca)
    , m_dock(dock)
    , m_avisos(avisos)
    , m_ventana(usuario, categorias(), acciones(std::move(imagenes)))
{
    BarraSuperior::Acciones menu;
    menu.abrir = [this](const std::string& s) { abrirSeccion(s); m_ventana.window().activate(); };
    menu.buscar = [this] { enfocarBuscador(); m_ventana.window().activate(); };
    menu.buscarActualizaciones = [this] { buscarActualizaciones(); };
    menu.actualizarTodo = [this] { actualizarTodo(); };
    menu.cancelar = [this](const std::string& id) { m_biblioteca.cancelar(id); };
    menu.acercaDe = [this] { if (alAcercaDe) alAcercaDe(); };
    menu.salir = [this] { salir(); };
    m_barra = std::make_unique<BarraSuperior>(m_ventana.window(), std::move(menu));

    m_ventana.alCancelar = [this](const std::string& id) { m_biblioteca.cancelar(id); };
    m_ventana.alElegirSeccion = [this](const std::string& s) { abrirSeccion(s); };
    m_ventana.window().onCloseRequested = [this] { salir(); };
    m_ventana.inicio().populares().alReintentar = [this] { cargarInicio(); };
    m_ventana.inicio().tendencia().alReintentar = [this] { cargarTendencia(); };
    m_ventana.categorias().alElegir = [this](const CategoriaDto& c) { cargarCategoria(c); };

    m_espera.setSingleShot(true);
    m_espera.onTimeout = [this] { buscar(m_ventana.buscador().text()); };
    m_ventana.buscador().onTextChanged = [this] { escribiendo(); };
    m_ventana.buscador().onAccepted = [this] {
        m_espera.stop();
        buscar(m_ventana.buscador().text());
    };

    PaginaFicha& ficha = m_ventana.ficha();
    ficha.alVolver = [this] { m_ventana.abrirSeccion(m_anterior); };
    ficha.alCancelar = [this](const AppDto& a) { m_biblioteca.cancelar(a.id); };
    ficha.alEliminar = [this](const AppDto& a) { confirmarEliminar(a.id, a.nombre); };
    ficha.alCambiarFuente = [this](const AppDto& a) {
        AppDto otra = a;
        std::swap(otra.id, otra.alterna);
        abrirFicha(otra, true);
    };
    ficha.alAbrirWeb = [this](const std::string& url) { if (alAbrirWeb) alAbrirWeb(url); };
    m_ventana.instaladas().alEliminar = [this](const PaqueteDto& p) { confirmarEliminar(p.id, p.nombre); };
    m_ventana.actualizaciones().alActualizarTodo = [this] { actualizarTodo(); };
    m_ventana.actualizaciones().alBuscar = [this] { buscarActualizaciones(); };

    m_biblioteca.alCambiarEstado = [this] { mostrarEstado(); };
    m_biblioteca.alCargarInstaladas = [this](const std::string& error, const std::string& aviso) {
        ui::reloadThemeIcons();
        if (error.empty())
            m_ventana.instaladas().setPaquetes(m_biblioteca.instaladas());
        else
            m_ventana.instaladas().setError(error);
        if (!aviso.empty())
            m_ventana.avisar(aviso);
    };
    m_biblioteca.alCargarActualizaciones = [this](const std::string& error, const std::string& aviso) {
        if (error.empty())
            m_ventana.actualizaciones().setPaquetes(m_biblioteca.actualizaciones());
        else
            m_ventana.actualizaciones().setError(error);
        if (!aviso.empty())
            m_ventana.avisar(aviso);
    };
    m_biblioteca.alTerminar = [this](const OperacionDto& op, const ResultadoDto& r) { terminado(op, r); };
    m_avisos.alPulsar = [this] { m_ventana.window().activate(); };
}

void TiendaController::terminado(const OperacionDto& op, const ResultadoDto& r)
{
    const bool todo = op.tipo == TipoOperacion::ActualizarTodo;
    // «GIMP se instaló», «Las apps de Flathub se actualizaron».
    std::string nombre = op.nombre;
    if (todo && !nombre.empty())
        nombre[0] = 'L';
    std::string mensaje;
    if (r.cancelado) {
        mensaje = todo ? "Actualización cancelada." : "Cancelado: " + op.nombre + ".";
    } else if (!r.bien) {
        const char* que = op.tipo == TipoOperacion::Instalar ? "instalar "
            : op.tipo == TipoOperacion::Eliminar             ? "eliminar "
                                                             : "actualizar ";
        mensaje = std::string("No se pudo ") + que + op.nombre + ": " + r.mensaje;
    } else {
        mensaje = nombre
            + (todo                                        ? " se actualizaron."
                   : op.tipo == TipoOperacion::Instalar     ? " se instaló."
                   : op.tipo == TipoOperacion::Eliminar     ? " se eliminó."
                                                            : " se actualizó.");
    }
    m_ventana.avisar(mensaje);
    if (!r.cancelado) {
        m_barra->mostrarFin(r.bien ? op.nombre : "Falló " + op.nombre, r.bien);
        // Con la ventana delante basta el aviso de dentro.
        if (!m_ventana.window().isActive())
            m_avisos.mostrar(r.bien ? (op.tipo == TipoOperacion::Instalar ? "Instalación terminada"
                                           : op.tipo == TipoOperacion::Eliminar ? "App eliminada" : "Actualización terminada")
                                    : "Algo salió mal", mensaje);
    }
    // Cancelar a medias pudo actualizar una parte.
    if (todo && !r.bien)
        buscarActualizaciones(false);
}

componentes::AccionesApp TiendaController::acciones(componentes::PedirImagen imagenes)
{
    componentes::AccionesApp a;
    a.imagen = std::move(imagenes);
    // Si ya se tiene desde la otra fuente, cuenta como instalada.
    a.estado = [this](const std::string& id) { return m_biblioteca.estado(m_biblioteca.equivalente(id)); };
    a.estadoExacto = [this](const std::string& id) { return m_biblioteca.estado(id); };
    a.abrirFicha = [this](const AppDto& app) { abrirFicha(app); };
    a.accion = [this](const AppDto& app) {
        AppDto esta = app;
        esta.id = m_biblioteca.equivalente(app.id);
        accion(esta);
    };
    a.accionExacta = [this](const AppDto& app) { accion(app); };
    return a;
}

void TiendaController::iniciar()
{
    m_preparando = m_hilos.run([this] { m_catalogo.preparar(); return true; }, [this](bool) {
        // Con el catálogo se reconocen más apps instaladas desde la otra fuente.
        if (!m_biblioteca.actual())
            m_biblioteca.cargar();
    });
    cargarInicio();
    cargarTendencia();
    m_ventana.instaladas().setCargando("Leyendo las apps instaladas…");
    m_biblioteca.cargar();
    buscarActualizaciones(false);
}

void TiendaController::cargarInicio()
{
    m_ventana.inicio().populares().setCargando();
    m_populares = m_hilos.run([this] { return m_catalogo.populares(); }, [this](ListaApps r) {
        if (!r.bien() || r.datos.empty()) {
            m_ventana.inicio().populares().setError(r.bien() ? "Flathub no devolvió apps." : r.error);
            return;
        }
        m_ventana.inicio().setDestacada(r.datos.front());
        r.datos.erase(r.datos.begin());
        m_ventana.inicio().populares().setApps(r.datos);
    });
}

void TiendaController::cargarTendencia()
{
    m_ventana.inicio().tendencia().setCargando();
    m_tendencia = m_hilos.run([this] { return m_catalogo.tendencia(); }, [this](ListaApps r) {
        if (r.bien())
            m_ventana.inicio().tendencia().setApps(r.datos);
        else
            m_ventana.inicio().tendencia().setError(r.error);
    });
}

void TiendaController::cargarPropias()
{
    m_ventana.propias().setCargando();
    m_propias = m_hilos.run([this] { return m_catalogo.propias(); }, [this](RespuestaDto<std::vector<FichaDto>> r) {
        if (!r.aviso.empty())
            m_ventana.avisar(r.aviso);
        m_ventana.propias().setFichas(r.datos);
    });
}

void TiendaController::cargarCategoria(const CategoriaDto& c)
{
    m_espera.stop();
    m_buscado.clear();
    auto& apps = m_ventana.resultados().apps();
    apps.setTitulo(c.titulo);
    apps.setCargando();
    apps.alReintentar = [this, c] { cargarCategoria(c); };
    m_ventana.abrirSeccion("resultados");
    m_ventana.marcar("categorias");
    m_resultados = m_hilos.run([this, id = c.id] { return m_catalogo.categoria(id); }, [this](ListaApps r) {
        if (!r.aviso.empty())
            m_ventana.avisar(r.aviso);
        if (r.bien())
            m_ventana.resultados().apps().setApps(r.datos, "No hay apps en esta categoría.");
        else
            m_ventana.resultados().apps().setError(r.error);
    });
}

void TiendaController::escribiendo()
{
    // Espera a que se deje de escribir: una consulta, no una por letra.
    m_espera.start(std::chrono::milliseconds(350));
}

void TiendaController::buscar(const std::string& escrito)
{
    const std::string que = texto::recortar(escrito);
    if (que.empty()) {
        if (!m_buscado.empty() && m_ventana.seccion() == "resultados")
            m_ventana.abrirSeccion("inicio");
        m_buscado.clear();
        return;
    }
    if (que.size() < 2 || (que == m_buscado && m_ventana.seccion() == "resultados"))
        return;
    m_buscado = que;
    auto& apps = m_ventana.resultados().apps();
    apps.setTitulo("Resultados de «" + que + "»");
    apps.setCargando();
    apps.alReintentar = [this, que] { m_buscado.clear(); buscar(que); };
    m_ventana.abrirSeccion("resultados");
    m_ventana.marcar({});
    m_resultados = m_hilos.run([this, que] { return m_catalogo.buscar(que); }, [this, que](ListaApps r) {
        if (!r.aviso.empty())
            m_ventana.avisar(r.aviso);
        if (r.bien())
            m_ventana.resultados().apps().setApps(r.datos, "No hay apps que coincidan con «" + que + "».");
        else
            m_ventana.resultados().apps().setError(r.error);
    });
}

void TiendaController::abrirSeccion(const std::string& id)
{
    m_espera.stop();
    m_ventana.abrirSeccion(id);
    if (id == "cutefish")
        cargarPropias();
}

void TiendaController::enfocarBuscador()
{
    m_ventana.buscador().setFocus();
    m_ventana.buscador().selectAll();
}

void TiendaController::abrirFicha(const AppDto& pedida, bool exacta)
{
    AppDto app = pedida;
    if (const std::string id = m_biblioteca.equivalente(app.id); !exacta && id != app.id) {
        app.alterna = app.id;
        app.id = id;
    }
    if (m_ventana.seccion() != "ficha")
        m_anterior = m_ventana.seccion();
    m_ventana.ficha().setApp(app);
    m_ventana.abrirSeccion("ficha");
    m_ficha = m_hilos.run([this, id = app.id] { return m_catalogo.ficha(id); }, [this](RespuestaDto<FichaDto> r) {
        if (r.bien())
            m_ventana.ficha().setFicha(r.datos);
        else
            m_ventana.ficha().setError(r.error);
    });
}

void TiendaController::accion(const AppDto& app)
{
    using Fase = EstadoAppDto::Fase;
    switch (m_biblioteca.estado(app.id).fase) {
    case Fase::NoInstalada: m_biblioteca.instalar(app.id, app.nombre); break;
    case Fase::Actualizable: m_biblioteca.actualizar(app.id); break;
    case Fase::Instalada:
        m_biblioteca.abrir(app.id);
        m_ventana.avisar("Abriendo " + app.nombre + "…");
        break;
    default: break;
    }
}

void TiendaController::confirmarEliminar(const std::string& id, const std::string& nombre)
{
    const auto preguntar = [this, id, nombre](const std::vector<std::string>& tambien) {
        std::string texto = "Se quitará la app. Tus datos y ajustes se conservan.";
        if (!tambien.empty()) {
            texto += "\n\nTambién se quitarán, porque dependen de ella: ";
            for (size_t i = 0; i < tambien.size(); ++i)
                texto += (i ? ", " : "") + tambien[i];
            texto += ".";
        }
        m_ventana.preguntar("¿Eliminar " + nombre + "?", texto, "Eliminar",
                            [this, id, tambien] { m_biblioteca.eliminar(id, tambien); });
    };
    if (origenDe(id) == Origen::Flathub) {
        preguntar({});
        return;
    }
    // En Debian otras cosas pueden depender de ella: se mira antes de preguntar.
    m_ventana.avisar("Comprobando qué depende de " + nombre + "…");
    m_biblioteca.consultarArrastre(id, [this, preguntar, nombre](const RespuestaDto<std::vector<std::string>>& r) {
        if (r.bien())
            preguntar(r.datos);
        else
            m_ventana.avisar("No se puede eliminar " + nombre + ". " + r.error);
    });
}

void TiendaController::actualizarTodo() { m_biblioteca.actualizarTodo(); }

void TiendaController::buscarActualizaciones(bool refrescar)
{
    // Mientras se cambia algo, la respuesta saldría vieja.
    if (m_biblioteca.buscando() || m_biblioteca.actual())
        return;
    m_ventana.actualizaciones().setCargando("Buscando actualizaciones…");
    m_biblioteca.buscarActualizaciones(refrescar);
}

void TiendaController::mostrarEstado()
{
    const int cuantas = int(m_biblioteca.actualizaciones().size());
    const OperacionDto* op = m_biblioteca.actual();
    m_ventana.refrescar();
    m_ventana.setContador(cuantas);
    m_ventana.actualizaciones().setOcupado(op != nullptr);
    m_barra->setActualizaciones(cuantas, op != nullptr);

    const double avance = m_biblioteca.avance();
    const auto actividad = m_biblioteca.actividad();
    m_barra->setActividad(actividad);
    m_ventana.setActividad(actividad);
    // Al dock, solo cuando cambia lo que enseña.
    const int porcentaje = op ? std::max(0, int(avance * 100)) : -1;
    if (cuantas != m_dockContador || porcentaje != m_dockAvance) {
        m_dockContador = cuantas;
        m_dockAvance = porcentaje;
        m_dock.mostrar(cuantas, porcentaje < 0 ? -1 : porcentaje / 100.0);
    }
}

void TiendaController::salir()
{
    const auto fin = [this] {
        m_dock.mostrar(0, -1);
        if (alSalir)
            alSalir();
    };
    if (!m_biblioteca.actual()) {
        fin();
        return;
    }
    m_ventana.preguntar("Hay un cambio en marcha", "Si sales ahora se cancelará " + m_biblioteca.actual()->nombre
                            + (m_biblioteca.enCola() ? " y lo que está en cola." : "."), "Salir", fin);
}
