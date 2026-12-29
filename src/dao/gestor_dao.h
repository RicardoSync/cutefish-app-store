#pragma once

#include <atomic>
#include <functional>
#include <string>
#include <vector>

#include "dto/operacion.h"
#include "dto/paquete.h"
#include "dto/resultado.h"

using ListaPaquetes = RespuestaDto<std::vector<PaqueteDto>>;
// `avance` de 0 a 1, o negativo si no se sabe; `detalle` puede ir vacío.
using AlAvanzar = std::function<void(double avance, const std::string& detalle)>;

// Quien instala y quita: flatpak, Debian o los dos. Bloquea: solo desde un segundo hilo.
class GestorDao
{
public:
    virtual ~GestorDao() = default;
    virtual ListaPaquetes instaladas() = 0;
    // Con `refrescar`, vuelve a bajar las listas antes de mirar.
    virtual ListaPaquetes actualizaciones(bool refrescar) = 0;
    // Qué más se iría al eliminarla.
    virtual RespuestaDto<std::vector<std::string>> arrastra(const std::string&) { return {}; }
    virtual ResultadoDto ejecutar(const OperacionDto& operacion, const AlAvanzar& alAvanzar,
                                  const std::atomic<bool>& cancelar) = 0;
    // Un paquete .deb ya descargado, con lo que necesite.
    virtual ResultadoDto instalarArchivo(const std::string&, const std::string& /*paquete*/, const AlAvanzar&,
                                         const std::atomic<bool>&)
    {
        return {false, "no se pueden instalar archivos."};
    }
    // Este no bloquea.
    virtual void abrir(const PaqueteDto& paquete) = 0;
    // La app se cierra: no esperar a lo que no se pueda cancelar.
    virtual void cerrar() {}
};
