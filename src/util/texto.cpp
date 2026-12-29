#include "util/texto.h"

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <cstdlib>

namespace {

bool digito(char c) { return c >= '0' && c <= '9'; }

void utf8(std::string& s, uint32_t c)
{
    if (c == 0 || c > 0x10FFFF || (c >= 0xD800 && c <= 0xDFFF))
        return;
    if (c < 0x80) {
        s += char(c);
    } else if (c < 0x800) {
        s += char(0xC0 | c >> 6);
        s += char(0x80 | (c & 0x3F));
    } else if (c < 0x10000) {
        s += char(0xE0 | c >> 12);
        s += char(0x80 | (c >> 6 & 0x3F));
        s += char(0x80 | (c & 0x3F));
    } else {
        s += char(0xF0 | c >> 18);
        s += char(0x80 | (c >> 12 & 0x3F));
        s += char(0x80 | (c >> 6 & 0x3F));
        s += char(0x80 | (c & 0x3F));
    }
}

void entidad(std::string& s, const std::string& e)
{
    if (e == "amp")
        s += '&';
    else if (e == "lt")
        s += '<';
    else if (e == "gt")
        s += '>';
    else if (e == "quot")
        s += '"';
    else if (e == "apos")
        s += '\'';
    else if (e == "nbsp")
        s += ' ';
    else if (e.size() > 1 && e[0] == '#')
        utf8(s, e[1] == 'x' ? std::strtoul(e.c_str() + 2, nullptr, 16) : std::strtoul(e.c_str() + 1, nullptr, 10));
    else
        s += '&' + e + ';';
}

} // namespace

bool texto::idValido(std::string_view id)
{
    if (id.empty() || id.size() > 300 || !std::isalnum(static_cast<unsigned char>(id[0])))
        return false;
    return std::all_of(id.begin(), id.end(), [](unsigned char c) {
        return c < 128 && (std::isalnum(c) || c == '.' || c == '-' || c == '_' || c == '/');
    });
}

std::string texto::recortar(std::string_view s)
{
    const size_t a = s.find_first_not_of(" \t\r\n");
    if (a == std::string_view::npos)
        return {};
    return std::string(s.substr(a, s.find_last_not_of(" \t\r\n") - a + 1));
}

std::vector<std::string> texto::partir(std::string_view s, char separador)
{
    std::vector<std::string> partes;
    for (size_t desde = 0;;) {
        const size_t hasta = s.find(separador, desde);
        partes.emplace_back(s.substr(desde, hasta - desde));
        if (hasta == std::string_view::npos)
            return partes;
        desde = hasta + 1;
    }
}

std::string texto::sinHtml(std::string_view html)
{
    std::string s;
    bool espacio = false;
    const auto saltar = [&](int lineas) {
        while (!s.empty() && s.back() == ' ')
            s.pop_back();
        espacio = false;
        if (s.empty())
            return;
        int hay = 0;
        while (hay < int(s.size()) && s[s.size() - 1 - hay] == '\n')
            ++hay;
        for (; hay < lineas; ++hay)
            s += '\n';
    };
    const auto poner = [&] {
        if (espacio && !s.empty() && s.back() != '\n' && s.back() != ' ')
            s += ' ';
        espacio = false;
    };
    for (size_t i = 0; i < html.size(); ++i) {
        const char c = html[i];
        if (c == '<') {
            const size_t fin = html.find('>', i);
            if (fin == std::string_view::npos)
                break;
            std::string etiqueta;
            for (char x : html.substr(i + 1, fin - i - 1)) {
                if (x == ' ')
                    break;
                etiqueta += char(std::tolower(static_cast<unsigned char>(x)));
            }
            i = fin;
            if (etiqueta == "li") {
                saltar(1);
                s += "•  ";
            } else if (etiqueta == "br" || etiqueta == "br/") {
                saltar(1);
            } else if (etiqueta == "p" || etiqueta == "/p" || etiqueta == "ul" || etiqueta == "/ul"
                       || etiqueta == "ol" || etiqueta == "/ol") {
                saltar(2);
            }
        } else if (c == '&') {
            const size_t fin = html.find(';', i);
            poner();
            if (fin == std::string_view::npos || fin - i > 10) {
                s += c;
            } else {
                entidad(s, std::string(html.substr(i + 1, fin - i - 1)));
                i = fin;
            }
        } else if (c == ' ' || c == '\n' || c == '\t' || c == '\r') {
            espacio = true;
        } else {
            poner();
            s += c;
        }
    }
    return recortar(s);
}

std::string texto::tamano(int64_t bytes)
{
    if (bytes <= 0)
        return {};
    const char* unidades[] = {"B", "kB", "MB", "GB", "TB"};
    double n = double(bytes);
    int u = 0;
    while (n >= 1000 && u < 4) {
        n /= 1000;
        ++u;
    }
    char t[32];
    std::snprintf(t, sizeof t, u < 2 || n >= 100 ? "%.0f %s" : "%.1f %s", n, unidades[u]);
    std::string s = t;
    std::replace(s.begin(), s.end(), '.', ',');
    return s;
}

std::string texto::cantidad(int64_t n)
{
    std::string s = std::to_string(n);
    for (int i = int(s.size()) - 3; i > 0; i -= 3)
        s.insert(size_t(i), ".");
    return s;
}

std::string texto::saludo(int h)
{
    return h >= 5 && h < 12 ? "Buenos días" : h >= 12 && h < 20 ? "Buenas tardes" : "Buenas noches";
}

std::string texto::fecha(const std::tm& t)
{
    static const char* dias[] = {"Domingo", "Lunes", "Martes", "Miércoles", "Jueves", "Viernes", "Sábado"};
    static const char* meses[] = {"enero", "febrero", "marzo", "abril", "mayo", "junio", "julio", "agosto",
                                  "septiembre", "octubre", "noviembre", "diciembre"};
    return std::string(dias[t.tm_wday]) + ", " + std::to_string(t.tm_mday) + " de " + meses[t.tm_mon];
}

std::string texto::hora(const std::tm& t)
{
    char s[16];
    std::snprintf(s, sizeof s, "%02d:%02d", t.tm_hour, t.tm_min);
    return s;
}

std::string texto::sinEscapes(std::string_view v)
{
    std::string s;
    for (size_t i = 0; i < v.size(); ++i) {
        if (v[i] != '\x1b') {
            s += v[i];
            continue;
        }
        if (++i >= v.size())
            break;
        if (v[i] == '[') {
            // Termina en una letra o en otro símbolo entre @ y ~.
            for (++i; i < v.size() && !(v[i] >= '@' && v[i] <= '~'); ++i) { }
        } else if (v[i] == ']') {
            for (++i; i < v.size() && v[i] != '\a' && v[i] != '\x1b'; ++i) { }
            if (i < v.size() && v[i] == '\x1b')
                ++i;
        }
    }
    return s;
}

double texto::avanceFlatpak(std::string_view salida)
{
    const std::string s = sinEscapes(salida);
    // «Instalando 2/5… ███▌  45%  3,4 MB/s», o sin «2/5» si solo hay un paso.
    size_t p = s.rfind('%');
    while (p != std::string::npos) {
        size_t a = p;
        while (a > 0 && digito(s[a - 1]))
            --a;
        if (a < p && p - a <= 3) {
            const double parte = std::min(100, std::atoi(s.c_str() + a)) / 100.0;
            size_t i = a;
            while (i > 0 && !digito(s[i - 1]) && s[i - 1] != '\n' && s[i - 1] != '\r')
                --i;
            const size_t finTotal = i;
            while (i > 0 && digito(s[i - 1]))
                --i;
            if (i < finTotal && i > 1 && s[i - 1] == '/' && digito(s[i - 2])) {
                const int total = std::atoi(s.c_str() + i);
                size_t j = i - 1;
                while (j > 0 && digito(s[j - 1]))
                    --j;
                const int paso = std::atoi(s.c_str() + j);
                if (total > 0 && paso > 0 && paso <= total)
                    return (paso - 1 + parte) / total;
            }
            return parte;
        }
        if (p == 0)
            break;
        p = s.rfind('%', p - 1);
    }
    return -1;
}

std::string texto::ultimaLinea(std::string_view salida)
{
    std::string s = sinEscapes(salida);
    std::replace(s.begin(), s.end(), '\r', '\n');
    std::string ultima;
    for (const std::string& linea : partir(s, '\n')) {
        if (std::string l = recortar(linea); !l.empty())
            ultima = std::move(l);
    }
    for (const char* prefijo : {"error: ", "Error: "}) {
        if (ultima.starts_with(prefijo))
            ultima.erase(0, 7);
    }
    return ultima;
}

std::string texto::velocidadFlatpak(std::string_view salida)
{
    std::string s = sinEscapes(salida);
    for (size_t p; (p = s.find("\u00a0")) != std::string::npos;)
        s.replace(p, 2, " ");
    const size_t p = s.rfind('%');
    if (p == std::string::npos)
        return {};
    std::string v = s.substr(p + 1, s.find_first_of("\r\n", p) - p - 1);
    v = recortar(v);
    const size_t fin = v.find("/s");
    if (fin == std::string::npos || v.empty() || !digito(v[0]) || v.starts_with("0 "))
        return {};
    v.resize(fin + 2);
    std::replace(v.begin(), v.end(), '.', ',');
    return v;
}

bool texto::paqueteValido(std::string_view p)
{
    return p.size() >= 2 && p.size() < 200 && (digito(p[0]) || (p[0] >= 'a' && p[0] <= 'z'))
        && std::all_of(p.begin(), p.end(), [](char c) {
               return digito(c) || (c >= 'a' && c <= 'z') || c == '+' || c == '-' || c == '.';
           });
}

std::string texto::minusculas(std::string s)
{
    for (char& c : s) {
        if (c >= 'A' && c <= 'Z')
            c += 'a' - 'A';
    }
    return s;
}

std::string texto::plegar(std::string_view v)
{
    // De U+00C0 a U+00FF, que en UTF-8 son C3 80 a C3 BF.
    static constexpr char letras[] = "aaaaaaaceeeeiiiidnooooo*ouuuuypsaaaaaaaceeeeiiiidnooooo/ouuuuypy";
    std::string s;
    for (size_t i = 0; i < v.size(); ++i) {
        const auto c = static_cast<unsigned char>(v[i]);
        const auto sig = i + 1 < v.size() ? static_cast<unsigned char>(v[i + 1]) : 0;
        if (c == 0xC3 && sig >= 0x80 && sig <= 0xBF) {
            s += letras[sig - 0x80];
            ++i;
        } else {
            s += c >= 'A' && c <= 'Z' ? char(c + 'a' - 'A') : char(c);
        }
    }
    return s;
}
