#pragma once

#include <cstdint>
#include <ctime>
#include <string>
#include <string_view>
#include <vector>

namespace texto {

// Un identificador de Flatpak (o id/arquitectura/rama) que se puede pasar a
// una orden sin que se confunda con una opción.
bool idValido(std::string_view id);
// Un nombre de paquete de Debian que se puede pasar a una orden.
bool paqueteValido(std::string_view paquete);
std::string minusculas(std::string s);
// Minúsculas y sin acentos, para buscar.
std::string plegar(std::string_view s);
std::string recortar(std::string_view s);
std::vector<std::string> partir(std::string_view s, char separador);
// La descripción de AppStream (HTML sencillo) como texto con párrafos y viñetas.
std::string sinHtml(std::string_view html);
std::string tamano(int64_t bytes);
std::string cantidad(int64_t n); // 1.234.567
std::string saludo(int hora);
std::string fecha(const std::tm& t); // lunes, 28 de diciembre
std::string hora(const std::tm& t);  // 20:59

// El avance total, de 0 a 1, según lo último que pintó flatpak en su terminal;
// negativo si todavía no hay ninguno. Solo mira números, así que sirve en
// cualquier idioma.
double avanceFlatpak(std::string_view salida);
// La velocidad que pinta junto a él («3,4 MB/s»), o vacío.
std::string velocidadFlatpak(std::string_view salida);
// Sin colores ni movimientos del cursor.
std::string sinEscapes(std::string_view salida);
// La última línea con texto: donde flatpak explica qué falló.
std::string ultimaLinea(std::string_view salida);

} // namespace texto
