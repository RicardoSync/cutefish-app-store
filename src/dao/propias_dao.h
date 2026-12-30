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
    // Con `carpeta`, guarda ahí el catálogo para cuando no haya internet.
    explicit PropiasDao(std::string carpeta = {});
    // Las que la tienda conoce sin catálogo.
    static const std::vector<FichaDto>& fijas();
    // Las fijas y las del último catálogo leído; no usa internet.
    std::vector<FichaDto> fichas();
    // Lee el catálogo publicado si el que hay ya es viejo. Si falla se queda el
    // de antes y devuelve el motivo.
    std::string renovar(bool refrescar);
    // Todas, con su última versión. Sin red llegan igual, con un aviso.
    RespuestaDto<std::vector<FichaDto>> lista();
    RespuestaDto<FichaDto> ficha(const std::string& id);

    // Se guarda unos minutos: GitHub limita las consultas sin cuenta.
    virtual RespuestaDto<VersionPropiaDto> ultima(const std::string& id, bool refrescar = false);
    // Baja su .deb a `archivo` y comprueba la suma que da GitHub.
    virtual ResultadoDto bajar(const VersionPropiaDto& version, const std::string& archivo, const AlAvanzar& alAvanzar,
                               const std::atomic<bool>& cancelar);

    struct Publicada
    {
        FichaDto ficha;
        VersionPropiaDto version;
    };
    // El index.json del catálogo. Lo que no sea de fiar se salta; con error si
    // no es un catálogo que esta tienda entienda.
    static RespuestaDto<std::vector<Publicada>> leerCatalogo(const std::string& json);

    // De la respuesta de GitHub; vacía si no trae un .deb de `repositorio` con su suma.
    static VersionPropiaDto leer(const std::string& json, const std::string& repositorio);

protected:
    virtual RespuestaDto<std::string> pedir(const std::string& url);

private:
    void usar(std::vector<Publicada> catalogo);
    std::string m_archivo;
    // Solo para renovar(): quien llega mientras otro baja el catálogo, lo espera.
    std::mutex m_renovando;
    std::chrono::steady_clock::time_point m_renovado;
    std::string m_fallo;
    std::vector<Publicada> m_catalogo; // con m_llave

    struct Guardada
    {
        VersionPropiaDto version;
        std::chrono::steady_clock::time_point cuando;
    };
    std::mutex m_llave;
    std::map<std::string, Guardada> m_versiones;
};
