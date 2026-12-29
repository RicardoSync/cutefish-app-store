#include "dao/flatpak_dao.h"

#include <algorithm>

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

} // namespace

FlatpakOrdenDao::FlatpakOrdenDao(std::string programa)
    : m_programa(std::move(programa))
{
}

ListaPaquetes FlatpakOrdenDao::instaladas()
{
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
            }
            lista.datos.push_back(std::move(p));
        }
    }
    if (bien == 0)
        return {{}, "No se pudieron buscar actualizaciones: " + error};
    std::stable_partition(lista.datos.begin(), lista.datos.end(), [](const PaqueteDto& p) { return p.esApp; });
    return lista;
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
    const std::string& objetivo = op.ref.empty() ? op.id : op.ref;
    if (op.tipo != TipoOperacion::ActualizarTodo && !texto::idValido(objetivo))
        return {false, "Esa app no es válida."};

    std::vector<std::string> orden {m_programa};
    switch (op.tipo) {
    case TipoOperacion::Instalar: {
        std::string donde = instalacionFlathub();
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
