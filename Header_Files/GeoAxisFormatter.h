#ifndef GEOAXISFORMATTER_H
#define GEOAXISFORMATTER_H

#include "core/view/LocalTangentPlane.h"

#include <QtDataVisualization/QValue3DAxisFormatter>

#include <optional>

// Rótulos en grados de longitud o de latitud para un eje de la trayectoria 3D
// que, por dentro, está en metros desde el origen (así Este y Norte tienen la
// misma escala y el recorrido no se deforma). Los decimales se ajustan al
// ancho del eje para que los rótulos no se repitan.
class GeoAxisFormatter : public QValue3DAxisFormatter {
    Q_OBJECT
public:
    enum class Kind { Longitude, Latitude };
    explicit GeoAxisFormatter(Kind kind, QObject* parent = nullptr);

    void setOrigin(const std::optional<LocalTangentPlane>& origin);
    // Rótulo de una posición del eje (en metros); «—» sin origen.
    QString labelFor(double metres, double axisSpanMetres) const;
    // Decimales para que un quinto del ancho del eje se distinga.
    static int decimalsFor(double axisSpanMetres);

protected:
    QValue3DAxisFormatter* createNewInstance() const override;
    void populateCopy(QValue3DAxisFormatter& copy) const override;
    QString stringForValue(qreal value, const QString& format) const override;

private:
    Kind m_kind;
    std::optional<LocalTangentPlane> m_origin;
};

#endif // GEOAXISFORMATTER_H
