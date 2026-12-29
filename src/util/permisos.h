#pragma once

#include <vector>

#include "base/json.h"
#include "dto/permiso.h"

namespace permisos {

// De «metadata.permissions», como lo publica Flathub. Los amplios, primero.
std::vector<PermisoDto> leer(const cutefish::base::json::Value& declarados);

} // namespace permisos
