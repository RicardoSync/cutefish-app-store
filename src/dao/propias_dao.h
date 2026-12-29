#pragma once

#include <atomic>
#include <chrono>
#include <map>
#include <mutex>
#include <string>
#include <vector>

#include "dao/gestor_dao.h"
#include "dto/ficha.h"
#include "dto/propia.h"
#include "dto/resultado.h"

// Las apps hechas para Cutefish que se bajan de sus releases en GitHub.
// Bloquea y se llama desde varios hilos.
class PropiasDao
{
public:
    virtual ~PropiasDao() = default;
    // Lo que se sabe de ellas sin internet.
    static const std::vector<FichaDto>& fichas();
    // Todas, con su última versión. Sin red llegan igual, con un aviso.
    RespuestaDto<std::vector<FichaDto>> lista();
    RespuestaDto<FichaDto> ficha(const std::string& id);

    // Se guarda unos minutos: GitHub limita las consultas sin cuenta.
    virtual RespuestaDto<VersionPropiaDto> ultima(const std::string& id, bool refrescar = false);
    // Baja su .deb a `archivo` y comprueba la suma que da GitHub.
    virtual ResultadoDto bajar(const VersionPropiaDto& version, const std::string& archivo, const AlAvanzar& alAvanzar,
                               const std::atomic<bool>& cancelar);

    // De la respuesta de GitHub; vacía si no trae un .deb de `repositorio` con su suma.
    static VersionPropiaDto leer(const std::string& json, const std::string& repositorio);

private:
    struct Guardada
    {
        VersionPropiaDto version;
        std::chrono::steady_clock::time_point cuando;
    };
    std::mutex m_llave;
    std::map<std::string, Guardada> m_versiones;
};
