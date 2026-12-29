#include "dao/flatpak_dao.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <filesystem>
#include <map>

#include "base/paths.h"
#include "base/process.h"
#include "util/orden.h"
#include "util/texto.h"

using namespace std::chrono_literals;

namespace {

// flatpak pone espacios duros dentro de los tamaños.
std::string limpio(std::string s)
{
    for (size_t p; (p = s.find("\u00a0")) != std::string::npos;)
        s.replace(p, 2, " ");
    return texto::recortar(s);
}

std::string bandera(const std::string& instalacion)
{
    if (instalacion == "user")
        return "--user";
    if (instalacion.empty() || instalacion == "system")
        return "--system";
    // Las demás salen como «system (nombre)» o con su nombre.
    std::string nombre = instalacion;
    if (const size_t a = nombre.find('('); a != std::string::npos)
        nombre = nombre.substr(a + 1, nombre.find(')') - a - 1);
    return "--installation=" + nombre;
}

// «724.5 MB», como lo escribe flatpak en inglés.
int64_t bytesDe(const std::string& tamano)
{
    static const std::map<std::string, double> unidades {{"kB", 1e3}, {"MB", 1e6}, {"GB", 1e9}};
    const std::string s = limpio(tamano);
    const size_t p = s.find(' ');
    const auto u = unidades.find(p == std::string::npos ? "" : s.substr(p + 1));
    if (u == unidades.end())
        return 0;
    // A mano: strtod depende del idioma.
    const size_t punto = s.find('.');
    double n = std::atoll(s.c_str());
    if (punto < p)
        n += double(std::atoll(s.substr(punto + 1, p - punto - 1).c_str())) / std::pow(10, double(p - punto - 1));
    return int64_t(n * u->second);
}

int64_t libre(const std::string& instalacion)
{
    const char* datos = std::getenv("XDG_DATA_HOME");
    const char* casa = std::getenv("HOME");
    const std::string mia = (datos && *datos ? std::string(datos) : std::string(casa ? casa : "") + "/.local/share") + "/flatpak";
    std::error_code e;
    const auto s = std::filesystem::space(instalacion == "user" ? mia : "/var/lib/flatpak", e);
    return e ? 0 : int64_t(s.available);
}

} // namespace

FlatpakOrdenDao::FlatpakOrdenDao(std::string programa)
    : m_programa(std::move(programa))
{
}

bool FlatpakOrdenDao::disponible(Origen) const { return !cutefish::base::paths::findExecutable(m_programa).empty(); }

ListaPaquetes FlatpakOrdenDao::instaladas()
{
    // Sin flatpak no hay nada suyo, y no es un error.
    if (!disponible(Origen::Flathub))
        return {};
    const auto s = orden::ejecutar(
        {m_programa, "list", "--app", "--columns=application,ref,name,version,size,installation,description"}, 30s);
    if (s.codigo != 0)
        return {{}, "No se pudo leer lo instalado: " + texto::ultimaLinea(s.error)};
    ListaPaquetes lista;
    for (const std::string& linea : texto::partir(s.texto, '\n')) {
        auto c = texto::partir(linea, '\t');
        c.resize(7);
        if (!texto::idValido(c[0]) || !texto::idValido(c[1]))
            continue;
        lista.datos.push_back({c[0], c[1], c[2].empty() ? c[0] : c[2], c[3], limpio(c[4]), c[6], c[5], true, {}, {}, {}});
    }
    return lista;
}

ListaPaquetes FlatpakOrdenDao::actualizaciones(bool)
{
    if (!disponible(Origen::Flathub))
        return {};
    const ListaPaquetes hay = instaladas();
    if (!hay.bien())
        return hay;
    ListaPaquetes lista;
    int bien = 0;
    std::string error;
    for (const std::string instalacion : {"system", "user"}) {
        const auto s = orden::ejecutar({m_programa, "remote-ls", "--updates", bandera(instalacion),
                                        "--columns=application,ref,name,version,download-size"}, 90s);
        if (s.codigo != 0) {
            error = texto::ultimaLinea(s.error);
            continue;
        }
        ++bien;
        for (const std::string& linea : texto::partir(s.texto, '\n')) {
            auto c = texto::partir(linea, '\t');
            c.resize(5);
            if (!texto::idValido(c[0]) || !texto::idValido(c[1]))
                continue;
            PaqueteDto p {c[0], c[1], c[2].empty() ? c[0] : c[2], c[3], limpio(c[4]), {}, instalacion, false, {}, {}, {}};
            const auto app = std::find_if(hay.datos.begin(), hay.datos.end(), [&](const PaqueteDto& i) {
                return i.ref == p.ref && i.instalacion == instalacion;
            });
            if (app != hay.datos.end()) {
                p.esApp = true;
                p.nombre = app->nombre;
            } else {
                // Puede haber varias ramas del mismo componente: cada una con su id.
                p.id = p.ref;
            }
            lista.datos.push_back(std::move(p));
        }
    }
    if (bien == 0)
        return {{}, "No se pudieron buscar actualizaciones: " + error};
    std::stable_partition(lista.datos.begin(), lista.datos.end(), [](const PaqueteDto& p) { return p.esApp; });
    return lista;
}

std::vector<std::pair<std::string, std::string>> FlatpakOrdenDao::leerSinUso(const std::string& salida)
{
    std::vector<std::pair<std::string, std::string>> l;
    for (const std::string& linea : texto::partir(texto::sinEscapes(salida), '\n')) {
        // « 1.<tab>   <tab>org.gnome.Platform<tab>51<tab>r»
        const auto c = texto::partir(linea, '\t');
        const std::string n = texto::recortar(c[0]);
        if (c.size() < 4 || n.size() < 2 || n.back() != '.' || n.find_first_not_of("0123456789.") != std::string::npos)
            continue;
        const std::string id = texto::recortar(c[2]);
        if (texto::idValido(id))
            l.emplace_back(id, texto::recortar(c[3]));
    }
    return l;
}

ListaPaquetes FlatpakOrdenDao::sinUso()
{
    if (!disponible(Origen::Flathub))
        return {};
    // En inglés, para leer los tamaños.
    const std::vector<std::string> base {"env", "LC_ALL=C.UTF-8", m_programa};
    const auto pedir = [&](std::vector<std::string> argumentos) {
        argumentos.insert(argumentos.begin(), base.begin(), base.end());
        // Sin nadie que conteste, flatpak enseña la lista y no quita nada.
        return orden::ejecutar(argumentos, 60s);
    };
    ListaPaquetes r;
    for (const std::string instalacion : {"system", "user"}) {
        const auto s = pedir({"uninstall", "--unused", bandera(instalacion)});
        const auto filas = leerSinUso(s.texto);
        if (filas.empty())
            continue;
        std::map<std::string, int64_t> tamanos;
        for (const std::string& l : texto::partir(pedir({"list", "--all", bandera(instalacion), "--columns=application,branch,size"}).texto, '\n')) {
            if (const auto c = texto::partir(l, '\t'); c.size() >= 3)
                tamanos[c[0] + "/" + c[1]] += bytesDe(c[2]);
        }
        for (const auto& [id, rama] : filas) {
            PaqueteDto p;
            p.id = p.nombre = id;
            p.version = rama;
            p.instalacion = instalacion;
            p.esApp = false;
            p.bytes = tamanos[id + "/" + rama];
            r.datos.push_back(std::move(p));
        }
    }
    return r;
}

ResultadoDto FlatpakOrdenDao::limpiar(const OperacionDto& op, const AlAvanzar& alAvanzar, const std::atomic<bool>& cancelar)
{
    int64_t liberado = 0;
    for (const std::string& instalacion : op.tambien) {
        alAvanzar(-1, "Quitando componentes");
        const int64_t antes = libre(instalacion);
        // Qué quitar lo vuelve a decidir flatpak: nunca algo que se haya empezado a usar.
        const auto s = orden::enTerminal({m_programa, "uninstall", "--unused", "-y", bandera(instalacion)}, [](std::string_view) {}, cancelar);
        if (cancelar)
            return {false, {}, true};
        if (s.codigo != 0)
            return {false, s.error.empty() ? texto::ultimaLinea(s.texto) : s.error};
        liberado += std::max<int64_t>(0, libre(instalacion) - antes);
    }
    return {true, liberado >= 1000000 ? "Se liberaron " + texto::tamano(liberado) + "." : std::string()};
}

std::string FlatpakOrdenDao::instalacionFlathub() const
{
    const auto s = orden::ejecutar({m_programa, "remotes", "--columns=name,options"}, 15s);
    std::string donde;
    for (const std::string& linea : texto::partir(s.texto, '\n')) {
        const auto c = texto::partir(linea, '\t');
        if (c.size() < 2 || c[0] != "flathub")
            continue;
        const auto opciones = texto::partir(c[1], ',');
        if (std::find(opciones.begin(), opciones.end(), "system") != opciones.end())
            return "system";
        if (std::find(opciones.begin(), opciones.end(), "user") != opciones.end())
            donde = "user";
    }
    return donde;
}

ResultadoDto FlatpakOrdenDao::ejecutar(const OperacionDto& op, const AlAvanzar& alAvanzar,
                                       const std::atomic<bool>& cancelar)
{
    if (cancelar)
        return {false, {}, true};
    if (op.tipo == TipoOperacion::Limpiar)
        return limpiar(op, alAvanzar, cancelar);
    const std::string& objetivo = op.ref.empty() ? op.id : op.ref;
    if (op.tipo != TipoOperacion::ActualizarTodo && !texto::idValido(objetivo))
        return {false, "Esa app no es válida."};

    std::vector<std::string> orden {m_programa};
    switch (op.tipo) {
    case TipoOperacion::Instalar: {
        std::string donde = instalacionFlathub();
        if (!op.archivo.empty()) {
            // Trae su propio repositorio.
            orden.insert(orden.end(), {"install", "-y", bandera(donde.empty() ? "user" : donde), "--from", op.archivo});
            break;
        }
        if (donde.empty()) {
            // Solo para esta cuenta: no pide contraseña.
            donde = "user";
            const auto s = orden::ejecutar({m_programa, "remote-add", "--user", "--if-not-exists", "flathub",
                                            "https://dl.flathub.org/repo/flathub.flatpakrepo"}, 60s);
            if (s.codigo != 0)
                return {false, "No se pudo añadir Flathub: " + texto::ultimaLinea(s.error)};
        }
        orden.insert(orden.end(), {"install", "-y", "--app", bandera(donde), "flathub", objetivo});
        break;
    }
    case TipoOperacion::Actualizar:
        orden.insert(orden.end(), {"update", "-y", bandera(op.instalacion), objetivo});
        break;
    case TipoOperacion::ActualizarTodo:
        orden.insert(orden.end(), {"update", "-y"});
        break;
    case TipoOperacion::Limpiar: break; // ya se hizo arriba
    case TipoOperacion::Eliminar:
        orden.insert(orden.end(), {"uninstall", "-y", "--app", bandera(op.instalacion), objetivo});
        break;
    }

    double ultimo = -1;
    std::string velocidad;
    const auto s = orden::enTerminal(orden, [&](std::string_view salida) {
        // Nunca hacia atrás, aunque flatpak repinte la línea a medias.
        const double a = std::max(ultimo, texto::avanceFlatpak(salida));
        const std::string v = texto::velocidadFlatpak(salida);
        if (a > ultimo + 0.004 || (a >= 0 && v != velocidad)) {
            ultimo = a;
            velocidad = v;
            alAvanzar(a, v);
        }
    }, cancelar);
    if (s.codigo == 0)
        return {};
    if (cancelar)
        return {false, {}, true};
    const std::string motivo = s.error.empty() ? texto::ultimaLinea(s.texto) : s.error;
    return {false, motivo.empty() ? "flatpak terminó con un error." : motivo};
}

void FlatpakOrdenDao::abrir(const PaqueteDto& paquete)
{
    if (texto::idValido(paquete.id))
        cutefish::base::Process::startDetached(m_programa, {"run", paquete.id});
}
