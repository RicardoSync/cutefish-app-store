// Pruebas sin pantalla y sin internet, con un flatpak de mentira: no tocan lo instalado.
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <unistd.h>

#include "controller/biblioteca_controller.h"
#include "controller/tienda_controller.h"
#include "dao/archivo_dao.h"
#include "dao/catalogos_dao.h"
#include "dao/debian_gestor_dao.h"
#include "dao/flatpak_dao.h"
#include "dao/gestores_dao.h"
#include "dao/propias_gestor_dao.h"
#include "dao/temas_dao.h"
#include "base/hash.h"
#include "base/paths.h"
#include "ui/application.h"
#include "ui/test_driver.h"
#include "util/orden.h"
#include "util/texto.h"
#include "util/yaml.h"

using namespace cutefish;
namespace fs = std::filesystem;
using Fase = EstadoAppDto::Fase;

static int fallos = 0;
#define COMPROBAR(x) \
    do { \
        if (!(x)) { \
            ++fallos; \
            std::printf("%s:%d: %s\n", __FILE__, __LINE__, #x); \
        } \
    } while (0)

static bool casi(double a, double b) { return a > b - 0.001 && a < b + 0.001; }

static std::string leer(const std::string& ruta)
{
    std::ifstream f(ruta);
    std::stringstream s;
    s << f.rdbuf();
    return s.str();
}

static void probarTexto()
{
    COMPROBAR(texto::idValido("org.gimp.GIMP") && texto::idValido("a.b.C/x86_64/stable"));
    COMPROBAR(!texto::idValido("--user") && !texto::idValido("") && !texto::idValido("a b") && !texto::idValido("a;b"));
    COMPROBAR(texto::sinHtml("<p>Hola\n   <em>mundo</em> &amp; m&#225;s</p><ul><li>uno</li><li>dos</li></ul><p>fin</p>")
              == "Hola mundo & más\n\n•  uno\n•  dos\n\nfin");
    COMPROBAR(texto::sinHtml("roto <a") == "roto" && texto::sinHtml("").empty());
    COMPROBAR(texto::tamano(102637041) == "103 MB" && texto::tamano(2100000) == "2,1 MB" && texto::tamano(0).empty());
    COMPROBAR(texto::cantidad(221769) == "221.769" && texto::cantidad(12) == "12" && texto::cantidad(1234567) == "1.234.567");
    COMPROBAR(texto::saludo(6) == "Buenos días" && texto::saludo(15) == "Buenas tardes" && texto::saludo(2) == "Buenas noches");
    std::tm t {};
    t.tm_mday = 28; t.tm_mon = 11; t.tm_wday = 1; t.tm_hour = 9; t.tm_min = 5;
    COMPROBAR(texto::fecha(t) == "Lunes, 28 de diciembre" && texto::hora(t) == "09:05");

    COMPROBAR(texto::avanceFlatpak("Buscando coincidencias…") < 0);
    COMPROBAR(casi(texto::avanceFlatpak("\rInstalando… ████▌      45%  3,4 MB/s"), 0.45));
    COMPROBAR(casi(texto::avanceFlatpak("Installing 1/4… ███ 100%  1 MB/s\r\x1b[KInstalling 2/4… ██ 50%  2.0 MB/s  00:12"), 0.375));
    COMPROBAR(casi(texto::avanceFlatpak("\x1b[1mInstalling 4/4\x1b[0m… \x1b[32m███\x1b[0m 100%"), 1));
    // Tal como lo pinta flatpak 1.16.
    const char* real = "\rInstalando… \x1b[2m███████████████████▊\x1b[22m  99%  20.4\u00a0MB/s\x1b[6n";
    COMPROBAR(casi(texto::avanceFlatpak(real), 0.99) && texto::velocidadFlatpak(real) == "20,4 MB/s");
    COMPROBAR(texto::velocidadFlatpak("Instalando…  0%  0 bytes/s").empty() && texto::velocidadFlatpak("Instalando… 4%").empty());
    COMPROBAR(texto::paqueteValido("libstdc++6") && !texto::paqueteValido("-y") && !texto::paqueteValido("a b") && !texto::paqueteValido("a;b"));
    COMPROBAR(texto::plegar("Edición ÑANDÚ") == "edicion nandu");
    COMPROBAR(texto::ultimaLinea("Una\r\n\x1b[31merror: No hay red\x1b[0m\r\n\r\n") == "No hay red");
}

static void probarFlathub()
{
    const auto l = FlathubCatalogoDao::leerLista(
        R"({"hits":[{"app_id":"a.b.C","name":"Uno","summary":"Dos","icon":"https://x/i.png","developer_name":null,"verification_verified":true,"installs_last_month":7},{"app_id":"--mala"}]})");
    COMPROBAR(l.bien() && l.datos.size() == 1 && l.datos[0].nombre == "Uno" && l.datos[0].verificada
              && l.datos[0].instalacionesMes == 7 && l.datos[0].desarrollador.empty());
    COMPROBAR(!FlathubCatalogoDao::leerLista("<html>").bien() && !FlathubCatalogoDao::leerLista("{}").bien());
    const auto f = FlathubCatalogoDao::leerFicha(
        R"({"id":"a.b.C","name":"Uno","description":"<p>x</p>","releases":[{"version":"3.1"}],"project_license":"LicenseRef-proprietary=x","urls":{"homepage":"https://x"},"screenshots":[{"sizes":[{"width":"1920","src":"g"},{"width":"1248","src":"m"},{"width":"224","src":"p"}]},{"sizes":[{"width":"1920","src":"solo"}]}]})",
        R"({"download_size":10,"installed_size":20})");
    COMPROBAR(f.bien() && f.datos.version == "3.1" && f.datos.licencia == "Propietaria" && f.datos.bytesDescarga == 10);
    COMPROBAR((f.datos.capturas == std::vector<std::string> {"m", "solo"}));
    COMPROBAR(FlathubCatalogoDao::leerFicha(R"({"id":"a.b.C"})", "").bien());
}

static const char* kCatalogo = R"(---
File: DEP-11
MediaBaseUrl: https://medios.ejemplo/trixie
---
Type: desktop-application
ID: a.b.Nueva
Package: nueva
Name:
  fr: Nouvelle
  es-MX: La nueva
  C: New one
Summary:
  C: Edits photos
Description:
  C: >-
    <p>Uno
      dos</p>

    <p>tres &amp; cuatro</p>
Developer:
  name:
    C: 'L''equipo'
Categories:
- Graphics
- GTK
Keywords:
  C:
  - imagen
  fr:
  - photo
Url:
  homepage: https://ejemplo.org/a?b=c
Icon:
  cached:
  - name: x.png
    width: 48
  remote:
  - url: a/64.png
    width: 64
  - url: a/128.png
    width: 128
  stock: nueva
Screenshots:
- default: true
  caption:
    C: uno
  thumbnails:
  - url: s/752.png
    width: 752
  - url: s/224.png
    width: 224
  source-image:
    url: s/orig.png
- source-image:
    url: s/sola.png
Releases:
- version: '1'
  description:
    C: >-
      <p>x</p>
---
Type: desktop-application
ID: solo.desktop
Package: solo-debian
Name:
  C: Solo Debian
Summary:
  C: "Una \xE9l\n  larga\
    \ frase"
Categories:
- Game
---
Type: addon
ID: x
Package: extra
Name:
  C: Extra
---
Type: desktop-application
ID: mala
Package: --mala
Name:
  C: Mala
)";

static void probarDebian()
{
    const yaml::Nodo n = yaml::leer("a: 1\nb:\n- x: 'it''s'\n  y: [2]\n- z\nc:\n  d: uno\n    dos\ne: |-\n  l1\n  l2\nf: \"q: \\\"r\\\"\"\n");
    COMPROBAR(n["a"].texto == "1" && n["b"].hijos.size() == 2 && n["b"].hijos[0]["x"].texto == "it's");
    COMPROBAR(n["b"].hijos[1].texto == "z" && n["c"]["d"].texto == "uno dos" && n["e"].texto == "l1\nl2" && n["f"].texto == "q: \"r\"");
    COMPROBAR(yaml::leer("").hijos.empty() && yaml::leer("solo texto\n- raro\n  : x").hijos.size() <= 1);

    const auto i = DebianCatalogoDao::leer(kCatalogo, "es");
    COMPROBAR(i.size() == 2);
    if (i.size() == 2) {
        COMPROBAR(i[0].app.id == "deb:nueva" && i[0].app.nombre == "La nueva" && i[0].app.desarrollador == "L'equipo");
        COMPROBAR(i[0].app.icono == "https://medios.ejemplo/trixie/a/128.png" && i[0].app.iconoTema == "nueva");
        COMPROBAR((i[0].categorias == std::vector<std::string> {"Graphics", "GTK"}) && i[0].web == "https://ejemplo.org/a?b=c");
        COMPROBAR((i[0].capturas == std::vector<std::string> {"https://medios.ejemplo/trixie/s/752.png", "https://medios.ejemplo/trixie/s/sola.png"}));
        COMPROBAR(texto::sinHtml(i[0].descripcion) == "Uno dos\n\ntres & cuatro");
        COMPROBAR(i[1].app.resumen == "Una él\n  larga frase");
    }
    COMPROBAR((DebianCatalogoDao::leerCapturas(
                   "<a href=\"image-1_224x1@1.png\"><a href=\"image-1_752x5@1.png\"><a href=\"image-1_1504x9@1.png\"><a href=\"image-1_orig.png\">"
                   "<a href=\"image-2_orig.jxl\"><a href=\"image-3/../../x.png\">", "https://m/")
               == std::vector<std::string> {"https://m/image-1_752x5@1.png", "https://m/image-2_orig.jxl"}));
    COMPROBAR(DebianCatalogoDao::buscarEn(i, "nueva").size() == 1 && DebianCatalogoDao::buscarEn(i, "IMAGEN").size() == 1);
    COMPROBAR(DebianCatalogoDao::buscarEn(i, "solo photos").empty() && DebianCatalogoDao::buscarEn(i, " ").empty());
    COMPROBAR(DebianCatalogoDao::clave("solo.desktop") == "solo" && DebianCatalogoDao::clave("a.b.Nueva") == "a.b.nueva");

    // La misma app en las dos fuentes sale una vez.
    AppDto f;
    f.id = "a.b.Nueva";
    const auto comun = [](const std::string& p) { return p == "nueva" ? std::string("a.b.nueva") : p; };
    const auto j = CatalogosDao::juntar({{f}, {}}, {{i[0].app, i[1].app}, {}}, comun, "solo debian");
    COMPROBAR(j.datos.size() == 2 && j.datos[0].id == "deb:solo-debian" && j.datos[1].alterna == "deb:nueva" && j.aviso.empty());
    const auto sinRed = CatalogosDao::juntar({{}, "Sin red."}, {{i[1].app}, {}}, comun);
    COMPROBAR(sinRed.bien() && sinRed.datos.size() == 1 && !sinRed.aviso.empty());
    COMPROBAR(!CatalogosDao::juntar({{}, "a"}, {{}, "b"}, comun).bien());

    // Lo instalado: ni lo imprescindible, ni lo del escritorio, ni lo que no se ve en el menú.
    const auto leerDesktop = [](const std::string& r) {
        return std::string("[Desktop Entry]\nType=Application\nName=") + (r.find("url") != std::string::npos ? "Url\nNoDisplay=true" : "App de " + r.substr(r.rfind('/') + 1))
            + "\nExec=x\nIcon=ico\n";
    };
    const auto p = DebianGestorDao::leerInstaladas(
        "code\t1:1.151.1-17\t1000\tno\toptional\tinstalled\n"
        "cutefish-terminal\t1\t1\tno\toptional\tinstalled\n"
        "bash\t1\t1\tyes\trequired\tinstalled\n"
        "quitada\t1\t1\tno\toptional\tconfig-files\n"
        "libx\t1\t1\tno\toptional\tinstalled\n",
        "code: /usr/share/applications/com.x.Code.desktop\ncode: /usr/share/applications/com.x.Code.url.desktop\n"
        "cutefish-terminal: /usr/share/applications/t.desktop\nbash: /usr/share/applications/b.desktop\n"
        "quitada, otra:amd64: /usr/share/applications/q.desktop\n", leerDesktop);
    COMPROBAR(p.size() == 1 && p[0].id == "deb:code" && p[0].version == "1.151.1" && p[0].iconoTema == "ico");
    COMPROBAR(p.size() == 1 && (p[0].claves == std::vector<std::string> {"com.x.code", "com.x.code.url"}));
    COMPROBAR(DebianGestorDao::protegido("cutefish-settings") && DebianGestorDao::protegido("sudo") && !DebianGestorDao::protegido("vlc"));
}

static void probarCatalogo(const std::string& d)
{
    const std::string suma(64, 'a');
    const auto app = [&](const std::string& paquete, const std::string& version, const std::string& repo = "ana/app",
                         const std::string& url = "https://github.com/ana/app/releases/download/v1/a.deb") {
        return R"({"paquete":")" + paquete + R"(","nombre":"App de Ana","resumen":"Hace algo","autor":"Ana","licencia":"MIT","icono":"https://x/i.png","capturas":["https://x/1.png","file:///etc/passwd"],"repositorio":")"
            + repo + R"(","version":")" + version + R"(","url":")" + url + R"(","sha256":")" + suma + R"(","bytes":5})";
    };
    const auto indice = [](const std::string& apps, int formato = 1) {
        return R"({"formato":)" + std::to_string(formato) + R"(,"apps":[)" + apps + "]}";
    };
    const auto l = PropiasDao::leerCatalogo(indice(app("app-ana", "1.2")));
    COMPROBAR(l.bien() && l.datos.size() == 1);
    if (l.datos.size() == 1) {
        const auto& p = l.datos[0];
        COMPROBAR(p.ficha.app.id == "deb:app-ana" && p.ficha.app.icono == "https://x/i.png" && p.ficha.web == "https://github.com/ana/app");
        COMPROBAR(p.ficha.capturas.size() == 1 && p.version.version == "1.2" && p.version.sha256 == suma && p.version.bytes == 5);
    }
    // Ni el sistema, ni la tienda, ni direcciones de otro sitio, ni versiones que no se podrían comparar.
    for (const std::string& malo : {app("sudo", "1"), app("cutefish-shell", "1"), app("cutefish-app-store", "9"), app("--x", "1"), app("app-ana", "1:2"),
                                    app("app-ana", "1-2"), app("app-ana", "1+x"), app("app-ana", "-1"), app("app-ana", "1", "ana/.."), app("app-ana", "1", "ana/otra"),
                                    app("app-ana", "1", "ana/app", "https://x/a.deb"), app("app-ana", "1", "ana/app", "https://github.com/ana/app/releases/download/v1/a.sh")})
        COMPROBAR(PropiasDao::leerCatalogo(indice(malo)).bien() && PropiasDao::leerCatalogo(indice(malo)).datos.empty());
    COMPROBAR(PropiasDao::leerCatalogo(indice(app("app-ana", "1") + "," + app("app-ana", "2"))).datos.size() == 1);
    COMPROBAR(!PropiasDao::leerCatalogo("<html>").bien() && !PropiasDao::leerCatalogo(indice("", 2)).bien());

    struct Red : PropiasDao
    {
        using PropiasDao::PropiasDao;
        std::string texto;
        std::vector<std::string> pedidas;
        RespuestaDto<std::string> pedir(const std::string& url) override
        {
            pedidas.push_back(url);
            return texto.empty() ? RespuestaDto<std::string> {{}, "Sin red."} : RespuestaDto<std::string> {texto, {}};
        }
    };
    const std::string carpeta = d + "/catalogo";
    {
        Red red(carpeta);
        COMPROBAR(!esPropia("deb:app-ana") && red.fichas().size() == 3);
        red.texto = indice(app("app-ana", "1.2") + "," + app("cutefish-control-center", "7.0"));
        COMPROBAR(red.renovar(false).empty() && esPropia("deb:app-ana") && red.fichas().size() == 4);
        COMPROBAR(red.fichas().back().app.id == kEstaTienda && red.ficha("deb:app-ana").datos.version == "1.2");
        COMPROBAR(red.ultima("deb:cutefish-control-center").datos.version == "7.0");
        COMPROBAR(red.pedidas.size() == 1);
        COMPROBAR(!DebianGestorDao::protegido("app-ana") && DebianGestorDao::protegido("sudo"));
    }
    // Sin internet sirve el guardado, y lo dice.
    Red sinRed(carpeta);
    COMPROBAR(sinRed.renovar(false) == "Sin red." && sinRed.fichas().size() == 4 && sinRed.ultima("deb:app-ana").datos.version == "1.2");
    COMPROBAR(!sinRed.ficha("deb:nada").bien());
    // Las que se retiran del catálogo dejan de ofrecerse; las fijas siguen.
    Red vacio;
    vacio.texto = indice("");
    COMPROBAR(vacio.renovar(false).empty() && !esPropia("deb:app-ana") && esPropia("deb:apolo-music-cutefish"));
}

static void probarPropias(const std::string& d)
{
    const std::string base = "https://github.com/RicardoSync/apolo-cutefish/releases/download/v1.2.0/";
    const auto json = [](const std::string& url, const std::string& suma) {
        return R"({"tag_name":"v1.2.0","assets":[{"browser_download_url":"https://x/a.zip","digest":"sha256:0"},{"browser_download_url":")"
            + url + R"(","size":12,"digest":")" + suma + "\"}]}";
    };
    const std::string r = "RicardoSync/apolo-cutefish";
    const auto v = PropiasDao::leer(json(base + "a.deb", "sha256:ab"), r);
    COMPROBAR(v.version == "1.2.0" && v.url == base + "a.deb" && v.sha256 == "ab" && v.bytes == 12);
    COMPROBAR(PropiasDao::leer(json("https://otro/a.deb", "sha256:ab"), r).url.empty());
    COMPROBAR(PropiasDao::leer(json(base + "a.deb", ""), r).url.empty() && PropiasDao::leer("<html>", r).url.empty());
    COMPROBAR(PropiasDao::fijas().size() == 3);
    for (const FichaDto& f : PropiasDao::fijas())
        COMPROBAR(esPropia(f.app.id) && fs::exists(f.app.iconoTema) && DebianGestorDao::protegido(paqueteDe(f.app.id)) == (f.app.id == kEstaTienda));
    COMPROBAR(DebianGestorDao::protegido("cutefish-app-store"));

    struct Propias : PropiasDao
    {
        bool falla = false;
        RespuestaDto<std::string> pedir(const std::string&) override { return {R"({"formato":1,"apps":[]})", {}}; }
        RespuestaDto<VersionPropiaDto> ultima(const std::string&, bool) override { return {{"0.10.0", "https://x", "", 9}, {}}; }
        ResultadoDto bajar(const VersionPropiaDto&, const std::string& archivo, const AlAvanzar& a, const std::atomic<bool>&) override
        {
            a(1, "Descargando");
            std::ofstream(archivo) << "deb";
            return {!falla, falla ? "la descarga llegó dañada." : ""};
        }
    } propias;
    struct Debian : GestorDao
    {
        std::string version = "0.9.0";
        std::vector<std::string> hecho;
        ListaPaquetes instaladas() override
        {
            PaqueteDto p;
            p.id = "deb:apolo-music-cutefish";
            p.version = version;
            PaqueteDto otro;
            otro.id = "deb:vlc";
            otro.version = "1";
            return {{p, otro}, {}};
        }
        ListaPaquetes actualizaciones(bool) override { return {}; }
        ResultadoDto ejecutar(const OperacionDto& op, const AlAvanzar&, const std::atomic<bool>&) override { hecho.push_back("debian " + op.id); return {}; }
        ResultadoDto instalarArchivo(const std::string& deb, const std::string& p, const AlAvanzar& a, const std::atomic<bool>&) override
        {
            a(0.5, "");
            hecho.push_back("archivo " + p + " " + leer(deb));
            version = "0.10.0";
            return {};
        }
        void abrir(const PaqueteDto&) override {}
    } debian;
    PropiasGestorDao g(debian, propias, d + "/debs");
    const std::atomic<bool> no = false;
    std::vector<double> avances;
    const AlAvanzar a = [&](double x, const std::string&) { avances.push_back(x); };
    const auto pendientes = g.actualizaciones(false);
    COMPROBAR(pendientes.datos.size() == 1 && pendientes.datos[0].version == "0.10.0");
    propias.falla = true;
    COMPROBAR(!g.ejecutar({TipoOperacion::Instalar, "deb:apolo-music-cutefish", "", "", "", Origen::Debian, {}}, a, no).bien && debian.hecho.empty());
    propias.falla = false;
    avances.clear();
    COMPROBAR(g.ejecutar({TipoOperacion::ActualizarTodo, "", "", "", "", Origen::Debian, {}}, a, no).bien);
    COMPROBAR((debian.hecho == std::vector<std::string> {"debian ", "archivo apolo-music-cutefish deb"}));
    COMPROBAR(avances.size() == 3 && casi(avances[1], 0.4) && casi(avances[2], 0.7));
    COMPROBAR(g.actualizaciones(false).datos.empty() && fs::is_empty(d + "/debs"));
    g.ejecutar({TipoOperacion::Eliminar, "deb:apolo-music-cutefish", "", "", "", Origen::Debian, {}}, a, no);
    g.ejecutar({TipoOperacion::Instalar, "deb:vlc", "", "", "", Origen::Debian, {}}, a, no);
    COMPROBAR(debian.hecho[2] == "debian deb:apolo-music-cutefish" && debian.hecho[3] == "debian deb:vlc");
}

// Se comporta como flatpak y apunta cómo lo llamaron.
static std::string flatpakDeMentira(const std::string& d)
{
    const std::string ruta = d + "/flatpak";
    std::ofstream(ruta) << "#!/bin/sh\nD='" << d << "'\necho \"$*\" >> \"$D/llamadas\"\n" << R"SH(
case "$1" in
list)
  case "$*" in
  *--all*) printf 'org.x.Vieja\t51\t1.1\302\240GB\norg.x.Vieja.Locale\t51\t400.5\302\240MB\n';;
  *) cat "$D/lista";;
  esac;;
remotes) printf 'flathub\tsystem\n';;
remote-ls) case "$*" in *--system*) cat "$D/nuevas";; esac;;
install|update)
  case "$*" in
  *falla*) echo "error: No hay espacio"; exit 1;;
  *lenta*) printf 'Instalando 1/2… ██ 40%%\r'; exec sleep 30;;
  esac
  [ -t 1 ] || exit 3
  for p in 10 50 100; do printf '\rInstalando 1/2… █ %s%%  1 MB/s' $p; sleep 0.03; done
  for p in 10 50 100; do printf '\rInstalando 2/2… █ %s%%  1 MB/s' $p; sleep 0.03; done
  [ "$1" = install ] && printf 'a.b.Nueva\ta.b.Nueva/x86_64/stable\tNueva\t1.0\t5\302\240MB\tsystem\tr\n' >> "$D/lista";;
uninstall)
  case "$*" in
  "uninstall --unused --system") printf '\nThese are pinned:\n  runtime/x/y/1\n\n 1.\t   \torg.x.Vieja\t51\tr\n 2.\t   \torg.x.Vieja.Locale\t51\tr\n\nProceed? [Y/n]: n\n';;
  *--unused*) echo "Nothing unused to uninstall";;
  *) : > "$D/lista";;
  esac;;
esac
exit 0
)SH";
    fs::permissions(ruta, fs::perms::owner_all);
    std::ofstream(d + "/lista") << "a.b.Vieja\ta.b.Vieja/x86_64/stable\tVieja\t1.0\t2.1\u00a0MB\tsystem\tresumen\n";
    std::ofstream(d + "/nuevas") << "a.b.Vieja\ta.b.Vieja/x86_64/stable\t\t2.0\t< 1\u00a0MB\n"
                                    "org.x.Platform\torg.x.Platform/x86_64/26\tPlataforma\t26\t9\u00a0MB\n";
    return ruta;
}

struct CatalogoFalso : CatalogoDao
{
    std::vector<std::string> buscado;
    std::thread::id hilo;
    static AppDto app(const std::string& id, const std::string& nombre)
    {
        AppDto a;
        a.id = id;
        a.nombre = nombre;
        a.resumen = "Resumen de " + nombre;
        a.desarrollador = "Alguien";
        return a;
    }
    ListaApps populares() override
    {
        hilo = std::this_thread::get_id();
        return {{app("a.b.Primera", "Primera"), app("a.b.Nueva", "Nueva"), app("a.b.Vieja", "Vieja"), app("a.b.lenta", "Lenta"), app("a.b.falla", "Falla")}, {}};
    }
    ListaApps tendencia() override { return {{}, "Sin red"}; }
    ListaApps categoria(const std::string& id) override { return {{app("a.b.Cat", "Cat " + id)}, {}}; }
    ListaApps buscar(const std::string& t) override { buscado.push_back(t); return {{}, {}}; }
    RespuestaDto<std::vector<FichaDto>> propias() override
    {
        auto l = PropiasDao::fijas();
        l[0].version = "9.1";
        return {l, {}};
    }
    RespuestaDto<FichaDto> ficha(const std::string& id) override
    {
        FichaDto f;
        f.app = app(id, id == "a.b.Nueva" ? "Nueva" : "Lenta");
        f.descripcion = "Una descripción larga";
        f.version = "1.0";
        return {f, {}};
    }
};

// Los paquetes de Debian, sin PackageKit.
struct DebianFalso : GestorDao
{
    std::vector<PaqueteDto> hay;
    std::vector<std::string> hecho;
    bool refrescado = false;
    DebianFalso()
    {
        // La misma que «Primera» de Flathub.
        PaqueteDto p;
        p.id = "deb:primera";
        p.nombre = "Primera deb";
        p.claves = {"a.b.primera"};
        hay = {p};
        p.id = "deb:necesaria";
        p.nombre = "Necesaria";
        p.claves = {};
        hay.push_back(p);
    }
    ListaPaquetes instaladas() override { return {hay, {}}; }
    ListaPaquetes actualizaciones(bool refrescar) override
    {
        refrescado = refrescado || refrescar;
        return {{}, "Sin lista."};
    }
    RespuestaDto<std::vector<std::string>> arrastra(const std::string& id) override
    {
        if (id == "deb:necesaria")
            return {{}, "El escritorio la necesita."};
        return {{"otra-cosa"}, {}};
    }
    ResultadoDto ejecutar(const OperacionDto& op, const AlAvanzar& alAvanzar, const std::atomic<bool>&) override
    {
        alAvanzar(0.5, "Descargando");
        std::this_thread::sleep_for(std::chrono::milliseconds(150));
        hecho.push_back((op.tipo == TipoOperacion::Eliminar ? "quitar " : "poner ") + op.id + (op.tambien.empty() ? "" : " +" + op.tambien[0]));
        if (op.tipo == TipoOperacion::Eliminar)
            std::erase_if(hay, [&](const PaqueteDto& p) { return p.id == op.id; });
        return {};
    }
    void abrir(const PaqueteDto& p) override { hecho.push_back("abrir " + p.id); }
};

struct AvisosFalsos : AvisoDao
{
    std::vector<std::string> dichos;
    void mostrar(const std::string& titulo, const std::string&) override { dichos.push_back(titulo); }
};

// GitHub y el escritorio, de mentira; los archivos, de verdad.
struct TemasFalsos : TemasGithubDao
{
    using TemasGithubDao::TemasGithubDao;
    std::map<std::string, std::string> web;
    std::string puesto;
    std::vector<std::string> puestos;
    bool admite = true;
    bool activo(std::string& id) override { id = puesto; return admite; }
    bool poner(const std::string& id) override { puesto = id; puestos.push_back(id); return admite; }
    RespuestaDto<std::string> pedir(const std::string& url) override
    {
        for (const auto& [fin, datos] : web) {
            if (url.ends_with(fin))
                return {datos, {}};
        }
        return {{}, "Sin red."};
    }
    // Publica «ana/vidrio» con ese look.json.
    void publicar(const std::string& version, const std::string& extra = {})
    {
        const std::string look = R"({"schema":1,"name":"Vidrio","version":")" + version + "\"" + extra + "}";
        const auto suma = base::CryptographicHash::hashHex(look, base::CryptographicHash::Algorithm::Sha256);
        const auto uno = [&](const std::string& id, int formato) {
            return R"({"id":")" + id + R"(","name":"Vidrio","description":"Claro","author":"ana","version":")" + version
                + R"(","license":"MIT","schema":)" + std::to_string(formato) + R"(,"look_sha256":")" + suma + R"(","preview_sha256":"aa"})";
        };
        web["/main/packs/ana/vidrio/look.json"] = look;
        web["/main/index.json"] = R"({"format":1,"looks":[)" + uno("ana/vidrio", 1) + "," + uno("../fuera", 1) + "," + uno("ana/futuro", 2) + "]}";
    }
};

struct DockFalso : DockDao
{
    int contador = 0;
    double avance = -1;
    double maximo = -1;
    void mostrar(int c, double a) override { contador = c; avance = a; maximo = std::max(maximo, a); }
};

static void probarTienda(const std::string& d)
{
    const auto espera = [](auto c) { return ui::TestDriver::waitFor(c, std::chrono::seconds(8)); };
    FlatpakOrdenDao flatpak(flatpakDeMentira(d));
    CatalogoFalso catalogo;
    DockFalso dock;
    DebianFalso debian;
    AvisosFalsos avisos;
    TemasFalsos temas(d + "/looks");
    GestoresDao gestor(flatpak, debian);
    BibliotecaController b(gestor);
    TiendaController t(catalogo, b, dock, avisos, temas, {}, "ricardo escobedo");
    ui::TestDriver ver(t.ventana().window(), [](const std::string& m) { ++fallos; std::printf("interfaz: %s\n", m.c_str()); });
    t.iniciar();
    COMPROBAR(b.instaladas().empty()); // aún no llega nada: no se bloqueó
    COMPROBAR(espera([&] { return ver.shows("app:a.b.Nueva") && b.actualizaciones().size() == 2 && b.instalada("a.b.Vieja"); }));
    COMPROBAR(catalogo.hilo != std::this_thread::get_id());
    COMPROBAR(ver.text("saludo").ends_with(", Ricardo") && ver.shows("destacada") && ver.showsText("Sin red"));
    COMPROBAR(ver.showsText("Sin lista.")); // falla una fuente y se ve la otra
    COMPROBAR(b.estado("a.b.Vieja").fase == Fase::Actualizable && b.actualizaciones()[0].nombre == "Vieja");
    COMPROBAR(b.instalada("a.b.Vieja")->tamano == "2.1 MB" && dock.contador == 2);
    ver.click("seccion:actualizaciones");
    COMPROBAR(ver.text("detalle:actualizaciones") == "1 app y 1 componente compartido por actualizar");
    // El componente sale en la lista y se actualiza solo.
    const std::string plataforma = "org.x.Platform/x86_64/26";
    COMPROBAR(ver.shows("paquete:" + plataforma) && ver.text("boton-paquete:" + plataforma) == "Actualizar");
    ver.click("boton-paquete:" + plataforma);
    COMPROBAR(b.estado(plataforma).fase == Fase::Trabajando && b.estado("a.b.Vieja").fase == Fase::Actualizable);
    // Al terminar se vuelve a buscar: el flatpak de mentira la sigue ofreciendo.
    COMPROBAR(espera([&] { return !b.actual() && !b.buscando() && b.actualizaciones().size() == 2; }));
    COMPROBAR(leer(d + "/llamadas").find("update -y --system " + plataforma + "\n") != std::string::npos);

    ver.click("seccion:acerca");
    COMPROBAR(ver.dialog() != nullptr);
    if (ui::Window* dialogo = ver.dialog()) {
        std::string abierta;
        t.alAbrirWeb = [&](const std::string& url) { abierta = url; };
        ui::TestDriver acerca(*dialogo, [](const std::string& m) { ++fallos; std::printf("acerca: %s\n", m.c_str()); });
        COMPROBAR(acerca.showsText("Ricardo Escobedo") && acerca.showsText("GPL-3.0"));
        acerca.click("acerca:codigo");
        COMPROBAR(abierta == "https://github.com/RicardoSync/cutefish-app-store");
        t.ventana().cerrarAcerca();
        COMPROBAR(espera([&] { return ver.dialog() == nullptr; }));
    }

    // Instalar, con avance.
    ver.click("seccion:inicio");
    ver.click("boton:a.b.Nueva");
    COMPROBAR(b.estado("a.b.Nueva").fase == Fase::Trabajando);
    COMPROBAR(espera([&] { return !b.actual() && b.instaladas().size() == 4 && b.instalada("a.b.Nueva")->version == "1.0"; }));
    COMPROBAR(!ver.shows("actividad") && avisos.dichos.size() == 2);
    COMPROBAR(dock.maximo > 0.5 && dock.avance < 0);
    COMPROBAR(ver.text("boton:a.b.Nueva") == "Abrir");
    COMPROBAR(leer(d + "/llamadas").find("install -y --app --system flathub a.b.Nueva\n") != std::string::npos);

    // Cancelar lo que está en marcha y lo que espera.
    b.instalar("a.b.lenta", "Lenta");
    b.instalar("a.b.falla", "Falla");
    COMPROBAR(b.estado("a.b.falla").fase == Fase::EnCola);
    COMPROBAR(espera([&] { return casi(b.avance(), 0.2); }));
    COMPROBAR(ver.text("actividad:titulo") == "Instalando Lenta" && ver.text("actividad:detalle") == "20 %  ·  1 en cola");
    b.cancelar("a.b.falla");
    COMPROBAR(b.estado("a.b.falla").fase == Fase::NoInstalada);
    ver.click("app:a.b.lenta");
    COMPROBAR(espera([&] { return ver.shows("ficha:descripcion"); }));
    ver.click("ficha:cancelar");
    COMPROBAR(espera([&] { return !b.actual(); }) && ver.showsText("Cancelado: Lenta."));
    ver.click("volver");
    COMPROBAR(t.ventana().seccion() == "inicio");

    // Un error de flatpak llega entero.
    ver.click("boton:a.b.falla");
    COMPROBAR(espera([&] { return ver.showsText("No se pudo instalar Falla: No hay espacio"); }));

    // Actualizar y eliminar.
    ver.click("seccion:actualizaciones");
    ver.click("actualizar-todo");
    COMPROBAR(b.estado("a.b.Vieja").fase == Fase::Trabajando);
    COMPROBAR(espera([&] { return !b.actual(); }) && b.actualizaciones().empty() && dock.contador == 0);
    COMPROBAR(ver.text("detalle:actualizaciones") == "Todo está al día.");
    ver.click("seccion:instaladas");
    ver.click("eliminar:a.b.Vieja");
    if (ui::Window* dialogo = ver.dialog()) {
        COMPROBAR(b.estado("a.b.Vieja").fase == Fase::Instalada); // nada hasta aceptar
        ui::TestDriver(*dialogo, [](const std::string& m) { ++fallos; std::printf("diálogo: %s\n", m.c_str()); })
            .clickText("Eliminar");
        COMPROBAR(espera([&] { return !b.actual() && !b.instalada("a.b.Vieja") && !b.instalada("a.b.Nueva"); }));
        COMPROBAR(leer(d + "/llamadas").find("uninstall -y --app --system a.b.Vieja/x86_64/stable\n") != std::string::npos);
    } else {
        COMPROBAR(!"pide confirmación");
    }

    // Debian: se reconoce la misma app, y quitar avisa de lo que arrastra.
    ver.click("seccion:inicio");
    COMPROBAR(b.equivalente("a.b.Primera") == "deb:primera" && b.estado("a.b.Primera").fase == Fase::NoInstalada);
    ver.click("destacada");
    COMPROBAR(t.ventana().ficha().app().id == "deb:primera");
    ver.click("ficha:accion");
    COMPROBAR(debian.hecho.back() == "abrir deb:primera");
    COMPROBAR(ver.chooseSegment("ficha:fuente", 0));
    COMPROBAR(espera([&] { return t.ventana().ficha().app().id == "a.b.Primera"; }));
    COMPROBAR(ver.text("ficha:accion") == "Obtener");
    ver.click("seccion:instaladas");
    ver.click("eliminar:deb:necesaria");
    COMPROBAR(espera([&] { return ver.showsText("No se puede eliminar Necesaria. El escritorio la necesita."); }));
    ver.click("eliminar:deb:primera");
    COMPROBAR(espera([&] { return ver.dialog() != nullptr; }));
    if (ui::Window* dialogo = ver.dialog()) {
        ui::TestDriver(*dialogo, [](const std::string& m) { ++fallos; std::printf("diálogo: %s\n", m.c_str()); })
            .clickText("Eliminar");
        COMPROBAR(espera([&] { return !b.actual() && !b.instalada("deb:primera"); }));
        COMPROBAR(debian.hecho.back() == "quitar deb:primera +otra-cosa");
    }
    ver.click("seccion:actualizaciones");
    COMPROBAR(!debian.refrescado);
    ver.clickText("Buscar");
    COMPROBAR(espera([&] { return debian.refrescado && !b.buscando(); }));

    // Las de la casa.
    ver.click("seccion:cutefish");
    COMPROBAR(espera([&] { return ver.shows("propia:deb:cutefish-control-center"); }));
    COMPROBAR(ver.text("detalle:deb:apolo-music-cutefish").find("Versión 9.1") != std::string::npos);
    ver.click("boton-propia:deb:cutefish-control-center");
    COMPROBAR(espera([&] { return !b.actual(); }) && debian.hecho.back() == "poner deb:cutefish-control-center");

    // Temas: poner, volver al original y quitar.
    temas.publicar("1.0.0");
    ver.click("seccion:temas");
    COMPROBAR(espera([&] { return ver.shows("aplicar-tema:ana/vidrio"); }) && !ver.shows("tema-original"));
    ver.click("aplicar-tema:ana/vidrio");
    COMPROBAR(espera([&] { return ver.shows("tema-original") && ver.text("aplicar-tema:ana/vidrio") == "En uso"; }));
    COMPROBAR(ver.showsText("Tema «Vidrio» aplicado."));
    ver.click("tema-original");
    COMPROBAR(espera([&] { return ver.text("aplicar-tema:ana/vidrio") == "Aplicar"; }) && temas.puesto.empty());
    ver.click("quitar-tema:ana/vidrio");
    COMPROBAR(espera([&] { return !ver.shows("quitar-tema:ana/vidrio"); }) && ver.shows("tema:ana/vidrio"));
    temas.admite = false;
    ver.click("buscar-temas");
    COMPROBAR(espera([&] { return ver.text("detalle:temas").starts_with("Este Cutefish todavía no admite"); }));

    // Una sola búsqueda al terminar de escribir.
    ver.focus("buscador");
    ver.typeText("gimp");
    COMPROBAR(espera([&] { return ver.showsText("No hay apps que coincidan con «gimp»."); }));
    COMPROBAR((catalogo.buscado == std::vector<std::string> {"gimp"}));
    ver.click("seccion:categorias");
    ver.click("categoria:game");
    COMPROBAR(espera([&] { return ver.showsText("Cat game"); }));

    // Cerrar con algo a medias lo detiene enseguida.
    b.instalar("a.b.lenta", "Lenta");
    COMPROBAR(espera([&] { return b.avance() > 0; }));
}

static void probarTemas(const std::string& d)
{
    for (const char* malo : {"", "a", "a/", "/b", "../b", "a/..", "a/b/c", "a b/c", "a/b?c"})
        COMPROBAR(!TemasGithubDao::idValido(malo));
    COMPROBAR(TemasGithubDao::idValido("gnugomez/lens") && TemasGithubDao::leerIndice("roto").empty());
    const std::string bien = R"x(<svg><defs/><use href="#a"/><path fill="url(#b)"/></svg>)x";
    COMPROBAR(TemasGithubDao::iconoValido("dark/camera.svg", bien) && TemasGithubDao::iconoValido("power-profile-balanced.svg", bien));
    for (const char* malo : {"../x.svg", "dark/../x.svg", "x.png", "otra/x.svg", ".svg"})
        COMPROBAR(!TemasGithubDao::iconoValido(malo, bien));
    for (const char* malo : {"<svg><script/></svg>", "<svg><image/></svg>", "<svg><use href='https://x'/></svg>", "<svg a='url(x)'/>", "hola"})
        COMPROBAR(!TemasGithubDao::iconoValido("camera.svg", malo));

    const std::string carpeta = d + "/looks";
    TemasFalsos t(carpeta);
    COMPROBAR(!t.lista().bien()); // sin red ni nada bajado
    t.publicar("1.0.0", R"(,"controlcenter":{"icons":"pack"})");
    auto l = t.lista();
    COMPROBAR(l.bien() && l.datos.temas.size() == 1 && l.datos.temas[0].instalada.empty());
    // A medias no queda nada.
    COMPROBAR(!t.aplicar(l.datos.temas[0]).bien && t.puestos.empty() && !fs::exists(carpeta + "/ana/vidrio"));
    t.web["vidrio/icons?recursive=1"] = R"({"tree":[{"path":"dark","type":"tree"},{"path":"dark/camera.svg","type":"blob"}]})";
    t.web["vidrio/icons/dark/camera.svg"] = bien;
    COMPROBAR(t.aplicar(l.datos.temas[0]).bien && t.puesto == "ana/vidrio");
    COMPROBAR(leer(carpeta + "/ana/vidrio/icons/dark/camera.svg") == bien);
    // Una versión nueva reemplaza a la vieja entera; si no coincide la suma, se queda la que había.
    t.publicar("1.10.0");
    l = t.lista();
    COMPROBAR(l.datos.temas[0].enUso && l.datos.temas[0].hayNueva());
    const std::string bueno = t.web["/main/packs/ana/vidrio/look.json"];
    t.web["/main/packs/ana/vidrio/look.json"] += " ";
    COMPROBAR(!t.aplicar(l.datos.temas[0]).bien && leer(carpeta + "/ana/vidrio/look.json").find("1.0.0") != std::string::npos);
    t.web["/main/packs/ana/vidrio/look.json"] = bueno;
    COMPROBAR(t.aplicar(l.datos.temas[0]).bien && leer(carpeta + "/ana/vidrio/look.json") == bueno && !fs::exists(carpeta + "/ana/vidrio/icons"));
    // Uno propio más avanzado no se pisa.
    t.publicar("1.9.0");
    COMPROBAR(!t.lista().datos.temas[0].hayNueva());
    // Sin red se ve lo bajado.
    t.web.clear();
    l = t.lista();
    COMPROBAR(l.bien() && !l.aviso.empty() && l.datos.temas.size() == 1 && l.datos.temas[0].sha256.empty() && l.datos.temas[0].enUso);
    COMPROBAR(t.quitar(l.datos.temas[0]).bien && t.puesto.empty() && fs::is_empty(carpeta));
}

static void probarPermisos()
{
    const auto de = [](const std::string& p) {
        return FlathubCatalogoDao::leerFicha(R"({"id":"a.b.C"})", R"({"metadata":)" + p + "}").datos;
    };
    const auto titulos = [](const FichaDto& f) {
        std::string s;
        for (const PermisoDto& p : f.permisos)
            s += (p.amplio ? "!" : "") + p.titulo + (p.titulo == "Algunas carpetas" ? "=" + p.detalle : "") + ";";
        return s;
    };
    COMPROBAR(titulos(de(R"({"permissions":{"shared":["ipc","network"],"sockets":["fallback-x11","pulseaudio","wayland"],"devices":["all"],"filesystems":["xdg-run/pipewire-0","host"],"session-bus":{"talk":["org.freedesktop.Flatpak"]}}})"))
              == "!Salir del aislamiento;!Todos tus archivos;!Cámara y dispositivos;Internet;Sonido y micrófono;");
    COMPROBAR(titulos(de(R"({"permissions":{"devices":["dri"],"sockets":["x11"],"filesystems":["xdg-download:ro","!home","/mnt"]}})"))
              == "Algunas carpetas=Descargas, /mnt;!Pantalla (X11);Tarjeta gráfica;");
    COMPROBAR(de(R"({"permissions":{"filesystems":["host:ro"]}})").permisos[0].detalle == "Puede leerlos");
    COMPROBAR(titulos(de(R"({"permissions":{"filesystems":["host:ro","home"]}})")) == "!Todos tus archivos;!Tu carpeta personal;");
    COMPROBAR(de("{}").conPermisos && de("{}").permisos.empty() && !de("null").conPermisos);
}

static void probarArchivos(const std::string& d)
{
    // Un .deb de verdad, hecho aquí.
    fs::create_directories(d + "/p/DEBIAN");
    std::ofstream(d + "/p/DEBIAN/control") << "Package: prueba-tienda\nVersion: 1.2-1\nArchitecture: all\nInstalled-Size: 2000\n"
                                              "Maintainer: Alguien <a@ejemplo.org>\nDescription: Una prueba\n Con más texto.\n";
    const std::string deb = d + "/con espacio.deb";
    COMPROBAR(orden::ejecutar({"dpkg-deb", "--root-owner-group", "-b", d + "/p", deb}, std::chrono::seconds(20)).codigo == 0);
    const auto a = archivo_dao::leer(deb);
    COMPROBAR(a.bien() && a.datos.id == "deb:prueba-tienda" && a.datos.version == "1.2-1" && a.datos.bytes == 2048000);
    COMPROBAR(a.datos.resumen == "Una prueba" && a.datos.instalada.empty() && a.datos.ruta == deb);
    std::ofstream(d + "/roto.deb") << "nada";
    COMPROBAR(!archivo_dao::leer(d + "/roto.deb").bien() && !archivo_dao::leer(d + "/no-existe.deb").bien() && !archivo_dao::leer("--x").bien());

    const auto r = archivo_dao::leerRef("[Flatpak Ref]\nName=org.gimp.GIMP\nTitle=GIMP from flathub\nUrl=https://dl.flathub.org/repo/\nGPGKey=ab=\n");
    COMPROBAR(r.bien() && r.datos.deFlathub && r.datos.firmado && r.datos.nombre == "GIMP");
    const auto otro = archivo_dao::leerRef("[Flatpak Ref]\nName=a.b.Otra\nUrl=https://dl.flathub.org/repo/../otro\n[X]\nName=z\n");
    COMPROBAR(otro.bien() && !otro.datos.deFlathub && !otro.datos.firmado && otro.datos.id == "a.b.Otra");
    for (const char* malo : {"", "Name=a.b.C\nUrl=https://x", "[Flatpak Ref]\nName=--user\nUrl=https://x", "[Flatpak Ref]\nName=deb:vlc\nUrl=https://x",
                             "[Flatpak Ref]\nName=a.b.C\nUrl=http://x"})
        COMPROBAR(!archivo_dao::leerRef(malo).bien());

    // Desde la ventana: pregunta y solo instala al aceptar.
    struct Debian : DebianFalso
    {
        std::string archivo;
        ResultadoDto ejecutar(const OperacionDto& op, const AlAvanzar&, const std::atomic<bool>&) override
        {
            hecho.push_back(op.id);
            archivo = op.archivo;
            for (PaqueteDto& p : hay) {
                if (p.id == op.id)
                    p.version = "0.9";
            }
            return {};
        }
    } debian;
    PaqueteDto tienda;
    tienda.id = std::string(kEstaTienda);
    tienda.nombre = "App Store";
    tienda.version = "0.1.0";
    debian.hay.push_back(tienda);
    FlatpakOrdenDao flatpak(flatpakDeMentira(d));
    GestoresDao g(flatpak, debian);
    CatalogoFalso catalogo;
    DockFalso dock;
    AvisosFalsos avisos;
    TemasFalsos temas(d + "/looks");
    BibliotecaController b(g);
    TiendaController t(catalogo, b, dock, avisos, temas, {}, "x");
    ui::TestDriver ver(t.ventana().window(), [](const std::string& m) { ++fallos; std::printf("archivos: %s\n", m.c_str()); });
    const auto espera = [](auto c) { return ui::TestDriver::waitFor(c, std::chrono::seconds(8)); };
    const auto aceptar = [&](const std::string& dice, const std::string& boton) {
        COMPROBAR(espera([&] { return ver.dialog() != nullptr; }));
        if (ui::Window* dialogo = ver.dialog()) {
            ui::TestDriver v(*dialogo, [](const std::string& m) { ++fallos; std::printf("diálogo: %s\n", m.c_str()); });
            COMPROBAR(v.showsText(dice));
            v.clickText(boton);
        }
        COMPROBAR(espera([&] { return ver.dialog() == nullptr; }));
    };
    t.iniciar();
    COMPROBAR(espera([&] { return b.instalada(tienda.id) && !b.buscando(); }));
    t.abrirArchivo(deb);
    COMPROBAR(espera([&] { return ver.dialog() != nullptr; }) && debian.hecho.empty());
    aceptar("¿Instalar prueba-tienda?", "Instalar");
    COMPROBAR(espera([&] { return !b.actual() && debian.archivo == deb; }));

    std::ofstream(d + "/otra.flatpakref") << "[Flatpak Ref]\nName=a.b.Nueva\nTitle=Otra\nUrl=https://ejemplo.org/repo\n";
    t.abrirArchivo(d + "/otra.flatpakref");
    aceptar("¿Instalar Otra?", "Instalar");
    COMPROBAR(espera([&] { return !b.actual() && b.instalada("a.b.Nueva"); }));
    COMPROBAR(leer(d + "/llamadas").find("install -y --system --from " + d + "/otra.flatpakref\n") != std::string::npos);

    // Limpiar: enseña qué es y cuánto ocupa, y solo toca donde sobra algo.
    const auto sobra = g.sinUso();
    COMPROBAR(sobra.datos.size() == 2 && sobra.datos[0].nombre == "org.x.Vieja" && sobra.datos[0].bytes + sobra.datos[1].bytes == 1500500000);
    ver.click("seccion:instaladas");
    COMPROBAR(!ver.shows("eliminar:" + tienda.id) && ver.shows("eliminar:deb:primera"));
    ver.click("limpiar");
    aceptar("¿Quitar lo que no se usa?", "Limpiar");
    COMPROBAR(espera([&] { return !b.actual() && ver.showsText("Limpieza terminada."); }));
    const std::string llamadas = leer(d + "/llamadas");
    COMPROBAR(llamadas.find("uninstall --unused -y --system\n") != std::string::npos && llamadas.find("--unused -y --user") == std::string::npos);

    // La tienda cambia de versión: ofrece reiniciarse.
    bool reinicia = false;
    t.alReiniciar = [&] { reinicia = true; };
    ArchivoDto nueva;
    nueva.id = tienda.id;
    nueva.nombre = "App Store";
    nueva.ruta = deb;
    b.instalarArchivo(nueva);
    aceptar("App Store se actualizó", "Reiniciar");
    COMPROBAR(reinicia);
}

// Sin flatpak: la tienda lo instala, añade Flathub y sigue con la app.
static void probarSinFlatpak(const std::string& d)
{
    struct Debian : DebianFalso
    {
        std::string carpeta;
        bool falla = true;
        ResultadoDto ejecutar(const OperacionDto& op, const AlAvanzar&, const std::atomic<bool>&) override
        {
            hecho.push_back(op.id);
            if (falla)
                return {false, "No se dio la contraseña."};
            const std::string ruta = flatpakDeMentira(carpeta);
            // Recién instalado no tiene Flathub.
            std::string guion = leer(ruta);
            const std::string remoto = "printf 'flathub\\tsystem\\n'";
            const size_t p = guion.find(remoto);
            COMPROBAR(p != std::string::npos);
            std::ofstream(ruta) << guion.replace(p, remoto.size(), ":");
            return {};
        }
    } debian;
    debian.carpeta = d;
    FlatpakOrdenDao flatpak(d + "/flatpak");
    GestoresDao g(flatpak, debian);
    const std::atomic<bool> no = false;
    const AlAvanzar a = [](double, const std::string&) {};
    const OperacionDto op {TipoOperacion::Instalar, "a.b.Nueva", "Nueva", {}, {}, Origen::Flathub, {}};
    COMPROBAR(!g.disponible(Origen::Flathub) && g.disponible(Origen::Debian));
    COMPROBAR(flatpak.instaladas().bien() && flatpak.actualizaciones(false).bien());
    const auto mal = g.ejecutar(op, a, no);
    COMPROBAR(!mal.bien && mal.mensaje == "falta Flatpak y no se pudo instalar. No se dio la contraseña.");
    debian.falla = false;
    {
        // Pregunta antes de instalarlo.
        const auto espera = [](auto c) { return ui::TestDriver::waitFor(c, std::chrono::seconds(8)); };
        CatalogoFalso catalogo;
        DockFalso dock;
        AvisosFalsos avisos;
        TemasFalsos temas(d + "/looks");
        BibliotecaController b(g);
        TiendaController t(catalogo, b, dock, avisos, temas, {}, "x");
        ui::TestDriver ver(t.ventana().window(), [](const std::string& m) { ++fallos; std::printf("sin flatpak: %s\n", m.c_str()); });
        t.iniciar();
        COMPROBAR(espera([&] { return ver.shows("boton:a.b.Nueva"); }));
        ver.click("boton:a.b.Nueva");
        COMPROBAR(ver.dialog() != nullptr && !b.actual());
        if (ui::Window* dialogo = ver.dialog())
            ui::TestDriver(*dialogo, [](const std::string&) { ++fallos; }).clickText("Instalar");
        COMPROBAR(espera([&] { return !b.actual() && b.instalada("a.b.Nueva"); }));
    }
    COMPROBAR(g.disponible(Origen::Flathub) && debian.hecho.back() == "deb:flatpak");
    const std::string llamadas = leer(d + "/llamadas");
    COMPROBAR(llamadas.find("remote-add --user --if-not-exists flathub https://dl.flathub.org/repo/flathub.flatpakrepo\n") != std::string::npos);
    COMPROBAR(llamadas.find("install -y --app --user flathub a.b.Nueva\n") != std::string::npos);
}

int main(int argc, char** argv)
{
    ui::Application app(argc, argv, ui::Application::Platform::Headless);
    probarTexto();
    probarFlathub();
    probarDebian();
    const std::string d = fs::temp_directory_path() / ("app-store-pruebas-" + std::to_string(getpid()));
    fs::create_directories(d);
    probarCatalogo(d);
    probarPropias(d);
    probarTienda(d);
    probarPermisos();
    probarTemas(d + "/temas");
    fs::create_directories(d + "/archivos");
    probarArchivos(d + "/archivos");
    fs::create_directories(d + "/sin");
    probarSinFlatpak(d + "/sin");
    fs::remove_all(d);
    // Al cerrar no se espera a lo que siga en marcha.
    const auto antes = std::chrono::steady_clock::now();
    std::thread cierre([] { std::this_thread::sleep_for(std::chrono::milliseconds(200)); orden::cerrar(); });
    COMPROBAR(orden::ejecutar({"sleep", "20"}, std::chrono::seconds(20)).codigo != 0);
    cierre.join();
    COMPROBAR(std::chrono::steady_clock::now() - antes < std::chrono::seconds(3));
    std::printf(fallos ? "%d fallos\n" : "Todo bien\n", fallos);
    return fallos != 0;
}
