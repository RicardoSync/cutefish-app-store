#include "dao/propias_dao.h"

#include <algorithm>
#include <fstream>
#include <future>
#include <sstream>

#include "base/hash.h"
#include "base/json.h"
#include "dao/http_dao.h"
#include "util/recursos.h"
#include "util/texto.h"

using cutefish::base::CryptographicHash;
namespace json = cutefish::base::json;

namespace {

FichaDto nueva(const std::string& paquete, const std::string& nombre, const std::string& icono,
               const std::string& resumen, const std::string& descripcion, const std::string& repositorio)
{
    FichaDto f;
    f.app.id = idDebian(paquete);
    f.app.nombre = nombre;
    f.app.resumen = resumen;
    f.app.desarrollador = "Ing. Ricardo Escobedo";
    f.app.iconoTema = recursos::ruta(icono);
    f.descripcion = descripcion;
    f.licencia = "GPL-3.0";
    f.web = "https://github.com/" + repositorio;
    return f;
}

std::string repositorioDe(const FichaDto& f) { return f.web.substr(std::string("https://github.com/").size()); }

const FichaDto* buscar(const std::string& id)
{
    const auto& l = PropiasDao::fichas();
    const auto i = std::find_if(l.begin(), l.end(), [&](const FichaDto& f) { return f.app.id == id; });
    return i == l.end() ? nullptr : &*i;
}

} // namespace

// Al añadir una, también en esPropia() (dto/origen.h).
const std::vector<FichaDto>& PropiasDao::fichas()
{
    static const std::vector<FichaDto> lista = [] {
        std::vector<FichaDto> l;
        l.push_back(nueva("apolo-music-cutefish", "Apolo Cutefish", "apps/apolo-cutefish.svg",
                          "Tu música y la de YouTube en un solo reproductor, con letra al ritmo de la canción.",
                          "Un reproductor de música para el escritorio Cutefish, al estilo del iTunes clásico. Reúne en la misma "
                          "biblioteca los archivos de tu computadora y las canciones de YouTube.\n\n"
                          "•  Lee tus carpetas y las ordena por canciones, álbumes, artistas y géneros, sin modificar tus archivos.\n"
                          "•  Busca en YouTube, reproduce, guarda y descarga canciones, sin cuenta.\n"
                          "•  Muestra la letra al ritmo de la canción.\n"
                          "•  Hace listas que mezclan canciones de tu disco y de YouTube.\n"
                          "•  Se controla desde la barra superior y el dock, y sigue sonando con la ventana cerrada.",
                          "RicardoSync/apolo-cutefish"));
        l.back().capturas = {"https://raw.githubusercontent.com/RicardoSync/apolo-cutefish/main/docs/canciones.png",
                             "https://raw.githubusercontent.com/RicardoSync/apolo-cutefish/main/docs/albumes.png"};
        l.push_back(nueva("cutefish-control-center", "Control Center", "apps/cutefish-control-center.svg",
                          "Lo que le falta a tu escritorio: Launchpad con la tecla Super, buscador rápido, barra y dock en dos "
                          "pantallas y temas GTK.",
                          "Un complemento para el escritorio Cutefish que reúne en una ventana lo que le falta.\n\n"
                          "•  Lanzador: la tecla Super abre el Launchpad.\n"
                          "•  Buscador: Super+Espacio busca apps, archivos, cuentas e internet.\n"
                          "•  Pantallas: la barra de menús y el dock, en una o en dos pantallas.\n"
                          "•  Temas GTK: WhiteSur y MacTahoe, estilo macOS, para apps como DBeaver.\n"
                          "•  Música: instala y actualiza Apolo Cutefish.\n\n"
                          "Antes de eliminarla, apaga en ella el Lanzador, el Buscador y Dos pantallas, y vuelve al tema Adwaita.",
                          "RicardoSync/cutefish-control-center"));
        l.push_back(nueva(paqueteDe(std::string(kEstaTienda)), "App Store", "cutefish-app-store.svg",
                          "Esta tienda: apps de Flathub, de Debian y hechas para Cutefish.",
                          "La tienda que estás usando. Se actualiza desde aquí, como las demás apps, y al terminar ofrece reiniciarse.",
                          "RicardoSync/cutefish-app-store"));
        return l;
    }();
    return lista;
}

VersionPropiaDto PropiasDao::leer(const std::string& texto, const std::string& repositorio)
{
    const auto j = json::Value::parse(texto);
    if (!j)
        return {};
    VersionPropiaDto v;
    v.version = (*j)["tag_name"].toString();
    if (v.version.starts_with('v'))
        v.version.erase(0, 1);
    const std::string descargas = "https://github.com/" + repositorio + "/releases/download/";
    for (const json::Value& archivo : (*j)["assets"].toArray()) {
        const std::string url = archivo["browser_download_url"].toString();
        const std::string suma = archivo["digest"].toString();
        if (!url.starts_with(descargas) || !url.ends_with(".deb") || !suma.starts_with("sha256:"))
            continue;
        v.url = url;
        v.sha256 = suma.substr(7);
        v.bytes = int64_t(archivo["size"].toDouble());
        break;
    }
    return v.version.empty() || v.url.empty() ? VersionPropiaDto {} : v;
}

RespuestaDto<VersionPropiaDto> PropiasDao::ultima(const std::string& id, bool refrescar)
{
    const FichaDto* f = buscar(id);
    if (!f)
        return {{}, "Esa app no es válida."};
    if (!refrescar) {
        std::lock_guard seguro(m_llave);
        const auto i = m_versiones.find(id);
        if (i != m_versiones.end() && std::chrono::steady_clock::now() - i->second.cuando < std::chrono::minutes(10))
            return {i->second.version, {}};
    }
    const auto r = http_dao::pedir("https://api.github.com/repos/" + repositorioDe(*f) + "/releases/latest", {}, "GitHub");
    if (!r.bien())
        return {{}, r.error};
    VersionPropiaDto v = leer(r.datos, repositorioDe(*f));
    if (v.url.empty())
        return {{}, "La última versión de " + f->app.nombre + " no trae un paquete .deb."};
    std::lock_guard seguro(m_llave);
    m_versiones[id] = {v, std::chrono::steady_clock::now()};
    return {v, {}};
}

RespuestaDto<FichaDto> PropiasDao::ficha(const std::string& id)
{
    const FichaDto* f = buscar(id);
    if (!f)
        return {{}, "Esa app no es válida."};
    RespuestaDto<FichaDto> r {*f, {}};
    const auto v = ultima(id);
    r.datos.version = v.datos.version;
    r.datos.bytesDescarga = v.datos.bytes;
    r.aviso = v.error;
    return r;
}

RespuestaDto<std::vector<FichaDto>> PropiasDao::lista()
{
    std::vector<std::future<RespuestaDto<FichaDto>>> pedidas;
    for (const FichaDto& f : fichas())
        pedidas.push_back(std::async(std::launch::async, [this, id = f.app.id] { return ficha(id); }));
    RespuestaDto<std::vector<FichaDto>> r;
    for (auto& p : pedidas) {
        auto f = p.get();
        if (!f.aviso.empty())
            r.aviso = f.aviso;
        r.datos.push_back(std::move(f.datos));
    }
    return r;
}

ResultadoDto PropiasDao::bajar(const VersionPropiaDto& v, const std::string& archivo, const AlAvanzar& alAvanzar,
                               const std::atomic<bool>& cancelar)
{
    const ResultadoDto r = http_dao::descargarGrande(v.url, archivo, v.bytes, alAvanzar, cancelar);
    if (!r.bien)
        return r;
    std::ifstream f(archivo, std::ios::binary);
    std::stringstream s;
    s << f.rdbuf();
    if (CryptographicHash::hashHex(s.str(), CryptographicHash::Algorithm::Sha256) != texto::minusculas(v.sha256))
        return {false, "la descarga llegó dañada. Inténtalo de nuevo."};
    return {};
}
