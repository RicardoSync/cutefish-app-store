#include "view/glifos.h"

#include <string>

#include "ui/icon.h"

namespace {

void trazo(const char* nombre, const std::string& contenido)
{
    cutefish::ui::Icon::registerGlyph(
        nombre, "<svg xmlns=\"http://www.w3.org/2000/svg\" width=\"24\" height=\"24\" viewBox=\"0 0 24 24\">"
                "<g fill=\"none\" stroke=\"#000\" stroke-width=\"2\" stroke-linecap=\"round\" stroke-linejoin=\"round\">"
                    + contenido + "</g></svg>");
}

} // namespace

void registrarGlifos()
{
    // La marca de recursos/icono-pequeno.svg en un solo color, para la barra superior.
    cutefish::ui::Icon::registerGlyph("as-marca",
        "<svg xmlns=\"http://www.w3.org/2000/svg\" width=\"24\" height=\"24\" viewBox=\"172 170 680 680\">"
        "<g transform=\"translate(512 416) rotate(90) scale(1.9)\"><path fill=\"#000\" fill-rule=\"evenodd\" d=\"M118 0C92 -46 52 -66 12 -66C-26 -66 -54 -44 -74 -20L-100 -50C-110 -61 -126 -54 -124 -40C-119 -14 -119 14 -124 40C-126 54 -110 61 -100 50L-74 20C-54 44 -26 66 12 66C52 66 92 46 118 0ZM41 -18a17 17 0 1 0 34 0a17 17 0 1 0 -34 0Z\"/></g>"
        "<path d=\"M250 640V704a84 84 0 0 0 84 84H690a84 84 0 0 0 84-84V640\" fill=\"none\" stroke=\"#000\" stroke-width=\"84\" stroke-linecap=\"round\"/></svg>");
    trazo("as-cerrar", "<path d=\"M7 7l10 10M17 7L7 17\"/>");
    trazo("as-listo", "<path d=\"M5 12.500l4.500 4.500L19 7.500\"/>");
    trazo("as-fallo", "<path d=\"M12 5v9M12 18.500h.01\"/>");
    trazo("as-acerca", "<circle cx=\"12\" cy=\"12\" r=\"8.500\"/><path d=\"M12 11.500v4.500M12 8h.01\"/>");
    trazo("as-aviso", "<path d=\"M12 4L3 19.500h18zM12 10.500v4M12 17h.01\"/>");
    trazo("as-carpeta", "<path d=\"M3.500 18V6.500A1.500 1.500 0 0 1 5 5h4l2 2.500h8A1.500 1.500 0 0 1 20.500 9v9a1.500 1.500 0 0 1-1.500 1.500H5A1.500 1.500 0 0 1 3.500 18z\"/>");
    trazo("as-camara", "<rect x=\"3\" y=\"7\" width=\"12\" height=\"10\" rx=\"2\"/><path d=\"M15 11l6-3v8l-6-3\"/>");
    trazo("as-inicio", "<path d=\"M4 11l8-7 8 7v8a1.500 1.500 0 0 1-1.500 1.500h-13A1.500 1.500 0 0 1 4 19zM10 20v-6h4v6\"/>");
    trazo("as-categorias", "<rect x=\"4\" y=\"4\" width=\"6\" height=\"6\" rx=\"1.5\"/><rect x=\"14\" y=\"4\" width=\"6\" height=\"6\" rx=\"1.5\"/><rect x=\"4\" y=\"14\" width=\"6\" height=\"6\" rx=\"1.5\"/><rect x=\"14\" y=\"14\" width=\"6\" height=\"6\" rx=\"1.5\"/>");
    trazo("as-instaladas", "<path d=\"M4 8l8-4 8 4v8l-8 4-8-4zM4 8l8 4 8-4M12 12v8\"/>");
    trazo("as-temas", "<path d=\"M12 3.500a8.500 8.500 0 1 0 0 17c1.500 0 2-1 1.500-2.200-.7-1.700.3-2.800 2-2.800H18a2.500 2.500 0 0 0 2.500-2.500C20.500 7.500 16.700 3.500 12 3.500zM7.500 12h.01M10 8h.01M14.500 8h.01\"/>");
    trazo("as-actualizar", "<path d=\"M19 12a7 7 0 1 1-2.200-5.100M19 4v4h-4\"/>");
    trazo("as-descargar", "<path d=\"M12 4v11M7.500 11l4.500 4.500 4.500-4.500M5 20h14\"/>");
    trazo("as-volver", "<path d=\"M14.500 5.500L8 12l6.500 6.500\"/>");
    trazo("as-verificada", "<circle cx=\"12\" cy=\"12\" r=\"8.500\"/><path d=\"M8.500 12.300l2.500 2.500 4.500-5\"/>");
    trazo("as-multimedia", "<path d=\"M9 18V6l10-2v12\"/><circle cx=\"6.500\" cy=\"18\" r=\"2.500\"/><circle cx=\"16.500\" cy=\"16\" r=\"2.500\"/>");
    trazo("as-desarrollo", "<path d=\"M8 7l-5 5 5 5M16 7l5 5-5 5M13.500 5l-3 14\"/>");
    trazo("as-educacion", "<path d=\"M2.500 9.500L12 5l9.500 4.500L12 14zM6.500 11.500V16c2 2 9 2 11 0v-4.500\"/>");
    trazo("as-salud", "<path d=\"M12 20C5 15.500 3.500 12 3.500 9A4.500 4.500 0 0 1 12 7a4.500 4.500 0 0 1 8.500 2c0 3-1.500 6.500-8.500 11z\"/>");
    trazo("as-juegos", "<rect x=\"3\" y=\"7\" width=\"18\" height=\"11\" rx=\"5\"/><path d=\"M8 10.500v4M6 12.500h4M15.500 11.500h.01M17.500 13.500h.01\"/>");
    trazo("as-graficos", "<path d=\"M4 20c0-3 1-5 3.500-5S11 18 9 19s-5 1-5 1zM10 14L19 4l1.500 1.500-9.500 10\"/>");
    trazo("as-internet", "<circle cx=\"12\" cy=\"12\" r=\"8.500\"/><ellipse cx=\"12\" cy=\"12\" rx=\"3.800\" ry=\"8.500\"/><path d=\"M3.500 12h17\"/>");
    trazo("as-oficina", "<path d=\"M13.500 3H7a2 2 0 0 0-2 2v14a2 2 0 0 0 2 2h10a2 2 0 0 0 2-2V8.500zM13.500 3v5.500H19M9 13h6M9 17h6\"/>");
    trazo("as-ciencia", "<path d=\"M9.500 3h5M10.500 3v6L5 18.500A1.700 1.700 0 0 0 6.500 21h11a1.700 1.700 0 0 0 1.500-2.500L13.500 9V3M7.500 15h9\"/>");
    trazo("as-sistema", "<rect x=\"3\" y=\"4\" width=\"18\" height=\"12\" rx=\"2\"/><path d=\"M12 16v4M8 20h8\"/>");
    trazo("as-utilidades", "<path d=\"M14.500 6.500a4 4 0 0 1 5-1L17 8l1 2 2.500-.5a4 4 0 0 1-6 3.500L8 19.500 4.500 16 11 9.500a4 4 0 0 1 3.500-3z\"/>");
}
