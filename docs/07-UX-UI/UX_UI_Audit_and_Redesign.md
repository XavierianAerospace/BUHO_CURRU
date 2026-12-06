# Documento 8 — Auditoría UX/UI y propuesta de rediseño (Fase X)

> Fuente: lectura de todo el código de UI (C++ y Python) y verificación del mapa Cesium en navegador. La GUI C++ interactiva no se ejecutó con hardware; los problemas de comportamiento provienen del código y están referenciados.

## 1. Auditoría de experiencia de usuario

| Dimensión | Situación actual | Evaluación |
|---|---|---|
| Navegación | 2–4 ventanas top-level independientes (Inicio, 2D, 3D+cámaras, visor Python, mapa Cesium manual); cambio por menú hamburguesa | Fragmentada; el operador gestiona ventanas en lugar de la misión |
| Jerarquía visual | Todo el espacio para 10 gráficas iguales; estado crítico (enlace, grabación) en etiquetas pequeñas (9–10 px) | Lo importante no destaca |
| Organización | Funciones de sesión (Grabar, Ver antiguos, Reiniciar) mezcladas con recepción (Recibir/No recibir) en la misma barra | Sin agrupación por tarea |
| Densidad | 10 gráficas + 6 servos + 8 indicadores + paquete crudo en una ventana | Saturada; servos 5–6 y "Paracaídas" sin datos |
| Consistencia de controles | Botones con 4 estilos distintos; menús en negro, diálogos del sistema | Inconsistente |
| Accesibilidad | Alertas solo por color, parpadeo a 2 Hz, sin atajos, sin nombres accesibles, contraste insuficiente en series (§3.1) | Deficiente |
| Facilidad de aprendizaje | "Iniciar Simulación" para datos reales; "Ángulo de ataque" para actitud; calibración que no hace nada | Terminología engañosa |
| Flujo de tareas | Conectar → abrir diálogo desde la ventana 2D; grabar → requiere ventana 2D; reproducir → deja la recepción deshabilitada | Dependencias ocultas (ARQ-02, UI-04) |
| Mensajes de error | Mayormente en `qDebug`/consola | Invisibles (UI-02) |
| Estados de carga | Ninguno (mapa: globo azul sin explicación) | Ausentes |
| Indicadores de proceso | Cronómetro de sesión (solo con ventana 2D); "Grabando hh:mm:ss" en el botón | Parciales |
| Retroalimentación | Botones *checkable* Rx; etiquetas de puerto | Desincronizable (UI-04) |
| Configuración | Solo puerto/baudios; todo lo demás compilado | Insuficiente |
| Visualizaciones | Eje X por muestras rotulado en segundos; trayectoria 3D (lon, índice, lat) | Engañosas (DAT-13) |
| Tablas / formularios | No hay tablas; un único formulario (serie) | — |

### Acciones con demasiados pasos o difíciles de localizar

| Tarea | Pasos hoy | Problema |
|---|---|---|
| Cambiar puerto serie estando en la ventana 3D | Menú → "Configurar COM y Baud" → **no ocurre nada** si la ventana 2D no existe | Función inaccesible |
| Ver el mapa offline | Abrir terminal → `python main.py` → esperar TileServer | Fuera de la app |
| Reproducir una grabación REC | Imposible (formato incompatible) | Callejón sin salida |
| Volver a datos en vivo tras reproducir | Reiniciar → pulsar "Recibir datos" (aunque ya parece activo) | Estado oculto |
| Saber si la grabación está activa desde la ventana 3D | Mirar el texto del botón | Sin indicador global |

## 2. Auditoría visual

| Elemento | Situación | Problema |
|---|---|---|
| Tipografía | Fuente del sistema, tamaños en px (9, 10, 12, 13, 15, 16, 18, 20) | Sin escala; textos de 9 px ilegibles en monitores de campo |
| Paleta | C++: negro, #2c2c2c, colores Qt primarios; PyWindow: #1a1a2e/#90caf9; Leaflet: #1e1e1e/#007bff | Tres identidades visuales |
| Espaciado y márgenes | 0 px entre gráficas; 24 px entre servos; valores ad hoc | Sin escala |
| Alineaciones | Rejilla 4×3 con la columna derecha mezclando servos y gráficas | Irregular |
| Iconografía | Emoji y caracteres (●, ■, ☰, 🗺️), un PNG de menú | Inconsistente, no escalable |
| Botones | Rojo puro, transparente, negro, blanco/naranja | Sin jerarquía (primario/secundario/peligro) |
| Inputs | `QComboBox` sin estilo | — |
| Paneles | Tarjetas #2c2c2c radio 8–10 px | Aceptable como base |
| Menús | Ítem deshabilitado pintado **verde** para indicar "pantalla actual" | Semántica invertida |
| Diálogos | Confirmación en inglés con icono "Critical" para una salida normal | Tono alarmista |
| Estados activos/deshabilitados | Rx activo verde, inactivo rojo; deshabilitados sin estilo propio | Dependencia del color |
| Indicadores de conexión | Serie: etiqueta de puerto; cámaras: "CONECTADO/DESCONECTADO" + overlay; TCP/mapa: ninguno | Incompletos |

### 2.1 Contraste medido (fórmula de luminancia relativa WCAG 2.x)

| Combinación | Dónde | Contraste | Requisito | Resultado |
|---|---|---|---|---|
| Texto blanco sobre rojo `#FF0000` ("● Grabar", 15 px) | `TopToolbar.cpp:43` | 4,0:1 | 4,5:1 (texto normal) | **No cumple** |
| Serie Longitud `Qt::blue #0000FF` sobre negro | `widget.cpp:92-110` | 2,4:1 | 3:1 (objetos gráficos) | **No cumple** |
| Serie Presión `Qt::darkMagenta #800080` sobre negro | Ídem | 2,2:1 | 3:1 | **No cumple** |
| Serie Latitud roja sobre fondo de alerta `rgb(120,0,0)` | `widget.h:66-69` | 2,9:1 | 3:1 | **No cumple** |
| Títulos de indicadores `#AAAAAA` sobre `#2C2C2C` (9 px) | `widget.cpp:380` | 6,0:1 | 4,5:1 | Cumple contraste; tamaño insuficiente |
| Estado de cámara rojo sobre `#111` | `CameraWidget.cpp:38` | 4,7:1 | 4,5:1 | Cumple por poco |

## 3. Design System propuesto

### 3.1 Tokens

| Token | Oscuro (por defecto, estación de tierra) | Claro |
|---|---|---|
| `color.bg` | `#0D1117` | `#F6F8FA` |
| `color.surface` | `#161B22` | `#FFFFFF` |
| `color.surface-2` | `#1F2630` | `#EEF1F4` |
| `color.border` | `#2D3643` | `#D0D7DE` |
| `color.text` | `#E6EDF3` | `#1F2328` |
| `color.text-muted` | `#9DA7B3` | `#59636E` |
| `color.accent` | `#4AA3FF` | `#0969DA` |
| `color.ok` | `#3FB950` | `#1A7F37` |
| `color.warn` | `#D29922` | `#9A6700` |
| `color.crit` | `#F85149` | `#CF222E` |
| `color.focus` | `#79C0FF` | `#0550AE` |
| `font.ui` | Segoe UI / Inter (variable) | Ídem |
| `font.mono` | Cascadia Mono / JetBrains Mono (cifras tabulares para valores) | Ídem |
| `type.scale` | 12 · 14 · 16 · 20 · 24 · 32 pt-equivalentes (mínimo 12) | Ídem |
| `space` | 4 · 8 · 12 · 16 · 24 · 32 | Ídem |
| `radius` | 4 (controles) · 8 (tarjetas) | Ídem |
| `dataviz.categorical` | Paleta tipo Okabe-Ito (`#56B4E9`, `#E69F00`, `#009E73`, `#F0E442`, `#0072B2`, `#D55E00`, `#CC79A7`, `#BBBBBB`) — contraste verificado sobre `surface` `#161B22`: mínimo **3,34:1** (`#0072B2`), máximo 13,08:1 (`#F0E442`); `color.text` sobre `surface` = 14,64:1 | Variante oscurecida (verificar en la Etapa 4) |

Las gráficas actuales tienen **una serie por gráfica**: el color debe codificar la **familia** de variables (actitud, GNSS, ambiente, actuadores), no la serie. Los estados (ok/aviso/crítico) se comunican con **icono + texto + color**, nunca solo color.

### 3.2 Componentes reutilizables (C++/Qt Widgets)

| Componente | Uso | Notas |
|---|---|---|
| `Button` (primario, secundario, peligro, fantasma) | Acciones | Un solo QSS generado desde tokens |
| `IconButton` + iconos SVG en `.qrc` | Barra y paneles | Set único de iconos con licencia permisiva |
| `StatusPill` | Enlace serie, Rx, REC, video, mapa | Icono + texto + color, con *tooltip* de detalle |
| `MetricCard` | Valor actual con unidad, tendencia y estado | Cifras tabulares |
| `ChartPanel` | Gráfica temporal con cursor, pausa/seguir, ventana de tiempo real | Extraída de `crearGrafica` |
| `CameraTile` | Video + fps/bitrate/edad del último frame | Métricas reales (no aleatorias) |
| `AlertBanner` + centro de notificaciones | Fallos de servicios, archivos y enlace | Con reconocimiento |
| `Toast` | Confirmaciones breves (sesión guardada) | No bloqueante |
| `Modal` | Confirmaciones destructivas (Reiniciar, Detener grabación) | Texto en español, icono acorde |
| `DataTable` (Model/View) | Sesiones, diagnóstico | `QTableView` + modelo |
| `NavRail` | Navegación de módulos | Atajos `Ctrl+1…8` |
| `StatusBar` segmentada | Estado global siempre visible | Ver §4 |

## 4. Navegación propuesta

```
┌──────────────────────────────────────────────────────────────────────────────────────────┐
│ BUHO_CURRU   [● REC 00:12:41]  Sesión 2026-11-20 15:00Z           ⚙  ?   ☾/☀           │
├──────┬───────────────────────────────────────────────────────────────────────────────────┤
│ ◉ Op │                                                                                   │
│ ▣ Cam│                       ÁREA DEL MÓDULO ACTIVO                                     │
│ ⤴ Tray│              (docks desacoplables para segunda pantalla)                         │
│ ✈ Act│                                                                                   │
│ 🗺 Map│                                                                                   │
│ ⏺ Ses│                                                                                   │
│ ⚙ Cfg│                                                                                   │
│ 🩺 Diag│                                                                                  │
├──────┴───────────────────────────────────────────────────────────────────────────────────┤
│ Serie COM5 115200 ● 5,0 Hz · última 0,2 s │ Rx ● │ Video 4/4 ● 30 fps │ Mapa ● │ TCP 1 cliente │
└──────────────────────────────────────────────────────────────────────────────────────────┘
```

- Un solo `QMainWindow` (shell) con *NavRail*; los módulos pueden desacoplarse como *docks* (operación con dos monitores).
- Barra de estado siempre visible con métricas reales; cada segmento abre el módulo Diagnóstico.
- Grabación y estado de enlace **globales**, no dependientes de una vista.

## 5. Propuestas por ventana (equivalencias garantizadas)

### 5.1 Inicio → Panel "Conexión" (primer arranque y menú Sesión)

```
┌ Conexión ─────────────────────────────────────────────┐
│ Fuente:  (●) Serie  ( ) Reproducir sesión  ( ) Simulador │
│ Puerto:  [COM5 — USB-SERIAL CH340        ▾]  ↻        │
│ Baudios: [115200 ▾]     Perfil de sitio: [Bogotá 2600 m ▾] │
│ Módulos al iniciar: ☑ Operación ☑ Cámaras ☑ Mapa ☐ Actitud │
│                       [ Iniciar adquisición ]          │
└───────────────────────────────────────────────────────┘
```

### 5.2 Gráficas 2D → Módulo "Operación"

```
┌ Operación ───────────────────────────────────────────────────────────────┐
│ [ALT 123,4 m ▲] [VEL.V 12 m/s] [SATS 9 ✓] [HDOP 0,9 ✓] [PRES 752 hPa ✓] │ ← MetricCards
│ ┌ Actitud ──────────────┐ ┌ GNSS ───────────────┐ ┌ Ambiente ─────────┐ │
│ │ Roll / Pitch / Yaw    │ │ Lat / Lon / Sats    │ │ Presión / Temp    │ │ ← ChartPanels
│ │ (t real, ventana 60 s)│ │ HDOP                │ │ AltDiff           │ │
│ └───────────────────────┘ └─────────────────────┘ └───────────────────┘ │
│ Servos: [S1 45°] [S2 45°] [S3 45°] [S4 45°]   Última trama (cruda) ▸   │
└─────────────────────────────────────────────────────────────────────────┘
```

### 5.3 Gráficas 3D + cámaras → Módulos "Cámaras" y "Trayectoria"

- **Cámaras**: rejilla 2×2 / 1+3 / pantalla completa (se conserva el modo foco y PiP actual), con fps, bitrate y edad del último frame **medidos**.
- **Trayectoria**: coordenadas locales **ENU en metros** (Este, Norte, Arriba) relativas al punto de lanzamiento, con eje temporal coloreado; sustituye al scatter (lon, índice de muestra, lat) que no tiene significado físico.
- **Estado (2026-12-06, Test_Results §15 y §16):** por decisión del equipo, la ventana conserva su división y sus herramientas (las cámaras siguen dentro de Trayectoria). Implementado: longitud, latitud y altura (por dentro, Este y Norte en metros con la misma escala), el cohete en la última posición, la trayectoria en miniatura con una cámara ampliada y fps y resolución medidos en las cámaras. Sin hacer: el bitrate y la edad del último frame, y el color por tiempo.

### 5.4 Visor Python → Módulos "Actitud" y "Mapa"

- **Actitud**: horizonte artificial + modelo 3D (orden de Euler corregido, convención documentada) + valores numéricos. Se renombra "Ángulo de ataque" a **"Actitud"** (el ángulo de ataque requiere el viento relativo, que no se mide).
- **Mapa**: Cesium offline con estado del servicio de teselas visible, atribución visible y trayectoria; fallback a teselas raster locales.

### 5.5 Nuevos módulos

| Módulo | Contenido |
|---|---|
| Sesiones | Tabla de sesiones (fecha, duración, muestras, tamaño, versión de esquema), Grabar/Detener, Reproducir con línea de tiempo y velocidad, Exportar (CSV/Parquet) |
| Configuración | Fuente, puertos (serie, TCP, video), bind de red, umbrales por perfil de sitio, unidades, tema, idioma |
| Diagnóstico | Estado de servicios (supervisor), puertos en uso, contadores (tramas válidas/inválidas, descartes, clientes), visor de logs |

### 5.6 Tabla de equivalencias (ningún control se elimina sin alternativa)

| Control actual | Ubicación actual | Nueva ubicación |
|---|---|---|
| ● Grabar / ■ Detener | `TopToolbar` | Cabecera global + módulo Sesiones (`Ctrl+R`) |
| Ver antiguos | `TopToolbar` | Sesiones → Reproducir (`Ctrl+O`) |
| Recibir datos / No recibir | `TopToolbar` | Pausa de adquisición en la barra de estado (`F5`) con estado único |
| Reiniciar | `TopToolbar` | Sesiones → "Nueva sesión" con confirmación |
| Tiempo de sesión | `TopToolbar` | Cabecera global |
| Pantalla 2D / Pantalla 3D | Menú | NavRail (`Ctrl+1…8`) |
| Configurar COM y Baud | Menú (solo con ventana 2D) | Configuración → Fuente y panel Conexión |
| Calibrar Acelerómetro/Giroscopio | Menú (sin efecto) | Oculto tras *feature flag* hasta implementarse **[PENDIENTE: definir protocolo de comandos hacia el firmware]** |
| Close the program | Menú | `Archivo → Salir` (`Ctrl+Q`) con confirmación solo si hay grabación activa |
| Ventana de tiempo (slider) | Ventana 2D | `ChartPanel` (segundos reales) |
| Hover/paneo/doble clic | Gráficas | Se conservan; + pausa (`Espacio`) |
| Servos 1–4 (5–6) | Ventana 2D | Operación (solo los existentes en la trama) |
| Indicadores Conexión/T. Inicio/Paracaídas | Ventana 2D | Sustituidos por métricas reales en la barra de estado; Paracaídas solo si existe en la trama |
| Paquete RAW | Ventana 2D | Operación → "Última trama" (expandible) y Diagnóstico |
| Maximizar cámara / 3D, PiP, posiciones rápidas | Ventana 3D | Cámaras/Trayectoria (se conservan) |
| Cargar .stl | Visor Python | Actitud → "Modelo 3D…" |
| Fuentes de mapa (menú hamburguesa Leaflet) | Visor Python | Mapa → selector de capa (offline por defecto; online opcional con atribución) |

### 5.7 Estado en la rama (Etapa 4)

En la rama `feature/modernizacion`, con la ventana principal activada (`ui.shell`). La ventana de inicio y la interfaz clásica se mantienen: la ventana principal es opcional hasta que la acepten los operadores. «Auto» = comprobado por `tst_main_shell` ([Test_Results R-113](../09-Testing/Test_Results.md#7-etapa-4--modernización-de-interfaces-2026-12-01)).

| Control actual | Dónde está ahora | Clics | Comprobado |
|---|---|---|---|
| ● Grabar / ■ Detener | Cabecera; Adquisición → Grabar (`Ctrl+R`); módulo Sesiones | 1 | Auto |
| Ver antiguos | Archivo → Reproducir sesión… (`Ctrl+O`); Sesiones → Reproducir | 2 | Auto |
| Recibir datos / No recibir | Segmento «Rx» de la barra de estado; Adquisición → Recibir datos (`F5`) | 1 | Auto |
| Reiniciar | Adquisición → Nueva sesión… y Sesiones → Nueva sesión…, con confirmación | 2 | Auto |
| Tiempo de sesión | Cabecera | 0 | Leyendo el código |
| Pantalla 2D / Pantalla 3D | Navegación: Operación (`Ctrl+1`) y Trayectoria (`Ctrl+2`) | 1 | Auto |
| Configurar COM y Baud | Adquisición → Configurar puerto serie…; Configuración → Aplicar puerto | 2 | Auto |
| Calibrar Acelerómetro/Giroscopio | Adquisición, solo con `ui.showCalibration` (siguen sin efecto) | 2 | Auto |
| Close the program | Archivo → Salir (`Ctrl+Q`), con confirmación solo si se graba | 2 | Auto |
| Ventana de tiempo (slider) | Operación, en segundos reales | 1 | Auto |
| Hover/paneo/doble clic | Gráficas, más `Espacio` para pausar | — | Auto (pausa) |
| Servos 1–4 (5–6) | Operación: solo los 4 de la trama | 1 | Auto |
| Indicadores Conexión/T. Inicio/Paracaídas | Barra de estado (enlace) y tarjeta «Inicio sesión»; Paracaídas retirado (no está en la trama) | 0 | Auto (`tst_dashboard_snapshot`) |
| Paquete RAW | Operación («Última trama») y Diagnóstico | 1 | Auto (Diagnóstico) |
| Maximizar cámara / 3D, PiP, posiciones rápidas | Trayectoria (vista 3D con las cámaras, sin cambios) | 1 | ⚠️ OpenGL, no se prueba offscreen |
| Cargar .stl | Visor FRECCIA_XAE, que se inicia desde Visores. El módulo Actitud nativo dibuja el horizonte y los valores, sin modelo 3D | 2 + visor | ⚠️ manual |
| Fuentes de mapa (menú hamburguesa Leaflet) | Retirado el 2026-12-05: el mapa 2D no va en la aplicación; el visor muestra el mapa 3D sin conexión | — | ✅ R-172 |

Atajos nuevos: `Ctrl+1…7` (Operación, Trayectoria, Actitud, Visores, Sesiones, Configuración, Diagnóstico), `F11` pantalla completa, `F1` lista de atajos. Los segmentos de la barra de estado que no tienen acción propia abren Diagnóstico.

Diferencias con la propuesta: 7 módulos y no 8 (Cámaras sigue en Trayectoria y Mapa en Visores); sin docks; el tema se guarda en el archivo de configuración y no en `QSettings`; sin i18n con `tr()`. Pendiente de validación: prueba de tareas con operadores y escalado en pantallas reales a 150 % y 200 %.

## 6. Diseño profesional

| Aspecto | Propuesta |
|---|---|
| Tema claro/oscuro | Tokens → QSS generado; conmutador en cabecera; preferencia persistida (`QSettings`) |
| Escalabilidad visual / DPI | Sin tamaños fijos en px; `QFontMetrics` y layouts; verificación a 100/150/200 % |
| Atajos | `F5` pausar adquisición, `Ctrl+R` grabar, `Ctrl+O` reproducir, `Espacio` pausar gráficas, `Ctrl+1…8` módulos, `F11` pantalla completa, `Ctrl+Q` salir |
| Navegación por teclado | Orden de tabulación definido; foco visible (`color.focus`) |
| Componentes adaptables | Docks y *splitters* con estado persistido |
| Errores y recuperación | Centro de notificaciones; cada error con acción sugerida ("Reintentar", "Abrir configuración") |
| Preferencias | Último puerto, perfil de sitio, disposición de docks, tema, idioma |
| Idioma | UI en español mediante `tr()` (preparada para inglés) |
