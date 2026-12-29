#include "util/permisos.h"

#include <algorithm>
#include <map>
#include <string>

using cutefish::base::json::Value;

std::vector<PermisoDto> permisos::leer(const Value& p)
{
    std::vector<PermisoDto> l;
    const auto tiene = [](const Value& lista, const std::string& que) {
        const auto& v = lista.toArray();
        return std::any_of(v.begin(), v.end(), [&](const Value& x) { return x.toString() == que; });
    };
    const Value& zocalos = p["sockets"];
    const Value& aparatos = p["devices"];

    if (tiene(p["session-bus"]["talk"], "org.freedesktop.Flatpak"))
        l.push_back({"as-aviso", "Salir del aislamiento", "Puede ejecutar programas de tu sistema", true});

    // «ruta», «ruta:ro», «ruta:create»; con «!» delante es que no la usa.
    int todo = 0; // 1, solo lectura; 2, también escribir
    int personal = 0;
    std::string carpetas;
    static const std::map<std::string, std::string> nombres {
        {"xdg-download", "Descargas"}, {"xdg-documents", "Documentos"}, {"xdg-pictures", "Imágenes"}, {"xdg-music", "Música"},
        {"xdg-videos", "Videos"}, {"xdg-desktop", "Escritorio"}, {"xdg-public-share", "Público"}, {"xdg-templates", "Plantillas"}};
    for (const Value& v : p["filesystems"].toArray()) {
        std::string ruta = v.toString();
        if (ruta.empty() || ruta[0] == '!')
            continue;
        const size_t dos = ruta.rfind(':');
        const int modo = dos != std::string::npos && ruta.substr(dos) == ":ro" ? 1 : 2;
        ruta = ruta.substr(0, dos);
        if (ruta == "host") {
            todo = std::max(todo, modo);
        } else if (ruta == "home" || ruta == "~") {
            personal = std::max(personal, modo);
        } else if (!ruta.starts_with("xdg-run")) { // canales con otros programas, no archivos
            const auto n = nombres.find(ruta);
            carpetas += (carpetas.empty() ? "" : ", ") + (n == nombres.end() ? ruta : n->second);
        }
    }
    const auto como = [](int modo) { return modo == 1 ? "Puede leerlos" : "Puede leerlos, cambiarlos y borrarlos"; };
    if (todo)
        l.push_back({"as-carpeta", "Todos tus archivos", como(todo), true});
    if (personal > todo)
        l.push_back({"as-carpeta", "Tu carpeta personal", como(personal), true});
    if (!carpetas.empty() && !todo)
        l.push_back({"as-carpeta", "Algunas carpetas", carpetas, false});

    if (tiene(aparatos, "all"))
        l.push_back({"as-camara", "Cámara y dispositivos", "Cámara, USB, mandos y demás", true});
    if (tiene(zocalos, "x11"))
        l.push_back({"as-sistema", "Pantalla (X11)", "Puede ver otras ventanas X11 y su teclado", true});
    if (tiene(zocalos, "session-bus") || tiene(zocalos, "system-bus"))
        l.push_back({"as-aviso", "Servicios del escritorio", "Habla con cualquiera, sin filtro", true});
    if (tiene(zocalos, "ssh-auth") || tiene(zocalos, "gpg-agent"))
        l.push_back({"as-aviso", "Tus claves", "Puede usar tus claves SSH o GPG", true});

    if (tiene(p["shared"], "network"))
        l.push_back({"as-internet", "Internet", "Puede conectarse a la red", false});
    if (tiene(zocalos, "pulseaudio"))
        l.push_back({"as-multimedia", "Sonido y micrófono", "Puede reproducir y grabar", false});
    if (!tiene(aparatos, "all")) {
        if (tiene(aparatos, "input"))
            l.push_back({"as-juegos", "Mandos", "Puede leer mandos y otras entradas", false});
        if (tiene(aparatos, "usb"))
            l.push_back({"as-sistema", "Dispositivos USB", "Puede usar los que conectes", false});
        if (tiene(aparatos, "kvm"))
            l.push_back({"as-sistema", "Virtualización", "Puede crear máquinas virtuales", false});
        if (tiene(aparatos, "dri"))
            l.push_back({"as-graficos", "Tarjeta gráfica", "Para dibujar más rápido", false});
    }
    if (tiene(zocalos, "cups"))
        l.push_back({"as-oficina", "Impresoras", "Puede imprimir", false});
    return l;
}
