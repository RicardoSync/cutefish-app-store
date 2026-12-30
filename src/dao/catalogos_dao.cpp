#include "dao/catalogos_dao.h"

#include <algorithm>
#include <chrono>
#include <future>
#include <thread>
#include <unordered_map>

#include "util/texto.h"

CatalogosDao::CatalogosDao(CatalogoDao& flathub, DebianCatalogoDao& debian, PropiasDao& propias)
    : m_flathub(flathub)
    , m_debian(debian)
    , m_propias(propias)
{
}

ListaApps CatalogosDao::juntar(ListaApps flathub, ListaApps debian,
                               const std::function<std::string(const std::string&)>& appstream, const std::string& buscado)
{
    if (!flathub.bien() && !debian.bien())
        return flathub;
    ListaApps r;
    if (!flathub.bien())
        r.aviso = flathub.error + " Solo se muestran las apps de Debian.";
    else if (!debian.bien())
        r.aviso = debian.error + " Solo se muestran las apps de Flathub.";
    std::unordered_map<std::string, size_t> porClave;
    for (size_t i = 0; i < flathub.datos.size(); ++i)
        porClave.emplace(DebianCatalogoDao::clave(flathub.datos[i].id), i);
    const std::string exacto = texto::plegar(buscado);
    std::vector<AppDto> resto;
    for (AppDto& a : debian.datos) {
        const auto i = porClave.find(DebianCatalogoDao::clave(appstream(paqueteDe(a.id))));
        if (i != porClave.end()) {
            AppDto& misma = flathub.datos[i->second];
            misma.alterna = a.id;
            misma.iconoTema = a.iconoTema;
        } else if (!exacto.empty() && (texto::plegar(a.nombre) == exacto || paqueteDe(a.id) == exacto)) {
            r.datos.push_back(std::move(a));
        } else {
            resto.push_back(std::move(a));
        }
    }
    r.datos.insert(r.datos.end(), std::make_move_iterator(flathub.datos.begin()), std::make_move_iterator(flathub.datos.end()));
    r.datos.insert(r.datos.end(), std::make_move_iterator(resto.begin()), std::make_move_iterator(resto.end()));
    return r;
}

ListaApps CatalogosDao::deDebian(const std::function<ListaApps()>& consulta)
{
    // Leer lo guardado es un momento; solo la primera descarga tarda más.
    for (int i = 0; i < 40 && m_debian.ocupado(); ++i)
        std::this_thread::sleep_for(std::chrono::milliseconds(50));
    if (m_debian.ocupado())
        return {{}, "El catálogo de Debian se está descargando por primera vez."};
    return consulta();
}

ListaApps CatalogosDao::categoria(const std::string& id)
{
    auto debian = std::async(std::launch::async, [&] { return deDebian([&] { return m_debian.categoria(id); }); });
    ListaApps flathub = m_flathub.categoria(id);
    return juntar(std::move(flathub), debian.get(), [this](const std::string& p) { return m_debian.appstreamDe(p); });
}

ListaApps CatalogosDao::buscar(const std::string& texto)
{
    auto debian = std::async(std::launch::async, [&] { return deDebian([&] { return m_debian.buscar(texto); }); });
    ListaApps flathub = m_flathub.buscar(texto);
    ListaApps r = juntar(std::move(flathub), debian.get(), [this](const std::string& p) { return m_debian.appstreamDe(p); }, texto);
    // Las de la casa, delante: para ellas no hace falta internet.
    const std::string buscado = texto::plegar(texto);
    size_t puestas = 0;
    for (const FichaDto& f : m_propias.fichas()) {
        if (texto::plegar(f.app.nombre).find(buscado) != std::string::npos || paqueteDe(f.app.id).find(buscado) != std::string::npos)
            r.datos.insert(r.datos.begin() + long(puestas++), f.app);
    }
    return r;
}

RespuestaDto<FichaDto> CatalogosDao::ficha(const std::string& id)
{
    if (esPropia(id))
        return m_propias.ficha(id);
    if (origenDe(id) == Origen::Debian) {
        // Si Flathub también la tiene, suele ser con el mismo id.
        const std::string comun = m_debian.appstreamDe(paqueteDe(id));
        std::future<RespuestaDto<FichaDto>> otra;
        if (texto::idValido(comun) && comun.find('.') != std::string::npos && !comun.ends_with(".desktop"))
            otra = std::async(std::launch::async, [&] { return m_flathub.ficha(comun); });
        auto r = m_debian.ficha(id);
        if (otra.valid() && otra.get().bien())
            r.datos.app.alterna = comun;
        return r;
    }
    auto r = m_flathub.ficha(id);
    if (const std::string p = m_debian.paqueteConAppstream(id); !p.empty())
        r.datos.app.alterna = idDebian(p);
    return r;
}
