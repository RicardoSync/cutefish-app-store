#pragma once

#include "dao/gestor_dao.h"
#include "dao/propias_dao.h"

// Los paquetes .deb, contando los de la casa: esos se bajan de GitHub y lo
// demás lo hace el gestor de Debian.
class PropiasGestorDao : public GestorDao
{
public:
    // Los .deb se bajan dentro de `carpeta` y se borran al terminar.
    PropiasGestorDao(GestorDao& debian, PropiasDao& propias, std::string carpeta);
    ListaPaquetes instaladas() override { return m_debian.instaladas(); }
    ListaPaquetes actualizaciones(bool refrescar) override;
    RespuestaDto<std::vector<std::string>> arrastra(const std::string& id) override { return m_debian.arrastra(id); }
    ResultadoDto ejecutar(const OperacionDto& operacion, const AlAvanzar& alAvanzar,
                          const std::atomic<bool>& cancelar) override;
    void abrir(const PaqueteDto& paquete) override { m_debian.abrir(paquete); }
    void cerrar() override { m_debian.cerrar(); }

private:
    // Las de la casa que tienen una versión nueva.
    ListaPaquetes pendientes(bool refrescar);
    ResultadoDto poner(const std::string& id, const AlAvanzar& alAvanzar, const std::atomic<bool>& cancelar);
    GestorDao& m_debian;
    PropiasDao& m_propias;
    std::string m_carpeta;
};
