#include "dao/dock_dao.h"

#include <algorithm>

#include "base/dbus.h"

using namespace cutefish::base;

void DockDbusDao::mostrar(int contador, double avance)
{
    auto* bus = dbus::Connection::session();
    if (!bus)
        return;
    dbus::VariantMap datos;
    datos["count"] = dbus::Variant(int64_t(contador));
    datos["count-visible"] = dbus::Variant(contador > 0);
    datos["progress"] = dbus::Variant(std::clamp(avance, 0.0, 1.0));
    datos["progress-visible"] = dbus::Variant(avance >= 0);
    bus->emitSignal("/io/github/CutefishAppStore", "com.canonical.Unity.LauncherEntry", "Update",
                    std::string("application://cutefish-app-store.desktop"), datos);
}
