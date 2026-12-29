#pragma once

#include <string>

// El trabajo en marcha, tal como se enseña en la ventana y en la barra superior.
struct ActividadDto
{
    std::string id; // vacío al actualizar todo
    std::string nombre;
    std::string titulo; // «Instalando GIMP»
    std::string detalle; // «45 %  ·  3,4 MB/s  ·  2 en cola»
    double avance = -1;
    bool cancelando = false;
};
