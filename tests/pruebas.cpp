// Pruebas sin pantalla y sin internet, con un flatpak de mentira: no tocan lo instalado.
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <unistd.h>

#include "controller/biblioteca_controller.h"
#include "controller/tienda_controller.h"
#include "dao/catalogos_dao.h"
#include "dao/debian_gestor_dao.h"
#include "dao/flatpak_dao.h"
#include "dao/gestores_dao.h"
#include "dao/propias_gestor_dao.h"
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
    COMPROBAR(PropiasDao::fichas().size() == 2);
    for (const FichaDto& f : PropiasDao::fichas())
        COMPROBAR(esPropia(f.app.id) && fs::exists(f.app.iconoTema) && !DebianGestorDao::protegido(paqueteDe(f.app.id)));
    COMPROBAR(DebianGestorDao::protegido("cutefish-app-store"));

    struct Propias : PropiasDao
    {
        bool falla = false;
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
list) cat "$D/lista";;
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
uninstall) : > "$D/lista";;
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
        auto l = PropiasDao::fichas();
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
    GestoresDao gestor(flatpak, debian);
    BibliotecaController b(gestor);
    TiendaController t(catalogo, b, dock, avisos, {}, "ricardo escobedo");
    ui::TestDriver ver(t.ventana().window(), [](const std::string& m) { ++fallos; std::printf("interfaz: %s\n", m.c_str()); });
    t.iniciar();
    COMPROBAR(b.instaladas().empty()); // aún no llega nada: no se bloqueó
    COMPROBAR(espera([&] { return ver.shows("app:a.b.Nueva") && b.actualizaciones().size() == 2; }));
    COMPROBAR(catalogo.hilo != std::this_thread::get_id());
    COMPROBAR(ver.text("saludo").ends_with(", Ricardo") && ver.shows("destacada") && ver.showsText("Sin red"));
    COMPROBAR(ver.showsText("Sin lista.")); // falla una fuente y se ve la otra
    COMPROBAR(b.estado("a.b.Vieja").fase == Fase::Actualizable && b.actualizaciones()[0].nombre == "Vieja");
    COMPROBAR(b.instalada("a.b.Vieja")->tamano == "2.1 MB" && dock.contador == 2);
    ver.click("seccion:actualizaciones");
    COMPROBAR(ver.text("detalle:actualizaciones") == "1 app y 1 componente compartido por actualizar");

    // Instalar, con avance.
    ver.click("seccion:inicio");
    ver.click("boton:a.b.Nueva");
    COMPROBAR(b.estado("a.b.Nueva").fase == Fase::Trabajando);
    COMPROBAR(espera([&] { return !b.actual() && b.instaladas().size() == 4 && b.instalada("a.b.Nueva")->version == "1.0"; }));
    COMPROBAR(!ver.shows("actividad") && avisos.dichos.size() == 1);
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

int main(int argc, char** argv)
{
    ui::Application app(argc, argv, ui::Application::Platform::Headless);
    probarTexto();
    probarFlathub();
    probarDebian();
    const std::string d = fs::temp_directory_path() / ("app-store-pruebas-" + std::to_string(getpid()));
    fs::create_directories(d);
    probarPropias(d);
    probarTienda(d);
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
