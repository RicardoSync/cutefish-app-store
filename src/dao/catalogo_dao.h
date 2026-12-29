#pragma once

#include <string>
#include <vector>

#include "dto/app.h"
#include "dto/ficha.h"
#include "dto/resultado.h"

using ListaApps = RespuestaDto<std::vector<AppDto>>;

// Las apps que se pueden instalar. Bloquea y se llama desde varios hilos.
class CatalogoDao
{
public:
    virtual ~CatalogoDao() = default;
    // Baja lo que haga falta de antemano. Se llama una vez, al empezar.
    virtual void preparar() {}
    virtual ListaApps populares() = 0;
    virtual ListaApps tendencia() = 0;
    virtual ListaApps categoria(const std::string& id) = 0;
    virtual ListaApps buscar(const std::string& texto) = 0;
    virtual RespuestaDto<FichaDto> ficha(const std::string& id) = 0;
    // Las hechas para Cutefish, con todo lo suyo.
    virtual RespuestaDto<std::vector<FichaDto>> propias() { return {}; }
};

// Flathub, por su API pública.
class FlathubCatalogoDao : public CatalogoDao
{
public:
    explicit FlathubCatalogoDao(std::string idioma);
    ListaApps populares() override;
    ListaApps tendencia() override;
    ListaApps categoria(const std::string& id) override;
    ListaApps buscar(const std::string& texto) override;
    RespuestaDto<FichaDto> ficha(const std::string& id) override;

    // Lo que responde Flathub, convertido a DTO.
    static ListaApps leerLista(const std::string& json);
    static RespuestaDto<FichaDto> leerFicha(const std::string& json, const std::string& resumen);

private:
    ListaApps lista(const std::string& ruta) const;
    std::string m_idioma;
};
