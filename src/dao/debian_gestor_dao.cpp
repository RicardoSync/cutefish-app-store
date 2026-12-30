#include "dao/debian_gestor_dao.h"

#include <algorithm>
#include <fstream>
#include <map>
#include <sstream>

#include "base/desktop_entry.h"
#include "base/process.h"
#include "dao/packagekit.h"
#include "util/orden.h"
#include "util/texto.h"

using namespace std::chrono_literals;
using cutefish::base::DesktopEntry;
namespace dbus = cutefish::base::dbus;
using Lista = std::vector<std::string>;

namespace {

std::string leerArchivo(const std::string& ruta)
{
    std::ifstream f(ruta);
    std::stringstream s;
    s << f.rdbuf();
    return s.str();
}

// Sin la época ni la revisión: «3.0.24» de «1:3.0.24-0+deb13u1».
std::string versionCorta(std::string v)
{
    if (const size_t p = v.find(':'); p != std::string::npos)
        v.erase(0, p + 1);
    if (const size_t p = v.rfind('-'); p != std::string::npos && p > 0)
        v.resize(p);
    if (const size_t p = v.find('+'); p != std::string::npos && p > 0)
        v.resize(p);
    return v;
}

packagekit::Metodo resolver(uint64_t filtro, const std::string& paquete)
{
    return [=](const dbus::Proxy& t, auto alResponder) {
        return t.callAsync("Resolve", std::move(alResponder), filtro, Lista {paquete});
    };
}

packagekit::Metodo conPaquetes(const char* metodo, uint64_t banderas, const Lista& ids)
{
    return [=](const dbus::Proxy& t, auto alResponder) {
        return t.callAsync(metodo, std::move(alResponder), banderas, ids);
    };
}

packagekit::Metodo quitar(uint64_t banderas, const std::string& id)
{
    // Con lo que dependa de él, que se enseña antes; sin limpiar lo demás.
    return [=](const dbus::Proxy& t, auto alResponder) {
        return t.callAsync("RemovePackages", std::move(alResponder), banderas, Lista {id}, true, false);
    };
}

ResultadoDto resultado(const packagekit::Resultado& r)
{
    if (r.bien)
        return {};
    return {false, r.error, r.cancelado};
}

// Lo que se quitaría, sin contar `menos`.
Lista quitados(const packagekit::Resultado& r, const std::string& menos)
{
    Lista l;
    for (const auto& p : r.paquetes) {
        if ((p.info == packagekit::Quitando || p.info == packagekit::Obsoleto) && p.nombre() != menos)
            l.push_back(p.nombre());
    }
    std::sort(l.begin(), l.end());
    l.erase(std::unique(l.begin(), l.end()), l.end());
    return l;
}

std::string juntar(const Lista& l)
{
    std::string s;
    for (size_t i = 0; i < l.size() && i < 6; ++i)
        s += (s.empty() ? "" : ", ") + l[i];
    return l.size() > 6 ? s + " y " + std::to_string(l.size() - 6) + " más" : s;
}

// El id completo del paquete para PackageKit.
packagekit::Resultado buscarId(const std::string& paquete, uint64_t filtro, std::string& id)
{
    auto r = packagekit::pedir(resolver(filtro, paquete), {.limite = 90s});
    for (const auto& p : r.paquetes) {
        if (p.nombre() == paquete)
            id = p.id;
    }
    if (r.bien && id.empty()) {
        r.bien = false;
        r.error = packagekit::motivo(8, {});
    }
    return r;
}

} // namespace

DebianGestorDao::DebianGestorDao(DebianCatalogoDao& catalogo)
    : m_catalogo(catalogo)
{
}

bool DebianGestorDao::protegido(const std::string& p)
{
    static const Lista nombres {"apt", "bash", "dbus", "dpkg", "flatpak", "init", "login", "network-manager", "packagekit",
                                "polkitd", "sudo", "systemd", "xwayland"};
    static const Lista principios {"cutefish-", "linux-image-", "grub-", "systemd-"};
    // Es una app, aunque se llame como lo del escritorio. Va escrita aquí: el
    // catálogo no decide qué se protege.
    if (p == "cutefish-control-center")
        return false;
    return p == "cutefish" || std::find(nombres.begin(), nombres.end(), p) != nombres.end()
        || std::any_of(principios.begin(), principios.end(), [&](const std::string& x) { return p.starts_with(x); });
}

std::vector<PaqueteDto> DebianGestorDao::leerInstaladas(const std::string& dpkg, const std::string& duenios,
                                                        const std::function<std::string(const std::string&)>& leer)
{
    std::map<std::string, Lista> archivos;
    for (const std::string& l : texto::partir(duenios, '\n')) {
        // «paquete:amd64, otro: /usr/share/applications/x.desktop»
        const size_t p = l.find(": /");
        if (p == std::string::npos || !l.ends_with(".desktop") || l.starts_with("diversion "))
            continue;
        for (std::string nombre : texto::partir(l.substr(0, p), ',')) {
            nombre = texto::recortar(nombre);
            nombre = nombre.substr(0, nombre.find(':'));
            archivos[nombre].push_back(l.substr(p + 2));
        }
    }
    std::vector<PaqueteDto> lista;
    for (const std::string& l : texto::partir(dpkg, '\n')) {
        // paquete, versión, kB, esencial, prioridad, estado
        const auto c = texto::partir(l, '\t');
        if (c.size() < 6 || c[5] != "installed" || c[3] == "yes" || c[4] == "required" || c[4] == "important"
            || !texto::paqueteValido(c[0]) || (protegido(c[0]) && !esPropia(idDebian(c[0]))))
            continue;
        const auto suyos = archivos.find(c[0]);
        if (suyos == archivos.end())
            continue;
        PaqueteDto p;
        std::string mejor;
        for (const std::string& ruta : suyos->second) {
            const std::string id = ruta.substr(ruta.rfind('/') + 1);
            const auto e = DesktopEntry::parse(id, ruta, leer(ruta));
            const std::string clave = DebianCatalogoDao::clave(id);
            // También los ocultos: Chrome trae uno con el mismo id que en Flathub.
            p.claves.push_back(clave);
            if (!e || !e->shouldShow())
                continue;
            // La que se llama como el paquete, o la del nombre más corto.
            const auto orden = [&](const std::string& k) { return std::pair(k != c[0], k.size()); };
            if (!mejor.empty() && orden(mejor) <= orden(clave))
                continue;
            mejor = clave;
            p.nombre = e->name;
            p.resumen = e->comment;
            p.iconoTema = e->icon;
            p.escritorio = ruta;
        }
        if (mejor.empty())
            continue;
        p.id = idDebian(c[0]);
        p.version = versionCorta(c[1]);
        p.tamano = texto::tamano(std::atoll(c[2].c_str()) * 1024);
        lista.push_back(std::move(p));
    }
    return lista;
}

ListaPaquetes DebianGestorDao::instaladas()
{
    const auto dpkg = orden::ejecutar({"dpkg-query", "-W", "-f",
                                       "${Package}\\t${Version}\\t${Installed-Size}\\t${Essential}\\t${Priority}\\t${db:Status-Status}\\n"}, 30s);
    if (dpkg.codigo != 0)
        return {{}, "No se pudieron leer los paquetes: " + texto::ultimaLinea(dpkg.error)};
    const auto duenios = orden::ejecutar({"dpkg-query", "-S", "/usr/share/applications/*.desktop"}, 30s);
    ListaPaquetes r {leerInstaladas(dpkg.texto, duenios.texto, leerArchivo), {}};
    for (PaqueteDto& p : r.datos) {
        if (const std::string id = m_catalogo.appstreamDe(paqueteDe(p.id)); !id.empty())
            p.claves.push_back(DebianCatalogoDao::clave(id));
    }
    return r;
}

ListaPaquetes DebianGestorDao::actualizaciones(bool refrescar)
{
    std::string aviso;
    if (refrescar) {
        const auto r = packagekit::pedir([](const dbus::Proxy& t, auto f) { return t.callAsync("RefreshCache", std::move(f), false); },
                                         {.soltar = &m_cerrando, .limite = 180s});
        // Con las listas de antes todavía se puede mirar.
        if (!r.bien)
            aviso = "No se pudieron refrescar las listas de Debian: " + r.error;
    }
    const auto r = packagekit::pedir(
        [](const dbus::Proxy& t, auto f) { return t.callAsync("GetUpdates", std::move(f), uint64_t(packagekit::Ninguno)); },
        {.soltar = &m_cerrando, .limite = 90s});
    if (!r.bien)
        return {{}, "No se pudieron buscar actualizaciones de Debian: " + r.error};
    const ListaPaquetes hay = instaladas();
    ListaPaquetes lista;
    lista.aviso = aviso;
    for (const auto& n : r.paquetes) {
        if (n.info == packagekit::Bloqueado || n.info == packagekit::Quitando || !texto::paqueteValido(n.nombre()))
            continue;
        PaqueteDto p;
        p.id = idDebian(n.nombre());
        p.esApp = false;
        p.nombre = n.nombre();
        p.resumen = n.resumen;
        const auto app = std::find_if(hay.datos.begin(), hay.datos.end(), [&](const PaqueteDto& x) { return x.id == p.id; });
        if (app != hay.datos.end())
            p = *app;
        p.ref = n.id;
        p.version = versionCorta(n.version());
        p.tamano.clear();
        lista.datos.push_back(std::move(p));
    }
    std::stable_partition(lista.datos.begin(), lista.datos.end(), [](const PaqueteDto& p) { return p.esApp; });
    return lista;
}

RespuestaDto<Lista> DebianGestorDao::arrastra(const std::string& id)
{
    const std::string paquete = paqueteDe(id);
    if (!texto::paqueteValido(paquete) || protegido(paquete))
        return {{}, "Es parte del sistema y no se puede quitar desde aquí."};
    std::string completo;
    if (const auto r = buscarId(paquete, packagekit::Instalados, completo); !r.bien)
        return {{}, r.error};
    const auto r = packagekit::pedir(quitar(packagekit::Simular, completo), {.soltar = &m_cerrando, .limite = 90s});
    if (!r.bien)
        return {{}, r.error};
    const Lista l = quitados(r, paquete);
    Lista delSistema;
    std::copy_if(l.begin(), l.end(), std::back_inserter(delSistema), protegido);
    if (!delSistema.empty())
        return {{}, "El escritorio la necesita: también se quitaría " + juntar(delSistema) + "."};
    return {l, {}};
}

ResultadoDto DebianGestorDao::instalar(const std::string& paquete, const AlAvanzar& alAvanzar, const std::atomic<bool>& cancelar)
{
    alAvanzar(-1, "Calculando dependencias");
    std::string id;
    if (const auto r = buscarId(paquete, packagekit::NoInstalados | packagekit::MasNuevo | packagekit::Arquitectura, id); !r.bien)
        return resultado(r);
    const auto prueba = packagekit::pedir(conPaquetes("InstallPackages", packagekit::Simular, {id}),
                                          {.cancelar = &cancelar, .soltar = &m_cerrando, .limite = 90s});
    if (!prueba.bien)
        return resultado(prueba);
    // Instalar una app nunca debe llevarse otra cosa.
    if (const Lista l = quitados(prueba, paquete); !l.empty())
        return {false, "para instalarla habría que quitar " + juntar(l) + ". No se cambió nada."};
    return resultado(packagekit::pedir(conPaquetes("InstallPackages", packagekit::SoloFirmados, {id}),
                                       {.alAvanzar = alAvanzar, .cancelar = &cancelar, .soltar = &m_cerrando}));
}

ResultadoDto DebianGestorDao::instalarArchivo(const std::string& deb, const std::string& paquete, const AlAvanzar& alAvanzar,
                                              const std::atomic<bool>& cancelar)
{
    alAvanzar(-1, "Calculando dependencias");
    const auto prueba = packagekit::pedir(conPaquetes("InstallFiles", packagekit::Simular, {deb}),
                                          {.cancelar = &cancelar, .soltar = &m_cerrando, .limite = 90s});
    if (!prueba.bien)
        return resultado(prueba);
    if (const Lista l = quitados(prueba, paquete); !l.empty())
        return {false, "para instalarla habría que quitar " + juntar(l) + ". No se cambió nada."};
    // Un .deb suelto no va firmado: quien lo bajó ya comprobó su suma.
    return resultado(packagekit::pedir(conPaquetes("InstallFiles", packagekit::Cualquiera, {deb}),
                                       {.alAvanzar = alAvanzar, .cancelar = &cancelar, .soltar = &m_cerrando}));
}

ResultadoDto DebianGestorDao::eliminar(const OperacionDto& op, const AlAvanzar& alAvanzar, const std::atomic<bool>& cancelar)
{
    alAvanzar(-1, "Comprobando");
    const std::string paquete = paqueteDe(op.id);
    // Otra vez: algo pudo cambiar desde que se preguntó.
    const auto l = arrastra(op.id);
    if (!l.bien())
        return {false, l.error};
    for (const std::string& p : l.datos) {
        if (std::find(op.tambien.begin(), op.tambien.end(), p) == op.tambien.end())
            return {false, "ahora también se quitaría " + p + ". Vuelve a intentarlo."};
    }
    std::string id;
    if (const auto r = buscarId(paquete, packagekit::Instalados, id); !r.bien)
        return resultado(r);
    return resultado(packagekit::pedir(quitar(packagekit::SoloFirmados, id),
                                       {.alAvanzar = alAvanzar, .cancelar = &cancelar, .soltar = &m_cerrando}));
}

ResultadoDto DebianGestorDao::actualizar(const std::string& paquete, const AlAvanzar& alAvanzar, const std::atomic<bool>& cancelar)
{
    alAvanzar(-1, "Calculando dependencias");
    // Con las versiones de ahora mismo, no con las de la lista en pantalla.
    const auto hay = packagekit::pedir(
        [](const dbus::Proxy& t, auto f) { return t.callAsync("GetUpdates", std::move(f), uint64_t(packagekit::Ninguno)); },
        {.cancelar = &cancelar, .soltar = &m_cerrando, .limite = 90s});
    if (!hay.bien)
        return resultado(hay);
    Lista ids;
    for (const auto& p : hay.paquetes) {
        if (p.info != packagekit::Bloqueado && p.info != packagekit::Quitando && (paquete.empty() || p.nombre() == paquete))
            ids.push_back(p.id);
    }
    if (ids.empty())
        return {};
    const auto prueba = packagekit::pedir(conPaquetes("UpdatePackages", packagekit::Simular, ids),
                                          {.cancelar = &cancelar, .soltar = &m_cerrando, .limite = 90s});
    if (!prueba.bien)
        return resultado(prueba);
    if (const Lista l = quitados(prueba, {}); std::any_of(l.begin(), l.end(), protegido))
        return {false, "quitaría partes del escritorio: " + juntar(l) + ". No se cambió nada."};
    return resultado(packagekit::pedir(conPaquetes("UpdatePackages", packagekit::SoloFirmados, ids),
                                       {.alAvanzar = alAvanzar, .cancelar = &cancelar, .soltar = &m_cerrando}));
}

ResultadoDto DebianGestorDao::ejecutar(const OperacionDto& op, const AlAvanzar& alAvanzar, const std::atomic<bool>& cancelar)
{
    if (cancelar)
        return {false, {}, true};
    if (op.tipo == TipoOperacion::ActualizarTodo)
        return actualizar({}, alAvanzar, cancelar);
    const std::string paquete = origenDe(op.id) == Origen::Debian ? paqueteDe(op.id) : std::string();
    if (!texto::paqueteValido(paquete))
        return {false, "Esa app no es válida."};
    switch (op.tipo) {
    case TipoOperacion::Instalar:
        if (!op.archivo.empty())
            return instalarArchivo(op.archivo, paquete, alAvanzar, cancelar);
        return instalar(paquete, alAvanzar, cancelar);
    case TipoOperacion::Actualizar: return actualizar(paquete, alAvanzar, cancelar);
    default: return eliminar(op, alAvanzar, cancelar);
    }
}

void DebianGestorDao::abrir(const PaqueteDto& p)
{
    const auto e = DesktopEntry::parse(p.escritorio.substr(p.escritorio.rfind('/') + 1), p.escritorio, leerArchivo(p.escritorio));
    if (!e)
        return;
    if (e->terminal || e->exec.empty()) {
        // gio sabe abrir una terminal para ella.
        cutefish::base::Process::startDetached("gio", {"launch", p.escritorio});
        return;
    }
    const auto orden = e->command();
    if (!orden.empty())
        cutefish::base::Process::startDetached(orden.front(), {orden.begin() + 1, orden.end()}, e->workingDirectory);
}
