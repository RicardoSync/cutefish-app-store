#pragma once

#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "dto/actividad.h"
#include "ui/dialog_window.h"
#include "ui/search_field.h"
#include "ui/toast.h"
#include "ui/window.h"
#include "view/paginas.h"

// La ventana: barra lateral, buscador y páginas. Solo muestra y avisa de lo
// que se pulsa; las decisiones son de los controladores.
class Ventana
{
public:
    Ventana(const std::string& usuario, const std::vector<CategoriaDto>& categorias,
            componentes::AccionesApp acciones);

    cutefish::ui::Window& window() { return m_window; }
    PaginaInicio& inicio() { return *m_inicio; }
    PaginaCategorias& categorias() { return *m_categorias; }
    PaginaTemas& temas() { return *m_temas; }
    PaginaPropias& propias() { return *m_propias; }
    PaginaResultados& resultados() { return *m_resultados; }
    PaginaPaquetes& instaladas() { return *m_instaladas; }
    PaginaPaquetes& actualizaciones() { return *m_actualizaciones; }
    PaginaFicha& ficha() { return *m_ficha; }
    cutefish::ui::SearchField& buscador() { return *m_buscador; }

    // inicio, categorias, cutefish, temas, instaladas, actualizaciones, resultados o ficha.
    void abrirSeccion(const std::string& id);
    const std::string& seccion() const { return m_seccion; }
    // Señala una entrada de la barra lateral; vacío, ninguna.
    void marcar(const std::string& id);
    void setContador(int actualizaciones);
    // Vuelve a preguntar el estado de cada app que se ve.
    void refrescar();
    // El trabajo en marcha, abajo de la barra lateral.
    void setActividad(const std::optional<ActividadDto>& actividad);
    void avisar(const std::string& mensaje) { m_aviso.show(mensaje); }
    void preguntar(const std::string& titulo, const std::string& texto, const std::string& boton,
                   std::function<void()> alAceptar, bool destructivo = true);
    void mostrarAcerca(std::function<void(const std::string& url)> alAbrirWeb);
    void cerrarAcerca() { m_acerca.reset(); }

    std::function<void()> alAcercaDe;
    // Al pulsar en la barra lateral.
    std::function<void(const std::string& id)> alElegirSeccion;
    // Vacío, si se está actualizando todo.
    std::function<void(const std::string& id)> alCancelar;

private:
    class Entrada;
    class Actividad;

    componentes::AccionesApp m_acciones;
    cutefish::ui::Window m_window;
    cutefish::ui::Toast m_aviso;
    std::unique_ptr<cutefish::ui::ConfirmDialog> m_pregunta;
    std::unique_ptr<cutefish::ui::DialogWindow> m_acerca;
    cutefish::ui::SearchField* m_buscador = nullptr;
    PaginaInicio* m_inicio = nullptr;
    PaginaCategorias* m_categorias = nullptr;
    PaginaTemas* m_temas = nullptr;
    PaginaPropias* m_propias = nullptr;
    PaginaResultados* m_resultados = nullptr;
    PaginaPaquetes* m_instaladas = nullptr;
    PaginaPaquetes* m_actualizaciones = nullptr;
    PaginaFicha* m_ficha = nullptr;
    Actividad* m_actividad = nullptr;
    std::map<std::string, Entrada*> m_entradas;
    std::map<std::string, cutefish::ui::View*> m_paginas;
    std::string m_seccion;
};
