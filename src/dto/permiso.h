#pragma once

#include <string>

// Algo que una app de Flatpak puede hacer fuera de su espacio aislado.
struct PermisoDto
{
    std::string glifo;
    std::string titulo;
    std::string detalle;
    // De los que conviene mirar antes de instalar.
    bool amplio = false;
};
