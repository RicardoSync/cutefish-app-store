#include "dao/archivo_dao.h"

#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <sstream>

#include "dto/origen.h"
#include "util/orden.h"
#include "util/texto.h"

using namespace std::chrono_literals;
namespace fs = std::filesystem;

namespace {

RespuestaDto<ArchivoDto> leerDeb(const std::string& ruta)
{
    const auto s = orden::ejecutar({"dpkg-deb", "--showformat=${Package}\\t${Version}\\t${Installed-Size}\\t${Maintainer}\\t${binary:Synopsis}\\n",
                                    "-W", ruta}, 30s);
    auto c = texto::partir(s.texto.substr(0, s.texto.find('\n')), '\t');
    c.resize(5);
    if (s.codigo != 0 || !texto::paqueteValido(c[0]) || c[1].empty())
        return {{}, "Ese archivo no es un paquete .deb válido o está dañado."};
    ArchivoDto a;
    a.id = idDebian(c[0]);
    a.nombre = c[0];
    a.version = c[1];
    a.bytes = std::atoll(c[2].c_str()) * 1024;
    a.autor = c[3];
    a.resumen = c[4];
    const auto hay = orden::ejecutar({"dpkg-query", "-W", "-f", "${db:Status-Status}\\t${Version}\\n", c[0]}, 10s);
    const auto e = texto::partir(hay.texto.substr(0, hay.texto.find('\n')), '\t');
    if (hay.codigo == 0 && e.size() == 2 && e[0] == "installed") {
        a.instalada = e[1];
        const auto es = [&](const char* que) {
            return orden::ejecutar({"dpkg", "--compare-versions", a.version, que, a.instalada}, 5s).codigo == 0;
        };
        a.comparada = es("gt") ? 1 : es("eq") ? 0 : -1;
    }
    return {a, {}};
}

} // namespace

RespuestaDto<ArchivoDto> archivo_dao::leerRef(const std::string& contenido)
{
    ArchivoDto a;
    bool dentro = false;
    for (const std::string& linea : texto::partir(contenido, '\n')) {
        const std::string l = texto::recortar(linea);
        if (l.starts_with('[')) {
            dentro = l == "[Flatpak Ref]";
            continue;
        }
        const size_t p = l.find('=');
        if (!dentro || p == std::string::npos || l.starts_with('#'))
            continue;
        const std::string clave = texto::recortar(l.substr(0, p));
        const std::string valor = texto::recortar(l.substr(p + 1));
        if (clave == "Name")
            a.id = valor;
        else if (clave == "Title")
            a.nombre = valor;
        else if (clave == "Url")
            a.url = valor;
        else if (clave == "GPGKey")
            a.firmado = !valor.empty();
    }
    // Un id con «deb:» se tomaría por un paquete de Debian.
    if (!texto::idValido(a.id) || origenDe(a.id) != Origen::Flathub || a.id.find('/') != std::string::npos)
        return {{}, "Ese archivo .flatpakref no es válido."};
    if (!a.url.starts_with("https://"))
        return {{}, "Ese .flatpakref no se descarga por una conexión segura (https)."};
    // Los de Flathub traen «GIMP from flathub» o nada.
    a.deFlathub = a.url == "https://dl.flathub.org/repo/" || a.url == "https://dl.flathub.org/repo";
    if (a.deFlathub && a.nombre.ends_with(" from flathub"))
        a.nombre.resize(a.nombre.size() - std::string(" from flathub").size());
    if (a.nombre.empty())
        a.nombre = a.id;
    return {a, {}};
}

RespuestaDto<ArchivoDto> archivo_dao::leer(const std::string& ruta)
{
    std::error_code e;
    // Absoluta: así tampoco puede pasar por una opción.
    if (!ruta.starts_with('/') || !fs::is_regular_file(ruta, e))
        return {{}, "No se encontró el archivo " + ruta + "."};
    RespuestaDto<ArchivoDto> r;
    if (ruta.ends_with(".flatpakref")) {
        if (fs::file_size(ruta, e) > 1024 * 1024)
            return {{}, "Ese archivo .flatpakref no es válido."};
        std::ifstream f(ruta);
        std::stringstream s;
        s << f.rdbuf();
        r = leerRef(s.str());
    } else {
        r = leerDeb(ruta);
    }
    r.datos.ruta = ruta;
    return r;
}
