#pragma once

#include <array>
#include <cstdio>
#include <string>
#include <vector>

// Un «look» de Cutefish: valores de estilo para el dock, los paneles y el centro de control.
struct TemaDto
{
    std::string id; // autor/nombre
    std::string nombre;
    std::string descripcion;
    std::string autor;
    std::string version;
    std::string licencia;
    std::string vista; // url de su captura
    std::string sha256; // de su look.json; vacía si ya no está publicado
    std::string instalada; // la versión bajada, si la hay
    bool enUso = false;

    // Lo publicado es más nuevo que lo bajado. Uno propio más avanzado no se pisa.
    bool hayNueva() const
    {
        const auto partes = [](const std::string& v) {
            std::array<int, 3> n {};
            std::sscanf(v.c_str(), "%d.%d.%d", &n[0], &n[1], &n[2]);
            return n;
        };
        return !sha256.empty() && !instalada.empty() && partes(version) > partes(instalada);
    }
};

struct TemasDto
{
    std::vector<TemaDto> temas;
    bool admite = true; // este Cutefish sabe aplicar temas
    std::string activo; // el id del que está puesto; vacío, el original
};
