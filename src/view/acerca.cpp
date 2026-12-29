#include "view/acerca.h"

#include "view/componentes.h"

using namespace cutefish;
using namespace componentes;
using ui::ColorId;

namespace {

constexpr const char* kProyecto = "https://github.com/RicardoSync/cutefish-app-store";

void dato(ui::View* padre, const char* que, const char* valor)
{
    auto* fila = padre->addChild<ui::Row>();
    fila->setLayoutHints(ancho());
    fila->setSpacing(10);
    rotulo(fila, que, 400, ColorId::DisabledText);
    // Solo su ancho: así queda pegado a la derecha.
    rotulo(fila, valor, 500)->setLayoutHints({});
}

} // namespace

std::unique_ptr<ui::DialogWindow> crearAcerca(ui::Window* ventana, std::function<void(const std::string&)> alAbrirWeb)
{
    auto dialogo = std::make_unique<ui::DialogWindow>(ventana, "Acerca de", 400);
    auto* c = dialogo->setContent<ui::Column>();
    c->setSpacing(10);

    auto* arriba = c->addChild<ui::Row>();
    arriba->setLayoutHints(ancho());
    arriba->setSpacing(14);
    arriba->addChild<IconoApp>(PedirImagen(), "cutefish-app-store", std::string(), 64);
    auto* textos = arriba->addChild<ui::Column>();
    textos->setLayoutHints(ancho());
    textos->setSpacing(2);
    rotulo(textos, "App Store", 700)->setFontSize(18);
    rotulo(textos, "Apps de Flathub, de Debian y hechas para Cutefish", 400, ColorId::DisabledText)->setWrap(true);

    dato(c, "Versión", APP_VERSION);
    dato(c, "Desarrollador", "Ricardo Escobedo");
    dato(c, "Licencia", "GPL-3.0");
    rotulo(c, "Es software libre y de código abierto: puedes usarlo, estudiarlo, modificarlo y compartirlo. "
              "Se ofrece sin garantía.", 400, ColorId::DisabledText)->setWrap(true);

    const auto enlace = [&](const char* titulo, const char* nombre, const std::string& url) {
        auto* b = c->addChild<ui::Button>(titulo);
        b->setName(nombre);
        b->setLayoutHints(ancho());
        b->onClicked = [alAbrirWeb, url] {
            if (alAbrirWeb)
                alAbrirWeb(url);
        };
    };
    enlace("Ver el código en GitHub", "acerca:codigo", kProyecto);
    enlace("Informar de un problema", "acerca:problema", std::string(kProyecto) + "/issues");
    enlace("Leer la licencia", "acerca:licencia", std::string(kProyecto) + "/blob/main/LICENSE");
    return dialogo;
}
