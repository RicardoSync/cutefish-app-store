#pragma once

#include <string>
#include <string_view>

// De dónde sale una app. Las de Debian llevan el id «deb:paquete».
enum class Origen { Flathub, Debian };

inline constexpr std::string_view kPrefijoDebian = "deb:";

inline Origen origenDe(std::string_view id)
{
    return id.starts_with(kPrefijoDebian) ? Origen::Debian : Origen::Flathub;
}
inline std::string idDebian(const std::string& paquete) { return std::string(kPrefijoDebian) + paquete; }
// «vlc» de «deb:vlc».
inline std::string paqueteDe(const std::string& id) { return id.substr(kPrefijoDebian.size()); }
// Esta misma app.
inline constexpr std::string_view kEstaTienda = "deb:cutefish-app-store";
// Las hechas para Cutefish: sus .deb se bajan de GitHub. Las fijas y las del
// catálogo que se haya leído (dao/propias_dao.cpp). Sirve desde cualquier hilo.
bool esPropia(std::string_view id);
inline const char* nombreDe(Origen o) { return o == Origen::Debian ? "Debian" : "Flathub"; }
// Lo que se enseña como su fuente.
inline const char* fuenteDe(std::string_view id) { return esPropia(id) ? "GitHub" : nombreDe(origenDe(id)); }
