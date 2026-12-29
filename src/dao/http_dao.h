#pragma once

#include <string>

#include "dao/gestor_dao.h"
#include "dto/resultado.h"

// Peticiones con curl, solo por https. Bloquea.
namespace http_dao {

RespuestaDto<std::string> pedir(const std::string& url, const std::string& json = {},
                                const std::string& quien = "Flathub");
bool descargar(const std::string& url, const std::string& archivo, int segundos = 30);

// Con avance de 0 a 1 según `bytes`, y se puede cancelar.
ResultadoDto descargarGrande(const std::string& url, const std::string& archivo, int64_t bytes, const AlAvanzar& alAvanzar,
                             const std::atomic<bool>& cancelar);

} // namespace http_dao
