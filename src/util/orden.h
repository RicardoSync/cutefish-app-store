#pragma once

#include <atomic>
#include <chrono>
#include <functional>
#include <string>
#include <string_view>
#include <vector>

// Ejecuta programas y espera a que terminen. Bloquea: solo desde un segundo hilo.
namespace orden {

struct Salida
{
    int codigo = -1;
    std::string texto;
    std::string error;
};

Salida ejecutar(const std::vector<std::string>& orden, std::chrono::seconds limite, const std::string& entrada = {});

// La app se cierra: corta lo que esté ejecutando `ejecutar` y lo que venga.
void cerrar();

// Dentro de una terminal simulada, que es como flatpak enseña su avance.
// `alEscribir` recibe lo último que pintó. Al poner `cancelar` en true, lo interrumpe.
Salida enTerminal(const std::vector<std::string>& orden, const std::function<void(std::string_view)>& alEscribir,
                  const std::atomic<bool>& cancelar);

} // namespace orden
