#pragma once

#include "dao/debian_catalogo_dao.h"
#include "dao/gestor_dao.h"

// Los paquetes de Debian: lee lo instalado con dpkg y cambia cosas con PackageKit.
class DebianGestorDao : public GestorDao
{
public:
    explicit DebianGestorDao(DebianCatalogoDao& catalogo);
    ListaPaquetes instaladas() override;
    ListaPaquetes actualizaciones(bool refrescar) override;
    RespuestaDto<std::vector<std::string>> arrastra(const std::string& id) override;
    ResultadoDto ejecutar(const OperacionDto& operacion, const AlAvanzar& alAvanzar,
                          const std::atomic<bool>& cancelar) override;
    ResultadoDto instalarArchivo(const std::string& deb, const std::string& paquete, const AlAvanzar& alAvanzar,
                                 const std::atomic<bool>& cancelar) override;
    void abrir(const PaqueteDto& paquete) override;
    void cerrar() override { m_cerrando = true; }

    // Los del escritorio y los imprescindibles: ni se listan ni se quitan.
    static bool protegido(const std::string& paquete);
    // Una app por paquete, a partir de sus archivos .desktop y de lo que dice dpkg.
    static std::vector<PaqueteDto> leerInstaladas(const std::string& dpkg, const std::string& duenios,
                                                  const std::function<std::string(const std::string& ruta)>& leer);

private:
    ResultadoDto instalar(const std::string& paquete, const AlAvanzar& alAvanzar, const std::atomic<bool>& cancelar);
    ResultadoDto eliminar(const OperacionDto& operacion, const AlAvanzar& alAvanzar, const std::atomic<bool>& cancelar);
    ResultadoDto actualizar(const std::string& paquete, const AlAvanzar& alAvanzar, const std::atomic<bool>& cancelar);

    DebianCatalogoDao& m_catalogo;
    std::atomic<bool> m_cerrando = false;
};
