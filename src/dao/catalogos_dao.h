#pragma once

#include <functional>

#include "dao/catalogo_dao.h"
#include "dao/debian_catalogo_dao.h"
#include "dao/propias_dao.h"

// Flathub y Debian como un solo catálogo: pregunta a los dos a la vez y junta
// en una las apps que están en ambos.
class CatalogosDao : public CatalogoDao
{
public:
    CatalogosDao(CatalogoDao& flathub, DebianCatalogoDao& debian, PropiasDao& propias);
    void preparar() override { m_debian.preparar(); }
    ListaApps populares() override { return m_flathub.populares(); }
    ListaApps tendencia() override { return m_flathub.tendencia(); }
    ListaApps categoria(const std::string& id) override;
    ListaApps buscar(const std::string& texto) override;
    RespuestaDto<FichaDto> ficha(const std::string& id) override;
    RespuestaDto<std::vector<FichaDto>> propias() override { return m_propias.lista(); }

    // `appstream` da el id común de un paquete de Debian. Lo que se llame
    // justo como `buscado` va primero.
    static ListaApps juntar(ListaApps flathub, ListaApps debian,
                            const std::function<std::string(const std::string& paquete)>& appstream,
                            const std::string& buscado = {});

private:
    // Sin hacer esperar a Flathub mientras Debian baja por primera vez.
    ListaApps deDebian(const std::function<ListaApps()>& consulta);
    CatalogoDao& m_flathub;
    DebianCatalogoDao& m_debian;
    PropiasDao& m_propias;
};
