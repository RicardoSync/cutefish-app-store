#include "dao/catalogo_dao.h"

#include <cstdlib>

#include "base/json.h"
#include "dao/http_dao.h"
#include "util/permisos.h"
#include "util/texto.h"

using cutefish::base::json::Value;

namespace {

const std::string kApi = "https://flathub.org/api/v2/";

// Flathub manda unos números como número y otros como texto.
int64_t numero(const Value& v)
{
    return v.isString() ? std::atoll(v.toString().c_str()) : v.toInt();
}

} // namespace

FlathubCatalogoDao::FlathubCatalogoDao(std::string idioma)
    : m_idioma(std::move(idioma))
{
}

ListaApps FlathubCatalogoDao::leerLista(const std::string& json)
{
    const auto raiz = Value::parse(json);
    if (!raiz || !(*raiz)["hits"].isArray())
        return {{}, "Flathub respondió algo que no se entiende."};
    ListaApps lista;
    for (const Value& v : (*raiz)["hits"].toArray()) {
        AppDto a;
        a.id = v["app_id"].toString();
        if (!texto::idValido(a.id))
            continue;
        a.nombre = v["name"].toString(a.id);
        a.resumen = v["summary"].toString();
        a.desarrollador = v["developer_name"].toString();
        a.icono = v["icon"].toString();
        a.verificada = v["verification_verified"].toBool();
        a.instalacionesMes = numero(v["installs_last_month"]);
        lista.datos.push_back(std::move(a));
    }
    return lista;
}

RespuestaDto<FichaDto> FlathubCatalogoDao::leerFicha(const std::string& json, const std::string& resumen)
{
    const auto raiz = Value::parse(json);
    if (!raiz || !raiz->isObject() || !texto::idValido((*raiz)["id"].toString()))
        return {{}, "Flathub respondió algo que no se entiende."};
    const Value& v = *raiz;
    RespuestaDto<FichaDto> r;
    FichaDto& f = r.datos;
    f.app.id = v["id"].toString();
    f.app.nombre = v["name"].toString(f.app.id);
    f.app.resumen = v["summary"].toString();
    f.app.desarrollador = v["developer_name"].toString();
    f.app.icono = v["icon"].toString();
    f.app.verificada = v["metadata"]["flathub::verification::verified"].toBool();
    f.descripcion = texto::sinHtml(v["description"].toString());
    f.version = v["releases"][size_t(0)]["version"].toString();
    f.licencia = v["project_license"].toString();
    if (f.licencia.starts_with("LicenseRef-proprietary"))
        f.licencia = "Propietaria";
    f.web = v["urls"]["homepage"].toString();
    for (const Value& captura : v["screenshots"].toArray()) {
        // La más grande que no pase de 1300 px: de sobra para la ventana.
        std::string mejor;
        int64_t ancho = 0;
        for (const Value& t : captura["sizes"].toArray()) {
            const int64_t w = numero(t["width"]);
            if (mejor.empty() || (w <= 1300 && (w > ancho || ancho > 1300)) || (ancho > 1300 && w < ancho)) {
                mejor = t["src"].toString();
                ancho = w;
            }
        }
        if (!mejor.empty() && f.capturas.size() < 8)
            f.capturas.push_back(mejor);
    }
    if (const auto s = Value::parse(resumen)) {
        f.bytesDescarga = numero((*s)["download_size"]);
        f.bytesInstalada = numero((*s)["installed_size"]);
        const Value& meta = (*s)["metadata"];
        // Sin «permissions» no pide nada; sin «metadata» no se sabe.
        f.conPermisos = meta.isObject();
        f.permisos = permisos::leer(meta["permissions"]);
    }
    return r;
}

ListaApps FlathubCatalogoDao::lista(const std::string& ruta) const
{
    const auto r = http_dao::pedir(kApi + ruta + "&locale=" + m_idioma);
    return r.bien() ? leerLista(r.datos) : ListaApps {{}, r.error};
}

ListaApps FlathubCatalogoDao::populares() { return lista("collection/popular?page=1&per_page=25"); }
ListaApps FlathubCatalogoDao::tendencia() { return lista("collection/trending?page=1&per_page=12"); }

ListaApps FlathubCatalogoDao::categoria(const std::string& id)
{
    return lista("collection/category/" + id + "?page=1&per_page=60");
}

ListaApps FlathubCatalogoDao::buscar(const std::string& texto)
{
    Value cuerpo = Value::object();
    cuerpo.insert("query", texto);
    cuerpo.insert("filters", Value(Value::Array {}));
    const auto r = http_dao::pedir(kApi + "search?locale=" + m_idioma, cuerpo.serialize());
    return r.bien() ? leerLista(r.datos) : ListaApps {{}, r.error};
}

RespuestaDto<FichaDto> FlathubCatalogoDao::ficha(const std::string& id)
{
    if (!texto::idValido(id))
        return {{}, "Esa app no existe."};
    const auto r = http_dao::pedir(kApi + "appstream/" + id + "?locale=" + m_idioma);
    if (!r.bien())
        return {{}, r.error};
    // Los tamaños vienen aparte; si fallan, la ficha sale sin ellos.
    return leerFicha(r.datos, http_dao::pedir(kApi + "summary/" + id).datos);
}
