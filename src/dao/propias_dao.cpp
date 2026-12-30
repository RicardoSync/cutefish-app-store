#include "dao/propias_dao.h"

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <future>
#include <set>
#include <shared_mutex>
#include <sstream>

#include "base/hash.h"
#include "base/json.h"
#include "dao/debian_gestor_dao.h"
#include "dao/http_dao.h"
#include "util/recursos.h"
#include "util/texto.h"

using cutefish::base::CryptographicHash;
namespace json = cutefish::base::json;
namespace fs = std::filesystem;

namespace {

const std::string kCatalogo = "https://raw.githubusercontent.com/RicardoSync/cutefish-apps/main/index.json";
const std::string kGithub = "https://github.com/";

// Los id del catálogo en uso, para esPropia().
std::shared_mutex g_llave;
std::set<std::string, std::less<>> g_delCatalogo;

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

std::string repositorioDe(const FichaDto& f) { return f.web.substr(kGithub.size()); }

bool todos(const std::string& s, const char* admitidos)
{
    return !s.empty() && s.find_first_not_of(admitidos) == std::string::npos;
}

// «dueño/repo», sin nada que lleve la dirección a otro sitio.
bool repositorioValido(const std::string& r)
{
    const auto partes = texto::partir(r, '/');
    return partes.size() == 2 && std::all_of(partes.begin(), partes.end(), [](const std::string& p) {
        return p != "." && p != ".."
            && todos(p, "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789._-");
    });
}

// Sin época, revisión ni «+»: lo instalado se compara sin ellas.
bool versionValida(const std::string& v)
{
    return v.size() < 100 && todos(v, "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789.~") && v[0] >= '0' && v[0] <= '9';
}

} // namespace

bool esPropia(std::string_view id)
{
    const auto& l = PropiasDao::fijas();
    if (std::any_of(l.begin(), l.end(), [&](const FichaDto& f) { return f.app.id == id; }))
        return true;
    std::shared_lock seguro(g_llave);
    return g_delCatalogo.contains(id);
}

PropiasDao::PropiasDao(std::string carpeta)
{
    if (carpeta.empty())
        return;
    m_archivo = carpeta + "/apps.json";
    std::ifstream f(m_archivo, std::ios::binary);
    std::stringstream s;
    s << f.rdbuf();
    if (auto r = leerCatalogo(s.str()); r.bien())
        usar(std::move(r.datos));
}

RespuestaDto<std::string> PropiasDao::pedir(const std::string& url) { return http_dao::pedir(url, {}, "GitHub"); }

// La tienda se queda fuera del catálogo: así puede actualizarse aunque este falle.
const std::vector<FichaDto>& PropiasDao::fijas()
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

RespuestaDto<std::vector<PropiasDao::Publicada>> PropiasDao::leerCatalogo(const std::string& texto)
{
    const auto j = json::Value::parse(texto);
    if (!j || !(*j)["apps"].isArray())
        return {{}, "El catálogo de apps Cutefish llegó dañado."};
    if ((*j)["formato"].toDouble() != 1)
        return {{}, "Actualiza la tienda para ver las apps Cutefish más nuevas."};
    RespuestaDto<std::vector<Publicada>> r;
    std::set<std::string> vistos;
    for (const json::Value& a : (*j)["apps"].toArray()) {
        const std::string paquete = a["paquete"].toString();
        const std::string repositorio = a["repositorio"].toString();
        Publicada p;
        p.version.version = a["version"].toString();
        p.version.url = a["url"].toString();
        p.version.sha256 = texto::minusculas(a["sha256"].toString());
        p.version.bytes = int64_t(a["bytes"].toDouble());
        // Un catálogo no puede hacerse pasar por el sistema ni por esta tienda.
        if (!texto::paqueteValido(paquete) || DebianGestorDao::protegido(paquete) || !repositorioValido(repositorio)
            || !versionValida(p.version.version) || !p.version.url.starts_with(kGithub + repositorio + "/releases/download/")
            || !p.version.url.ends_with(".deb") || p.version.sha256.size() != 64 || !todos(p.version.sha256, "0123456789abcdef")
            || a["nombre"].toString().empty() || !vistos.insert(paquete).second)
            continue;
        FichaDto& f = p.ficha;
        f.app.id = idDebian(paquete);
        f.app.nombre = a["nombre"].toString();
        f.app.resumen = a["resumen"].toString();
        f.app.desarrollador = a["autor"].toString();
        if (const std::string icono = a["icono"].toString(); icono.starts_with("https://"))
            f.app.icono = icono;
        f.descripcion = a["descripcion"].toString();
        f.licencia = a["licencia"].toString();
        f.web = kGithub + repositorio;
        for (const json::Value& c : a["capturas"].toArray()) {
            if (c.toString().starts_with("https://"))
                f.capturas.push_back(c.toString());
        }
        r.datos.push_back(std::move(p));
    }
    return r;
}

void PropiasDao::usar(std::vector<Publicada> catalogo)
{
    std::set<std::string, std::less<>> ids;
    for (const Publicada& p : catalogo)
        ids.insert(p.ficha.app.id);
    {
        std::lock_guard seguro(m_llave);
        m_catalogo = std::move(catalogo);
    }
    std::lock_guard seguro(g_llave);
    g_delCatalogo = std::move(ids);
}

std::string PropiasDao::renovar(bool refrescar)
{
    std::lock_guard uno(m_renovando);
    // Refrescar varias apps seguidas lo baja una sola vez.
    const auto vale = refrescar ? std::chrono::seconds(15) : std::chrono::seconds(m_fallo.empty() ? 600 : 60);
    const auto ahora = std::chrono::steady_clock::now();
    if (m_renovado.time_since_epoch().count() != 0 && ahora - m_renovado < vale)
        return m_fallo;
    const auto r = pedir(kCatalogo);
    m_renovado = std::chrono::steady_clock::now();
    if (!r.bien())
        return m_fallo = r.error;
    auto leido = leerCatalogo(r.datos);
    if (!leido.bien())
        return m_fallo = leido.error;
    m_fallo.clear();
    usar(std::move(leido.datos));
    if (!m_archivo.empty()) {
        // Con otro nombre hasta que esté entero.
        std::error_code e;
        fs::create_directories(fs::path(m_archivo).parent_path(), e);
        std::ofstream f(m_archivo + ".nuevo", std::ios::binary);
        f << r.datos;
        f.close();
        if (f)
            fs::rename(m_archivo + ".nuevo", m_archivo, e);
    }
    return {};
}

std::vector<FichaDto> PropiasDao::fichas()
{
    std::vector<FichaDto> l = fijas();
    std::lock_guard seguro(m_llave);
    for (const Publicada& p : m_catalogo) {
        const auto i = std::find_if(l.begin(), l.end(), [&](const FichaDto& f) { return f.app.id == p.ficha.app.id; });
        if (i != l.end())
            *i = p.ficha;
        else
            l.insert(l.end() - 1, p.ficha); // la tienda, la última
    }
    return l;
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
    if (id != kEstaTienda)
        renovar(refrescar);
    {
        std::lock_guard seguro(m_llave);
        for (const Publicada& p : m_catalogo) {
            if (p.ficha.app.id == id)
                return {p.version, {}};
        }
        const auto i = m_versiones.find(id);
        if (!refrescar && i != m_versiones.end()
            && std::chrono::steady_clock::now() - i->second.cuando < std::chrono::minutes(10))
            return {i->second.version, {}};
    }
    // Las fijas que no estén en el catálogo se preguntan a GitHub.
    const auto& l = fijas();
    const auto f = std::find_if(l.begin(), l.end(), [&](const FichaDto& x) { return x.app.id == id; });
    if (f == l.end())
        return {{}, "Esa app ya no está en el catálogo."};
    const auto r = pedir("https://api.github.com/repos/" + repositorioDe(*f) + "/releases/latest");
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
    const auto v = ultima(id);
    const auto l = fichas();
    const auto f = std::find_if(l.begin(), l.end(), [&](const FichaDto& x) { return x.app.id == id; });
    if (f == l.end())
        return {{}, "Esa app ya no está en el catálogo."};
    RespuestaDto<FichaDto> r {*f, {}};
    r.datos.version = v.datos.version;
    r.datos.bytesDescarga = v.datos.bytes;
    r.aviso = v.error;
    return r;
}

RespuestaDto<std::vector<FichaDto>> PropiasDao::lista()
{
    RespuestaDto<std::vector<FichaDto>> r;
    r.aviso = renovar(false);
    std::vector<std::future<RespuestaDto<FichaDto>>> pedidas;
    for (const FichaDto& f : fichas())
        pedidas.push_back(std::async(std::launch::async, [this, id = f.app.id] { return ficha(id); }));
    for (auto& p : pedidas) {
        auto f = p.get();
        if (!f.bien())
            continue;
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
