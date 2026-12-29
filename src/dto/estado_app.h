#pragma once

#include <string>

// Qué se puede hacer con una app en este momento.
struct EstadoAppDto
{
    enum class Fase { NoInstalada, Instalada, Actualizable, EnCola, Trabajando, Cancelando };
    Fase fase = Fase::NoInstalada;
    // De 0 a 1; negativo mientras no se sabe.
    double avance = -1;
    // Qué está haciendo, o a qué velocidad.
    std::string detalle;
};
