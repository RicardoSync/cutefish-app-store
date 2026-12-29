#pragma once

#include "dao/gestor_dao.h"

// Las apps de Flatpak, con el programa flatpak.
class FlatpakOrdenDao : public GestorDao
{
public:
    explicit FlatpakOrdenDao(std::string programa = "flatpak");
    ListaPaquetes instaladas() override;
    ListaPaquetes actualizaciones(bool refrescar) override;
    ListaPaquetes sinUso() override;
    ResultadoDto ejecutar(const OperacionDto& operacion, const AlAvanzar& alAvanzar,
                          const std::atomic<bool>& cancelar) override;
    bool disponible(Origen) const override;
    void abrir(const PaqueteDto& paquete) override;

    // Las filas de lo que `flatpak uninstall --unused` propone quitar: id y rama.
    static std::vector<std::pair<std::string, std::string>> leerSinUso(const std::string& salida);

private:
    ResultadoDto limpiar(const OperacionDto& operacion, const AlAvanzar& alAvanzar, const std::atomic<bool>& cancelar);
    // Dónde está configurado Flathub; vacío si no lo está.
    std::string instalacionFlathub() const;
    std::string m_programa;
};
