#pragma once

#include <functional>
#include <memory>
#include <optional>
#include <string>

#include "base/timer.h"
#include "dto/actividad.h"
#include "ui/menu.h"
#include "ui/status_item.h"
#include "ui/window.h"

// Lo que la app pone en el escritorio: su menú en la barra superior, el menú
// de su icono en el dock y el avance junto al reloj mientras trabaja.
class BarraSuperior
{
public:
    struct Acciones
    {
        std::function<void(const std::string& seccion)> abrir;
        std::function<void()> buscar;
        std::function<void()> buscarActualizaciones;
        std::function<void()> actualizarTodo;
        std::function<void(const std::string& id)> cancelar;
        std::function<void()> acercaDe;
        std::function<void()> salir;
    };
    BarraSuperior(cutefish::ui::Window& ventana, Acciones acciones);
    ~BarraSuperior();

    void setActualizaciones(int cuantas, bool ocupado);
    // El trabajo en marcha, con su barra de avance; vacío lo quita.
    void setActividad(const std::optional<ActividadDto>& actividad);
    // Unos segundos con cómo terminó.
    void mostrarFin(const std::string& nombre, bool bien);

private:
    class Avance;
    bool asegurar();
    void abrirMenu();
    cutefish::ui::Window& m_ventana;
    Acciones m_acciones;
    cutefish::ui::Menu m_menu;
    cutefish::ui::Menu m_dock;
    cutefish::ui::Menu* m_tienda = nullptr;
    size_t m_todoMenu = 0;
    size_t m_todoDock = 0;
    std::unique_ptr<cutefish::ui::StatusItem> m_item;
    Avance* m_avance = nullptr;
    std::optional<ActividadDto> m_actividad;
    std::unique_ptr<cutefish::ui::Menu> m_menuAvance;
    cutefish::base::Timer m_despedida;
};
