#pragma once

#include <vector>

#include "dto/app.h"
#include "dto/permiso.h"

// Todo lo que muestra la página de una app.
struct FichaDto
{
    AppDto app;
    std::string descripcion; // texto sin etiquetas
    std::string version;
    std::string licencia;
    std::string web;
    int64_t bytesDescarga = 0;
    int64_t bytesInstalada = 0;
    // Cuántos paquetes baja contando los que necesita; 0 si no se sabe.
    int paquetes = 0;
    std::vector<std::string> capturas; // URL
    // Solo si se conocen; vacíos, no pide ninguno.
    bool conPermisos = false;
    std::vector<PermisoDto> permisos;
};
