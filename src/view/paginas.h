#pragma once

#include <ctime>
#include <functional>
#include <memory>
#include <string>
#include <vector>

#include "base/timer.h"
#include "dto/categoria.h"
#include "dto/ficha.h"
#include "dto/paquete.h"
#include "dto/tema.h"
#include "ui/button.h"
#include "view/componentes.h"

// Saludo, fecha, hora y las apps populares.
class PaginaInicio : public cutefish::ui::Column
{
public:
    PaginaInicio(const std::string& usuario, const componentes::AccionesApp& acciones);
    componentes::SeccionApps& populares() { return *m_populares; }
    componentes::SeccionApps& tendencia() { return *m_tendencia; }
    void setDestacada(const AppDto& app);
    void ponerHora(const std::tm& t);
    void refrescar();

private:
    void actualizarHora();
    const componentes::AccionesApp& m_acciones;
    std::string m_usuario;
    cutefish::ui::Label* m_saludo;
    cutefish::ui::Label* m_fecha;
    cutefish::ui::Label* m_hora;
    cutefish::ui::Column* m_hueco;
    componentes::BotonEstado* m_boton = nullptr;
    std::string m_destacada;
    componentes::SeccionApps* m_populares;
    componentes::SeccionApps* m_tendencia;
    cutefish::base::Timer m_reloj;
};

class PaginaCategorias : public cutefish::ui::Column
{
public:
    explicit PaginaCategorias(const std::vector<CategoriaDto>& categorias);
    std::function<void(const CategoriaDto&)> alElegir;
};

// Las apps hechas para Cutefish, con lo que hace cada una.
class PaginaPropias : public cutefish::ui::Column
{
public:
    explicit PaginaPropias(const componentes::AccionesApp& acciones);
    void setCargando();
    void setFichas(const std::vector<FichaDto>& fichas);
    void refrescar();

private:
    const componentes::AccionesApp& m_acciones;
    cutefish::ui::BusyIndicator* m_giro;
    cutefish::ui::Column* m_lista;
    std::vector<std::pair<std::string, componentes::BotonEstado*>> m_botones;
};

// Los temas del escritorio, con su captura.
class PaginaTemas : public cutefish::ui::Column
{
public:
    explicit PaginaTemas(const componentes::AccionesApp& acciones);
    void setCargando();
    void setError(const std::string& mensaje);
    void setTemas(const TemasDto& temas);
    // Mientras se baja o se pone uno no se puede pedir otro.
    void setOcupado(bool ocupado);
    std::function<void(const TemaDto&)> alAplicar;
    std::function<void(const TemaDto&)> alQuitar;
    std::function<void()> alOriginal;
    std::function<void()> alBuscar;

private:
    const componentes::AccionesApp& m_acciones;
    cutefish::ui::Label* m_detalle;
    cutefish::ui::BusyIndicator* m_giro;
    cutefish::ui::Button* m_buscar;
    cutefish::ui::Button* m_original;
    cutefish::ui::Column* m_lista;
    // Los que se pueden pulsar cuando no hay nada en marcha.
    std::vector<cutefish::ui::Button*> m_botones;
};

// Los resultados de una búsqueda o de una categoría.
class PaginaResultados : public cutefish::ui::Column
{
public:
    explicit PaginaResultados(const componentes::AccionesApp& acciones);
    componentes::SeccionApps& apps() { return *m_apps; }

private:
    componentes::SeccionApps* m_apps;
};

// Lo instalado, o lo que se puede actualizar.
class PaginaPaquetes : public cutefish::ui::Column
{
public:
    enum class Modo { Instaladas, Actualizaciones };
    PaginaPaquetes(Modo modo, const componentes::AccionesApp& acciones);
    void setCargando(const std::string& mensaje);
    void setError(const std::string& mensaje);
    void setPaquetes(const std::vector<PaqueteDto>& paquetes);
    void setOcupado(bool ocupado);
    void refrescar();
    std::function<void(const PaqueteDto&)> alEliminar;
    std::function<void()> alLimpiar;
    std::function<void()> alActualizarTodo;
    std::function<void()> alBuscar;

private:
    Modo m_modo;
    const componentes::AccionesApp& m_acciones;
    cutefish::ui::Label* m_detalle;
    cutefish::ui::BusyIndicator* m_giro;
    cutefish::ui::Button* m_todo = nullptr;
    cutefish::ui::Button* m_buscar = nullptr;
    // Una rejilla, o una por grupo con su título.
    cutefish::ui::Column* m_lista;
    std::vector<std::pair<std::string, componentes::BotonEstado*>> m_botones;
    std::vector<cutefish::ui::Button*> m_eliminar;
    size_t m_cuantos = 0;
    bool m_ocupado = false;
};

class PaginaFicha : public cutefish::ui::Column
{
public:
    explicit PaginaFicha(const componentes::AccionesApp& acciones);
    // Lo que ya se sabe de la lista, mientras llega el resto.
    void setApp(const AppDto& app);
    void setFicha(const FichaDto& ficha);
    void setError(const std::string& mensaje);
    void refrescar();
    const AppDto& app() const { return m_app; }
    std::function<void()> alVolver;
    std::function<void(const AppDto&)> alEliminar;
    std::function<void(const AppDto&)> alCancelar;
    // La misma app, en la otra fuente.
    std::function<void(const AppDto&)> alCambiarFuente;
    std::function<void(const std::string& url)> alAbrirWeb;

private:
    void cabecera();
    cutefish::base::Timer m_cambio;
    const componentes::AccionesApp& m_acciones;
    AppDto m_app;
    cutefish::ui::Column* m_contenido;
    cutefish::ui::Column* m_cabecera;
    cutefish::ui::Column* m_cuerpo;
    componentes::BotonEstado* m_boton = nullptr;
    cutefish::ui::Button* m_eliminar = nullptr;
    cutefish::ui::Button* m_cancelar = nullptr;
    cutefish::ui::ProgressBar* m_barra = nullptr;
};
