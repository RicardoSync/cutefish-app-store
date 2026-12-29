#pragma once

#include "dao/gestor_dao.h"

// Las apps de Flatpak, con el programa flatpak.
class FlatpakOrdenDao : public GestorDao
{
public:
    explicit FlatpakOrdenDao(std::string programa = "flatpak");
    ListaPaquetes instaladas() override;
    ListaPaquetes actualizaciones(bool refrescar) override;
    ResultadoDto ejecutar(const OperacionDto& operacion, const AlAvanzar& alAvanzar,
                          const std::atomic<bool>& cancelar) override;
    void abrir(const PaqueteDto& paquete) override;

private:
    // Dónde está configurado Flathub; vacío si no lo está.
    std::string instalacionFlathub() const;
    std::string m_programa;
};
