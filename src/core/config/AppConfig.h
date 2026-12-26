#ifndef APPCONFIG_H
#define APPCONFIG_H

#include <QByteArray>
#include <QJsonObject>
#include <QJsonValue>
#include <QList>
#include <QMap>
#include <QProcessEnvironment>
#include <QString>
#include <QStringList>

#include <utility>

// Configuración centralizada (Etapa 2, ADR-0008; COM-05, COM-06, COM-09, COD-07,
// DAT-17).
//
// Capas, de menor a mayor prioridad:
//   1. valores por defecto: config/defaults.json, compilado en buho_core (única
//      fuente de esos valores);
//   2. perfil, opcional: <carpeta de perfiles>/<perfil>.json;
//   3. archivo del usuario: %APPDATA%\BUHO_CURRU\config.json, o el que indique
//      la variable BUHO_CONFIG;
//   4. las variables de entorno que ya existían (BUHO_TOPIC_PORT, BUHO_DATA_DIR...);
//   5. argumentos «--set clave=valor».
// El perfil y el archivo del usuario son parciales: solo llevan lo que cambia.
// Una clave desconocida, de otro tipo o fuera de rango se ignora con un aviso y
// sigue vigente la capa anterior: nada se aplica ni se descarta en silencio.
// El esquema está en config/config.schema.json; una prueba comprueba que el
// esquema, defaults.json y estas validaciones coinciden.
class AppConfig {
public:
    static constexpr int kVersion = 1;

    struct LoadRequest {
        QString profile;                  // vacío: sin perfil
        QStringList profileDirs;          // dónde buscar <perfil>.json
        QString userFile;                 // vacío: userConfigPath(environment)
        QProcessEnvironment environment = QProcessEnvironment::systemEnvironment();
        QStringList assignments;          // "clave=valor"
    };

    // Solo los valores por defecto.
    AppConfig();

    // Las cinco capas en orden. Los avisos se añaden a `warnings`.
    static AppConfig load(const LoadRequest& request, QStringList* warnings);

    static QByteArray defaultsJson();
    // BUHO_CONFIG, o <AppDataLocation>/config.json (Windows: %APPDATA%\BUHO_CURRU).
    static QString userConfigPath(const QProcessEnvironment& env = QProcessEnvironment::systemEnvironment());

    void applyObject(const QString& layer, const QJsonObject& values, QStringList* warnings);
    // false si el archivo no existe (no es un error) o no se pudo usar (con aviso).
    bool applyFile(const QString& layer, const QString& path, QStringList* warnings);
    void applyEnvironment(const QProcessEnvironment& env, QStringList* warnings);
    void applyAssignments(const QStringList& assignments, QStringList* warnings);

    // Guarda claves en el archivo del usuario sin tocar las demás y las aplica.
    // `dottedValues`: {"serial.port": "COM5", ...}. No sobrescribe un archivo
    // existente que no sea JSON válido.
    bool saveUserValues(const QJsonObject& dottedValues, QString* error);
    void setUserFile(const QString& path) { m_userFile = path; }
    QString userFile() const { return m_userFile; }

    QJsonValue value(const QString& key) const;   // clave con puntos: "serial.port"
    QString sourceOf(const QString& key) const;   // capa que fijó el valor

    QString serialPort() const;   // configuración vacía: COM3 (Windows) o /dev/pts/3
    int serialBaud() const;
    QString topicBind() const;
    quint16 topicPort() const;
    quint16 topicV1Port() const;
    QList<quint16> videoPorts() const;
    QString videoBind() const;   // video.bind (SEG-03)
    QString ffmpegPath() const;
    QString viewerPath() const;
    QString mapPython() const;
    QString mapScript() const;
    QString mapMbtiles() const;
    QString mapUrl() const;   // servidor del mapa 3D ya en marcha (vacío: lo arranca la app)
    QString dataDir() const;
    std::pair<double, double> pressureWarn() const;
    std::pair<double, double> pressureCrit() const;
    int signalTimeoutMs() const;
    QString sessionOperator() const;   // vacío: sin operador en el manifiesto
    bool shellEnabled() const;
    QString uiTheme() const;          // "dark" o "light"
    bool showCalibration() const;
    QString uiLanguage() const;       // "es" o "en"
    bool recordVideo() const;         // video.record
    double flight(const char* key) const;   // flight.<key>, claves numéricas del modo vuelo
    QStringList flightChecklist() const;    // flight.checklist, separada por «|»
    bool flightVoice() const;
    QString mobileBind() const;
    quint16 mobilePort() const;
    bool commandsEnabled() const;

private:
    void merge(QJsonObject& target, const QJsonObject& defaults, const QJsonObject& layerValues,
               const QString& prefix, const QString& layer, QStringList* warnings);

    QJsonObject m_defaults;
    QJsonObject m_values;
    QMap<QString, QString> m_sources;
    QString m_userFile;
};

#endif // APPCONFIG_H
