#pragma once

#include <cstdint>
#include <string>

// La última versión publicada de una app de la casa.
struct VersionPropiaDto
{
    std::string version;
    std::string url;
    std::string sha256;
    int64_t bytes = 0;
};
