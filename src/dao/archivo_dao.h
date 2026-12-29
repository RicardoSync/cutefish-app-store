#pragma once

#include <string>

#include "dto/archivo.h"
#include "dto/resultado.h"

// Lee lo que dice de sí mismo un .deb o un .flatpakref, sin instalar nada. Bloquea.
namespace archivo_dao {

RespuestaDto<ArchivoDto> leer(const std::string& ruta);
// El contenido de un .flatpakref.
RespuestaDto<ArchivoDto> leerRef(const std::string& contenido);

} // namespace archivo_dao
