#pragma once

#include <atomic>
#include <chrono>
#include <functional>
#include <string>
#include <vector>

#include "base/dbus.h"
#include "dao/gestor_dao.h"

// Una petición a PackageKit, el servicio del sistema que maneja apt y pide la
// contraseña. Bloquea: solo desde un segundo hilo.
namespace packagekit {

// Los números de su interfaz pública.
enum Info : uint32_t { Instalado = 1, Bloqueado = 9, Quitando = 13, Obsoleto = 15 };
enum Bandera : uint64_t { Cualquiera = 1 << 0, SoloFirmados = 1 << 1, Simular = 1 << 2 };
enum Filtro : uint64_t { Ninguno = 1 << 1, Instalados = 1 << 2, NoInstalados = 1 << 3, MasNuevo = 1 << 16, Arquitectura = 1 << 18 };

struct Paquete
{
    uint32_t info = 0;
    std::string id; // nombre;versión;arquitectura;repositorio
    std::string resumen;
    std::string nombre() const { return id.substr(0, id.find(';')); }
    std::string version() const;
};

struct Resultado
{
    bool bien = false;
    bool cancelado = false;
    std::string error;
    std::vector<Paquete> paquetes;
};

struct Opciones
{
    AlAvanzar alAvanzar {};
    const std::atomic<bool>* cancelar = nullptr;
    // Al cerrar la app: suelta lo que no se deja cancelar.
    const std::atomic<bool>* soltar = nullptr;
    std::chrono::seconds limite {0}; // 0: sin límite
};

using Metodo = std::function<cutefish::base::dbus::PendingCall(
    const cutefish::base::dbus::Proxy& transaccion, std::function<void(const cutefish::base::dbus::Reply&)>)>;
Resultado pedir(const Metodo& metodo, const Opciones& opciones);

// Lo que se le cuenta al usuario de un error suyo.
std::string motivo(uint32_t codigo, const std::string& detalle);

} // namespace packagekit
