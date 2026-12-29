#include <algorithm>

#include "util/texto.h"
#include "view/paginas.h"

using namespace cutefish;
using namespace componentes;
using ui::ColorId;

PaginaCategorias::PaginaCategorias(const std::vector<CategoriaDto>& categorias)
{
    auto* c = desplazable(this);
    rotulo(c, "Categorías", 700)->setFontSize(22);
    auto* rejilla = c->addChild<Rejilla>(210, 64, 10);
    for (const CategoriaDto& k : categorias) {
        auto* t = rejilla->addChild<Tarjeta>();
        t->setName("categoria:" + k.id);
        t->addChild<Insignia>(k.glifo, k.color, 36);
        rotulo(t, k.titulo, 600);
        t->alPulsar = [this, k] {
            if (alElegir)
                alElegir(k);
        };
    }
}

PaginaPropias::PaginaPropias(const AccionesApp& acciones)
    : m_acciones(acciones)
{
    auto* c = desplazable(this);
    auto* arriba = c->addChild<ui::Row>();
    arriba->setLayoutHints(ancho());
    arriba->setSpacing(10);
    auto* textos = arriba->addChild<ui::Column>();
    textos->setLayoutHints(ancho());
    textos->setSpacing(2);
    rotulo(textos, "Apps Cutefish", 700)->setFontSize(22);
    rotulo(textos, "Hechas para tu escritorio. Se instala la última versión publicada en GitHub.", 400,
           ColorId::DisabledText)->setWrap(true);
    m_giro = arriba->addChild<ui::BusyIndicator>();
    m_giro->setVisible(false);
    m_lista = c->addChild<ui::Column>();
    m_lista->setLayoutHints(ancho());
    m_lista->setSpacing(12);
}

void PaginaPropias::setCargando() { m_giro->setVisible(true); }

void PaginaPropias::setFichas(const std::vector<FichaDto>& fichas)
{
    m_giro->setVisible(false);
    m_botones.clear();
    vaciar(m_lista);
    for (const FichaDto& f : fichas) {
        auto* t = m_lista->addChild<Tarjeta>();
        t->setName("propia:" + f.app.id);
        t->setLayoutHints(ancho());
        t->setMargins({18, 16, 18, 16});
        t->setSpacing(18);
        t->addChild<IconoApp>(m_acciones.imagen, f.app.id, std::string(), 80, f.app.iconoTema);
        auto* textos = t->addChild<ui::Column>();
        textos->setLayoutHints(ancho());
        textos->setSpacing(4);
        rotulo(textos, f.app.nombre, 700)->setFontSize(17);
        rotulo(textos, f.app.resumen)->setWrap(true);
        std::string detalle = f.app.desarrollador;
        if (!f.version.empty())
            detalle += "  ·  Versión " + f.version;
        if (f.bytesDescarga > 0)
            detalle += "  ·  " + texto::tamano(f.bytesDescarga);
        auto* d = rotulo(textos, detalle, 400, ColorId::DisabledText);
        d->setName("detalle:" + f.app.id);
        d->setWrap(true);
        auto* boton = t->addChild<BotonEstado>();
        boton->setName("boton-propia:" + f.app.id);
        boton->alPulsar = [this, app = f.app] { m_acciones.accion(app); };
        t->alPulsar = [this, app = f.app] { m_acciones.abrirFicha(app); };
        m_botones.emplace_back(f.app.id, boton);
    }
    refrescar();
    requestLayout();
}

void PaginaPropias::refrescar()
{
    for (auto& [id, boton] : m_botones)
        boton->setEstado(m_acciones.estado(id));
}

namespace {
constexpr const char* kQueEsUnTema = "Cambian el cristal, los colores y las animaciones del dock, los paneles y el centro de "
                                     "control. Los publica la comunidad de Cutefish en GitHub.";
} // namespace

PaginaTemas::PaginaTemas(const AccionesApp& acciones)
    : m_acciones(acciones)
{
    auto* c = desplazable(this);
    auto* arriba = c->addChild<ui::Row>();
    arriba->setLayoutHints(ancho());
    arriba->setSpacing(10);
    auto* textos = arriba->addChild<ui::Column>();
    textos->setLayoutHints(ancho());
    textos->setSpacing(2);
    rotulo(textos, "Temas", 700)->setFontSize(22);
    m_detalle = rotulo(textos, kQueEsUnTema, 400, ColorId::DisabledText);
    m_detalle->setName("detalle:temas");
    m_detalle->setWrap(true);
    m_giro = arriba->addChild<ui::BusyIndicator>();
    m_giro->setVisible(false);
    m_original = arriba->addChild<ui::Button>("Volver al original");
    m_original->setName("tema-original");
    m_original->setToolTip("El aspecto de fábrica de Cutefish");
    m_original->setVisible(false);
    m_original->onClicked = [this] {
        if (alOriginal)
            alOriginal();
    };
    m_buscar = arriba->addChild<ui::Button>("Buscar");
    m_buscar->setName("buscar-temas");
    m_buscar->setToolTip("Volver a mirar los temas publicados");
    m_buscar->onClicked = [this] {
        if (alBuscar)
            alBuscar();
    };
    m_lista = c->addChild<ui::Column>();
    m_lista->setLayoutHints(ancho());
    m_lista->setSpacing(12);
}

void PaginaTemas::setCargando() { setOcupado(true); }

void PaginaTemas::setOcupado(bool ocupado)
{
    m_giro->setVisible(ocupado);
    m_buscar->setEnabled(!ocupado);
    m_original->setEnabled(!ocupado);
    for (auto* b : m_botones)
        b->setEnabled(!ocupado);
}

void PaginaTemas::setError(const std::string& mensaje)
{
    m_detalle->setText(mensaje);
    setOcupado(false);
}

void PaginaTemas::setTemas(const TemasDto& temas)
{
    m_botones.clear();
    vaciar(m_lista);
    m_detalle->setText(!temas.admite        ? "Este Cutefish todavía no admite temas. Actualiza el sistema para usarlos."
                           : temas.temas.empty() ? "Todavía no hay temas publicados."
                                                 : kQueEsUnTema);
    m_original->setVisible(temas.admite && !temas.activo.empty());
    for (const TemaDto& t : temas.temas) {
        auto* tarjeta = m_lista->addChild<Tarjeta>();
        tarjeta->setName("tema:" + t.id);
        tarjeta->setLayoutHints(ancho());
        tarjeta->setMargins({16, 16, 18, 16});
        tarjeta->setSpacing(18);
        if (!t.vista.empty())
            tarjeta->addChild<ImagenRemota>(m_acciones.imagen, t.vista, ui::SizeF {272, 170}, 10, true);
        auto* textos = tarjeta->addChild<ui::Column>();
        textos->setLayoutHints(ancho());
        textos->setSpacing(4);
        rotulo(textos, t.nombre, 700)->setFontSize(17);
        rotulo(textos, t.descripcion)->setWrap(true);
        std::string detalle = "De " + t.autor + "  ·  Versión " + t.version;
        if (!t.licencia.empty())
            detalle += "  ·  " + t.licencia;
        if (t.sha256.empty())
            detalle += "  ·  Solo en este equipo";
        auto* d = rotulo(textos, detalle, 400, ColorId::DisabledText);
        d->setName("detalle-tema:" + t.id);
        d->setWrap(true);

        auto* fila = textos->addChild<ui::Row>();
        fila->setSpacing(8);
        ui::LayoutHints aire;
        aire.margins = {0, 8, 0, 0};
        fila->setLayoutHints(aire);
        const bool puesto = t.enUso && !t.hayNueva();
        auto* aplicar = fila->addChild<ui::Button>(puesto ? "En uso" : t.hayNueva() ? "Actualizar" : "Aplicar");
        aplicar->setName("aplicar-tema:" + t.id);
        aplicar->onClicked = [this, t] {
            if (alAplicar)
                alAplicar(t);
        };
        if (temas.admite && !puesto)
            m_botones.push_back(aplicar);
        else
            aplicar->setEnabled(false);
        // Uno que no está publicado puede ser obra de quien usa el equipo: no se borra desde aquí.
        if (!t.instalada.empty() && !t.sha256.empty()) {
            auto* quitar = fila->addChild<ui::Button>("Quitar");
            quitar->setName("quitar-tema:" + t.id);
            quitar->onClicked = [this, t] {
                if (alQuitar)
                    alQuitar(t);
            };
            m_botones.push_back(quitar);
        }
    }
    setOcupado(false);
    requestLayout();
}

PaginaResultados::PaginaResultados(const AccionesApp& acciones)
{
    m_apps = desplazable(this)->addChild<SeccionApps>("", acciones);
}

PaginaPaquetes::PaginaPaquetes(Modo modo, const AccionesApp& acciones)
    : m_modo(modo)
    , m_acciones(acciones)
{
    auto* c = desplazable(this);
    auto* arriba = c->addChild<ui::Row>();
    arriba->setLayoutHints(ancho());
    arriba->setSpacing(10);
    auto* textos = arriba->addChild<ui::Column>();
    textos->setLayoutHints(ancho());
    textos->setSpacing(2);
    rotulo(textos, modo == Modo::Instaladas ? "Instaladas" : "Actualizaciones", 700)->setFontSize(22);
    m_detalle = rotulo(textos, {}, 400, ColorId::DisabledText);
    m_detalle->setName(modo == Modo::Instaladas ? "detalle:instaladas" : "detalle:actualizaciones");
    m_detalle->setWrap(true);
    m_giro = arriba->addChild<ui::BusyIndicator>();
    m_giro->setVisible(false);
    if (modo == Modo::Instaladas) {
        auto* limpiar = arriba->addChild<ui::Button>("Limpiar");
        limpiar->setName("limpiar");
        limpiar->setToolTip("Quitar los componentes de Flatpak que ya no usa ninguna app");
        limpiar->onClicked = [this] {
            if (alLimpiar)
                alLimpiar();
        };
    }
    if (modo == Modo::Actualizaciones) {
        m_buscar = arriba->addChild<ui::Button>("Buscar");
        m_buscar->onClicked = [this] {
            if (alBuscar)
                alBuscar();
        };
        m_todo = arriba->addChild<ui::Button>("Actualizar todo");
        m_todo->setName("actualizar-todo");
        m_todo->onClicked = [this] {
            if (alActualizarTodo)
                alActualizarTodo();
        };
        m_todo->setVisible(false);
    }
    m_lista = c->addChild<ui::Column>();
    m_lista->setLayoutHints(ancho());
    m_lista->setSpacing(8);
}

void PaginaPaquetes::setCargando(const std::string& mensaje)
{
    m_detalle->setText(mensaje);
    m_giro->setVisible(true);
    if (m_buscar)
        m_buscar->setEnabled(false);
}

void PaginaPaquetes::setError(const std::string& mensaje)
{
    m_detalle->setText(mensaje);
    m_giro->setVisible(false);
    if (m_buscar)
        m_buscar->setEnabled(true);
}

void PaginaPaquetes::setPaquetes(const std::vector<PaqueteDto>& paquetes)
{
    m_giro->setVisible(false);
    m_botones.clear();
    m_eliminar.clear();
    vaciar(m_lista);
    m_cuantos = paquetes.size();
    size_t componentes = 0;
    size_t delSistema = 0;
    // Cada grupo con su título, en el orden en que se crean.
    Rejilla* apps = nullptr;
    Rejilla* sistema = nullptr;
    Rejilla* compartidos = nullptr;
    const auto grupo = [&](const char* titulo) {
        if (m_modo == Modo::Actualizaciones)
            rotulo(m_lista, titulo, 600)->setFontSize(15);
        auto* r = m_lista->addChild<Rejilla>(460, 68, 8);
        r->setLayoutHints(ancho());
        return r;
    };
    const auto hay = [&](bool esApp, Origen origen) {
        return std::any_of(paquetes.begin(), paquetes.end(), [&](const PaqueteDto& p) {
            return p.esApp == esApp && (esApp || origenDe(p.id) == origen);
        });
    };
    if (hay(true, Origen::Flathub))
        apps = grupo("Apps");
    if (hay(false, Origen::Debian))
        sistema = grupo("Paquetes del sistema");
    if (hay(false, Origen::Flathub))
        compartidos = grupo("Componentes compartidos");
    for (const PaqueteDto& p : paquetes) {
        const bool deDebian = origenDe(p.id) == Origen::Debian;
        if (!p.esApp)
            ++(deDebian ? delSistema : componentes);
        AppDto app;
        app.id = p.id;
        app.nombre = p.nombre;
        app.resumen = p.resumen;
        app.iconoTema = p.iconoTema;
        auto* t = (p.esApp ? apps : deDebian ? sistema : compartidos)->addChild<Tarjeta>();
        t->setName("paquete:" + p.id);
        if (p.esApp)
            t->addChild<IconoApp>(m_acciones.imagen, p.id, std::string(), 44, p.iconoTema);
        else
            t->addChild<Insignia>(deDebian ? "as-sistema" : "as-instaladas", ui::accent::grey, 36);
        auto* textos = t->addChild<ui::Column>();
        textos->setLayoutHints(ancho());
        textos->setSpacing(2);
        textos->addChild<NombreConFuente>(p.nombre, fuenteDe(p.id));
        std::string detalle = p.version;
        if (!p.tamano.empty())
            detalle += (detalle.empty() ? "" : "  ·  ") + p.tamano;
        // El nombre de un paquete no siempre dice qué es.
        if (!p.esApp && !p.resumen.empty())
            detalle += (detalle.empty() ? "" : "  ·  ") + p.resumen;
        rotulo(textos, detalle, 400, ColorId::DisabledText);
        if (m_modo == Modo::Instaladas) {
            auto* quitar = t->addChild<ui::Button>("Eliminar");
            quitar->setName("eliminar:" + p.id);
            quitar->setVisible(p.id != kEstaTienda);
            quitar->onClicked = [this, p] {
                if (alEliminar)
                    alEliminar(p);
            };
            m_eliminar.push_back(quitar);
        }
        auto* boton = t->addChild<BotonEstado>();
        boton->setName("boton-paquete:" + p.id);
        boton->alPulsar = [this, app] { m_acciones.accion(app); };
        if (p.esApp)
            t->alPulsar = [this, app] { m_acciones.abrirFicha(app); };
        m_botones.emplace_back(p.id, boton);
    }
    if (m_modo == Modo::Instaladas) {
        m_detalle->setText(paquetes.empty() ? "Todavía no has instalado apps."
                           : paquetes.size() == 1 ? "1 app" : std::to_string(paquetes.size()) + " apps");
    } else {
        const size_t deApps = paquetes.size() - componentes - delSistema;
        std::vector<std::string> partes;
        const auto contar = [&](size_t n, const char* uno, const char* varios) {
            if (n)
                partes.push_back(std::to_string(n) + " " + (n == 1 ? uno : varios));
        };
        contar(deApps, "app", "apps");
        contar(componentes, "componente compartido", "componentes compartidos");
        contar(delSistema, "paquete del sistema", "paquetes del sistema");
        std::string s;
        for (size_t i = 0; i < partes.size(); ++i)
            s += (i == 0 ? "" : i + 1 == partes.size() ? " y " : ", ") + partes[i];
        m_detalle->setText(s.empty() ? "Todo está al día." : s + " por actualizar");
        m_todo->setVisible(!paquetes.empty());
    }
    setOcupado(m_ocupado);
    refrescar();
    requestLayout();
}

void PaginaPaquetes::setOcupado(bool ocupado)
{
    m_ocupado = ocupado;
    if (m_todo)
        m_todo->setEnabled(!ocupado);
    if (m_buscar)
        m_buscar->setEnabled(!ocupado && !m_giro->isVisible());
}

void PaginaPaquetes::refrescar()
{
    using Fase = EstadoAppDto::Fase;
    for (size_t i = 0; i < m_botones.size(); ++i) {
        const EstadoAppDto e = m_acciones.estado(m_botones[i].first);
        m_botones[i].second->setEstado(e);
        if (i < m_eliminar.size())
            m_eliminar[i]->setEnabled(e.fase == Fase::Instalada || e.fase == Fase::Actualizable);
    }
}
