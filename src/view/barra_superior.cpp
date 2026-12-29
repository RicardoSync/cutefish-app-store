#include "view/barra_superior.h"

#include <algorithm>

#include "ui/application.h"
#include "ui/icon.h"
#include "ui/keys.h"
#include "ui/label.h"
#include "ui/layout.h"
#include "ui/painter.h"
#include "ui/shortcut_convention.h"

using namespace cutefish;

// Marca, nombre, barra y porcentaje, del ancho que deja la barra superior.
class BarraSuperior::Avance : public ui::Row
{
public:
    Avance()
    {
        setMargins({8, 0, 8, 0});
        setSpacing(6);
        m_icono = addChild<ui::Icon>("as-marca", 15);
        m_nombre = addChild<ui::Label>();
        m_nombre->setWeight(500);
        ui::LayoutHints ancho;
        ancho.fillWidth = true;
        m_nombre->setLayoutHints(ancho);
        m_linea = addChild<Linea>();
        m_cifra = addChild<ui::Label>();
        m_cifra->setWeight(600);
        m_cifra->setFontFeatures({{"tnum", 1}});
    }
    void poner(const std::string& icono, const std::string& nombre, const std::string& cifra, double avance)
    {
        m_icono->setIconName(icono);
        m_nombre->setText(nombre);
        m_cifra->setText(cifra);
        m_cifra->setVisible(!cifra.empty());
        m_linea->setVisible(!cifra.empty());
        m_linea->avance = avance;
        m_linea->requestPaint();
    }
    void pintar(ui::Color color)
    {
        m_icono->setColor(color);
        m_nombre->setColor(color);
        m_cifra->setColor(color);
        m_linea->color = color;
        m_linea->requestPaint();
    }
    std::function<void()> alPulsar;
    bool acceptsPointer() const override { return true; }

protected:
    void pointerPress(const ui::PointerEvent&) override
    {
        if (alPulsar)
            alPulsar();
    }

private:
    class Linea : public ui::View
    {
    public:
        double avance = -1;
        ui::Color color;
        ui::SizeF sizeHint() const override { return {54, 5}; }

    protected:
        void paint(ui::Painter& painter) override
        {
            const ui::RectF r = localRect();
            painter.fillRoundedRect(r, r.height / 2, color.withAlpha(0.25));
            if (avance > 0)
                painter.fillRoundedRect({0, 0, std::max(r.height, r.width * std::min(1.0, avance)), r.height},
                                        r.height / 2, color);
        }
    };
    ui::Icon* m_icono;
    ui::Label* m_nombre;
    Linea* m_linea;
    ui::Label* m_cifra;
};

BarraSuperior::BarraSuperior(ui::Window& ventana, Acciones acciones)
    : m_ventana(ventana)
    , m_acciones(std::move(acciones))
{
    // Command o Ctrl, según el modo de teclado de Cutefish.
    const uint32_t mod = ui::commandKeys() ? ui::SuperModifier : ui::ControlModifier;
    const auto tecla = [&](ui::Menu* menu, size_t fila, const char* letra, std::function<void()> accion) {
        menu->setItemKeyEquivalent(fila, letra, mod);
        m_ventana.addShortcut(mod, ui::key::letter(letra[0]), std::move(accion));
    };
    const auto ir = [this](const char* seccion) {
        return [this, s = std::string(seccion)] { m_acciones.abrir(s); };
    };

    auto* app = m_menu.addSubmenu("App Store");
    app->setRole(ui::MenuRole::Application);
    app->addItem("Acerca de App Store", [this] { m_acciones.acercaDe(); });
    app->addSeparator();
    tecla(app, app->addItem("Salir de App Store", [this] { m_acciones.salir(); }), "q", [this] { m_acciones.salir(); });

    m_tienda = m_menu.addSubmenu("Tienda");
    tecla(m_tienda, m_tienda->addItem("Buscar apps…", [this] { m_acciones.buscar(); }), "f",
          [this] { m_acciones.buscar(); });
    m_tienda->addSeparator();
    tecla(m_tienda, m_tienda->addItem("Buscar actualizaciones", [this] { m_acciones.buscarActualizaciones(); }), "r",
          [this] { m_acciones.buscarActualizaciones(); });
    m_todoMenu = m_tienda->addItem("Actualizar todo", [this] { m_acciones.actualizarTodo(); });

    auto* ver = m_menu.addSubmenu("Ir");
    tecla(ver, ver->addItem("Inicio", ir("inicio")), "1", ir("inicio"));
    tecla(ver, ver->addItem("Categorías", ir("categorias")), "2", ir("categorias"));
    tecla(ver, ver->addItem("Apps Cutefish", ir("cutefish")), "3", ir("cutefish"));
    tecla(ver, ver->addItem("Temas", ir("temas")), "4", ir("temas"));
    tecla(ver, ver->addItem("Instaladas", ir("instaladas")), "5", ir("instaladas"));
    tecla(ver, ver->addItem("Actualizaciones", ir("actualizaciones")), "6", ir("actualizaciones"));

    m_dock.addItem("Buscar apps…", [this] { m_acciones.buscar(); });
    m_dock.addItem("Instaladas", ir("instaladas"));
    m_dock.addItem("Actualizaciones", ir("actualizaciones"));
    m_todoDock = m_dock.addItem("Actualizar todo", [this] { m_acciones.actualizarTodo(); });

    m_despedida.setSingleShot(true);
    m_despedida.onTimeout = [this] { setActividad(m_actividad); };
    setActualizaciones(0, false);
    ui::Application::instance()->setMainMenu(&m_menu);
    ui::Application::instance()->setDockMenu(&m_dock);
}

BarraSuperior::~BarraSuperior()
{
    ui::Application::instance()->setMainMenu(nullptr);
    ui::Application::instance()->setDockMenu(nullptr);
}

void BarraSuperior::setActualizaciones(int cuantas, bool ocupado)
{
    const std::string t = cuantas > 0 ? "Actualizar todo (" + std::to_string(cuantas) + ")" : "Actualizar todo";
    m_tienda->setItemText(m_todoMenu, t);
    m_tienda->setItemEnabled(m_todoMenu, cuantas > 0 && !ocupado);
    m_dock.setItemText(m_todoDock, t);
    m_dock.setItemEnabled(m_todoDock, cuantas > 0 && !ocupado);
}

bool BarraSuperior::asegurar()
{
    if (!ui::Application::instance()->hasConnection() || !ui::StatusItem::isSupported())
        return false;
    if (!m_item) {
        m_item = std::make_unique<ui::StatusItem>();
        m_item->setIdentifier("cutefish-app-store-avance");
        auto vista = std::make_unique<Avance>();
        m_avance = vista.get();
        m_avance->alPulsar = [this] { abrirMenu(); };
        m_item->setContentView(std::move(vista));
        // Ancho fijo: que no se muevan los demás iconos con cada cifra.
        m_item->setWidth(230);
        m_item->onAppearanceChanged = [this] { m_avance->pintar(m_item->foregroundColor()); };
        m_avance->pintar(m_item->foregroundColor());
        m_item->show();
    }
    return true;
}

void BarraSuperior::setActividad(const std::optional<ActividadDto>& actividad)
{
    m_actividad = actividad;
    if (!actividad) {
        // Si se está enseñando cómo terminó, se quita sola.
        if (!m_despedida.isActive()) {
            m_menuAvance.reset();
            m_avance = nullptr;
            m_item.reset();
        }
        return;
    }
    if (!asegurar())
        return;
    m_despedida.stop();
    m_avance->poner("as-marca", actividad->nombre,
                    actividad->avance < 0 || actividad->cancelando ? "…" : std::to_string(int(actividad->avance * 100)) + " %",
                    actividad->avance);
    m_avance->setToolTip(actividad->titulo + "\n" + actividad->detalle);
}

void BarraSuperior::mostrarFin(const std::string& nombre, bool bien)
{
    // Si ya empezó lo siguiente, manda eso.
    if (m_actividad && m_actividad->avance >= 0)
        return;
    if (!asegurar())
        return;
    m_avance->poner(bien ? "as-listo" : "as-fallo", bien ? nombre + ": listo" : nombre, {}, -1);
    m_avance->setToolTip({});
    m_despedida.start(std::chrono::seconds(5));
}

void BarraSuperior::abrirMenu()
{
    m_menuAvance = std::make_unique<ui::Menu>();
    if (m_actividad) {
        m_menuAvance->setItemEnabled(m_menuAvance->addItem(m_actividad->titulo, [] {}), false);
        m_menuAvance->setItemEnabled(m_menuAvance->addItem(m_actividad->detalle, [] {}), false);
        m_menuAvance->addSeparator();
        const size_t fila = m_menuAvance->addItem("Cancelar", [this, id = m_actividad->id] { m_acciones.cancelar(id); });
        m_menuAvance->setItemEnabled(fila, !m_actividad->cancelando);
    }
    m_menuAvance->addItem("Abrir App Store", [this] { m_ventana.activate(); });
    m_menuAvance->popupAt(&m_item->window(), {0, m_item->height()});
}
