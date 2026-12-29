#pragma once

#include <string>
#include <utility>

struct ResultadoDto
{
    bool bien = true;
    std::string mensaje; // por qué falló, o algo que añadir si fue bien
    bool cancelado = false;
};

// Datos, o el motivo por el que no llegaron.
template<typename T>
struct RespuestaDto
{
    T datos {};
    std::string error;
    // Llegaron, pero falta algo.
    std::string aviso {};
    bool bien() const { return error.empty(); }
};
