#include "dao/temas_dao.h"

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <map>
#include <sstream>
#include <unistd.h>

#include "base/dbus.h"
#include "base/event_loop.h"
#include "base/hash.h"
#include "base/json.h"
#include "dao/http_dao.h"
#include "util/texto.h"

using namespace cutefish::base;
namespace fs = std::filesystem;

namespace {

const std::string kArchivos = "https://raw.githubusercontent.com/cutefishos/looks/main/";
const std::string kArbol = "https://api.github.com/repos/cutefishos/looks/git/trees/main:packs/";
constexpr const char* kSinServicio = "Cutefish no respondió. Inténtalo de nuevo.";

std::string leerArchivo(const fs::path& ruta)
{
    std::ifstream f(ruta, std::ios::binary);
    std::stringstream s;
    s << f.rdbuf();
    return s.str();
}

bool escribir(const fs::path& ruta, const std::string& datos)
{
    std::error_code e;
    fs::create_directories(ruta.parent_path(), e);
    std::ofstream f(ruta, std::ios::binary);
    f << datos;
    f.close();
    return bool(f);
}

// Una conexión propia: la compartida es del hilo de la interfaz.
template<typename F>
auto conApariencia(F&& usar)
{
    EventLoop bucle;
    const auto bus = dbus::Connection::open(dbus::Connection::Bus::Session, &bucle);
    dbus::Proxy p(bus.get(), "org.cutefish.Services", "/org/cutefish/Services/Appearance", "org.cutefish.Services.Appearance");
    p.setTimeout(std::chrono::seconds(5));
    return usar(p);
}

} // namespace

TemasGithubDao::TemasGithubDao(std::string carpeta)
    : m_carpeta(std::move(carpeta))
{
}

RespuestaDto<std::string> TemasGithubDao::pedir(const std::string& url) { return http_dao::pedir(url, {}, "GitHub"); }

bool TemasGithubDao::activo(std::string& id)
{
    return conApariencia([&](const dbus::Proxy& p) {
        const auto v = p.property<std::string>("look");
        id = v.value_or("");
        return v.has_value();
    });
}

bool TemasGithubDao::poner(const std::string& id)
{
    return conApariencia([&](const dbus::Proxy& p) {
        if (p.call("setLook", id).isError())
            return false;
        // Si ya estaba puesto, setLook no vuelve a leer la versión nueva.
        return id.empty() || !p.call("reloadLook").isError();
    });
}

bool TemasGithubDao::idValido(const std::string& id)
{
    const auto parte = [](const std::string& s) {
        return !s.empty() && s.size() <= 100 && s != "." && s != ".." && std::all_of(s.begin(), s.end(), [](unsigned char c) {
            return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '.' || c == '_' || c == '-';
        });
    };
    const size_t barra = id.find('/');
    return barra != std::string::npos && parte(id.substr(0, barra)) && parte(id.substr(barra + 1));
}

std::vector<TemaDto> TemasGithubDao::leerIndice(const std::string& texto)
{
    std::vector<TemaDto> r;
    const auto j = json::Value::parse(texto);
    if (!j)
        return r;
    for (const json::Value& t : (*j)["looks"].toArray()) {
        TemaDto d;
        d.id = t["id"].toString();
        d.nombre = t["name"].toString();
        d.descripcion = t["description"].toString();
        d.autor = t["author"].toString();
        d.version = t["version"].toString();
        d.licencia = t["license"].toString();
        d.sha256 = texto::minusculas(t["look_sha256"].toString());
        // Otro formato de tema necesita un Cutefish y una tienda más nuevos.
        if (!idValido(d.id) || d.nombre.empty() || d.version.empty() || d.sha256.size() != 64 || t["schema"].toDouble() != 1)
            continue;
        // La suma en la dirección: si cambia la captura, no sale la guardada.
        d.vista = kArchivos + "packs/" + d.id + "/preview.png?v=" + t["preview_sha256"].toString().substr(0, 16);
        r.push_back(std::move(d));
    }
    return r;
}

bool TemasGithubDao::iconoValido(const std::string& ruta, const std::string& svg)
{
    std::string nombre = ruta;
    for (const char* variante : {"light/", "dark/"}) {
        if (nombre.starts_with(variante)) {
            nombre.erase(0, std::string(variante).size());
            break;
        }
    }
    if (!nombre.ends_with(".svg") || nombre.size() < 5
        || !std::all_of(nombre.begin(), nombre.end() - 4, [](char c) { return (c >= 'a' && c <= 'z') || c == '-'; }))
        return false;
    const std::string s = texto::minusculas(svg);
    if (svg.size() > 64 * 1024 || s.find("<svg") == std::string::npos)
        return false;
    for (const char* malo : {"<!doctype", "<!entity", "<script", "<style", "<image", "<foreignobject", "file:", "data:", "@import"}) {
        if (s.find(malo) != std::string::npos)
            return false;
    }
    // Las referencias, solo a algo del mismo archivo.
    for (const std::string clave : {"href=", "url("}) {
        for (size_t p = s.find(clave); p != std::string::npos; p = s.find(clave, p + 1)) {
            size_t q = p + clave.size();
            while (q < s.size() && (s[q] == '"' || s[q] == '\'' || s[q] == ' '))
                ++q;
            if (q >= s.size() || s[q] != '#')
                return false;
        }
    }
    return true;
}

RespuestaDto<TemasDto> TemasGithubDao::lista()
{
    RespuestaDto<TemasDto> r;
    r.datos.admite = activo(r.datos.activo);
    const auto indice = pedir(kArchivos + "index.json");
    if (indice.bien())
        r.datos.temas = leerIndice(indice.datos);
    else
        r.aviso = indice.error;

    std::error_code e;
    for (const auto& autor : fs::directory_iterator(m_carpeta, e)) {
        std::error_code e2;
        for (const auto& carpeta : fs::directory_iterator(autor.path(), e2)) {
            const std::string id = autor.path().filename().string() + "/" + carpeta.path().filename().string();
            const auto j = json::Value::parse(leerArchivo(carpeta.path() / "look.json"));
            if (!idValido(id) || !j || !j->isObject())
                continue;
            auto i = std::find_if(r.datos.temas.begin(), r.datos.temas.end(), [&](const TemaDto& t) { return t.id == id; });
            if (i == r.datos.temas.end()) {
                // Hecho aquí, retirado, o no hay red.
                TemaDto t;
                t.id = id;
                t.nombre = (*j)["name"].toString(id);
                t.descripcion = (*j)["description"].toString();
                t.autor = autor.path().filename().string();
                t.version = (*j)["version"].toString();
                t.licencia = (*j)["license"].toString();
                i = r.datos.temas.insert(r.datos.temas.end(), std::move(t));
            }
            i->instalada = (*j)["version"].toString("?");
        }
    }
    for (TemaDto& t : r.datos.temas)
        t.enUso = !t.instalada.empty() && t.id == r.datos.activo;
    if (r.datos.temas.empty() && !indice.bien())
        r.error = indice.error;
    return r;
}

ResultadoDto TemasGithubDao::bajar(const TemaDto& t)
{
    const auto look = pedir(kArchivos + "packs/" + t.id + "/look.json");
    if (!look.bien())
        return {false, look.error};
    const auto j = json::Value::parse(look.datos);
    if (CryptographicHash::hashHex(look.datos, CryptographicHash::Algorithm::Sha256) != t.sha256 || !j)
        return {false, "La descarga no coincide con lo publicado. Si el tema acaba de cambiar, inténtalo en unos minutos."};

    std::map<std::string, std::string> archivos {{"look.json", look.datos}};
    if ((*j)["controlcenter"]["icons"].toString() == "pack") {
        const auto arbol = pedir(kArbol + t.id + "/icons?recursive=1");
        if (!arbol.bien())
            return {false, arbol.error};
        const json::Value a = json::Value::parse(arbol.datos).value_or(json::Value());
        int cuantos = 0;
        for (const json::Value& f : a["tree"].toArray()) {
            if (f["type"].toString() != "blob")
                continue;
            const std::string ruta = f["path"].toString();
            // El nombre se mira antes de pedirlo; el contenido, después.
            if (++cuantos > 64 || !iconoValido(ruta, "<svg"))
                return {false, "El tema trae archivos que no se admiten."};
            const auto svg = pedir(kArchivos + "packs/" + t.id + "/icons/" + ruta);
            if (!svg.bien())
                return {false, svg.error};
            if (!iconoValido(ruta, svg.datos))
                return {false, "El tema trae archivos que no se admiten."};
            archivos["icons/" + ruta] = svg.datos;
        }
    }

    // Entero en una carpeta aparte, y de golpe a su sitio: nunca queda uno a medias.
    const fs::path destino = fs::path(m_carpeta) / t.id;
    const fs::path nueva = fs::path(m_carpeta) / (".nuevo-" + std::to_string(getpid()));
    const fs::path vieja = fs::path(m_carpeta) / (".viejo-" + std::to_string(getpid()));
    std::error_code e;
    fs::remove_all(nueva, e);
    fs::remove_all(vieja, e);
    bool bien = true;
    for (const auto& [ruta, datos] : archivos)
        bien = bien && escribir(nueva / ruta, datos);
    if (bien) {
        fs::create_directories(destino.parent_path(), e);
        fs::rename(destino, vieja, e); // falla si no había: da igual
        fs::rename(nueva, destino, e);
        bien = !e;
        std::error_code e2;
        if (!bien)
            fs::rename(vieja, destino, e2);
    }
    fs::remove_all(nueva, e);
    fs::remove_all(vieja, e);
    return bien ? ResultadoDto {} : ResultadoDto {false, "No se pudo guardar el tema en tu carpeta personal."};
}

ResultadoDto TemasGithubDao::aplicar(const TemaDto& t)
{
    if (!idValido(t.id))
        return {false, "Ese tema no es válido."};
    if (!t.sha256.empty() && (t.instalada.empty() || t.hayNueva())) {
        if (const auto r = bajar(t); !r.bien)
            return r;
    }
    return poner(t.id) ? ResultadoDto {} : ResultadoDto {false, kSinServicio};
}

ResultadoDto TemasGithubDao::original() { return poner({}) ? ResultadoDto {} : ResultadoDto {false, kSinServicio}; }

ResultadoDto TemasGithubDao::quitar(const TemaDto& t)
{
    if (!idValido(t.id))
        return {false, "Ese tema no es válido."};
    std::string puesto;
    if (activo(puesto) && puesto == t.id && !poner({}))
        return {false, kSinServicio};
    std::error_code e;
    const fs::path carpeta = fs::path(m_carpeta) / t.id;
    fs::remove_all(carpeta, e);
    if (e)
        return {false, "No se pudo borrar el tema."};
    fs::remove(carpeta.parent_path(), e); // la del autor, si quedó vacía
    return {};
}
