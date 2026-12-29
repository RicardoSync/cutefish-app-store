#pragma once

#include <string>

// Iconos y capturas, guardados en la caché de la cuenta.
class ImagenDao
{
public:
    explicit ImagenDao(std::string carpeta);
    // Si ya se descargó, su archivo; vacío si no. No bloquea.
    std::string enCache(const std::string& url) const;
    // La descarga si hace falta. Bloquea. Vacío si no se pudo.
    std::string traer(const std::string& url) const;
    // Borra lo que lleva más de 30 días.
    void limpiar() const;

private:
    std::string ruta(const std::string& url) const;
    std::string m_carpeta;
};
