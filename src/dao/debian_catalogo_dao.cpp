#include "dao/debian_catalogo_dao.h"

#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <future>
#include <map>
#include <sstream>
#include <unistd.h>
#include <unordered_map>

#include "dao/http_dao.h"
#include "util/orden.h"
#include "util/texto.h"
#include "util/yaml.h"

namespace fs = std::filesystem;
using namespace std::chrono_literals;

namespace {

constexpr auto kCaduca = std::chrono::hours(24 * 7);

#if defined(__x86_64__)
constexpr const char* kArquitectura = "amd64";
#elif defined(__aarch64__)
constexpr const char* kArquitectura = "arm64";
#else
constexpr const char* kArquitectura = "i386";
#endif

bool esDelIdioma(std::string_view clave, const std::string& idioma)
{
    return clave.starts_with(idioma)
        && (clave.size() == idioma.size() || clave[idioma.size()] == '-' || clave[idioma.size()] == '_');
}

// En el idioma pedido, en una variante suya, o en el original.
const yaml::Nodo& traducido(const yaml::Nodo& n, const std::string& idioma)
{
    if (const yaml::Nodo& x = n[idioma]; !x.clave.empty())
        return x;
    for (const yaml::Nodo& x : n.hijos) {
        if (esDelIdioma(x.clave, idioma))
            return x;
    }
    return n["C"];
}

std::string leerArchivo(const std::string& ruta)
{
    std::ifstream f(ruta, std::ios::binary);
    std::stringstream s;
    s << f.rdbuf();
    return s.str();
}

// «Campo: valor» y sus líneas de continuación, como los escribe apt.
std::map<std::string, std::string> campos(const std::string& salida)
{
    std::map<std::string, std::string> r;
    std::string* actual = nullptr;
    for (const std::string& l : texto::partir(salida, '\n')) {
        if (l.empty()) {
            if (!r.empty())
                break;
        } else if (l[0] == ' ' || l[0] == '\t') {
            if (actual)
                *actual += "\n" + l;
        } else if (const size_t p = l.find(':'); p != std::string::npos) {
            actual = &r[l.substr(0, p)];
            *actual = texto::recortar(l.substr(p + 1));
        }
    }
    return r;
}

// La descripción larga de un paquete: un punto solo separa párrafos.
std::string descripcionDePaquete(const std::string& campo)
{
    std::string s;
    bool primera = true;
    for (const std::string& l : texto::partir(campo, '\n')) {
        if (std::exchange(primera, false))
            continue; // el resumen
        const std::string t = texto::recortar(l);
        if (t == ".")
            s += "\n\n";
        else if (l.starts_with("  "))
            s += (s.empty() || s.back() == '\n' ? "" : "\n") + (t.starts_with("* ") || t.starts_with("- ") ? "•  " + t.substr(2) : t);
        else
            s += (s.empty() || s.back() == '\n' ? "" : " ") + t;
    }
    return texto::recortar(s);
}

const std::vector<std::string>& categoriasDe(const std::string& id)
{
    static const std::map<std::string, std::vector<std::string>> mapa {
        {"game", {"Game"}},
        {"audiovideo", {"AudioVideo", "Audio", "Video"}},
        {"graphics", {"Graphics"}},
        {"network", {"Network"}},
        {"office", {"Office"}},
        {"development", {"Development"}},
        {"education", {"Education"}},
        {"science", {"Science"}},
        {"healthfitness", {"MedicalSoftware", "Sports"}},
        {"utility", {"Utility"}},
        {"system", {"System", "Settings"}},
    };
    static const std::vector<std::string> nada;
    const auto i = mapa.find(id);
    return i == mapa.end() ? nada : i->second;
}

} // namespace

DebianCatalogoDao::DebianCatalogoDao(std::string idioma, std::string carpeta, std::string listas)
    : m_idioma(std::move(idioma))
    , m_carpeta(std::move(carpeta))
    , m_listas(std::move(listas))
{
}

std::string DebianCatalogoDao::clave(std::string id)
{
    if (id.ends_with(".desktop"))
        id.resize(id.size() - 8);
    return texto::minusculas(std::move(id));
}

DebianCatalogoDao::Indice DebianCatalogoDao::leer(std::string_view todo, const std::string& idioma,
                                                  const std::string& iconos)
{
    // Solo los campos que se usan y solo en el idioma pedido: es un archivo de 23 MB.
    const auto omitir = [&](std::string_view padre, std::string_view clave) {
        if (padre == "Name" || padre == "Summary" || padre == "Description" || padre == "Keywords" || padre == "name")
            return clave != "C" && !esDelIdioma(clave, idioma);
        return clave == "Releases" || clave == "ContentRating" || clave == "Languages" || clave == "Provides"
            || clave == "caption" || clave == "Branding";
    };
    std::string medios = "https://appstream.debian.org/media/trixie";
    Indice lista;
    std::unordered_map<std::string, size_t> porPaquete;
    const auto enMedios = [&](const std::string& url) {
        return url.empty() || url.starts_with("https://") ? url : url.starts_with("http") ? std::string() : medios + "/" + url;
    };
    while (!todo.empty()) {
        const size_t fin = todo.find("\n---");
        const std::string_view doc = todo.substr(0, fin);
        todo.remove_prefix(fin == std::string_view::npos ? todo.size() : std::min(todo.size(), todo.find('\n', fin + 1)));
        if (doc.find("MediaBaseUrl:") != std::string_view::npos && doc.find("\nPackage:") == std::string_view::npos) {
            const std::string base = yaml::leer(doc)["MediaBaseUrl"].texto;
            if (base.starts_with("https://"))
                medios = base;
            continue;
        }
        if (doc.find("Type: desktop-application") == std::string_view::npos)
            continue;
        const yaml::Nodo n = yaml::leer(doc, omitir);
        Componente c;
        c.paquete = n["Package"].texto;
        c.appstream = n["ID"].texto;
        if (n["Type"].texto != "desktop-application" || !texto::paqueteValido(c.paquete))
            continue;
        c.app.id = idDebian(c.paquete);
        c.app.nombre = traducido(n["Name"], idioma).texto;
        c.app.resumen = traducido(n["Summary"], idioma).texto;
        if (c.app.nombre.empty())
            c.app.nombre = c.paquete;
        c.app.desarrollador = traducido(n["Developer"]["name"], idioma).texto;
        if (c.app.desarrollador.empty())
            c.app.desarrollador = traducido(n["DeveloperName"], idioma).texto;
        c.app.iconoTema = n["Icon"]["stock"].texto;
        int64_t ancho = 0;
        for (const yaml::Nodo& i : n["Icon"]["remote"].hijos) {
            if (const int64_t w = std::atoll(i["width"].texto.c_str()); w >= ancho) {
                ancho = w;
                c.app.icono = enMedios(i["url"].texto);
            }
        }
        // Las direcciones de los iconos caducan; los que vienen en el paquete de iconos, no.
        for (const yaml::Nodo& i : n["Icon"]["cached"].hijos) {
            const std::string& nombre = i["name"].texto;
            std::error_code e;
            if (iconos.empty() || i["width"].texto != "128" || nombre.find('/') != std::string::npos)
                continue;
            if (const std::string ruta = iconos + "/" + nombre; fs::is_regular_file(ruta, e))
                c.app.icono = ruta;
        }
        for (const yaml::Nodo& i : n["Categories"].hijos)
            c.categorias.push_back(i.texto);
        c.descripcion = traducido(n["Description"], idioma).texto;
        c.licencia = n["ProjectLicense"].texto;
        c.web = n["Url"]["homepage"].texto;
        for (const yaml::Nodo& captura : n["Screenshots"].hijos) {
            std::string mejor;
            int64_t w = 0;
            for (const yaml::Nodo& t : captura["thumbnails"].hijos) {
                if (const int64_t x = std::atoll(t["width"].texto.c_str()); x > w && x <= 1300) {
                    w = x;
                    mejor = enMedios(t["url"].texto);
                }
            }
            if (mejor.empty())
                mejor = enMedios(captura["source-image"]["url"].texto);
            if (!mejor.empty() && c.capturas.size() < 8)
                c.capturas.push_back(mejor);
        }
        c.nombre = texto::plegar(c.app.nombre);
        c.resumen = texto::plegar(c.app.resumen);
        for (const yaml::Nodo& i : n["Keywords"].hijos) {
            for (const yaml::Nodo& p : i.hijos)
                c.palabras += texto::plegar(p.texto) + "\n";
        }
        // Se instala por paquete: si trae varias apps, queda la que se llama como él.
        const auto [i, nueva] = porPaquete.emplace(c.paquete, lista.size());
        if (nueva) {
            lista.push_back(std::move(c));
        } else {
            const auto parecida = [&](const Componente& x) { return clave(x.appstream).find(x.paquete) != std::string::npos; };
            if (parecida(c) && !parecida(lista[i->second]))
                lista[i->second] = std::move(c);
        }
    }
    return lista;
}

std::vector<AppDto> DebianCatalogoDao::buscarEn(const Indice& indice, const std::string& escrito)
{
    std::vector<std::string> partes;
    const std::string todo = texto::plegar(texto::recortar(escrito));
    for (const std::string& p : texto::partir(todo, ' ')) {
        if (!p.empty())
            partes.push_back(p);
    }
    if (partes.empty())
        return {};
    std::vector<std::pair<int, const Componente*>> hay;
    for (const Componente& c : indice) {
        int puntos = c.nombre == todo || c.paquete == todo ? 200 : c.nombre.starts_with(todo) ? 100 : 0;
        bool todas = true;
        for (const std::string& p : partes) {
            const int n = c.nombre.starts_with(p) ? 60 : c.nombre.find(p) != std::string::npos ? 40
                : c.paquete.find(p) != std::string::npos                                      ? 35
                : c.palabras.find(p) != std::string::npos                                     ? 20
                : c.resumen.find(p) != std::string::npos                                      ? 10
                                                                                              : 0;
            todas = todas && n > 0;
            puntos += n;
        }
        if (todas)
            hay.emplace_back(puntos, &c);
    }
    std::stable_sort(hay.begin(), hay.end(), [](const auto& a, const auto& b) { return a.first > b.first; });
    std::vector<AppDto> r;
    for (const auto& [puntos, c] : hay)
        r.push_back(c->app);
    return r;
}

std::vector<std::string> DebianCatalogoDao::fuentes() const
{
    // Los repositorios de Debian que este equipo ya tiene, por sus listas de apt:
    // «deb.debian.org_debian_dists_trixie_main_binary-amd64_Packages».
    std::vector<std::string> r;
    std::error_code e;
    const std::string fin = std::string("_binary-") + kArquitectura + "_Packages";
    for (const auto& archivo : fs::directory_iterator(m_listas, e)) {
        const std::string n = archivo.path().filename();
        const size_t p = n.find("_dists_");
        if (p == std::string::npos || !n.ends_with(fin))
            continue;
        const auto partes = texto::partir(n.substr(p + 7, n.size() - fin.size() - p - 7), '_');
        // Las de seguridad y las de «-updates» no traen catálogo propio.
        if (partes.size() != 2 || !texto::paqueteValido(partes[0]) || partes[0].find('-') != std::string::npos
            || !texto::paqueteValido(partes[1]))
            continue;
        const std::string firma = leerArchivo(m_listas + "/" + n.substr(0, p + 7) + partes[0] + "_InRelease");
        if (firma.find("\nOrigin: Debian\n") != std::string::npos)
            r.push_back(partes[0] + "/" + partes[1]);
    }
    std::sort(r.begin(), r.end(), [](const std::string& a, const std::string& b) {
        // main primero: si algo está en dos, vale el suyo.
        return std::pair(!a.ends_with("/main"), a) < std::pair(!b.ends_with("/main"), b);
    });
    r.erase(std::unique(r.begin(), r.end()), r.end());
    return r;
}

std::string DebianCatalogoDao::archivo(const std::string& fuente) const
{
    std::string nombre = fuente;
    std::replace(nombre.begin(), nombre.end(), '/', '-');
    return m_carpeta + "/" + nombre + ".yml.gz";
}

std::string DebianCatalogoDao::carpetaIconos(const std::string& fuente) const
{
    const std::string a = archivo(fuente);
    return a.substr(0, a.size() - 7) + "-iconos";
}

bool DebianCatalogoDao::traer(const std::string& fuente, bool& cambio) const
{
    const std::string ruta = archivo(fuente);
    const std::string iconos = carpetaIconos(fuente);
    const std::string base = "https://deb.debian.org/debian/dists/" + fuente + "/dep11/";
    const std::string parcial = "." + std::to_string(getpid());
    std::error_code e;
    const auto fecha = fs::last_write_time(ruta, e);
    if (!e && fs::file_time_type::clock::now() - fecha < kCaduca && fs::is_directory(iconos, e))
        return true;
    // Los iconos (11 MB) a la vez que la lista (8 MB).
    auto dibujos = std::async(std::launch::async, [&] {
        const std::string tar = iconos + ".tar.gz" + parcial;
        const std::string nueva = iconos + parcial;
        std::error_code f;
        if (http_dao::descargar(base + "icons-128x128.tar.gz", tar, 180) && fs::create_directories(nueva, f)
            && orden::ejecutar({"tar", "-xzf", tar, "-C", nueva, "--no-same-owner"}, 60s).codigo == 0) {
            fs::remove_all(iconos, f);
            fs::rename(nueva, iconos, f);
        }
        fs::remove(tar, f);
        fs::remove_all(nueva, f);
    });
    const bool bien = http_dao::descargar(base + "Components-" + kArquitectura + ".yml.gz", ruta + parcial, 180);
    dibujos.wait();
    if (bien) {
        fs::rename(ruta + parcial, ruta, e);
        cambio = true;
    }
    fs::remove(ruta + parcial, e);
    return bien;
}

std::vector<std::string> DebianCatalogoDao::leerCapturas(const std::string& listado, const std::string& carpeta)
{
    // «image-2_752x518@1.png»: de cada número, la más ancha que no pase de 1300.
    std::map<int, std::pair<int, std::string>> mejores;
    for (size_t p = 0; (p = listado.find("href=\"image-", p)) != std::string::npos;) {
        p += 6;
        const std::string nombre = listado.substr(p, listado.find('"', p) - p);
        const bool limpio = nombre.size() < 100 && std::all_of(nombre.begin(), nombre.end(), [](unsigned char c) {
            return std::isalnum(c) || c == '-' || c == '_' || c == '@' || c == '.';
        });
        const size_t guion = nombre.find('_');
        if (!limpio || guion == std::string::npos || !(nombre.ends_with(".png") || nombre.ends_with(".jxl")))
            continue;
        const int numero = std::atoi(nombre.c_str() + 6);
        const int ancho = std::atoi(nombre.c_str() + guion + 1); // 0 en la original
        auto& mejor = mejores[numero];
        if (mejor.second.empty() || (ancho > mejor.first && ancho <= 1300))
            mejor = {ancho, carpeta + nombre};
    }
    std::vector<std::string> r;
    for (auto& [numero, mejor] : mejores) {
        if (r.size() < 8)
            r.push_back(std::move(mejor.second));
    }
    return r;
}

DebianCatalogoDao::IndicePtr DebianCatalogoDao::actual()
{
    const std::lock_guard candado(m_cerrojo);
    return m_indice;
}

void DebianCatalogoDao::publicar(IndicePtr indice)
{
    const std::lock_guard candado(m_cerrojo);
    if (indice)
        m_indice = std::move(indice);
}

bool DebianCatalogoDao::ocupado()
{
    if (actual())
        return false;
    const std::unique_lock candado(m_carga, std::try_to_lock);
    return !candado.owns_lock();
}

DebianCatalogoDao::IndicePtr DebianCatalogoDao::leerCache(const std::vector<std::string>& lista) const
{
    Indice todo;
    std::error_code e;
    for (const std::string& f : lista) {
        const std::string ruta = archivo(f);
        if (!fs::exists(ruta, e))
            continue;
        std::string datos;
        {
            std::ifstream a(ruta, std::ios::binary);
            char m[2] {};
            a.read(m, 2);
            // curl pudo entregarlo ya descomprimido.
            datos = m[0] == '\x1f' && m[1] == '\x8b' ? orden::ejecutar({"gzip", "-dc", ruta}, 30s).texto : leerArchivo(ruta);
        }
        Indice i = leer(datos, m_idioma, carpetaIconos(f));
        todo.insert(todo.end(), std::make_move_iterator(i.begin()), std::make_move_iterator(i.end()));
    }
    return todo.empty() ? nullptr : std::make_shared<const Indice>(std::move(todo));
}

void DebianCatalogoDao::preparar()
{
    const std::lock_guard candado(m_carga);
    const auto lista = fuentes();
    // Primero lo guardado, para no hacer esperar a nadie; luego se renueva si está viejo.
    if (!actual())
        publicar(leerCache(lista));
    std::error_code e;
    fs::create_directories(m_carpeta, e);
    std::vector<std::future<bool>> bajadas;
    for (const std::string& f : lista)
        bajadas.push_back(std::async(std::launch::async, [this, &f] {
            bool cambio = false;
            traer(f, cambio);
            return cambio;
        }));
    bool cambio = false;
    for (auto& b : bajadas)
        cambio = b.get() || cambio;
    if (cambio)
        publicar(leerCache(lista));
}

DebianCatalogoDao::IndicePtr DebianCatalogoDao::indice(std::string* error)
{
    if (IndicePtr i = actual())
        return i;
    preparar();
    IndicePtr i = actual();
    if (!i && error)
        *error = fuentes().empty() ? "Este equipo no tiene repositorios de Debian."
                                   : "No se pudo descargar el catálogo de Debian. Revisa tu internet.";
    return i;
}

ListaApps DebianCatalogoDao::categoria(const std::string& id)
{
    std::string error;
    const IndicePtr i = indice(&error);
    if (!i)
        return {{}, error};
    const auto& cuales = categoriasDe(id);
    ListaApps r;
    for (const Componente& c : *i) {
        if (std::find_first_of(c.categorias.begin(), c.categorias.end(), cuales.begin(), cuales.end()) != c.categorias.end())
            r.datos.push_back(c.app);
    }
    std::sort(r.datos.begin(), r.datos.end(),
              [](const AppDto& a, const AppDto& b) { return texto::plegar(a.nombre) < texto::plegar(b.nombre); });
    return r;
}

ListaApps DebianCatalogoDao::buscar(const std::string& escrito)
{
    std::string error;
    const IndicePtr i = indice(&error);
    if (!i)
        return {{}, error};
    return {buscarEn(*i, escrito), {}};
}

std::string DebianCatalogoDao::appstreamDe(const std::string& paquete)
{
    if (const IndicePtr i = actual()) {
        for (const Componente& c : *i) {
            if (c.paquete == paquete)
                return c.appstream;
        }
    }
    return {};
}

std::string DebianCatalogoDao::paqueteConAppstream(const std::string& id)
{
    if (const IndicePtr i = actual()) {
        const std::string k = clave(id);
        for (const Componente& c : *i) {
            if (clave(c.appstream) == k)
                return c.paquete;
        }
    }
    return {};
}

RespuestaDto<FichaDto> DebianCatalogoDao::ficha(const std::string& id)
{
    const std::string paquete = origenDe(id) == Origen::Debian ? paqueteDe(id) : std::string();
    if (!texto::paqueteValido(paquete))
        return {{}, "Esa app no existe."};
    RespuestaDto<FichaDto> r;
    FichaDto& f = r.datos;
    f.app.id = id;
    f.app.nombre = paquete;
    if (const IndicePtr i = ocupado() ? nullptr : indice()) {
        for (const Componente& c : *i) {
            if (c.paquete != paquete)
                continue;
            f.app = c.app;
            f.descripcion = texto::sinHtml(c.descripcion);
            f.licencia = c.licencia;
            f.web = c.web;
            f.capturas = c.capturas;
            break;
        }
    }
    if (!f.capturas.empty()) {
        // «…/org/videolan/vlc/<código>/screenshots/…»: Debian cambia el código sin
        // actualizar el catálogo, así que se mira el que hay ahora.
        const std::string& una = f.capturas.front();
        const size_t fin = una.find("/screenshots/");
        const size_t codigo = fin == std::string::npos ? fin : una.rfind('/', fin - 1);
        if (codigo != std::string::npos && una.starts_with("https://appstream.debian.org/media/")) {
            const std::string carpeta = una.substr(0, codigo + 1);
            const std::string listado = http_dao::pedir(carpeta, {}, "Debian").datos;
            std::string actual;
            for (size_t p = 0; (p = listado.find("href=\"", p)) != std::string::npos;) {
                p += 6;
                const std::string x = listado.substr(p, 33);
                if (x.size() == 33 && x[32] == '/' && x.find_first_not_of("0123456789abcdef") == 32)
                    actual = x;
            }
            f.capturas.clear();
            if (!actual.empty()) {
                const std::string fotos = carpeta + actual + "screenshots/";
                f.capturas = leerCapturas(http_dao::pedir(fotos, {}, "Debian").datos, fotos);
            }
        }
    }
    // Versión y textos de los paquetes que no salen en el catálogo, como los de otros repositorios.
    auto datos = campos(orden::ejecutar({"apt-cache", "show", "--no-all-versions", paquete}, 20s).texto);
    if (datos.empty() && f.app.icono.empty() && f.descripcion.empty())
        return {{}, "El paquete «" + paquete + "» no está en tus repositorios."};
    f.version = datos["Version"];
    if (f.web.empty())
        f.web = datos["Homepage"];
    std::string* larga = nullptr;
    for (const std::string& k : {"Description-" + m_idioma, std::string("Description"), std::string("Description-en")}) {
        if (!datos[k].empty() && !larga)
            larga = &datos[k];
    }
    if (larga && f.app.resumen.empty())
        f.app.resumen = larga->substr(0, larga->find('\n'));
    if (larga && f.descripcion.empty())
        f.descripcion = descripcionDePaquete(*larga);
    if (const size_t p = f.version.find(':'); p != std::string::npos)
        f.version.erase(0, p + 1);
    // Lo que bajaría contando lo que necesita: «'http…' archivo bytes suma». No instala nada.
    const auto s = orden::ejecutar({"apt-get", "install", "--print-uris", "-qq", "-y", paquete}, 20s);
    for (const std::string& l : texto::partir(s.texto, '\n')) {
        const auto c = texto::partir(l, ' ');
        if (l.starts_with("'") && c.size() >= 3) {
            f.bytesDescarga += std::atoll(c[2].c_str());
            ++f.paquetes;
        }
    }
    return r;
}
