#pragma once

#include <functional>
#include <string>

#include "base/dbus.h"

// Las notificaciones del escritorio.
class AvisoDao
{
public:
    virtual ~AvisoDao() = default;
    virtual void mostrar(const std::string& titulo, const std::string& cuerpo) = 0;
    // Al pulsar una.
    std::function<void()> alPulsar;
};

class AvisoDbusDao : public AvisoDao
{
public:
    void mostrar(const std::string& titulo, const std::string& cuerpo) override;

private:
    uint32_t m_id = 0;
    cutefish::base::dbus::PendingCall m_llamada;
    cutefish::base::dbus::Match m_pulsada;
};
