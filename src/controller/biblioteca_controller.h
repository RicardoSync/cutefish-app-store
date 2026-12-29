#pragma once

#include <atomic>
#include <deque>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "base/thread_pool.h"
#include "dao/gestor_dao.h"
#include "dto/actividad.h"
#include "dto/archivo.h"
#include "dto/estado_app.h"

// Qué hay instalado, qué se puede actualizar y la cola de trabajos. Todo lo que
// tarda va en otro hilo; los avisos llegan siempre en el de la interfaz.
class BibliotecaController
{
public:
    explicit BibliotecaController(GestorDao& dao);
    // Interrumpe lo que esté en marcha y espera a que pare.
    ~BibliotecaController();

    void cargar();
    // Con `refrescar`, bajando antes las listas nuevas.
    void buscarActualizaciones(bool refrescar = false);
    bool buscando() const { return m_buscando.isPending(); }

    EstadoAppDto estado(const std::string& id) const;
    // El id con el que ya está instalada desde la otra fuente, o el mismo.
    std::string equivalente(const std::string& id) const;
    const PaqueteDto* instalada(const std::string& id) const;
    const std::vector<PaqueteDto>& instaladas() const { return m_instaladas; }
    const std::vector<PaqueteDto>& actualizaciones() const { return m_actualizaciones; }

    // Falso si falta el programa de esa fuente; instalar una app lo pone antes.
    bool disponible(Origen origen) const { return m_dao.disponible(origen); }
    void instalar(const std::string& id, const std::string& nombre);
    void actualizar(const std::string& id);
    void actualizarTodo();
    // Pregunta qué más se iría con ella.
    void consultarArrastre(const std::string& id,
                           std::function<void(const RespuestaDto<std::vector<std::string>>&)> alSaber);
    // `tambien`: lo que se aceptó quitar además.
    void eliminar(const std::string& id, const std::vector<std::string>& tambien = {});
    // Lo que se abrió con la tienda; también sobre una versión anterior.
    void instalarArchivo(const ArchivoDto& archivo);
    // Los componentes que ya no usa ninguna app, y quitarlos.
    void consultarSinUso(std::function<void(const ListaPaquetes&)> alSaber);
    void limpiar(const std::vector<std::string>& instalaciones);
    void cancelar(const std::string& id);
    void abrir(const std::string& id);

    // El trabajo en marcha, si hay.
    const OperacionDto* actual() const { return m_actual ? &m_actual->operacion : nullptr; }
    double avance() const { return m_actual ? m_actual->avance : -1; }
    size_t enCola() const { return m_cola.size(); }
    // Lo mismo, listo para enseñar.
    std::optional<ActividadDto> actividad() const;

    std::function<void()> alCambiarEstado;
    // Con el error, si no se pudo leer, o el aviso de lo que falta.
    std::function<void(const std::string& error, const std::string& aviso)> alCargarInstaladas;
    std::function<void(const std::string& error, const std::string& aviso)> alCargarActualizaciones;
    std::function<void(const OperacionDto&, const ResultadoDto&)> alTerminar;

private:
    struct Trabajo
    {
        OperacionDto operacion;
        double avance = -1;
        std::string detalle;
        // Lo leen los dos hilos.
        std::shared_ptr<std::atomic<bool>> cancelar = std::make_shared<std::atomic<bool>>(false);
    };
    void pedir(OperacionDto operacion);
    void siguiente();
    void avisar();

    GestorDao& m_dao;
    std::vector<PaqueteDto> m_instaladas;
    std::vector<PaqueteDto> m_actualizaciones;
    std::deque<OperacionDto> m_cola;
    std::optional<Trabajo> m_actual;
    // Vive lo que el controlador: un avance que llega tarde lo comprueba.
    std::shared_ptr<char> m_vivo = std::make_shared<char>();
    cutefish::base::Job m_leyendo;
    cutefish::base::Job m_buscando;
    cutefish::base::Job m_trabajando;
    cutefish::base::Job m_arrastre;
    cutefish::base::Job m_sinUso;
    cutefish::base::ThreadPool m_consultas {2};
    // De uno en uno: ni flatpak ni apt dejan hacer dos cambios a la vez.
    cutefish::base::ThreadPool m_trabajos {1};
};
