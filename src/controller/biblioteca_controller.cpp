#include "controller/biblioteca_controller.h"

#include <algorithm>

#include "base/event_loop.h"
#include "util/texto.h"

using namespace cutefish;

namespace {

const PaqueteDto* encontrar(const std::vector<PaqueteDto>& lista, const std::string& id)
{
    const auto p = std::find_if(lista.begin(), lista.end(), [&](const PaqueteDto& x) { return x.id == id; });
    return p == lista.end() ? nullptr : &*p;
}

} // namespace

BibliotecaController::BibliotecaController(GestorDao& dao)
    : m_dao(dao)
{
}

BibliotecaController::~BibliotecaController()
{
    if (m_actual)
        *m_actual->cancelar = true;
    m_dao.cerrar();
}

void BibliotecaController::avisar()
{
    if (alCambiarEstado)
        alCambiarEstado();
}

void BibliotecaController::cargar()
{
    m_leyendo = m_consultas.run([this] { return m_dao.instaladas(); }, [this](ListaPaquetes r) {
        if (r.bien())
            m_instaladas = std::move(r.datos);
        if (alCargarInstaladas)
            alCargarInstaladas(r.error, r.aviso);
        avisar();
    });
}

void BibliotecaController::buscarActualizaciones(bool refrescar)
{
    m_buscando = m_consultas.run([this, refrescar] { return m_dao.actualizaciones(refrescar); }, [this](ListaPaquetes r) {
        if (r.bien())
            m_actualizaciones = std::move(r.datos);
        if (alCargarActualizaciones)
            alCargarActualizaciones(r.error, r.aviso);
        avisar();
    });
}

const PaqueteDto* BibliotecaController::instalada(const std::string& id) const
{
    return encontrar(m_instaladas, id);
}

EstadoAppDto BibliotecaController::estado(const std::string& id) const
{
    using Fase = EstadoAppDto::Fase;
    const bool pendiente = encontrar(m_actualizaciones, id) != nullptr;
    const auto incluye = [&](const OperacionDto& op) {
        return op.tipo == TipoOperacion::ActualizarTodo ? pendiente && op.origen == origenDe(id) : op.id == id;
    };
    if (m_actual) {
        const OperacionDto& op = m_actual->operacion;
        if (incluye(op))
            return {*m_actual->cancelar ? Fase::Cancelando : Fase::Trabajando, m_actual->avance, m_actual->detalle};
    }
    for (const OperacionDto& op : m_cola) {
        if (incluye(op))
            return {Fase::EnCola, -1, {}};
    }
    // Los paquetes del sistema y los componentes se actualizan sin estar entre las apps.
    if (pendiente)
        return {Fase::Actualizable, -1, {}};
    return {instalada(id) ? Fase::Instalada : Fase::NoInstalada, -1, {}};
}

std::string BibliotecaController::equivalente(const std::string& id) const
{
    if (origenDe(id) == Origen::Debian || estado(id).fase != EstadoAppDto::Fase::NoInstalada)
        return id;
    const std::string clave = texto::minusculas(id);
    for (const PaqueteDto& p : m_instaladas) {
        if (std::find(p.claves.begin(), p.claves.end(), clave) != p.claves.end())
            return p.id;
    }
    return id;
}

std::optional<ActividadDto> BibliotecaController::actividad() const
{
    if (!m_actual)
        return {};
    const OperacionDto& op = m_actual->operacion;
    ActividadDto a;
    a.id = op.id;
    a.nombre = op.nombre;
    a.titulo = std::string(op.tipo == TipoOperacion::Instalar      ? "Instalando "
                               : op.tipo == TipoOperacion::Eliminar ? "Eliminando "
                               : op.tipo == TipoOperacion::Limpiar  ? "Quitando "
                                                                    : "Actualizando ")
        + op.nombre;
    a.avance = m_actual->avance;
    a.cancelando = *m_actual->cancelar;
    const auto poner = [&](const std::string& s) { a.detalle += (a.detalle.empty() ? "" : "  ·  ") + s; };
    if (a.cancelando)
        poner("Cancelando…");
    else if (a.avance >= 0)
        poner(std::to_string(int(a.avance * 100)) + " %");
    if (!a.cancelando && !m_actual->detalle.empty())
        poner(m_actual->detalle);
    if (a.detalle.empty())
        poner("Preparando…");
    if (!m_cola.empty())
        poner(std::to_string(m_cola.size()) + " en cola");
    return a;
}

void BibliotecaController::abrir(const std::string& id)
{
    if (const PaqueteDto* p = instalada(id))
        m_dao.abrir(*p);
}

void BibliotecaController::consultarArrastre(const std::string& id,
                                             std::function<void(const RespuestaDto<std::vector<std::string>>&)> alSaber)
{
    m_arrastre = m_consultas.run([this, id] { return m_dao.arrastra(id); },
                                 [alSaber = std::move(alSaber)](RespuestaDto<std::vector<std::string>> r) { alSaber(r); });
}

void BibliotecaController::instalar(const std::string& id, const std::string& nombre)
{
    if (estado(id).fase == EstadoAppDto::Fase::NoInstalada)
        pedir({TipoOperacion::Instalar, id, nombre, {}, {}, origenDe(id), {}});
}

void BibliotecaController::instalarArchivo(const ArchivoDto& a)
{
    using Fase = EstadoAppDto::Fase;
    const Fase fase = estado(a.id).fase;
    if (fase == Fase::NoInstalada || fase == Fase::Instalada || fase == Fase::Actualizable)
        pedir({TipoOperacion::Instalar, a.id, a.nombre, {}, {}, origenDe(a.id), {}, a.ruta});
}

void BibliotecaController::consultarSinUso(std::function<void(const ListaPaquetes&)> alSaber)
{
    m_sinUso = m_consultas.run([this] { return m_dao.sinUso(); }, [alSaber = std::move(alSaber)](ListaPaquetes r) { alSaber(r); });
}

void BibliotecaController::limpiar(const std::vector<std::string>& instalaciones)
{
    const auto igual = [](const OperacionDto& op) { return op.tipo == TipoOperacion::Limpiar; };
    if (!(m_actual && igual(m_actual->operacion)) && std::none_of(m_cola.begin(), m_cola.end(), igual))
        pedir({TipoOperacion::Limpiar, {}, "los componentes sin uso", {}, {}, Origen::Flathub, instalaciones});
}

void BibliotecaController::actualizar(const std::string& id)
{
    const PaqueteDto* p = encontrar(m_actualizaciones, id);
    if (p && estado(id).fase == EstadoAppDto::Fase::Actualizable)
        pedir({TipoOperacion::Actualizar, id, p->nombre, p->ref, p->instalacion, origenDe(id), {}});
}

void BibliotecaController::actualizarTodo()
{
    for (const Origen origen : {Origen::Flathub, Origen::Debian}) {
        const auto igual = [&](const OperacionDto& op) {
            return op.tipo == TipoOperacion::ActualizarTodo && op.origen == origen;
        };
        const bool hay = std::any_of(m_actualizaciones.begin(), m_actualizaciones.end(),
                                     [&](const PaqueteDto& p) { return origenDe(p.id) == origen; });
        if (!hay || (m_actual && igual(m_actual->operacion)) || std::any_of(m_cola.begin(), m_cola.end(), igual))
            continue;
        pedir({TipoOperacion::ActualizarTodo, {}, origen == Origen::Debian ? "los paquetes de Debian" : "las apps de Flathub",
               {}, {}, origen, {}});
    }
}

void BibliotecaController::eliminar(const std::string& id, const std::vector<std::string>& tambien)
{
    using Fase = EstadoAppDto::Fase;
    const PaqueteDto* p = instalada(id);
    const Fase fase = estado(id).fase;
    if (p && (fase == Fase::Instalada || fase == Fase::Actualizable))
        pedir({TipoOperacion::Eliminar, id, p->nombre, p->ref, p->instalacion, origenDe(id), tambien});
}

void BibliotecaController::cancelar(const std::string& id)
{
    if (!id.empty())
        std::erase_if(m_cola, [&](const OperacionDto& op) { return op.id == id; });
    // Sin id, o con el de una app que va en «Actualizar todo», para el conjunto.
    if (m_actual
        && (m_actual->operacion.id == id
            || (m_actual->operacion.tipo == TipoOperacion::ActualizarTodo && (id.empty() || m_actual->operacion.origen == origenDe(id)))))
        *m_actual->cancelar = true;
    avisar();
}

void BibliotecaController::pedir(OperacionDto operacion)
{
    m_cola.push_back(std::move(operacion));
    if (!m_actual)
        siguiente();
    avisar();
}

void BibliotecaController::siguiente()
{
    if (m_cola.empty())
        return;
    m_actual.emplace();
    m_actual->operacion = std::move(m_cola.front());
    m_cola.pop_front();

    const base::LoopHandle interfaz = base::EventLoop::current()->handle();
    const std::weak_ptr<char> vivo = m_vivo;
    const auto cancelar = m_actual->cancelar;
    m_trabajando = m_trabajos.run(
        [this, op = m_actual->operacion, cancelar, interfaz, vivo] {
            return m_dao.ejecutar(op, [&](double a, const std::string& detalle) {
                interfaz.post([this, a, detalle, cancelar, vivo] {
                    // Solo si sigue siendo el mismo trabajo.
                    if (vivo.expired() || !m_actual || m_actual->cancelar != cancelar)
                        return;
                    m_actual->avance = a;
                    m_actual->detalle = detalle;
                    avisar();
                });
            }, *cancelar);
        },
        [this](ResultadoDto r) {
            const OperacionDto op = std::move(m_actual->operacion);
            m_actual.reset();
            if (r.bien) {
                // Se anota ya; cargar() lo confirma enseguida con flatpak.
                const auto quitar = [&](std::vector<PaqueteDto>& lista) {
                    std::erase_if(lista, [&](const PaqueteDto& p) { return p.id == op.id; });
                };
                if (op.tipo == TipoOperacion::ActualizarTodo)
                    std::erase_if(m_actualizaciones, [&](const PaqueteDto& p) { return origenDe(p.id) == op.origen; });
                else
                    quitar(m_actualizaciones);
                if (op.tipo == TipoOperacion::Eliminar)
                    quitar(m_instaladas);
                if (op.tipo == TipoOperacion::Instalar && !instalada(op.id))
                    m_instaladas.push_back({op.id, op.id, op.nombre, {}, {}, {}, {}, true, {}, {}, {}});
                if (alCargarActualizaciones && op.tipo != TipoOperacion::Instalar)
                    alCargarActualizaciones({}, {});
            }
            siguiente();
            cargar();
            if (alTerminar)
                alTerminar(op, r);
            avisar();
        });
}
