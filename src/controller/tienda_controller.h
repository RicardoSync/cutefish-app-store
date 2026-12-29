#pragma once

#include <memory>
#include <string>
#include <vector>

#include "base/thread_pool.h"
#include "base/timer.h"
#include "controller/biblioteca_controller.h"
#include "dao/aviso_dao.h"
#include "dao/catalogo_dao.h"
#include "dao/dock_dao.h"
#include "dao/temas_dao.h"
#include "view/barra_superior.h"
#include "view/ventana.h"

// Une la ventana con el catálogo y la biblioteca.
class TiendaController
{
public:
    TiendaController(CatalogoDao& catalogo, BibliotecaController& biblioteca, DockDao& dock, AvisoDao& avisos, TemasDao& temas,
                     componentes::PedirImagen imagenes, const std::string& usuario);

    static const std::vector<CategoriaDto>& categorias();
    Ventana& ventana() { return m_ventana; }
    // Pide lo primero que se ve.
    void iniciar();
    void abrirSeccion(const std::string& id);
    // `exacta`: la de esa fuente, aunque esté instalada desde la otra.
    void abrirFicha(const AppDto& app, bool exacta = false);
    void buscar(const std::string& texto);
    void enfocarBuscador();
    void acercaDe();
    // Un .deb o un .flatpakref: enseña qué es y pregunta si se instala.
    void abrirArchivo(const std::string& ruta);
    // Busca los componentes que nadie usa y pregunta si se quitan.
    void limpiar();
    void actualizarTodo();
    void buscarActualizaciones(bool refrescar = true);
    // Pregunta antes si hay algo a medias.
    void salir();
    std::function<void()> alSalir;
    // Salir y volver a abrir, ya con la versión nueva.
    std::function<void()> alReiniciar;
    std::function<void(const std::string& url)> alAbrirWeb;

private:
    componentes::AccionesApp acciones(componentes::PedirImagen imagenes);
    void accion(const AppDto& app);
    void instalar(const AppDto& app);
    void terminado(const OperacionDto& operacion, const ResultadoDto& resultado);
    void preguntarArchivo(const ArchivoDto& archivo);
    void vigilarVersion();
    void confirmarEliminar(const std::string& id, const std::string& nombre);
    void cargarInicio();
    void cargarTendencia();
    void cargarPropias();
    void cargarTemas();
    void cambiarTema(std::function<ResultadoDto()> trabajo, const std::string& alTerminar);
    void cargarCategoria(const CategoriaDto& categoria);
    void escribiendo();
    void mostrarEstado();

    CatalogoDao& m_catalogo;
    BibliotecaController& m_biblioteca;
    DockDao& m_dock;
    AvisoDao& m_avisos;
    TemasDao& m_daoTemas;
    Ventana m_ventana;
    std::unique_ptr<BarraSuperior> m_barra;
    // De dónde se abrió la ficha, para volver.
    std::string m_anterior = "inicio";
    std::string m_buscado;
    // La versión instalada de la tienda al empezar: si cambia, hay que reiniciarla.
    std::string m_version;
    bool m_reiniciar = false;
    int m_dockContador = -1;
    int m_dockAvance = -2;
    cutefish::base::Timer m_espera;
    // Al pedir algo nuevo, la respuesta anterior ya no llega.
    cutefish::base::Job m_preparando;
    cutefish::base::Job m_populares;
    cutefish::base::Job m_tendencia;
    cutefish::base::Job m_propias;
    cutefish::base::Job m_resultados;
    cutefish::base::Job m_ficha;
    cutefish::base::Job m_archivo;
    cutefish::base::Job m_temas;
    cutefish::base::ThreadPool m_hilos {4};
    // Los cambios de tema, de uno en uno.
    cutefish::base::ThreadPool m_hiloTemas {1};
    bool m_cambiandoTema = false;
};
