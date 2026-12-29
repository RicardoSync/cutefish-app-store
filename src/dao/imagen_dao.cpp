#include "dao/imagen_dao.h"

#include <atomic>
#include <chrono>
#include <filesystem>
#include <unistd.h>

#include "base/hash.h"
#include "dao/http_dao.h"

namespace fs = std::filesystem;
using cutefish::base::CryptographicHash;

ImagenDao::ImagenDao(std::string carpeta)
    : m_carpeta(std::move(carpeta))
{
}

std::string ImagenDao::ruta(const std::string& url) const
{
    return m_carpeta + "/" + CryptographicHash::hashHex(url, CryptographicHash::Algorithm::Sha256);
}

std::string ImagenDao::enCache(const std::string& url) const
{
    std::error_code e;
    const std::string r = ruta(url);
    return !url.empty() && fs::exists(r, e) ? r : std::string();
}

std::string ImagenDao::traer(const std::string& url) const
{
    if (!url.starts_with("https://"))
        return {};
    if (std::string r = enCache(url); !r.empty())
        return r;
    std::error_code e;
    fs::create_directories(m_carpeta, e);
    // Con otro nombre hasta que esté entera: otro hilo podría leerla a medias.
    static std::atomic<int> cuenta = 0;
    const std::string r = ruta(url);
    const std::string parcial = r + "." + std::to_string(getpid()) + "-" + std::to_string(++cuenta);
    if (http_dao::descargar(url, parcial)) {
        fs::rename(parcial, r, e);
        if (!e)
            return r;
    }
    fs::remove(parcial, e);
    return {};
}

void ImagenDao::limpiar() const
{
    std::error_code e;
    const auto limite = fs::file_time_type::clock::now() - std::chrono::hours(24 * 30);
    for (const auto& archivo : fs::directory_iterator(m_carpeta, e)) {
        std::error_code e2;
        if (archivo.is_regular_file(e2) && archivo.last_write_time(e2) < limite && !e2)
            fs::remove(archivo.path(), e2);
    }
}
