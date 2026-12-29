#pragma once

#include <string>
#include <vector>

#include "dto/origen.h"

enum class TipoOperacion { Instalar, Actualizar, ActualizarTodo, Eliminar, Limpiar };

struct OperacionDto
{
    TipoOperacion tipo = TipoOperacion::Instalar;
    std::string id;
    std::string nombre;
    // Vacíos al instalar: lo decide el DAO.
    std::string ref;
    std::string instalacion;
    Origen origen = Origen::Flathub;
    // Lo que se aceptó quitar además, al eliminar; al limpiar, en qué instalaciones.
    std::vector<std::string> tambien;
    // El .deb o .flatpakref que se abrió, si no viene del catálogo.
    std::string archivo {};
};
