#include "view/ventana.h"

#include "base/signal.h"
#include "ui/window_header.h"
#include "util/recursos.h"
#include "view/acerca.h"
#include "view/glifos.h"

using namespace cutefish;
using namespace componentes;
using ui::ColorId;

// Una fila de la barra lateral, con un contador opcional.
class Ventana::Entrada : public ui::Row
{
public:
    Entrada(const std::string& id, const std::string& titulo, const std::string& glifo, ui::Color color)
    {
        setName("seccion:" + id);
        setLayoutHints(ancho());
        setMargins({8, 6, 10, 6});
        setSpacing(10);
        addChild<Insignia>(glifo, color, 24);
        m_texto = rotulo(this, titulo, 500);
        m_contador = addChild<ui::Label>();
        m_contador->setWeight(600);
        m_contador->setVisible(false);
    }
    std::function<void()> alPulsar;
    void setElegida(bool elegida)
    {
        m_elegida = elegida;
        m_texto->setColor(elegida ? ColorId::HighlightedText : ColorId::Text);
        m_contador->setColor(elegida ? ColorId::HighlightedText : ColorId::DisabledText);
        requestPaint();
    }
    void setContador(int n)
    {
        m_contador->setText(std::to_string(n));
        m_contador->setVisible(n > 0);
    }
    bool acceptsPointer() const override { return true; }

protected:
    void paint(ui::Painter& painter) override
    {
        const ui::Theme& tema = ui::Theme::current();
        if (m_elegida)
            painter.fillRoundedRect(localRect(), tema.mediumRadius, tema.highlight, ui::themeCorners());
        else if (m_encima)
            painter.fillRoundedRect(localRect(), tema.mediumRadius, tema.text.withAlpha(0.06), ui::themeCorners());
    }
    void pointerEnter() override { m_encima = true; requestPaint(); }
    void pointerLeave() override { m_encima = false; requestPaint(); }
    void pointerPress(const ui::PointerEvent& event) override
    {
        if (event.button == ui::MouseButton::Left && alPulsar)
            alPulsar();
    }

private:
    ui::Label* m_texto;
    ui::Label* m_contador;
    bool m_elegida = false;
    bool m_encima = false;
};

// «Instalando GIMP», con su barra y un botón para cancelar.
class Ventana::Actividad : public ui::Column
{
public:
    Actividad()
    {
        setName("actividad");
        setLayoutHints(ancho());
        setMargins({12, 10, 12, 12});
        setSpacing(6);
        auto* arriba = addChild<ui::Row>();
        arriba->setLayoutHints(ancho());
        arriba->setSpacing(6);
        m_titulo = rotulo(arriba, {}, 600);
        m_titulo->setName("actividad:titulo");
        m_cancelar = arriba->addChild<Cruz>();
        m_cancelar->setName("actividad:cancelar");
        m_cancelar->setToolTip("Cancelar");
        m_barra = addChild<ui::ProgressBar>();
        m_barra->setLayoutHints(ancho());
        m_detalle = rotulo(this, {}, 400, ColorId::DisabledText);
        m_detalle->setName("actividad:detalle");
        m_detalle->setFontSize(11);
        m_detalle->setFontFeatures({{"tnum", 1}});
        setVisible(false);
    }
    void poner(const ActividadDto& a, std::function<void()> alCancelar)
    {
        m_titulo->setText(a.titulo);
        m_detalle->setText(a.detalle);
        m_barra->setIndeterminate(a.avance < 0);
        if (a.avance >= 0)
            m_barra->setValue(a.avance);
        m_cancelar->setVisible(!a.cancelando);
        m_cancelar->alPulsar = std::move(alCancelar);
    }

protected:
    void paint(ui::Painter& painter) override
    {
        const ui::Theme& tema = ui::Theme::current();
        painter.fillRoundedRect(localRect(), tema.hugeRadius, tema.secondBackground, ui::themeCorners());
    }

private:
    class Cruz : public ui::Row
    {
    public:
        Cruz() { addChild<ui::Icon>("as-cerrar", 16); }
        std::function<void()> alPulsar;
        bool acceptsPointer() const override { return true; }

    protected:
        void pointerRelease(const ui::PointerEvent& e) override
        {
            // Una copia: al cancelar se cambia la original.
            if (const auto f = alPulsar; f && e.button == ui::MouseButton::Left && localRect().contains(e.position))
                f();
        }
    };
    ui::Label* m_titulo;
    ui::Label* m_detalle;
    ui::ProgressBar* m_barra;
    Cruz* m_cancelar;
};

namespace {

// El logotipo con el nombre, en la versión que se lee sobre el tema actual.
class Logotipo : public ui::View
{
public:
    Logotipo()
        : m_imagen(addChild<ui::ImageView>())
    {
        m_imagen->setFillMode(ui::ImageView::FillMode::PreserveAspectFit);
        m_imagen->setSourceSize(sizeHint());
        elegir();
        m_tema = ui::Theme::changed().connect([this] { elegir(); });
    }
    ui::SizeF sizeHint() const override { return {92, 26}; }

protected:
    void layout() override { m_imagen->setGeometry(localRect()); }

private:
    void elegir()
    {
        m_imagen->setSource(recursos::ruta(ui::Theme::current().darkMode ? "logo-con-nombre-oscuro.svg"
                                                                         : "logo-con-nombre-claro.svg"));
    }
    ui::ImageView* m_imagen;
    base::Subscription m_tema;
};

} // namespace

Ventana::Ventana(const std::string& usuario, const std::vector<CategoriaDto>& categorias, AccionesApp acciones)
    : m_acciones(std::move(acciones))
    , m_aviso(&m_window)
{
    registrarGlifos();
    m_window.setTitle("App Store");
    m_window.setMinimumSize({760, 500});
    m_window.resize({1040, 720});

    auto raiz = std::make_unique<ui::Column>();
    auto* cabecera = raiz->addChild<ui::WindowHeader>();
    cabecera->setLayoutHints(ancho());
    cabecera->setContentUnderButtons(true);
    auto* titulo = cabecera->setContent<ui::Row>();
    titulo->addStretch();
    titulo->addChild<Logotipo>();
    titulo->addStretch();

    auto* cuerpo = raiz->addChild<ui::Row>();
    cuerpo->setLayoutHints(todo());
    auto* lateral = cuerpo->addChild<ui::Column>();
    ui::LayoutHints fijo;
    fijo.preferredWidth = 212;
    fijo.fillHeight = true;
    lateral->setLayoutHints(fijo);
    lateral->setMargins({12, 8, 0, 16});
    lateral->setSpacing(4);
    m_buscador = lateral->addChild<ui::SearchField>("Buscar apps");
    m_buscador->setName("buscador");
    ui::LayoutHints campo = ancho();
    campo.margins = {0, 0, 0, 8};
    m_buscador->setLayoutHints(campo);

    const auto entrada = [&](const char* id, const char* titulo, const char* glifo, ui::Color color) {
        auto* e = lateral->addChild<Entrada>(id, titulo, glifo, color);
        e->alPulsar = [this, clave = std::string(id)] {
            if (alElegirSeccion)
                alElegirSeccion(clave);
        };
        m_entradas[id] = e;
    };
    entrada("inicio", "Inicio", "as-inicio", ui::accent::blue);
    entrada("categorias", "Categorías", "as-categorias", ui::accent::orange);
    entrada("cutefish", "Apps Cutefish", "as-marca", ui::accent::pink);
    entrada("temas", "Temas", "as-temas", ui::accent::red);
    entrada("instaladas", "Instaladas", "as-instaladas", ui::accent::green);
    entrada("actualizaciones", "Actualizaciones", "as-actualizar", ui::accent::purple);
    lateral->addStretch();
    lateral->addChild<Entrada>("acerca", "Acerca de", "as-acerca", ui::accent::grey)->alPulsar = [this] {
        if (alAcercaDe)
            alAcercaDe();
    };
    m_actividad = lateral->addChild<Actividad>();

    auto* contenido = cuerpo->addChild<ui::Column>();
    contenido->setLayoutHints(todo());
    m_paginas["inicio"] = m_inicio = contenido->addChild<PaginaInicio>(usuario, m_acciones);
    m_paginas["categorias"] = m_categorias = contenido->addChild<PaginaCategorias>(categorias);
    m_paginas["cutefish"] = m_propias = contenido->addChild<PaginaPropias>(m_acciones);
    m_paginas["temas"] = m_temas = contenido->addChild<PaginaTemas>(m_acciones);
    m_paginas["resultados"] = m_resultados = contenido->addChild<PaginaResultados>(m_acciones);
    m_paginas["instaladas"] = m_instaladas =
        contenido->addChild<PaginaPaquetes>(PaginaPaquetes::Modo::Instaladas, m_acciones);
    m_paginas["actualizaciones"] = m_actualizaciones =
        contenido->addChild<PaginaPaquetes>(PaginaPaquetes::Modo::Actualizaciones, m_acciones);
    m_paginas["ficha"] = m_ficha = contenido->addChild<PaginaFicha>(m_acciones);
    for (auto& [id, pagina] : m_paginas)
        pagina->setLayoutHints(todo());

    m_window.setContentView(std::move(raiz));
    abrirSeccion("inicio");
}

void Ventana::abrirSeccion(const std::string& id)
{
    if (!m_paginas.contains(id))
        return;
    m_seccion = id;
    for (auto& [clave, pagina] : m_paginas)
        pagina->setVisible(clave == id);
    // La ficha y los resultados dejan marcada la entrada de donde vienen.
    if (m_entradas.contains(id))
        marcar(id);
}

void Ventana::marcar(const std::string& id)
{
    for (auto& [clave, entrada] : m_entradas)
        entrada->setElegida(clave == id);
}

void Ventana::setContador(int n) { m_entradas["actualizaciones"]->setContador(n); }

void Ventana::setActividad(const std::optional<ActividadDto>& a)
{
    m_actividad->setVisible(a.has_value());
    if (a)
        m_actividad->poner(*a, [this, id = a->id] {
            if (alCancelar)
                alCancelar(id);
        });
}

void Ventana::refrescar()
{
    m_inicio->refrescar();
    m_propias->refrescar();
    m_resultados->apps().refrescar();
    m_instaladas->refrescar();
    m_actualizaciones->refrescar();
    m_ficha->refrescar();
}

void Ventana::preguntar(const std::string& titulo, const std::string& texto, const std::string& boton,
                        std::function<void()> alAceptar, bool destructivo)
{
    m_pregunta = std::make_unique<ui::ConfirmDialog>(&m_window, titulo, texto);
    m_pregunta->setConfirmText(boton);
    m_pregunta->setCancelText("Cancelar");
    m_pregunta->setDestructive(destructivo);
    m_pregunta->onAccepted = std::move(alAceptar);
    m_pregunta->show();
}

void Ventana::mostrarAcerca(std::function<void(const std::string&)> alAbrirWeb)
{
    m_acerca = crearAcerca(&m_window, std::move(alAbrirWeb));
    m_acerca->show();
}
