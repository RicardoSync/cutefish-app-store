#pragma once

#include <cstdint>
#include <string>

#include "dto/origen.h"

// Una app del catálogo, como sale en las listas.
struct AppDto
{
    std::string id;
    std::string nombre;
    std::string resumen;
    std::string desarrollador;
    std::string icono; // URL
    bool verificada = false;
    int64_t instalacionesMes = 0;
    // El id de la misma app en la otra fuente, si está en las dos.
    std::string alterna;
    // El nombre de su icono en el sistema, si no es su id.
    std::string iconoTema;
};
