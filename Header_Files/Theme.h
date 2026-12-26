#ifndef THEME_H
#define THEME_H

#include <QColor>
#include <QString>

#include <array>

class QApplication;

// Sistema de diseño (Etapa 4, UI-08, UI-09; Documento 8 §3).
//
// Antes cada ventana tenía sus colores y tamaños en píxeles escritos en el código
// (negro, #2c2c2c, colores primarios de Qt, fuentes de 9 a 20 px). Ahora:
//   - tokens de color para el tema oscuro (por defecto) y el claro;
//   - una sola hoja de estilo, generada a partir de los tokens, con tamaños de
//     fuente en puntos (escalan con los ppp del monitor) y roles por propiedad
//     (`role`, `variant`, `level`) en lugar de estilos sueltos;
//   - colores de gráficas por familia de variables (actitud, GNSS, ambiente,
//     actuadores) de la paleta Okabe-Ito, apta para daltonismo;
//   - el contraste WCAG 2.x de cada combinación se comprueba en las pruebas.
// Los estados nunca se comunican solo con color: se acompañan de icono y texto.
namespace Theme {

enum class Mode { Dark, Light };
enum class Family { Attitude, Gnss, Environment, Actuators };
enum class Level { Off, Ok, Warn, Crit };

// Tokens de color de un tema (docs/07-UX-UI/Design_System.md).
struct Palette {
    QColor bg, surface, surface2, border;
    QColor text, textMuted;
    QColor accent, onAccent;      // botón primario / elemento seleccionado
    QColor ok, warn, crit, onCrit;
    QColor focus;
    QColor warnTint, critTint;    // fondo de una gráfica en aviso o en crítico
    std::array<QColor, 4> family; // Attitude, Gnss, Environment, Actuators
};

const Palette& palette(Mode mode);
QColor familyColor(Mode mode, Family family);
QColor levelColor(Mode mode, Level level);

// Icono y texto de un estado ("▲ Aviso"): nunca solo color (UI-06).
QString levelGlyph(Level level);
QString levelName(Level level);

Mode modeFromName(const QString& name);   // "light" -> Light; cualquier otro -> Dark
QString modeName(Mode mode);

// Contraste WCAG 2.x entre dos colores (1 a 21).
double contrast(const QColor& a, const QColor& b);

// Hoja de estilo de toda la aplicación.
QString styleSheet(Mode mode);
void apply(QApplication& app, Mode mode);

// Escala tipográfica en puntos (mínimo 9 pt ≈ 12 px a 100 %).
namespace Type {
constexpr double caption = 9.0;
constexpr double body = 10.5;
constexpr double subtitle = 12.0;
constexpr double title = 15.0;
constexpr double metric = 19.0;    // valores del modo vuelo
constexpr double display = 24.0;
}

} // namespace Theme

#endif // THEME_H
