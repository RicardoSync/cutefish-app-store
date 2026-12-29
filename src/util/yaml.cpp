#include "util/yaml.h"

#include <cstdint>
#include <cstdlib>

namespace {

struct Linea
{
    size_t sangria;
    std::string_view texto; // sin la sangría; vacío en las líneas en blanco
};

void utf8(std::string& s, uint32_t c)
{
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
        s += char(0xF0 | (c >> 18 & 7));
        s += char(0x80 | (c >> 12 & 0x3F));
        s += char(0x80 | (c >> 6 & 0x3F));
        s += char(0x80 | (c & 0x3F));
    }
}

class Lector
{
public:
    Lector(std::string_view doc, const std::function<bool(std::string_view, std::string_view)>& omitir)
        : m_omitir(omitir)
    {
        while (!doc.empty()) {
            const size_t fin = doc.find('\n');
            std::string_view l = doc.substr(0, fin);
            doc.remove_prefix(fin == std::string_view::npos ? doc.size() : fin + 1);
            const size_t s = l.find_first_not_of(' ');
            m_lineas.push_back(s == std::string_view::npos ? Linea {0, {}} : Linea {s, l.substr(s)});
        }
    }

    // Los elementos que empiezan justo en esa sangría.
    void bloque(size_t sangria, yaml::Nodo& nodo)
    {
        saltarVacias();
        if (fin())
            return;
        const bool lista = esElemento(m_lineas[m_i].texto);
        while (saltarVacias(), !fin()) {
            Linea& l = m_lineas[m_i];
            if (l.sangria != sangria || esElemento(l.texto) != lista)
                break;
            if (lista)
                elemento(l, sangria, nodo);
            else if (!par(l, sangria, nodo))
                ++m_i;
        }
        // Lo más metido que nadie reclamó.
        while (!fin() && (m_lineas[m_i].texto.empty() || m_lineas[m_i].sangria > sangria))
            ++m_i;
    }

private:
    bool fin() const { return m_i >= m_lineas.size(); }
    void saltarVacias()
    {
        while (!fin() && m_lineas[m_i].texto.empty())
            ++m_i;
    }
    static bool esElemento(std::string_view t) { return t == "-" || t.starts_with("- "); }

    // Dónde acaba la clave de «clave: valor», o npos si no es eso.
    static size_t finClave(std::string_view t)
    {
        size_t i = 0;
        if (!t.empty() && (t[0] == '"' || t[0] == '\'')) {
            i = t.find(t[0], 1);
            if (i == std::string_view::npos)
                return i;
            ++i;
            return i < t.size() && t[i] == ':' && (i + 1 == t.size() || t[i + 1] == ' ') ? i : std::string_view::npos;
        }
        for (; i < t.size(); ++i) {
            if (t[i] == ':' && (i + 1 == t.size() || t[i + 1] == ' '))
                return i;
        }
        return std::string_view::npos;
    }

    void elemento(Linea& l, size_t sangria, yaml::Nodo& nodo)
    {
        yaml::Nodo& hijo = nodo.hijos.emplace_back();
        std::string_view resto = l.texto.substr(1);
        const size_t s = resto.find_first_not_of(' ');
        if (s == std::string_view::npos) {
            ++m_i;
            dentro(sangria, hijo);
            return;
        }
        resto.remove_prefix(s);
        if (esElemento(resto) || finClave(resto) != std::string_view::npos) {
            // «- clave: valor» abre una tabla en la misma línea.
            l = {sangria + 1 + s, resto};
            const std::string clave = nodo.clave;
            hijo.clave = clave;
            bloque(l.sangria, hijo);
            hijo.clave.clear();
        } else {
            valor(resto, sangria, hijo);
        }
    }

    bool par(const Linea& l, size_t sangria, yaml::Nodo& nodo)
    {
        const size_t p = finClave(l.texto);
        if (p == std::string_view::npos)
            return false;
        std::string_view clave = l.texto.substr(0, p);
        if (clave.size() > 1 && (clave[0] == '"' || clave[0] == '\''))
            clave = clave.substr(1, clave.size() - 2);
        if (m_omitir && m_omitir(nodo.clave, clave)) {
            ++m_i;
            while (!fin() && (m_lineas[m_i].texto.empty() || m_lineas[m_i].sangria > sangria
                              || (m_lineas[m_i].sangria == sangria && esElemento(m_lineas[m_i].texto))))
                ++m_i;
            return true;
        }
        std::string_view resto = l.texto.substr(p + 1);
        const size_t s = resto.find_first_not_of(' ');
        yaml::Nodo& hijo = nodo.hijos.emplace_back();
        hijo.clave = clave;
        if (s == std::string_view::npos) {
            ++m_i;
            dentro(sangria, hijo);
        } else {
            valor(resto.substr(s), sangria, hijo);
        }
        return true;
    }

    // Lo que cuelga de una clave sin valor en su línea.
    void dentro(size_t sangria, yaml::Nodo& hijo)
    {
        saltarVacias();
        if (fin())
            return;
        const Linea l = m_lineas[m_i];
        const bool elem = esElemento(l.texto);
        if (l.sangria < sangria || (l.sangria == sangria && (!elem || hijo.clave.empty())))
            return;
        if (elem || finClave(l.texto) != std::string_view::npos)
            bloque(l.sangria, hijo);
        else
            valor(l.texto, sangria, hijo);
    }

    void valor(std::string_view primero, size_t sangria, yaml::Nodo& hijo)
    {
        std::string& s = hijo.texto;
        ++m_i;
        const auto sigue = [&] { return !fin() && (m_lineas[m_i].texto.empty() || m_lineas[m_i].sangria > sangria); };
        if (primero[0] == '|' || primero[0] == '>') {
            const char union_ = primero[0] == '|' ? '\n' : ' ';
            for (; sigue(); ++m_i) {
                const std::string_view t = m_lineas[m_i].texto;
                if (t.empty())
                    s += '\n';
                else
                    (s.empty() || s.back() == '\n' ? s : s += union_) += t;
            }
            while (!s.empty() && s.back() == '\n')
                s.pop_back();
            return;
        }
        if (primero[0] == '"' || primero[0] == '\'') {
            entreComillas(primero, s, sigue);
            return;
        }
        s = primero;
        for (; sigue(); ++m_i) {
            const std::string_view t = m_lineas[m_i].texto;
            if (t.empty())
                s += '\n';
            else
                (s.back() == '\n' ? s : s += ' ') += t;
        }
        while (!s.empty() && (s.back() == '\n' || s.back() == ' '))
            s.pop_back();
    }

    template<typename Sigue>
    void entreComillas(std::string_view t, std::string& s, const Sigue& sigue)
    {
        const char comilla = t[0];
        t.remove_prefix(1);
        while (true) {
            bool pegada = false;
            for (size_t i = 0; i < t.size(); ++i) {
                const char c = t[i];
                if (c == comilla) {
                    if (comilla == '\'' && i + 1 < t.size() && t[i + 1] == '\'') {
                        s += '\'';
                        ++i;
                        continue;
                    }
                    return;
                }
                if (c != '\\' || comilla == '\'') {
                    s += c;
                    continue;
                }
                if (++i >= t.size()) {
                    pegada = true; // la línea sigue abajo sin espacio
                    break;
                }
                const size_t cifras = t[i] == 'x' ? 2 : t[i] == 'u' ? 4 : t[i] == 'U' ? 8 : 0;
                if (cifras) {
                    utf8(s, uint32_t(std::strtoul(std::string(t.substr(i + 1, cifras)).c_str(), nullptr, 16)));
                    i += cifras;
                } else if (t[i] == '_') {
                    utf8(s, 0xA0);
                } else {
                    s += t[i] == 'n' || t[i] == 'N' || t[i] == 'L' || t[i] == 'P' ? '\n' : t[i] == 't' ? '\t' : t[i] == 'r' ? '\r' : t[i];
                }
            }
            if (!sigue())
                return;
            bool vacias = false;
            for (; sigue() && m_lineas[m_i].texto.empty(); ++m_i) {
                s += '\n';
                vacias = true;
            }
            if (!sigue())
                return;
            if (!pegada && !vacias)
                s += ' ';
            t = m_lineas[m_i++].texto;
        }
    }

    std::vector<Linea> m_lineas;
    size_t m_i = 0;
    const std::function<bool(std::string_view, std::string_view)>& m_omitir;
};

} // namespace

const yaml::Nodo& yaml::Nodo::operator[](std::string_view cual) const
{
    static const Nodo nada;
    for (const Nodo& n : hijos) {
        if (n.clave == cual)
            return n;
    }
    return nada;
}

yaml::Nodo yaml::leer(std::string_view documento, const std::function<bool(std::string_view, std::string_view)>& omitir)
{
    Nodo raiz;
    Lector(documento, omitir).bloque(0, raiz);
    return raiz;
}
