#include "view/componentes.h"

#include <algorithm>
#include <cmath>

#include "ui/button.h"
#include "ui/scroll_view.h"

using namespace cutefish;
using ui::ColorId;

namespace componentes {

ui::LayoutHints ancho()
{
    ui::LayoutHints h;
    h.fillWidth = true;
    return h;
}

ui::LayoutHints todo()
{
    ui::LayoutHints h = ancho();
    h.fillHeight = true;
    return h;
}

ui::LayoutHints tamano(double ancho, double alto)
{
    ui::LayoutHints h;
    h.preferredWidth = ancho;
    h.preferredHeight = alto;
    return h;
}

ui::Label* rotulo(ui::View* padre, const std::string& contenido, int peso, ColorId color)
{
    auto* l = padre->addChild<ui::Label>(contenido);
    l->setWeight(peso);
    l->setColor(color);
    l->setLayoutHints(ancho());
    return l;
}

void vaciar(ui::View* padre)
{
    while (!padre->children().empty())
        padre->takeChild(padre->children().back().get());
}

ui::Column* desplazable(ui::View* padre)
{
    auto* vista = padre->addChild<ui::ScrollView>();
    vista->setLayoutHints(todo());
    auto* columna = vista->setContent<ui::Column>();
    columna->setMargins({24, 8, 24, 28});
    columna->setSpacing(14);
    return columna;
}

Tarjeta::Tarjeta()
{
    setMargins({12, 10, 12, 10});
    setSpacing(12);
}

void Tarjeta::paint(ui::Painter& painter)
{
    const ui::Theme& tema = ui::Theme::current();
    painter.fillRoundedRect(localRect(), tema.hugeRadius, tema.secondBackground, ui::themeCorners());
    if (m_encima && alPulsar)
        painter.fillRoundedRect(localRect(), tema.hugeRadius, tema.text.withAlpha(0.05), ui::themeCorners());
}

void Tarjeta::pointerEnter()
{
    m_encima = true;
    requestPaint();
}

void Tarjeta::pointerLeave()
{
    m_encima = false;
    requestPaint();
}

void Tarjeta::pointerRelease(const ui::PointerEvent& event)
{
    if (event.button == ui::MouseButton::Left && localRect().contains(event.position) && alPulsar)
        alPulsar();
}

Insignia::Insignia(const std::string& glifo, ui::Color color, double lado)
    : m_icono(addChild<ui::Icon>(glifo, lado * 0.56))
    , m_color(color)
    , m_lado(lado)
{
    m_icono->setColor(ui::Color::rgb(0xFFFFFF));
}

void Insignia::layout()
{
    const double lado = m_lado * 0.56;
    const ui::RectF r = localRect();
    m_icono->setGeometry({(r.width - lado) / 2, (r.height - lado) / 2, lado, lado});
}

void Insignia::paint(ui::Painter& painter)
{
    painter.fillRoundedRect(localRect(), m_lado * 0.27, m_color, ui::themeCorners());
}

ImagenRemota::ImagenRemota(const PedirImagen& pedir, const std::string& url, ui::SizeF medida, double radio,
                           bool recortar)
    : m_medida(medida)
    , m_radio(radio)
    , m_imagen(addChild<ui::ImageView>())
{
    m_imagen->setFillMode(recortar ? ui::ImageView::FillMode::PreserveAspectCrop
                                   : ui::ImageView::FillMode::PreserveAspectFit);
    m_imagen->setSourceSize(medida);
    if (recortar)
        m_imagen->setCornerRadius(radio);
    m_imagen->onStatusChanged = [this](auto) { requestPaint(); };
    if (url.starts_with('/'))
        m_imagen->setSource(url);
    else if (!url.empty() && pedir)
        m_pedido = pedir(url, [this](const std::string& archivo) { m_imagen->setSource(archivo); });
}

void ImagenRemota::layout() { m_imagen->setGeometry(localRect()); }

void ImagenRemota::paint(ui::Painter& painter)
{
    if (m_imagen->status() != ui::ImageView::Status::Ready)
        painter.fillRoundedRect(localRect(), m_radio, ui::Theme::current().text.withAlpha(0.06), ui::themeCorners());
}

IconoApp::IconoApp(const PedirImagen& pedir, const std::string& id, const std::string& url, double lado,
                   const std::string& tema)
    : m_lado(lado)
{
    if (!ui::themeIconPath(id, int(lado)).empty())
        addChild<ui::ThemeIcon>(id, lado);
    else if (url.empty() && tema.starts_with('/'))
        addChild<ui::ImageView>(tema)->setFillMode(ui::ImageView::FillMode::PreserveAspectFit);
    else if (url.empty() && !tema.empty() && !ui::themeIconPath(tema, int(lado)).empty())
        addChild<ui::ThemeIcon>(tema, lado);
    else if (url.empty())
        addChild<Insignia>("as-instaladas", ui::accent::grey, lado);
    else
        addChild<ImagenRemota>(pedir, url, ui::SizeF {lado, lado}, lado * 0.24, false);
}

NombreConFuente::NombreConFuente(const std::string& nombre, const std::string& fuente)
    : m_nombre(addChild<ui::Label>(nombre))
    , m_fuente(addChild<Etiqueta>(fuente))
{
    m_nombre->setWeight(600);
    setLayoutHints(ancho());
}

ui::SizeF NombreConFuente::sizeHint() const
{
    const ui::SizeF n = m_nombre->sizeHint();
    const ui::SizeF f = m_fuente->sizeHint();
    return {n.width + 6 + f.width, std::max(n.height, f.height)};
}

void NombreConFuente::layout()
{
    const ui::RectF r = localRect();
    const ui::SizeF n = m_nombre->sizeHint();
    const ui::SizeF f = m_fuente->sizeHint();
    const double w = std::max(0.0, std::min(std::ceil(n.width), r.width - f.width - 6));
    m_nombre->setGeometry({0, (r.height - n.height) / 2, w, n.height});
    m_fuente->setGeometry({w + 6, (r.height - f.height) / 2, f.width, f.height});
}

Etiqueta::Etiqueta(const std::string& texto)
{
    setMargins({6, 1, 6, 1});
    auto* l = addChild<ui::Label>(texto);
    l->setFontSize(10);
    l->setWeight(600);
    l->setColor(ColorId::DisabledText);
}

void Etiqueta::paint(ui::Painter& painter)
{
    painter.fillRoundedRect(localRect(), localRect().height / 2, ui::Theme::current().text.withAlpha(0.07));
}

void IconoApp::layout()
{
    for (const auto& hijo : children())
        hijo->setGeometry(localRect());
}

BotonEstado::BotonEstado()
    : m_texto(addChild<ui::Label>())
{
    m_texto->setWeight(600);
    m_texto->setTextAlignment(ui::Label::TextAlignment::Center);
    m_texto->setVerticallyCentered(true);
    setEstado({});
}

void BotonEstado::setEstado(const EstadoAppDto& estado)
{
    using Fase = EstadoAppDto::Fase;
    m_estado = estado;
    std::string t;
    ColorId color = ColorId::Text;
    switch (estado.fase) {
    case Fase::NoInstalada: t = "Obtener"; color = ColorId::Highlight; break;
    case Fase::Instalada: t = "Abrir"; break;
    case Fase::Actualizable: t = "Actualizar"; color = ColorId::HighlightedText; break;
    case Fase::EnCola: t = "En cola"; color = ColorId::DisabledText; break;
    case Fase::Trabajando:
        t = estado.avance < 0 ? "Preparando…" : std::to_string(int(estado.avance * 100)) + " %";
        break;
    case Fase::Cancelando: t = "Cancelando…"; color = ColorId::DisabledText; break;
    }
    m_texto->setText(t);
    m_texto->setColor(color);
    requestPaint();
}

void BotonEstado::layout() { m_texto->setGeometry(localRect()); }

void BotonEstado::paint(ui::Painter& painter)
{
    using Fase = EstadoAppDto::Fase;
    const ui::Theme& tema = ui::Theme::current();
    const ui::RectF r = localRect();
    const double radio = r.height / 2;
    if (m_estado.fase == Fase::Actualizable) {
        painter.fillRoundedRect(r, radio, m_encima ? tema.highlight.darker(1.1) : tema.highlight);
        return;
    }
    const bool pulsable = m_estado.fase == Fase::NoInstalada || m_estado.fase == Fase::Instalada;
    painter.fillRoundedRect(r, radio, tema.text.withAlpha(m_encima && pulsable ? 0.13 : 0.07));
    if (m_estado.fase == Fase::Trabajando && m_estado.avance > 0) {
        painter.save();
        painter.clip({0, 0, r.width * std::min(1.0, m_estado.avance), r.height});
        painter.fillRoundedRect(r, radio, tema.highlight.withAlpha(0.35));
        painter.restore();
    }
}

void BotonEstado::pointerEnter()
{
    m_encima = true;
    requestPaint();
}

void BotonEstado::pointerLeave()
{
    m_encima = false;
    requestPaint();
}

void BotonEstado::pointerRelease(const ui::PointerEvent& event)
{
    if (event.button == ui::MouseButton::Left && localRect().contains(event.position) && alPulsar)
        alPulsar();
}

Rejilla::Rejilla(double anchoMinimo, double alto, double espacio)
    : m_ancho(anchoMinimo)
    , m_alto(alto)
    , m_espacio(espacio)
{
    setLayoutHints(ancho());
}

int Rejilla::columnas(double ancho) const
{
    return std::max(1, int((ancho + m_espacio) / (m_ancho + m_espacio)));
}

double Rejilla::heightForWidth(double ancho) const
{
    const int n = int(children().size());
    const int c = columnas(ancho);
    const int filas = (n + c - 1) / c;
    return filas == 0 ? 0 : filas * m_alto + (filas - 1) * m_espacio;
}

void Rejilla::layout()
{
    const double total = localRect().width;
    const int c = columnas(total);
    const double w = (total - (c - 1) * m_espacio) / c;
    int i = 0;
    for (const auto& hijo : children()) {
        hijo->setGeometry({(i % c) * (w + m_espacio), (i / c) * (m_alto + m_espacio), w, m_alto});
        ++i;
    }
}

TarjetaApp::TarjetaApp(const AppDto& app, const AccionesApp& acciones)
    : m_app(app)
    , m_acciones(acciones)
{
    setName("app:" + app.id);
    addChild<IconoApp>(acciones.imagen, app.id, app.icono, 48, app.iconoTema);
    auto* textos = addChild<ui::Column>();
    textos->setLayoutHints(ancho());
    textos->setSpacing(2);
    const bool debian = origenDe(app.id) == Origen::Debian;
    if (debian || !app.alterna.empty()) {
        textos->addChild<NombreConFuente>(app.nombre, app.alterna.empty() ? fuenteDe(app.id) : "2 fuentes");
    } else {
        rotulo(textos, app.nombre, 600);
    }
    auto* resumen = rotulo(textos, app.resumen, 400, ColorId::DisabledText);
    resumen->setWrap(true);
    resumen->setMaximumLineCount(2);
    m_boton = addChild<BotonEstado>();
    m_boton->setName("boton:" + app.id);
    m_boton->alPulsar = [this] { m_acciones.accion(m_app); };
    alPulsar = [this] { m_acciones.abrirFicha(m_app); };
    refrescar();
}

void TarjetaApp::refrescar() { m_boton->setEstado(m_acciones.estado(m_app.id)); }

SeccionApps::SeccionApps(const std::string& titulo, const AccionesApp& acciones)
    : m_acciones(acciones)
{
    setLayoutHints(ancho());
    setSpacing(10);
    m_titulo = rotulo(this, titulo, 700);
    m_titulo->setFontSize(18);

    m_carga = addChild<ui::Row>();
    m_carga->setLayoutHints(ancho());
    m_carga->setMargins({0, 28, 0, 28});
    m_carga->addStretch();
    m_carga->addChild<ui::BusyIndicator>();
    m_carga->addStretch();

    m_error = addChild<ui::Column>();
    m_error->setLayoutHints(ancho());
    m_error->setMargins({0, 20, 0, 20});
    m_error->setSpacing(12);
    m_motivo = rotulo(m_error, {}, 400, ColorId::DisabledText);
    m_motivo->setWrap(true);
    m_motivo->setTextAlignment(ui::Label::TextAlignment::Center);
    auto* reintentar = m_error->addChild<ui::Button>("Reintentar");
    ui::LayoutHints centro;
    centro.alignment = ui::Alignment::Center;
    reintentar->setLayoutHints(centro);
    reintentar->onClicked = [this] {
        if (alReintentar)
            alReintentar();
    };

    m_vacio = rotulo(this, {}, 400, ColorId::DisabledText);
    m_vacio->setWrap(true);
    m_filtro = addChild<ui::SegmentedControl>(std::vector<std::string> {"Todas", "Flathub", "Debian"});
    m_filtro->setName("filtro");
    m_filtro->setLayoutHints(tamano(280, m_filtro->sizeHint().height));
    m_filtro->setVisible(false);
    m_filtro->onCurrentChanged = [this](int cual) { filtrar(cual); };
    m_rejilla = addChild<Rejilla>(300, 76, 10);
    m_mas = addChild<ui::Button>("Mostrar más");
    m_mas->setName("mostrar-mas");
    m_mas->setLayoutHints(centro);
    m_mas->onClicked = [this] { anadir(60); };
    mostrar(nullptr);
}

void SeccionApps::setTitulo(const std::string& titulo) { m_titulo->setText(titulo); }

void SeccionApps::mostrar(ui::View* cual)
{
    for (ui::View* v : std::initializer_list<ui::View*> {m_carga, m_error, m_vacio, m_rejilla})
        v->setVisible(v == cual);
    if (cual != m_rejilla) {
        m_mas->setVisible(false);
        if (cual != m_vacio)
            m_filtro->setVisible(false);
    }
}

void SeccionApps::setCargando() { mostrar(m_carga); }

void SeccionApps::setError(const std::string& mensaje)
{
    m_motivo->setText(mensaje);
    mostrar(m_error);
}

void SeccionApps::setApps(const std::vector<AppDto>& apps, const std::string& siVacio)
{
    m_todas = apps;
    m_vacio->setText(siVacio);
    // El filtro solo sirve si hay de las dos fuentes.
    bool flathub = false;
    bool debian = false;
    for (const AppDto& a : apps) {
        const bool deDebian = origenDe(a.id) == Origen::Debian;
        flathub = flathub || !deDebian;
        debian = debian || deDebian || !a.alterna.empty();
    }
    m_filtro->setCurrentIndex(0);
    filtrar(0);
    m_filtro->setVisible(flathub && debian);
}

void SeccionApps::filtrar(int cual)
{
    m_visibles.clear();
    for (AppDto a : m_todas) {
        const Origen pedido = cual == 2 ? Origen::Debian : Origen::Flathub;
        if (cual != 0 && origenDe(a.id) != pedido) {
            if (a.alterna.empty())
                continue;
            std::swap(a.id, a.alterna);
        }
        m_visibles.push_back(std::move(a));
    }
    m_tarjetas.clear();
    vaciar(m_rejilla);
    mostrar(m_visibles.empty() ? static_cast<ui::View*>(m_vacio) : m_rejilla);
    anadir(60);
}

void SeccionApps::anadir(size_t cuantas)
{
    const size_t fin = std::min(m_visibles.size(), m_tarjetas.size() + cuantas);
    for (size_t i = m_tarjetas.size(); i < fin; ++i)
        m_tarjetas.push_back(m_rejilla->addChild<TarjetaApp>(m_visibles[i], m_acciones));
    m_mas->setVisible(fin < m_visibles.size());
    m_mas->setText("Mostrar más (" + std::to_string(m_visibles.size() - fin) + ")");
    requestLayout();
}

void SeccionApps::refrescar()
{
    for (TarjetaApp* t : m_tarjetas)
        t->refrescar();
}

} // namespace componentes
