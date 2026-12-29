#include <chrono>
#include <cstdlib>
#include <cstring>

#include "base/dbus.h"
#include "base/paths.h"
#include "controller/biblioteca_controller.h"
#include "controller/imagenes_controller.h"
#include "controller/tienda_controller.h"
#include "dao/aviso_dao.h"
#include "dao/catalogos_dao.h"
#include "dao/debian_gestor_dao.h"
#include "dao/dock_dao.h"
#include "dao/flatpak_dao.h"
#include "dao/gestores_dao.h"
#include "dao/imagen_dao.h"
#include "dao/propias_gestor_dao.h"
#include "dao/usuario_dao.h"
#include "ui/about_dialog.h"
#include "ui/application.h"
#include "util/orden.h"
#include "base/mime_apps.h"

using namespace cutefish;

namespace {

constexpr const char* kNombre = "io.github.CutefishAppStore";
constexpr const char* kRuta = "/io/github/CutefishAppStore";

// «es» de es_MX.UTF-8, como lo pide Flathub.
std::string idioma()
{
    for (const char* v : {"LANGUAGE", "LC_ALL", "LC_MESSAGES", "LANG"}) {
        const char* x = std::getenv(v);
        if (x && std::isalpha(static_cast<unsigned char>(x[0])) && std::isalpha(static_cast<unsigned char>(x[1]))
            && !std::isalpha(static_cast<unsigned char>(x[2])))
            return std::string(x, 2);
    }
    return "es";
}

} // namespace

int main(int argc, char** argv)
{
    std::string seccion;
    for (int i = 1; i + 1 < argc; ++i) {
        if (std::strcmp(argv[i], "--seccion") == 0)
            seccion = argv[i + 1];
    }

    ui::Application app(argc, argv);
    app.setApplicationId("cutefish-app-store");

    // Una sola ventana: si ya está abierta, la trae al frente.
    std::function<void(const std::string&, const std::string&)> abrir;
    auto* bus = base::dbus::Connection::session();
    std::unique_ptr<base::dbus::Object> objeto;
    if (bus) {
        objeto = std::make_unique<base::dbus::Object>(bus, kRuta, kNombre);
        objeto->addMethod("Abrir", [&abrir](const std::string& cual, const std::string& token) {
            if (abrir)
                abrir(cual, token);
        });
        objeto->publish();
        if (!bus->requestName(kNombre, base::dbus::Connection::DoNotQueue)) {
            auto m = bus->newMethodCall(kNombre, kRuta, kNombre, "Abrir");
            m.append(seccion, app.takeActivationToken());
            bus->call(m, std::chrono::seconds(2));
            return 0;
        }
    }

    const std::string cache = base::paths::cacheHome() + "/cutefish-app-store";
    FlathubCatalogoDao flathub(idioma());
    DebianCatalogoDao debian(idioma(), cache + "/debian");
    PropiasDao propias;
    CatalogosDao catalogo(flathub, debian, propias);
    FlatpakOrdenDao flatpak;
    DebianGestorDao paquetes(debian);
    PropiasGestorDao conPropias(paquetes, propias, cache);
    GestoresDao gestor(flatpak, conPropias);
    ImagenDao imagenes(cache + "/imagenes");
    AvisoDbusDao avisos;
    DockDbusDao dock;
    ImagenesController controlImagenes(imagenes);
    BibliotecaController biblioteca(gestor);
    TiendaController tienda(catalogo, biblioteca, dock, avisos, controlImagenes.pedir(), usuario_dao::nombre());

    ui::AboutDialog acerca(&tienda.ventana().window());
    acerca.setName("App Store");
    acerca.setDescription("Apps de Flathub, de Debian y hechas para Cutefish");
    acerca.setIconSource("cutefish-app-store");
    acerca.setLink("https://github.com/RicardoSync/cutefish-app-store");
    tienda.alAcercaDe = [&] { acerca.show(); };
    tienda.alSalir = [&] { app.quit(); };
    tienda.alAbrirWeb = [](const std::string& url) { base::mimeapps::openUri(url, {}, [](bool) {}); };
    abrir = [&](const std::string& cual, const std::string& token) {
        if (!cual.empty())
            tienda.abrirSeccion(cual);
        tienda.ventana().window().activate(token);
    };

    if (!seccion.empty())
        tienda.abrirSeccion(seccion);
    tienda.ventana().window().show();
    tienda.iniciar();
    const int codigo = app.run();
    abrir = nullptr;
    orden::cerrar();
    return codigo;
}
