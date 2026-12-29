#pragma once

#include <memory>
#include <mutex>
#include <string>
#include <vector>

#include "dao/catalogo_dao.h"

// Las apps de los repositorios de Debian, con los datos AppStream que publica
// Debian. Se guardan en la caché de la cuenta: después de la primera vez
// también sirve sin internet.
class DebianCatalogoDao : public CatalogoDao
{
public:
    struct Componente
    {
        AppDto app;
        std::string paquete;
        std::string appstream; // su id común, tal cual
        std::vector<std::string> categorias;
        std::string descripcion; // con etiquetas
        std::string licencia;
        std::string web;
        std::vector<std::string> capturas;
        // Ya sin acentos ni mayúsculas, para buscar.
        std::string nombre;
        std::string resumen;
        std::string palabras;
    };
    using Indice = std::vector<Componente>;

    DebianCatalogoDao(std::string idioma, std::string carpeta, std::string listas = "/var/lib/apt/lists");

    void preparar() override;
    // La primera descarga sigue en camino: no hay nada que consultar todavía.
    bool ocupado();

    ListaApps populares() override { return {}; }
    ListaApps tendencia() override { return {}; }
    ListaApps categoria(const std::string& id) override;
    ListaApps buscar(const std::string& texto) override;
    RespuestaDto<FichaDto> ficha(const std::string& id) override;

    // El id de AppStream de un paquete y el paquete de un id, solo con lo que
    // ya esté leído: ni descargan ni esperan.
    std::string appstreamDe(const std::string& paquete);
    std::string paqueteConAppstream(const std::string& id);

    // `iconos`: la carpeta con los iconos ya descargados, si la hay.
    static Indice leer(std::string_view yaml, const std::string& idioma, const std::string& iconos = {});
    // Las capturas que hay de verdad en una carpeta de Debian, de su listado: una por imagen.
    static std::vector<std::string> leerCapturas(const std::string& listado, const std::string& carpeta);
    static std::vector<AppDto> buscarEn(const Indice& indice, const std::string& texto);
    // La clave por la que se reconoce la misma app en las dos fuentes.
    static std::string clave(std::string id);

private:
    using IndicePtr = std::shared_ptr<const Indice>;
    IndicePtr actual();
    void publicar(IndicePtr indice);
    // Lo que haya en la caché; nulo si no hay nada.
    IndicePtr leerCache(const std::vector<std::string>& fuentes) const;
    // Lo descarga si aún no hay nada y entonces espera. Nulo si no se pudo: `error` dice por qué.
    IndicePtr indice(std::string* error = nullptr);
    std::vector<std::string> fuentes() const; // «trixie/main»
    // Baja lo que falte o esté viejo de una fuente. Falso si no se pudo.
    bool traer(const std::string& fuente, bool& cambio) const;
    std::string archivo(const std::string& fuente) const;
    std::string carpetaIconos(const std::string& fuente) const;

    std::string m_idioma;
    std::string m_carpeta;
    std::string m_listas;
    // Solo para m_indice: nunca se retiene mientras se descarga.
    std::mutex m_cerrojo;
    IndicePtr m_indice;
    // Quien lee o descarga el catálogo, de uno en uno.
    std::mutex m_carga;
};
