#include "util/orden.h"

#include <cerrno>
#include <csignal>
#include <poll.h>
#include <pty.h>
#include <sys/wait.h>
#include <unistd.h>

#include "base/event_loop.h"
#include "base/paths.h"
#include "base/process.h"

using namespace cutefish;

static std::atomic<bool> cerrando = false;

void orden::cerrar() { cerrando = true; }

orden::Salida orden::ejecutar(const std::vector<std::string>& orden, std::chrono::seconds limite,
                              const std::string& entrada)
{
    Salida s;
    // Un bucle propio: el de la interfaz es de otro hilo.
    base::EventLoop bucle;
    base::Process proceso(&bucle);
    proceso.setStandardInput(entrada);
    proceso.onFinished = [&](int codigo, bool roto) { s.codigo = roto ? -1 : codigo; };
    if (!proceso.start(orden.front(), {orden.begin() + 1, orden.end()})) {
        s.error = "No se pudo iniciar " + orden.front();
        return s;
    }
    const auto fin = std::chrono::steady_clock::now() + limite;
    while (!proceso.waitForFinished(std::chrono::milliseconds(100))) {
        if (cerrando || std::chrono::steady_clock::now() > fin) {
            s.error = "Tardó demasiado en responder";
            break; // al salir, Process lo termina
        }
    }
    s.texto = proceso.standardOutput();
    if (s.error.empty())
        s.error = proceso.standardError();
    return s;
}

orden::Salida orden::enTerminal(const std::vector<std::string>& orden,
                                const std::function<void(std::string_view)>& alEscribir,
                                const std::atomic<bool>& cancelar)
{
    Salida s;
    const std::string programa = base::paths::findExecutable(orden.front());
    if (programa.empty()) {
        s.error = "No se encontró " + orden.front();
        return s;
    }
    // Todo listo antes de fork(): con varios hilos, el hijo solo puede hacer execv.
    std::vector<char*> argumentos;
    for (const std::string& a : orden)
        argumentos.push_back(const_cast<char*>(a.c_str()));
    argumentos.push_back(nullptr);
    winsize medida {40, 160, 0, 0};
    int fd = -1;
    const pid_t pid = forkpty(&fd, nullptr, nullptr, &medida);
    if (pid < 0) {
        s.error = "No se pudo iniciar " + orden.front();
        return s;
    }
    if (pid == 0) {
        execv(programa.c_str(), argumentos.data());
        _exit(127);
    }

    int avisos = 0;
    auto ultimoAviso = std::chrono::steady_clock::now();
    char trozo[4096];
    while (true) {
        if (cancelar && avisos < 3) {
            const auto ahora = std::chrono::steady_clock::now();
            if (avisos == 0 || ahora - ultimoAviso > std::chrono::seconds(4)) {
                ::kill(pid, avisos == 0 ? SIGINT : avisos == 1 ? SIGTERM : SIGKILL);
                ++avisos;
                ultimoAviso = ahora;
            }
        }
        pollfd p {fd, POLLIN, 0};
        const int listo = poll(&p, 1, 200);
        if (listo < 0 && errno != EINTR)
            break;
        if (listo <= 0)
            continue;
        const ssize_t n = read(fd, trozo, sizeof trozo);
        if (n < 0 && errno == EINTR)
            continue;
        if (n <= 0)
            break; // al salir el programa, la terminal da error de lectura
        s.texto.append(trozo, size_t(n));
        if (s.texto.size() > 16384)
            s.texto.erase(0, s.texto.size() - 8192);
        const std::string_view todo = s.texto;
        alEscribir(todo.substr(todo.size() > 2048 ? todo.size() - 2048 : 0));
    }
    close(fd);
    int estado = 0;
    while (waitpid(pid, &estado, 0) < 0 && errno == EINTR) { }
    s.codigo = WIFEXITED(estado) ? WEXITSTATUS(estado) : -1;
    return s;
}
