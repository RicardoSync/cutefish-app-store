#pragma once

#include <cstdint>
#include <string>

// Un .deb o un .flatpakref que se abrió con la tienda.
struct ArchivoDto
{
    std::string ruta;
    std::string id; // «deb:paquete» o el id de Flatpak
    std::string nombre;
    std::string version;
    std::string resumen;
    std::string autor; // del .deb: quien dice mantenerlo
    int64_t bytes = 0; // instalado
    // La que ya hay de ese paquete, y si la del archivo es más vieja (-1), igual (0) o más nueva (1).
    std::string instalada;
    int comparada = 1;
    // Del .flatpakref: de dónde se baja, y si va firmado.
    std::string url;
    bool firmado = false;
    bool deFlathub = false;
};
