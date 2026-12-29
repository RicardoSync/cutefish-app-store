#include "dao/gestores_dao.h"

#include <algorithm>
#include <future>

#include "util/texto.h"

GestoresDao::GestoresDao(GestorDao& flatpak, GestorDao& debian)
    : m_flatpak(flatpak)
    , m_debian(debian)
{
}

ListaPaquetes GestoresDao::juntar(ListaPaquetes a, ListaPaquetes b)
{
    if (!a.bien() && !b.bien())
        return {{}, a.error + " " + b.error};
    ListaPaquetes r = std::move(a);
    r.datos.insert(r.datos.end(), std::make_move_iterator(b.datos.begin()), std::make_move_iterator(b.datos.end()));
    // Si falla una, se enseña la otra y se avisa.
    std::string aviso;
    for (const std::string& s : {r.error, r.aviso, b.error, b.aviso}) {
        if (!s.empty())
            aviso += (aviso.empty() ? "" : " ") + s;
    }
    r.error.clear();
    r.aviso = aviso;
    std::stable_partition(r.datos.begin(), r.datos.end(), [](const PaqueteDto& p) { return p.esApp; });
    return r;
}

ListaPaquetes GestoresDao::instaladas()
{
    auto debian = std::async(std::launch::async, [this] { return m_debian.instaladas(); });
    ListaPaquetes flatpak = m_flatpak.instaladas();
    ListaPaquetes r = juntar(std::move(flatpak), debian.get());
    std::sort(r.datos.begin(), r.datos.end(),
              [](const PaqueteDto& a, const PaqueteDto& b) { return texto::plegar(a.nombre) < texto::plegar(b.nombre); });
    return r;
}

ListaPaquetes GestoresDao::actualizaciones(bool refrescar)
{
    auto debian = std::async(std::launch::async, [&] { return m_debian.actualizaciones(refrescar); });
    ListaPaquetes flatpak = m_flatpak.actualizaciones(refrescar);
    return juntar(std::move(flatpak), debian.get());
}

RespuestaDto<std::vector<std::string>> GestoresDao::arrastra(const std::string& id) { return de(origenDe(id)).arrastra(id); }

ResultadoDto GestoresDao::ejecutar(const OperacionDto& op, const AlAvanzar& alAvanzar, const std::atomic<bool>& cancelar)
{
    if (op.tipo == TipoOperacion::Instalar && origenDe(op.id) == Origen::Flathub && !disponible(Origen::Flathub)) {
        if (const ResultadoDto r = ponerFlatpak(alAvanzar, cancelar); !r.bien)
            return r;
    }
    return de(op.tipo == TipoOperacion::ActualizarTodo ? op.origen : origenDe(op.id)).ejecutar(op, alAvanzar, cancelar);
}

ResultadoDto GestoresDao::ponerFlatpak(const AlAvanzar& alAvanzar, const std::atomic<bool>& cancelar)
{
    alAvanzar(-1, "Instalando Flatpak");
    // Sin cifra: el avance que se enseña es el de la app.
    ResultadoDto r = m_debian.ejecutar({TipoOperacion::Instalar, idDebian("flatpak"), "Flatpak", {}, {}, Origen::Debian, {}},
                                       [&](double, const std::string&) { alAvanzar(-1, "Instalando Flatpak"); }, cancelar);
    if (!r.bien && !r.cancelado)
        r.mensaje = "falta Flatpak y no se pudo instalar. " + r.mensaje;
    else if (r.bien && !disponible(Origen::Flathub))
        r = {false, "Flatpak se instaló, pero no se encuentra su programa."};
    if (r.bien)
        alAvanzar(-1, "Preparando Flathub");
    return r;
}

void GestoresDao::abrir(const PaqueteDto& p) { de(origenDe(p.id)).abrir(p); }

void GestoresDao::cerrar()
{
    m_flatpak.cerrar();
    m_debian.cerrar();
}
