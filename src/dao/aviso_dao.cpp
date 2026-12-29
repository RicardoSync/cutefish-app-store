#include "dao/aviso_dao.h"

#include "util/recursos.h"

using namespace cutefish::base;

void AvisoDbusDao::mostrar(const std::string& titulo, const std::string& cuerpo)
{
    auto* bus = dbus::Connection::session();
    if (!bus)
        return;
    const std::string nombre = "org.freedesktop.Notifications";
    const std::string ruta = "/org/freedesktop/Notifications";
    if (m_pulsada.isNull()) {
        dbus::MatchRule regla;
        regla.path = ruta;
        regla.interface = nombre;
        regla.member = "ActionInvoked";
        m_pulsada = bus->subscribe(regla, [this](const dbus::Message& m) {
            if (m_id && m.argument<uint32_t>() == m_id && alPulsar)
                alPulsar();
        });
    }
    // El cuerpo admite etiquetas: los nombres de las apps no deben contar como tales.
    std::string seguro;
    for (const char c : cuerpo)
        seguro += c == '<' ? "&lt;" : c == '>' ? "&gt;" : c == '&' ? "&amp;" : std::string(1, c);
    dbus::VariantMap pistas;
    pistas["desktop-entry"] = dbus::Variant(std::string("cutefish-app-store"));
    auto m = bus->newMethodCall(nombre, ruta, nombre, "Notify");
    m.append(std::string("App Store"), uint32_t(0), recursos::ruta("png/cutefish-app-store-128.png"), titulo, seguro,
             std::vector<std::string> {"default", "Abrir App Store"}, pistas, int32_t(-1));
    m_llamada = bus->callAsync(m, [this](const dbus::Reply& r) { m_id = r.value<uint32_t>().value_or(0); });
}
