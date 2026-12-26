#include "Theme.h"

#include <QCoreApplication>
#include <QApplication>
#include <QPalette>

#include <cmath>

namespace Theme {

namespace {

// Documento 8 §3.1. Las gráficas usan Okabe-Ito sobre el tema oscuro y una
// variante oscurecida sobre el claro (≥ 3:1 sobre la superficie, medido).
Palette makeDark()
{
    Palette p;
    p.bg = QColor("#0D1117");
    p.surface = QColor("#161B22");
    p.surface2 = QColor("#1F2630");
    p.border = QColor("#2D3643");
    p.text = QColor("#E6EDF3");
    p.textMuted = QColor("#9DA7B3");
    p.accent = QColor("#4AA3FF");
    p.onAccent = QColor("#0D1117");
    p.ok = QColor("#3FB950");
    p.warn = QColor("#D29922");
    p.crit = QColor("#F85149");
    p.onCrit = QColor("#0D1117");   // el blanco sobre este rojo no llega a 4,5:1
    p.focus = QColor("#79C0FF");
    p.warnTint = QColor("#3F3722");
    p.critTint = QColor("#48272B");
    p.family = {QColor("#56B4E9"), QColor("#E69F00"), QColor("#009E73"), QColor("#CC79A7")};
    return p;
}

Palette makeLight()
{
    Palette p;
    p.bg = QColor("#F6F8FA");
    p.surface = QColor("#FFFFFF");
    p.surface2 = QColor("#EEF1F4");
    p.border = QColor("#D0D7DE");
    p.text = QColor("#1F2328");
    p.textMuted = QColor("#59636E");
    p.accent = QColor("#0969DA");
    p.onAccent = QColor("#FFFFFF");
    p.ok = QColor("#197A35");   // #1A7F37 del Documento 8 da 4,48:1 sobre surface2 (medido)
    p.warn = QColor("#8F5F00");   // #9A6700 del Documento 8 da 4,29:1 sobre surface2 (medido)
    p.crit = QColor("#CF222E");
    p.onCrit = QColor("#FFFFFF");
    p.focus = QColor("#0550AE");
    p.warnTint = QColor("#E9DEC7");
    p.critTint = QColor("#F4CED1");
    p.family = {QColor("#1F6FA8"), QColor("#9A6200"), QColor("#007A5A"), QColor("#A3487E")};
    return p;
}

double channel(double c)
{
    return c <= 0.03928 ? c / 12.92 : std::pow((c + 0.055) / 1.055, 2.4);
}

double luminance(const QColor& c)
{
    return 0.2126 * channel(c.redF()) + 0.7152 * channel(c.greenF()) + 0.0722 * channel(c.blueF());
}

QString hex(const QColor& c)
{
    return c.name(QColor::HexRgb);
}

} // namespace

const Palette& palette(Mode mode)
{
    static const Palette dark = makeDark();
    static const Palette light = makeLight();
    return mode == Mode::Light ? light : dark;
}

QColor familyColor(Mode mode, Family family)
{
    return palette(mode).family[static_cast<size_t>(family)];
}

QColor levelColor(Mode mode, Level level)
{
    const Palette& p = palette(mode);
    switch (level) {
    case Level::Ok: return p.ok;
    case Level::Warn: return p.warn;
    case Level::Crit: return p.crit;
    case Level::Off: break;
    }
    return p.textMuted;
}

QString levelGlyph(Level level)
{
    switch (level) {
    case Level::Ok: return QStringLiteral("✔");
    case Level::Warn: return QStringLiteral("▲");
    case Level::Crit: return QStringLiteral("✖");
    case Level::Off: break;
    }
    return QStringLiteral("○");
}

QString levelName(Level level)
{
    switch (level) {
    case Level::Ok: return QCoreApplication::translate("Theme", "Normal");
    case Level::Warn: return QCoreApplication::translate("Theme", "Aviso");
    case Level::Crit: return QCoreApplication::translate("Theme", "Crítico");
    case Level::Off: break;
    }
    return QCoreApplication::translate("Theme", "Sin dato");
}

Mode modeFromName(const QString& name)
{
    return name.trimmed().compare(QLatin1String("light"), Qt::CaseInsensitive) == 0 ? Mode::Light : Mode::Dark;
}

QString modeName(Mode mode)
{
    return mode == Mode::Light ? QStringLiteral("light") : QStringLiteral("dark");
}

double contrast(const QColor& a, const QColor& b)
{
    const double la = luminance(a), lb = luminance(b);
    return (std::max(la, lb) + 0.05) / (std::min(la, lb) + 0.05);
}

QString styleSheet(Mode mode)
{
    const Palette& p = palette(mode);
    QString qss = QStringLiteral(R"(
QWidget { color: @text; background-color: @bg; font-family: "Segoe UI", "Inter", "Noto Sans", sans-serif; font-size: @bodypt; }
QWidget:disabled { color: @muted; }
QFrame[role="card"] { background-color: @surface; border: 1px solid @border; border-radius: 8px; }
QFrame[role="card"] QLabel { background-color: transparent; }
QLabel[role="muted"] { color: @muted; font-size: @captionpt; }
QLabel[role="value"] { font-size: @subtitlept; font-weight: 600; font-family: "Cascadia Mono", "Consolas", monospace; }
QLabel[role="title"] { font-size: @titlept; font-weight: 600; }
QLabel[role="metric"] { font-size: @metricpt; font-weight: 600; }
QLabel[role="hero"] { font-size: @displaypt; font-weight: 600; }
QLabel[role="heroMono"] { font-size: @displaypt; font-weight: 600; font-family: "Cascadia Mono", "Consolas", monospace; }
QLabel[role="heading"] { font-size: @subtitlept; font-weight: 600; }
QLabel[role="mono"] { font-family: "Cascadia Mono", "Consolas", monospace; font-size: @captionpt; background-color: @surface2; border: 1px solid @border; border-radius: 4px; padding: 4px; }
QLabel[role="videoOverlay"] { background-color: @videoOverlay; color: @oncrit; font-size: @titlept; font-weight: bold; border: 2px solid @crit; }
QLabel[role="videoOverlay"][compact="true"] { font-size: @captionpt; border-width: 1px; }
QLabel[role="startupAnimation"] { background: transparent; }
QFrame#pipContainer { background-color: rgba(0, 0, 0, 150); border: 1px solid @border; border-radius: 4px; }
QLabel[level="ok"] { color: @ok; }
QLabel[level="warn"] { color: @warn; }
QLabel[level="crit"] { color: @crit; }
QLabel[level="off"] { color: @muted; }
QToolButton[level="ok"] { color: @ok; }
QToolButton[level="warn"] { color: @warn; }
QToolButton[level="crit"] { color: @crit; }
QToolButton[level="off"] { color: @muted; }
QStatusBar QToolButton { padding: 2px 8px; }
QFrame[role="pill"] { background-color: @surface2; border: 1px solid @border; border-radius: 10px; }
QFrame[role="pill"] QLabel { background-color: transparent; }
QFrame[role="banner"] { border-radius: 4px; border: 1px solid @border; background-color: @surface2; }
QFrame[role="banner"][level="warn"] { background-color: @warntint; border-color: @warn; }
QFrame[role="banner"][level="crit"] { background-color: @crittint; border-color: @crit; }
QFrame[role="banner"] QLabel { background-color: transparent; }
QPushButton, QToolButton { background-color: @surface2; color: @text; border: 1px solid @border; border-radius: 4px; padding: 4px 12px; }
QPushButton:hover, QToolButton:hover { border-color: @accent; }
QPushButton:focus, QToolButton:focus { border: 2px solid @focus; }
QPushButton:disabled, QToolButton:disabled { color: @muted; background-color: @surface; }
QPushButton:checked, QToolButton:checked { background-color: @accent; color: @onaccent; border-color: @accent; }
QPushButton[variant="primary"] { background-color: @accent; color: @onaccent; border: 1px solid @accent; }
QPushButton[variant="danger"] { background-color: @crit; color: @oncrit; border: 1px solid @crit; }
QPushButton[variant="ghost"], QToolButton[variant="ghost"] { background-color: transparent; border: 1px solid transparent; }
QToolButton[role="nav"] { background-color: transparent; border: none; border-left: 3px solid transparent; border-radius: 0px; padding: 8px 12px; text-align: left; }
QToolButton[role="nav"]:checked { background-color: @surface2; color: @text; border-left: 3px solid @accent; }
QToolButton[role="nav"]:focus { border-left: 3px solid @focus; }
QComboBox, QLineEdit, QSpinBox, QDoubleSpinBox, QPlainTextEdit { background-color: @surface2; color: @text; border: 1px solid @border; border-radius: 4px; padding: 2px 6px; selection-background-color: @accent; selection-color: @onaccent; }
QComboBox:focus, QLineEdit:focus, QSpinBox:focus, QDoubleSpinBox:focus, QPlainTextEdit:focus { border: 2px solid @focus; }
QComboBox QAbstractItemView { background-color: @surface; color: @text; selection-background-color: @accent; selection-color: @onaccent; }
QCheckBox, QRadioButton { background-color: transparent; spacing: 6px; }
QMenuBar { background-color: @surface; color: @text; }
QMenuBar::item:selected { background-color: @surface2; }
QMenu { background-color: @surface; color: @text; border: 1px solid @border; }
QMenu::item { padding: 6px 24px; }
QMenu::item:selected { background-color: @surface2; }
QMenu::item:disabled { color: @muted; }
QStatusBar { background-color: @surface; color: @text; border-top: 1px solid @border; }
QStatusBar QLabel { background-color: transparent; }
QToolTip { background-color: @surface2; color: @text; border: 1px solid @border; }
QTabWidget::pane { border: none; }
QTabBar::tab { background-color: @surface; color: @muted; padding: 6px 14px; border: 1px solid @border; border-bottom: none; }
QTabBar::tab:selected { color: @text; border-top: 2px solid @accent; }
QTableView { background-color: @surface; alternate-background-color: @surface2; gridline-color: @border; selection-background-color: @accent; selection-color: @onaccent; }
QHeaderView::section { background-color: @surface2; color: @text; border: none; border-bottom: 1px solid @border; padding: 4px 8px; }
QSlider { background-color: transparent; }
QSlider::groove:horizontal { height: 6px; background-color: @border; border-radius: 3px; }
QSlider::handle:horizontal { background-color: @accent; width: 16px; margin: -5px 0; border-radius: 8px; }
QScrollBar:vertical { background-color: @surface; width: 12px; }
QScrollBar::handle:vertical { background-color: @border; border-radius: 6px; min-height: 24px; }
QGroupBox { border: 1px solid @border; border-radius: 8px; margin-top: 12px; padding-top: 8px; }
QGroupBox::title { subcontrol-origin: margin; left: 10px; padding: 0 4px; color: @muted; }
)");
    const QList<QPair<QString, QString>> tokens = {
        {"@videoOverlay", QCoreApplication::translate("Theme", "rgba(%1, %2, %3, 70)").arg(p.crit.red()).arg(p.crit.green()).arg(p.crit.blue())},
        {"@surface2", hex(p.surface2)}, {"@surface", hex(p.surface)}, {"@bg", hex(p.bg)},
        {"@border", hex(p.border)}, {"@text", hex(p.text)}, {"@muted", hex(p.textMuted)},
        {"@onaccent", hex(p.onAccent)}, {"@accent", hex(p.accent)}, {"@oncrit", hex(p.onCrit)},
        {"@ok", hex(p.ok)}, {"@warntint", hex(p.warnTint)}, {"@crittint", hex(p.critTint)},
        {"@warn", hex(p.warn)}, {"@crit", hex(p.crit)}, {"@focus", hex(p.focus)},
        {"@captionpt", QString::number(Type::caption) + "pt"}, {"@bodypt", QString::number(Type::body) + "pt"},
        {"@subtitlept", QString::number(Type::subtitle) + "pt"}, {"@titlept", QString::number(Type::title) + "pt"},
        {"@metricpt", QString::number(Type::metric) + "pt"}, {"@displaypt", QString::number(Type::display) + "pt"},
    };
    for (const auto& t : tokens)
        qss.replace(t.first, t.second);
    return qss;
}

void apply(QApplication& app, Mode mode)
{
    const Palette& p = palette(mode);
    QPalette pal = app.palette();
    pal.setColor(QPalette::Window, p.bg);
    pal.setColor(QPalette::WindowText, p.text);
    pal.setColor(QPalette::Base, p.surface);
    pal.setColor(QPalette::AlternateBase, p.surface2);
    pal.setColor(QPalette::Text, p.text);
    pal.setColor(QPalette::Button, p.surface2);
    pal.setColor(QPalette::ButtonText, p.text);
    pal.setColor(QPalette::Highlight, p.accent);
    pal.setColor(QPalette::HighlightedText, p.onAccent);
    pal.setColor(QPalette::ToolTipBase, p.surface2);
    pal.setColor(QPalette::ToolTipText, p.text);
    pal.setColor(QPalette::PlaceholderText, p.textMuted);
    app.setPalette(pal);
    app.setStyleSheet(styleSheet(mode));
}

} // namespace Theme
