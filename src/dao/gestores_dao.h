#pragma once

#include "dao/gestor_dao.h"

// Reparte el trabajo entre flatpak y Debian según de dónde sea la app.
class GestoresDao : public GestorDao
{
public:
    GestoresDao(GestorDao& flatpak, GestorDao& debian);
    ListaPaquetes instaladas() override;
    ListaPaquetes actualizaciones(bool refrescar) override;
    ListaPaquetes sinUso() override { return m_flatpak.sinUso(); }
    RespuestaDto<std::vector<std::string>> arrastra(const std::string& id) override;
    ResultadoDto ejecutar(const OperacionDto& operacion, const AlAvanzar& alAvanzar,
                          const std::atomic<bool>& cancelar) override;
    bool disponible(Origen origen) const override
    {
        return (origen == Origen::Debian ? m_debian : m_flatpak).disponible(origen);
    }
    void abrir(const PaqueteDto& paquete) override;
    void cerrar() override;

private:
    // Instala flatpak desde Debian; Flathub lo añade después su DAO.
    ResultadoDto ponerFlatpak(const AlAvanzar& alAvanzar, const std::atomic<bool>& cancelar);
    GestorDao& de(Origen origen) { return origen == Origen::Debian ? m_debian : m_flatpak; }
    static ListaPaquetes juntar(ListaPaquetes a, ListaPaquetes b);
    GestorDao& m_flatpak;
    GestorDao& m_debian;
};
