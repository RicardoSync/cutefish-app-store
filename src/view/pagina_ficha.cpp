#include "util/texto.h"
#include "view/paginas.h"

#include "ui/scroll_view.h"

using namespace cutefish;
using namespace componentes;
using ui::ColorId;

namespace {

void dato(ui::View* padre, const std::string& titulo, const std::string& valor)
{
    if (valor.empty())
        return;
    auto* c = padre->addChild<Tarjeta>();
    auto* textos = c->addChild<ui::Column>();
    textos->setLayoutHints(ancho());
    textos->setSpacing(2);
    auto* t = rotulo(textos, titulo, 500, ColorId::DisabledText);
    t->setFontSize(11);
    rotulo(textos, valor, 600);
}

} // namespace

PaginaFicha::PaginaFicha(const AccionesApp& acciones)
    : m_acciones(acciones)
{
    m_cambio.setSingleShot(true);
    m_cambio.onTimeout = [this] {
        if (alCambiarFuente)
            alCambiarFuente(m_app);
    };
    m_contenido = desplazable(this);
    auto* volver = m_contenido->addChild<Tarjeta>();
    volver->setName("volver");
    volver->setMargins({8, 6, 14, 6});
    volver->setSpacing(4);
    volver->addChild<ui::Icon>("as-volver", 16);
    volver->addChild<ui::Label>("Volver");
    volver->alPulsar = [this] {
        if (alVolver)
            alVolver();
    };
    m_cabecera = m_contenido->addChild<ui::Column>();
    m_cabecera->setLayoutHints(ancho());
    m_cabecera->setSpacing(12);
    m_cuerpo = m_contenido->addChild<ui::Column>();
    m_cuerpo->setLayoutHints(ancho());
    m_cuerpo->setSpacing(14);
}

void PaginaFicha::cabecera()
{
    vaciar(m_cabecera);
    auto* f = m_cabecera->addChild<ui::Row>();
    f->setLayoutHints(ancho());
    f->setSpacing(18);
    f->addChild<IconoApp>(m_acciones.imagen, m_app.id, m_app.icono, 96, m_app.iconoTema);
    auto* textos = f->addChild<ui::Column>();
    textos->setLayoutHints(ancho());
    textos->setSpacing(4);
    auto* nombre = rotulo(textos, m_app.nombre, 700);
    nombre->setName("ficha:nombre");
    nombre->setFontSize(24);
    auto* resumen = rotulo(textos, m_app.resumen);
    resumen->setWrap(true);
    if (!m_app.desarrollador.empty()) {
        auto* d = textos->addChild<ui::Row>();
        d->setLayoutHints(ancho());
        d->setSpacing(5);
        if (m_app.verificada) {
            auto* sello = d->addChild<ui::Icon>("as-verificada", 14);
            sello->setColor(ui::ColorId::Highlight);
            sello->setToolTip("Publicada por sus autores, según Flathub");
        }
        rotulo(d, m_app.desarrollador, 400, ColorId::DisabledText);
    }

    auto* botones = m_cabecera->addChild<ui::Row>();
    botones->setLayoutHints(ancho());
    botones->setSpacing(10);
    m_boton = botones->addChild<BotonEstado>();
    m_boton->setName("ficha:accion");
    m_boton->alPulsar = [this] { m_acciones.accionExacta(m_app); };
    m_eliminar = botones->addChild<ui::Button>("Eliminar");
    m_eliminar->setName("ficha:eliminar");
    m_eliminar->onClicked = [this] {
        if (alEliminar)
            alEliminar(m_app);
    };
    m_cancelar = botones->addChild<ui::Button>("Cancelar");
    m_cancelar->setName("ficha:cancelar");
    m_cancelar->onClicked = [this] {
        if (alCancelar)
            alCancelar(m_app);
    };
    m_barra = botones->addChild<ui::ProgressBar>();
    m_barra->setLayoutHints(ancho());
    if (!m_app.alterna.empty()) {
        auto* fuente = m_cabecera->addChild<ui::Row>();
        fuente->setSpacing(10);
        fuente->addChild<ui::Label>("Instalar desde")->setColor(ColorId::DisabledText);
        auto* cual = fuente->addChild<ui::SegmentedControl>(std::vector<std::string> {"Flathub", "Debian"});
        cual->setName("ficha:fuente");
        cual->setLayoutHints(tamano(200, cual->sizeHint().height));
        cual->setCurrentIndex(origenDe(m_app.id) == Origen::Debian ? 1 : 0);
        cual->onCurrentChanged = [this](int) {
            // Después de este clic: cambiar de ficha borra este control.
            m_cambio.start(std::chrono::milliseconds(0));
        };
    }
    refrescar();
}

void PaginaFicha::setApp(const AppDto& app)
{
    m_app = app;
    cabecera();
    vaciar(m_cuerpo);
    auto* carga = m_cuerpo->addChild<ui::Row>();
    carga->setLayoutHints(ancho());
    carga->setMargins({0, 40, 0, 40});
    carga->addStretch();
    carga->addChild<ui::BusyIndicator>();
    carga->addStretch();
    static_cast<ui::ScrollView*>(children().front().get())->setScrollPosition({0, 0});
}

void PaginaFicha::setError(const std::string& mensaje)
{
    vaciar(m_cuerpo);
    rotulo(m_cuerpo, mensaje, 400, ColorId::DisabledText)->setWrap(true);
}

void PaginaFicha::setFicha(const FichaDto& ficha)
{
    // La búsqueda no siempre trae lo mismo que la ficha: manda la ficha.
    const int64_t mes = m_app.instalacionesMes;
    const AppDto antes = m_app;
    m_app = ficha.app;
    if (m_app.alterna.empty())
        m_app.alterna = antes.alterna;
    if (m_app.icono.empty() && m_app.iconoTema.empty()) {
        m_app.icono = antes.icono;
        m_app.iconoTema = antes.iconoTema;
    }
    // Un paquete sin ficha solo sabe su propio nombre.
    if (origenDe(m_app.id) == Origen::Debian && m_app.nombre == paqueteDe(m_app.id) && !antes.nombre.empty())
        m_app.nombre = antes.nombre;
    m_app.instalacionesMes = mes;
    cabecera();
    vaciar(m_cuerpo);

    if (!ficha.capturas.empty()) {
        auto* tira = m_cuerpo->addChild<ui::ScrollView>();
        tira->setScrollDirections(true, false);
        ui::LayoutHints h = ancho();
        h.preferredHeight = 260;
        tira->setLayoutHints(h);
        auto* fila = tira->setContent<ui::Row>();
        fila->setSpacing(12);
        for (const std::string& url : ficha.capturas)
            fila->addChild<ImagenRemota>(m_acciones.imagen, url, ui::SizeF {430, 250}, 12, false);
    }

    auto* datos = m_cuerpo->addChild<Rejilla>(150, 56, 10);
    dato(datos, "Fuente", fuenteDe(m_app.id));
    dato(datos, "Versión", ficha.version);
    dato(datos, "Descarga", texto::tamano(ficha.bytesDescarga));
    if (ficha.paquetes > 1)
        dato(datos, "Paquetes que trae", std::to_string(ficha.paquetes));
    dato(datos, "Instalada ocupa", texto::tamano(ficha.bytesInstalada));
    if (mes > 0)
        dato(datos, "Instalaciones al mes", texto::cantidad(mes));
    dato(datos, "Licencia", ficha.licencia);

    if (ficha.conPermisos || origenDe(m_app.id) == Origen::Debian) {
        rotulo(m_cuerpo, "Permisos", 700)->setFontSize(18);
        auto* nota = rotulo(m_cuerpo, !ficha.conPermisos ? "Los paquetes .deb no van aislados: la app puede usar todo lo que tú puedes usar."
                                      : ficha.permisos.empty() ? "No pide ningún permiso especial."
                                                               : "Lo que puede usar sin preguntarte, según Flathub.",
                            400, ColorId::DisabledText);
        nota->setName("ficha:permisos");
        nota->setWrap(true);
        if (!ficha.permisos.empty()) {
            auto* rejilla = m_cuerpo->addChild<Rejilla>(300, 60, 10);
            for (const PermisoDto& p : ficha.permisos) {
                auto* t = rejilla->addChild<Tarjeta>();
                t->setToolTip(p.detalle);
                t->addChild<Insignia>(p.glifo, p.amplio ? ui::accent::orange : ui::accent::grey, 32);
                auto* textos = t->addChild<ui::Column>();
                textos->setLayoutHints(ancho());
                textos->setSpacing(2);
                rotulo(textos, p.titulo, 600);
                rotulo(textos, p.detalle, 400, ColorId::DisabledText);
            }
        }
    }

    if (!ficha.descripcion.empty()) {
        rotulo(m_cuerpo, "Descripción", 700)->setFontSize(18);
        auto* d = rotulo(m_cuerpo, ficha.descripcion);
        d->setName("ficha:descripcion");
        d->setWrap(true);
    }
    if (ficha.web.starts_with("https://") || ficha.web.starts_with("http://")) {
        auto* web = m_cuerpo->addChild<ui::Button>("Abrir su página web");
        web->onClicked = [this, url = ficha.web] {
            if (alAbrirWeb)
                alAbrirWeb(url);
        };
    }
    requestLayout();
}

void PaginaFicha::refrescar()
{
    using Fase = EstadoAppDto::Fase;
    if (!m_boton)
        return;
    const EstadoAppDto e = m_acciones.estadoExacto(m_app.id);
    const bool activa = e.fase == Fase::EnCola || e.fase == Fase::Trabajando || e.fase == Fase::Cancelando;
    m_boton->setEstado(e);
    m_eliminar->setVisible(m_app.id != kEstaTienda && (e.fase == Fase::Instalada || e.fase == Fase::Actualizable));
    m_cancelar->setVisible(activa);
    m_cancelar->setEnabled(e.fase != Fase::Cancelando);
    m_barra->setVisible(activa);
    m_barra->setIndeterminate(e.avance < 0);
    if (e.avance >= 0)
        m_barra->setValue(e.avance);
}
