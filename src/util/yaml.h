#pragma once

#include <functional>
#include <string>
#include <string_view>
#include <vector>

// Lo justo de YAML para leer los catálogos AppStream de Debian (DEP-11):
// tablas, listas y textos en bloque, entre comillas o seguidos.
namespace yaml {

struct Nodo
{
    std::string clave; // vacía en los elementos de una lista
    std::string texto;
    std::vector<Nodo> hijos;
    // Un nodo vacío si no está.
    const Nodo& operator[](std::string_view clave) const;
};

// `omitir` evita leer lo que no interesa, como los demás idiomas.
Nodo leer(std::string_view documento, const std::function<bool(std::string_view padre, std::string_view clave)>& omitir = {});

} // namespace yaml
