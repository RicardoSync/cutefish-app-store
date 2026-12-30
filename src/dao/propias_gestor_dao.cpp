#include "dao/propias_gestor_dao.h"

#include <algorithm>
#include <cstdlib>
#include <filesystem>

#include "util/orden.h"

namespace fs = std::filesystem;

PropiasGestorDao::PropiasGestorDao(GestorDao& debian, PropiasDao& propias, std::string carpeta)
    : m_debian(debian)
    , m_propias(propias)
    , m_carpeta(std::move(carpeta))
{
}

ListaPaquetes PropiasGestorDao::pendientes(bool refrescar)
{
    ListaPaquetes r;
    // Antes de mirar cuáles son: el catálogo puede traer alguna nueva.
    if (const std::string fallo = m_propias.renovar(refrescar); !fallo.empty())
        r.aviso = "No se pudo leer el catálogo de apps Cutefish: " + fallo;
    for (PaqueteDto& p : m_debian.instaladas().datos) {
        if (!esPropia(p.id))
            continue;
        const auto v = m_propias.ultima(p.id, refrescar);
        if (!v.bien()) {
            r.aviso = "No se pudo comprobar " + p.nombre + ": " + v.error;
            continue;
        }
        if (orden::ejecutar({"dpkg", "--compare-versions", v.datos.version, "gt", p.version}, std::chrono::seconds(5)).codigo != 0)
            continue;
        p.version = v.datos.version;
        p.tamano.clear();
        r.datos.push_back(std::move(p));
    }
    return r;
}

ListaPaquetes PropiasGestorDao::actualizaciones(bool refrescar)
{
    ListaPaquetes r = m_debian.actualizaciones(refrescar);
    ListaPaquetes mias = pendientes(refrescar);
    if (!r.bien()) {
        if (mias.datos.empty())
            return r;
        mias.aviso = r.error;
        return mias;
    }
    std::erase_if(r.datos, [](const PaqueteDto& p) { return esPropia(p.id); });
    r.datos.insert(r.datos.begin(), std::make_move_iterator(mias.datos.begin()), std::make_move_iterator(mias.datos.end()));
    if (!mias.aviso.empty())
        r.aviso += (r.aviso.empty() ? "" : " ") + mias.aviso;
    return r;
}

ResultadoDto PropiasGestorDao::ejecutar(const OperacionDto& op, const AlAvanzar& alAvanzar, const std::atomic<bool>& cancelar)
{
    if (op.tipo == TipoOperacion::ActualizarTodo) {
        ResultadoDto r = m_debian.ejecutar(op, alAvanzar, cancelar);
        if (!r.bien)
            return r;
        for (const PaqueteDto& p : pendientes(false).datos) {
            if (r = poner(p.id, alAvanzar, cancelar); !r.bien)
                return r;
        }
        return r;
    }
    if (esPropia(op.id) && op.archivo.empty() && op.tipo != TipoOperacion::Eliminar)
        return poner(op.id, alAvanzar, cancelar);
    return m_debian.ejecutar(op, alAvanzar, cancelar);
}

ResultadoDto PropiasGestorDao::poner(const std::string& id, const AlAvanzar& alAvanzar, const std::atomic<bool>& cancelar)
{
    if (cancelar)
        return {false, {}, true};
    alAvanzar(-1, "Buscando la última versión");
    const auto v = m_propias.ultima(id, true);
    if (!v.bien())
        return {false, v.error};
    // Una carpeta nueva y privada: nadie más puede cambiar el paquete.
    std::error_code e;
    fs::create_directories(m_carpeta, e);
    std::string obra = m_carpeta + "/deb-XXXXXX";
    if (!mkdtemp(obra.data()))
        return {false, "no se pudo escribir en " + m_carpeta + "."};
    const std::string deb = obra + "/" + paqueteDe(id) + ".deb";
    // Bajar cuenta como el primer 40 %.
    ResultadoDto r = m_propias.bajar(v.datos, deb,
                                     [&](double a, const std::string& d) { alAvanzar(a < 0 ? a : a * 0.4, d); }, cancelar);
    if (r.bien)
        r = m_debian.instalarArchivo(deb, paqueteDe(id),
                                     [&](double a, const std::string& d) { alAvanzar(0.4 + std::max(0.0, a) * 0.6, d); }, cancelar);
    fs::remove_all(obra, e);
    return r;
}
