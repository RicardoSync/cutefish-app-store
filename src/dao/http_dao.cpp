#include "dao/http_dao.h"

#include <algorithm>
#include <filesystem>
#include <vector>

#include "util/orden.h"

namespace {

std::vector<std::string> curl(const std::string& url, int segundos = 30)
{
    // -q: sin el ~/.curlrc de la cuenta.
    return {"curl", "-q", "--silent", "--fail", "--location", "--proto", "=https", "--proto-redir", "=https",
            "--connect-timeout", "10", "--max-time", std::to_string(segundos), "--compressed", "--url", url};
}

std::string motivo(int codigo, const std::string& quien)
{
    switch (codigo) {
    case 5: case 6: case 7: return "No hay conexión con " + quien + ". Revisa tu internet.";
    case 22: return quien + " no pudo responder. Inténtalo más tarde.";
    case 28: return quien + " tardó demasiado en responder.";
    default: return "No se pudo consultar " + quien + ".";
    }
}

} // namespace

RespuestaDto<std::string> http_dao::pedir(const std::string& url, const std::string& json,
                                         const std::string& quien)
{
    auto orden = curl(url);
    if (!json.empty())
        orden.insert(orden.end(), {"--header", "Content-Type: application/json", "--data-binary", "@-"});
    auto s = orden::ejecutar(orden, std::chrono::seconds(35), json);
    if (s.codigo != 0)
        return {{}, motivo(s.codigo, quien)};
    return {std::move(s.texto), {}};
}

bool http_dao::descargar(const std::string& url, const std::string& archivo, int segundos)
{
    auto orden = curl(url, segundos);
    orden.insert(orden.end(), {"--max-filesize", "20000000", "--output", archivo});
    return orden::ejecutar(orden, std::chrono::seconds(segundos + 5)).codigo == 0;
}

ResultadoDto http_dao::descargarGrande(const std::string& url, const std::string& archivo, int64_t bytes,
                                       const AlAvanzar& alAvanzar, const std::atomic<bool>& cancelar)
{
    alAvanzar(bytes > 0 ? 0 : -1, "Descargando");
    // Con su barra puesta, curl escribe algo a cada rato; el avance real es lo que ya hay en el disco.
    const auto s = orden::enTerminal({"curl", "-q", "--progress-bar", "--fail", "--location", "--proto", "=https",
                                      "--proto-redir", "=https", "--connect-timeout", "10", "--max-time", "900",
                                      "--max-filesize", "300000000", "--output", archivo, "--url", url},
                                     [&](std::string_view) {
                                         std::error_code e;
                                         const auto hay = std::filesystem::file_size(archivo, e);
                                         if (!e && bytes > 0)
                                             alAvanzar(std::min(1.0, double(hay) / double(bytes)), "Descargando");
                                     }, cancelar);
    if (cancelar)
        return {false, {}, true};
    if (s.codigo != 0)
        return {false, motivo(s.codigo, "GitHub")};
    return {};
}
