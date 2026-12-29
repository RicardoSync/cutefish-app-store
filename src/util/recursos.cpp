#include "util/recursos.h"

#include <filesystem>

namespace fs = std::filesystem;

std::string recursos::ruta(const std::string& nombre)
{
    static const std::string carpeta = [] {
        std::error_code e;
        const fs::path programa = fs::read_symlink("/proc/self/exe", e);
        const fs::path instalada = programa.parent_path().parent_path() / "share/cutefish-app-store/recursos";
        // Sin instalar, CMake deja un enlace junto al programa.
        return (fs::is_directory(instalada, e) ? instalada : programa.parent_path() / "recursos").string();
    }();
    return carpeta + "/" + nombre;
}
