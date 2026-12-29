#include "util/texto.h"
#include "view/paginas.h"

#include "ui/path.h"

using namespace cutefish;
using namespace componentes;
using ui::ColorId;

namespace {

// La app más popular, en grande.
class Destacada : public Tarjeta
{
protected:
    void paint(ui::Painter& painter) override
    {
        const ui::RectF r = localRect();
        ui::LinearGradient g;
        g.start = {0, 0};
        g.end = {r.width, r.height};
        g.stops = {{0, ui::accent::blue}, {1, ui::accent::purple}};
        painter.fillRoundedRect(r, ui::Theme::current().hugeRadius, g, ui::themeCorners());
    }
};

} // namespace

PaginaInicio::PaginaInicio(const std::string& usuario, const AccionesApp& acciones)
    : m_acciones(acciones)
{
    // Solo el primer nombre: «Buenas noches, Ricardo».
    m_usuario = usuario.substr(0, usuario.find(' '));
    if (!m_usuario.empty() && m_usuario[0] >= 'a' && m_usuario[0] <= 'z')
        m_usuario[0] -= 'a' - 'A';
    auto* c = desplazable(this);

    auto* arriba = c->addChild<ui::Row>();
    arriba->setLayoutHints(ancho());
    auto* textos = arriba->addChild<ui::Column>();
    textos->setLayoutHints(ancho());
    textos->setSpacing(2);
    m_fecha = rotulo(textos, {}, 500, ColorId::DisabledText);
    m_saludo = rotulo(textos, {}, 700);
    m_saludo->setName("saludo");
    m_saludo->setFontSize(28);
    m_hora = arriba->addChild<ui::Label>();
    m_hora->setFontSize(34);
    m_hora->setWeight(300);
    m_hora->setFontFeatures({{"tnum", 1}});

    m_hueco = c->addChild<ui::Column>();
    m_hueco->setLayoutHints(ancho());
    m_hueco->setVisible(false);
    m_populares = c->addChild<SeccionApps>("Populares en Flathub", acciones);
    m_tendencia = c->addChild<SeccionApps>("En tendencia", acciones);

    m_reloj.setSingleShot(true);
    m_reloj.onTimeout = [this] { actualizarHora(); };
    actualizarHora();
}

void PaginaInicio::actualizarHora()
{
    const std::time_t ahora = std::time(nullptr);
    std::tm t {};
    localtime_r(&ahora, &t);
    ponerHora(t);
    // Despierta justo al cambiar el minuto.
    m_reloj.start(std::chrono::milliseconds((60 - t.tm_sec % 60) * 1000 + 50));
}

void PaginaInicio::ponerHora(const std::tm& t)
{
    const std::string saludo = texto::saludo(t.tm_hour);
    m_saludo->setText(m_usuario.empty() ? saludo : saludo + ", " + m_usuario);
    m_fecha->setText(texto::fecha(t));
    m_hora->setText(texto::hora(t));
}

void PaginaInicio::setDestacada(const AppDto& app)
{
    vaciar(m_hueco);
    m_destacada = app.id;
    auto* t = m_hueco->addChild<Destacada>();
    t->setName("destacada");
    t->setLayoutHints(ancho());
    t->setMargins({20, 18, 20, 18});
    t->setSpacing(18);
    t->addChild<IconoApp>(m_acciones.imagen, app.id, app.icono, 84, app.iconoTema);
    auto* textos = t->addChild<ui::Column>();
    textos->setLayoutHints(ancho());
    textos->setSpacing(3);
    const ui::Color blanco = ui::Color::rgb(0xFFFFFF);
    auto* etiqueta = rotulo(textos, "LA MÁS POPULAR", 700);
    etiqueta->setFontSize(11);
    etiqueta->setColor(blanco.withAlpha(0.75));
    auto* nombre = rotulo(textos, app.nombre, 700);
    nombre->setFontSize(22);
    nombre->setColor(blanco);
    auto* resumen = rotulo(textos, app.resumen);
    resumen->setWrap(true);
    resumen->setMaximumLineCount(2);
    resumen->setColor(blanco.withAlpha(0.9));

    // El botón sobre una placa clara, para que se lea sobre el degradado.
    class Placa : public ui::Column
    {
    protected:
        void paint(ui::Painter& p) override
        {
            p.fillRoundedRect(localRect(), localRect().height / 2, ui::Theme::current().background);
        }
    };
    m_boton = t->addChild<Placa>()->addChild<BotonEstado>();
    m_boton->alPulsar = [this, app] { m_acciones.accion(app); };
    t->alPulsar = [this, app] { m_acciones.abrirFicha(app); };
    m_hueco->setVisible(true);
    refrescar();
}

void PaginaInicio::refrescar()
{
    if (m_boton)
        m_boton->setEstado(m_acciones.estado(m_destacada));
    m_populares->refrescar();
    m_tendencia->refrescar();
}
