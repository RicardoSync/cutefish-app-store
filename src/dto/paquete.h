#pragma once

#include <cstdint>
#include <string>
#include <vector>

// Algo instalado, o su actualización pendiente.
struct PaqueteDto
{
    std::string id;
    std::string ref; // flatpak: id/arquitectura/rama; Debian: el id de PackageKit
    std::string nombre;
    std::string version;
    std::string tamano; // ya con unidades
    std::string resumen;
    std::string instalacion; // "system", "user" u otra
    // Falso en los componentes que comparten las apps.
    bool esApp = true;
    // Otros nombres de la misma app, en minúsculas, para reconocerla en la otra fuente.
    std::vector<std::string> claves;
    std::string iconoTema;
    std::string escritorio; // su archivo .desktop
    int64_t bytes = 0; // instalado, si se sabe
};
