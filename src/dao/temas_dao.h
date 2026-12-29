#pragma once

#include <string>
#include <vector>

#include "dto/resultado.h"
#include "dto/tema.h"

// Los temas de github.com/cutefishos/looks. Bloquea; se llama desde otro hilo, de uno en uno.
class TemasDao
{
public:
    virtual ~TemasDao() = default;
    // Los publicados y los bajados. Sin red llegan los bajados, con un aviso.
    virtual RespuestaDto<TemasDto> lista() = 0;
    // Lo baja si falta o hay una versión nueva, y lo pone.
    virtual ResultadoDto aplicar(const TemaDto& tema) = 0;
    // El aspecto original de Cutefish.
    virtual ResultadoDto original() = 0;
    // Borra lo bajado; si estaba puesto, vuelve al original.
    virtual ResultadoDto quitar(const TemaDto& tema) = 0;
};

class TemasGithubDao : public TemasDao
{
public:
    // Donde los busca Cutefish: ~/.local/share/cutefish/looks
    explicit TemasGithubDao(std::string carpeta);
    RespuestaDto<TemasDto> lista() override;
    ResultadoDto aplicar(const TemaDto& tema) override;
    ResultadoDto original() override;
    ResultadoDto quitar(const TemaDto& tema) override;

    // «autor/nombre», sin nada que saque de la carpeta.
    static bool idValido(const std::string& id);
    static std::vector<TemaDto> leerIndice(const std::string& json);
    // Un icono: solo dibujo, sin nada que se ejecute o se cargue de fuera.
    static bool iconoValido(const std::string& ruta, const std::string& svg);

protected:
    // Lo que sale del equipo, para poder probar el resto sin ello.
    virtual RespuestaDto<std::string> pedir(const std::string& url);
    virtual bool activo(std::string& id);
    virtual bool poner(const std::string& id);

private:
    ResultadoDto bajar(const TemaDto& tema);
    std::string m_carpeta;
};
