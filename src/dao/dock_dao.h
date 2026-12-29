#pragma once

// El icono de la app en el dock: un contador y una barra de avance.
class DockDao
{
public:
    virtual ~DockDao() = default;
    // `avance` negativo quita la barra.
    virtual void mostrar(int contador, double avance) = 0;
};

// Con la señal com.canonical.Unity.LauncherEntry, que escucha el dock de Cutefish.
class DockDbusDao : public DockDao
{
public:
    void mostrar(int contador, double avance) override;
};
