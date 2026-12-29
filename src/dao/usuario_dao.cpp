#include "dao/usuario_dao.h"

#include <pwd.h>
#include <unistd.h>

std::string usuario_dao::nombre()
{
    const passwd* cuenta = getpwuid(getuid());
    if (!cuenta)
        return {};
    // El campo gecos es "Nombre,oficina,teléfono,...".
    std::string completo = cuenta->pw_gecos ? cuenta->pw_gecos : "";
    completo = completo.substr(0, completo.find(','));
    return completo.empty() ? cuenta->pw_name : completo;
}
