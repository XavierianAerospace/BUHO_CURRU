#ifndef BUHO_CORE_VIEW_LOCALTANGENTPLANE_H
#define BUHO_CORE_VIEW_LOCALTANGENTPLANE_H

// Coordenadas locales Este-Norte-Arriba (ENU) en metros para la vista de
// trayectoria (Documento 8 §5.3).
//
// Antes, la vista 3D dibujaba la longitud y la latitud en grados: un vuelo de
// unos cientos de metros ocupaba centésimas de grado (las etiquetas de los ejes
// repetían el mismo número) y un grado de longitud no mide lo mismo que uno de
// latitud, así que la forma del recorrido salía deformada. Ahora cada posición
// se expresa en metros respecto a un origen (la primera posición válida de la
// sesión) con la conversión exacta WGS-84 → ECEF → ENU, sin aproximaciones de
// distancia corta.
class LocalTangentPlane {
public:
    struct Enu {
        double east = 0.0;    // m
        double north = 0.0;   // m
        double up = 0.0;      // m
    };

    // Origen en grados y metros sobre el elipsoide.
    LocalTangentPlane(double latDeg, double lonDeg, double heightM = 0.0);

    Enu toEnu(double latDeg, double lonDeg, double heightM = 0.0) const;

    // Lo inverso: grados y metros de un punto dado en metros desde el origen
    // (para rotular los ejes y los puntos en longitud y latitud).
    struct Geodetic {
        double latitude = 0.0;    // grados
        double longitude = 0.0;   // grados
        double height = 0.0;      // m
    };
    Geodetic toGeodetic(double east, double north, double up = 0.0) const;

    double originLatitude() const { return m_lat0; }
    double originLongitude() const { return m_lon0; }

private:
    double m_lat0;
    double m_lon0;
    double m_x0, m_y0, m_z0;          // origen en ECEF (m)
    double m_sinLat, m_cosLat, m_sinLon, m_cosLon;
};

// Rangos de los ejes horizontales con la MISMA escala en Este y Norte, para
// que un metro hacia el este mida en pantalla lo mismo que uno hacia el norte
// (antes cada eje se ajustaba por separado y deformaba el recorrido). Centrados
// en los datos y con un ancho mínimo para que un punto quieto no deje un eje de
// ancho cero.
struct HorizontalRanges {
    float eastMin = 0.0f;
    float eastMax = 0.0f;
    float northMin = 0.0f;
    float northMax = 0.0f;
};
HorizontalRanges equalScaleRanges(double eastMin, double eastMax, double northMin, double northMax,
                                  double minimumSpan = 10.0);

#endif // BUHO_CORE_VIEW_LOCALTANGENTPLANE_H
