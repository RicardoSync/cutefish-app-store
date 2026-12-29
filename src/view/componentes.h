#pragma once

#include <functional>
#include <string>
#include <vector>

#include "base/thread_pool.h"
#include "dto/app.h"
#include "dto/estado_app.h"
#include "ui/color_id.h"
#include "ui/event.h"
#include "ui/icon.h"
#include "ui/image_view.h"
#include "ui/label.h"
#include "ui/layout.h"
#include "ui/painter.h"
#include "ui/button.h"
#include "ui/progress_bar.h"
#include "ui/segmented_control.h"
#include "ui/theme.h"

// Piezas que comparten las páginas.
namespace componentes {

// Consigue una imagen de internet en otro hilo y entrega su archivo (vacío si
// no se pudo). Mientras viva el Job, la respuesta sigue en camino.
using PedirImagen = std::function<cutefish::base::Job(const std::string& url,
                                                      std::function<void(const std::string& archivo)> alLlegar)>;

cutefish::ui::LayoutHints ancho();
cutefish::ui::LayoutHints todo();
cutefish::ui::LayoutHints tamano(double ancho, double alto);
cutefish::ui::Label* rotulo(cutefish::ui::View* padre, const std::string& contenido, int peso = 400,
                           cutefish::ui::ColorId color = cutefish::ui::ColorId::Text);
void vaciar(cutefish::ui::View* padre);
// Columna con desplazamiento que llena la página.
cutefish::ui::Column* desplazable(cutefish::ui::View* padre);

// Fila con fondo de tarjeta que se puede pulsar.
class Tarjeta : public cutefish::ui::Row
{
public:
    Tarjeta();
    std::function<void()> alPulsar;
    bool acceptsPointer() const override { return bool(alPulsar); }

protected:
    void paint(cutefish::ui::Painter& painter) override;
    void pointerEnter() override;
    void pointerLeave() override;
    void pointerRelease(const cutefish::ui::PointerEvent& event) override;

private:
    bool m_encima = false;
};

// Icono blanco sobre un cuadrado redondeado de color.
class Insignia : public cutefish::ui::View
{
public:
    Insignia(const std::string& glifo, cutefish::ui::Color color, double lado);
    cutefish::ui::SizeF sizeHint() const override { return {m_lado, m_lado}; }

protected:
    void layout() override;
    void paint(cutefish::ui::Painter& painter) override;

private:
    cutefish::ui::Icon* m_icono;
    cutefish::ui::Color m_color;
    double m_lado;
};

// Una imagen de internet, con un hueco gris mientras llega.
class ImagenRemota : public cutefish::ui::View
{
public:
    ImagenRemota(const PedirImagen& pedir, const std::string& url, cutefish::ui::SizeF medida, double radio,
                 bool recortar);
    cutefish::ui::SizeF sizeHint() const override { return m_medida; }

protected:
    void layout() override;
    void paint(cutefish::ui::Painter& painter) override;

private:
    cutefish::ui::SizeF m_medida;
    double m_radio;
    cutefish::ui::ImageView* m_imagen;
    cutefish::base::Job m_pedido;
};

// El icono de una app: el instalado si existe, y si no el de internet.
class IconoApp : public cutefish::ui::View
{
public:
    IconoApp(const PedirImagen& pedir, const std::string& id, const std::string& url, double lado,
             const std::string& tema = {});
    cutefish::ui::SizeF sizeHint() const override { return {m_lado, m_lado}; }

protected:
    void layout() override;

private:
    double m_lado;
};

// La fuente de una app, en una pastilla pequeña.
class Etiqueta : public cutefish::ui::Row
{
public:
    explicit Etiqueta(const std::string& texto);

protected:
    void paint(cutefish::ui::Painter& painter) override;
};

// El nombre y, pegada a él, su fuente. Si no cabe, se recorta el nombre.
class NombreConFuente : public cutefish::ui::View
{
public:
    NombreConFuente(const std::string& nombre, const std::string& fuente);
    cutefish::ui::SizeF sizeHint() const override;
    double heightForWidth(double) const override { return sizeHint().height; }

protected:
    void layout() override;

private:
    cutefish::ui::Label* m_nombre;
    Etiqueta* m_fuente;
};

// La píldora Obtener / Abrir / Actualizar, que también enseña el avance.
class BotonEstado : public cutefish::ui::View
{
public:
    BotonEstado();
    void setEstado(const EstadoAppDto& estado);
    const EstadoAppDto& estado() const { return m_estado; }
    std::function<void()> alPulsar;
    cutefish::ui::SizeF sizeHint() const override { return {104, 28}; }
    bool acceptsPointer() const override { return true; }

protected:
    void layout() override;
    void paint(cutefish::ui::Painter& painter) override;
    void pointerEnter() override;
    void pointerLeave() override;
    void pointerRelease(const cutefish::ui::PointerEvent& event) override;

private:
    EstadoAppDto m_estado;
    cutefish::ui::Label* m_texto;
    bool m_encima = false;
};

// Celdas del mismo tamaño, tantas por fila como quepan.
class Rejilla : public cutefish::ui::View
{
public:
    Rejilla(double anchoMinimo, double alto, double espacio);
    cutefish::ui::SizeF sizeHint() const override { return {m_ancho, heightForWidth(m_ancho)}; }
    double heightForWidth(double ancho) const override;

protected:
    void layout() override;

private:
    int columnas(double ancho) const;
    double m_ancho;
    double m_alto;
    double m_espacio;
};

// Lo que una tarjeta de app puede pedir al controlador.
struct AccionesApp
{
    PedirImagen imagen;
    std::function<EstadoAppDto(const std::string& id)> estado;
    std::function<void(const AppDto&)> abrirFicha;
    // Obtener, abrir o actualizar, según el estado.
    std::function<void(const AppDto&)> accion;
    // Lo mismo sin mirar si está instalada desde la otra fuente.
    std::function<EstadoAppDto(const std::string& id)> estadoExacto;
    std::function<void(const AppDto&)> accionExacta;
};

class TarjetaApp : public Tarjeta
{
public:
    TarjetaApp(const AppDto& app, const AccionesApp& acciones);
    void refrescar();

private:
    AppDto m_app;
    const AccionesApp& m_acciones;
    BotonEstado* m_boton;
};

// Título, filtro por fuente y rejilla de apps, con sus avisos de carga, de error y de vacío.
class SeccionApps : public cutefish::ui::Column
{
public:
    SeccionApps(const std::string& titulo, const AccionesApp& acciones);
    void setTitulo(const std::string& titulo);
    void setCargando();
    void setError(const std::string& mensaje);
    void setApps(const std::vector<AppDto>& apps, const std::string& siVacio = {});
    void refrescar();
    std::function<void()> alReintentar;

private:
    void mostrar(cutefish::ui::View* cual);
    void filtrar(int cual);
    void anadir(size_t cuantas);
    const AccionesApp& m_acciones;
    cutefish::ui::Label* m_titulo;
    cutefish::ui::Row* m_carga;
    cutefish::ui::Column* m_error;
    cutefish::ui::Label* m_motivo;
    cutefish::ui::Label* m_vacio;
    cutefish::ui::SegmentedControl* m_filtro;
    Rejilla* m_rejilla;
    cutefish::ui::Button* m_mas;
    std::vector<AppDto> m_todas;
    std::vector<AppDto> m_visibles; // las que pasan el filtro
    std::vector<TarjetaApp*> m_tarjetas;
};

} // namespace componentes
