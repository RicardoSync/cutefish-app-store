#pragma once

#include <string>

#include "ui/geometry.h"

struct CategoriaDto
{
    std::string id; // el de Flathub
    std::string titulo;
    std::string glifo;
    cutefish::ui::Color color;
};
