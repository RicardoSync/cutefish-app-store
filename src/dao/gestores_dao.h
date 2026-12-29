#pragma once

#include "dao/gestor_dao.h"

// Reparte el trabajo entre flatpak y Debian según de dónde sea la app.
class GestoresDao : public GestorDao
{
public:
    GestoresDao(GestorDao& flatpak, GestorDao& debian);
    ListaPaquetes instaladas() override;
    ListaPaquetes actualizaciones(bool refrescar) override;
    RespuestaDto<std::vector<std::string>> arrastra(const std::string& id) override;
    ResultadoDto ejecutar(const OperacionDto& operacion, const AlAvanzar& alAvanzar,
                          const std::atomic<bool>& cancelar) override;
    void abrir(const PaqueteDto& paquete) override;
    void cerrar() override;

private:
    GestorDao& de(Origen origen) { return origen == Origen::Debian ? m_debian : m_flatpak; }
    static ListaPaquetes juntar(ListaPaquetes a, ListaPaquetes b);
    GestorDao& m_flatpak;
    GestorDao& m_debian;
};
