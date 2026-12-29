#include "dao/packagekit.h"

#include <algorithm>
#include <cstdlib>

#include "base/event_loop.h"
#include "util/texto.h"

using namespace cutefish;
using namespace std::chrono_literals;
namespace dbus = base::dbus;

namespace {

constexpr const char* kServicio = "org.freedesktop.PackageKit";

// Lo que está haciendo, según su número de estado.
const char* describir(uint32_t estado)
{
    switch (estado) {
    case 1: case 30: return "Esperando a otro programa…";
    case 6: return "Quitando paquetes";
    case 7: case 20: case 21: return "Actualizando las listas";
    case 8: return "Descargando";
    case 9: case 10: case 16: case 35: case 36: return "Instalando paquetes";
    case 11: return "Terminando";
    case 13: return "Calculando dependencias";
    case 31: return "Esperando tu contraseña…";
    default: return "";
    }
}

} // namespace

std::string packagekit::Paquete::version() const
{
    const auto c = texto::partir(id, ';');
    return c.size() > 1 ? c[1] : std::string();
}

std::string packagekit::motivo(uint32_t codigo, const std::string& detalle)
{
    switch (codigo) {
    case 2: case 10: case 37: case 43: return "No se pudo descargar. Revisa tu internet.";
    case 8: return "El paquete no está en tus repositorios. Prueba a buscar actualizaciones.";
    case 20: return "Es un paquete del sistema y no se puede quitar.";
    case 26: return "Otro programa está instalando paquetes. Espera a que termine.";
    case 46: return "No hay espacio en el disco.";
    case 48: return "No se dio la contraseña.";
    case 5: case 30: case 31: case 50: case 51: return "El repositorio no está firmado como debería.";
    default: break;
    }
    const std::string s = texto::recortar(detalle);
    return s.empty() ? "PackageKit terminó con un error." : s.substr(0, std::min<size_t>(s.find('\n'), 220));
}

packagekit::Resultado packagekit::pedir(const Metodo& metodo, const Opciones& o)
{
    Resultado r;
    base::EventLoop bucle;
    const auto bus = dbus::Connection::open(dbus::Connection::Bus::System, &bucle);
    if (!bus) {
        r.error = "No se pudo hablar con el sistema.";
        return r;
    }
    const dbus::Proxy servicio(bus.get(), kServicio, "/org/freedesktop/PackageKit", kServicio);
    const dbus::Reply creada = servicio.call("CreateTransaction");
    const auto ruta = creada.value<dbus::ObjectPath>();
    if (!ruta) {
        r.error = "PackageKit no está disponible: " + creada.error().message;
        return r;
    }
    dbus::Proxy t(bus.get(), kServicio, ruta->path, std::string(kServicio) + ".Transaction");
    // Mientras se escribe la contraseña la respuesta no llega.
    t.setTimeout(1h);

    uint32_t porcentaje = 101;
    uint32_t estado = 0;
    bool descargo = false;
    double ultimo = -1;
    uint32_t codigo = 0;
    std::string detalle;
    const auto acabar = [&](bool bien) {
        r.bien = bien;
        bucle.quit();
    };
    const auto avanzar = [&] {
        if (!o.alAvanzar)
            return;
        descargo = descargo || estado == 8;
        if (porcentaje <= 100) {
            const double p = porcentaje / 100.0;
            // Primero baja y luego instala; cada parte cuenta de 0 a 100.
            const double total = estado == 8 ? p / 2 : descargo ? 0.5 + p / 2 : p;
            if (estado == 6 || estado == 8 || estado == 9 || estado == 10 || estado == 16)
                ultimo = std::max(ultimo, total);
        }
        o.alAvanzar(ultimo, describir(estado));
    };

    std::vector<dbus::Match> oidos;
    oidos.push_back(t.onSignal("Package", [&](const dbus::Message& m) {
        Paquete p;
        if (m.read(p.info, p.id, p.resumen)) {
            p.info &= 0xFFFF; // arriba van otros datos
            r.paquetes.push_back(std::move(p));
        }
    }));
    oidos.push_back(t.onSignal("ErrorCode", [&](const dbus::Message& m) { m.read(codigo, detalle); }));
    oidos.push_back(t.onSignal("Finished", [&](const dbus::Message& m) {
        const uint32_t salida = m.argument<uint32_t>().value_or(0);
        r.cancelado = salida == 3 || codigo == 17;
        if (salida != 1)
            r.error = motivo(codigo, detalle);
        acabar(salida == 1);
    }));
    oidos.push_back(t.onPropertiesChanged([&](const dbus::VariantMap& c, const std::vector<std::string>&) {
        const auto leer = [&](const char* nombre, uint32_t& valor) {
            const auto i = c.find(nombre);
            if (i == c.end())
                return false;
            valor = i->second.get<uint32_t>().value_or(valor);
            return true;
        };
        const bool a = leer("Status", estado);
        const bool b = leer("Percentage", porcentaje);
        if (a || b)
            avanzar();
    }));
    // Si el servicio se cae, nadie avisaría del final.
    bool visto = false;
    const dbus::NameWatch vigia = bus->watchName(kServicio, [&](const std::string& duenio) {
        if (!duenio.empty()) {
            visto = true;
        } else if (visto) {
            r.error = "PackageKit se cerró antes de terminar.";
            acabar(false);
        }
    });

    const char* idioma = std::getenv("LANG");
    t.call("SetHints", std::vector<std::string> {std::string("locale=") + (idioma ? idioma : "C.UTF-8"), "interactive=true",
                                                 "background=false"});
    const dbus::PendingCall llamada = metodo(t, [&](const dbus::Reply& respuesta) {
        if (respuesta.isError()) {
            r.error = respuesta.error().name.find("NotAuthorized") != std::string::npos
                    || respuesta.error().name.find("RefusedByPolicy") != std::string::npos
                ? motivo(48, {})
                : motivo(0, respuesta.error().message);
            acabar(false);
        }
    });

    const auto inicio = std::chrono::steady_clock::now();
    int vueltas = 0;
    dbus::PendingCall cancelando;
    const int reloj = bucle.startTimer(200ms, true, [&] {
        const bool soltar = o.soltar && *o.soltar;
        if (soltar || (o.cancelar && *o.cancelar)) {
            // Una vez por segundo: mientras instala no se deja, y luego quizá sí.
            if (vueltas++ % 5 == 0)
                cancelando = t.callAsync("Cancel", [](const dbus::Reply&) {});
            if (soltar && vueltas > 5) {
                r.cancelado = true;
                acabar(false);
            }
        }
        if (o.limite > 0s && std::chrono::steady_clock::now() - inicio > o.limite) {
            r.error = "PackageKit tardó demasiado en responder.";
            t.send("Cancel");
            acabar(false);
        }
    });
    bucle.run();
    bucle.stopTimer(reloj);
    return r;
}
