# Manual de usuario — XAE_003_Telemetry

> Versión 2.0.0 (rama `feature/modernizacion`, 2026-12-03). Describe lo que la aplicación hace hoy.
> **Pendiente de validación con los operadores** (Documento 16): ninguna persona del equipo ha seguido todavía
> este manual con la aplicación instalada. Si algo no coincide, anótelo: el manual se corrige, no la memoria.

## 1. Qué es

XAE_003_Telemetry, la aplicación 003 del Semillero XavierianAerospace (XAE), es la estación de tierra
de telemetría (repositorio BUHO_CURRU). Recibe la telemetría del cohete por el puerto serie (radio USB), la muestra en gráficas, guarda
**todo** lo recibido y permite volver a reproducir cualquier sesión. También muestra las cuatro cámaras de video
y la trayectoria en 3D, y puede abrir los visores externos (actitud con el modelo 3D y mapa offline).

Lo que conviene saber desde el principio:

- **Nada se pierde**: cada sesión guarda las líneas tal como llegaron (`raw.log`) y las muestras interpretadas
  (`samples.csv`), aunque no se pulse «Grabar».
- **Los datos no se corrigen**: un valor dudoso se marca (fuera de rango, cambio demasiado rápido, pico, posición
  sin satélites suficientes), pero nunca se cambia por otro.
- **Los estados llevan icono y texto**: ✔ Normal, ▲ Aviso, ✖ Crítico, ○ Sin dato.

## 2. Instalar y abrir

1. Ejecute `XAE_003_Telemetry-2.0.0-win64.exe`. Se instala para su usuario, sin pedir permisos de administrador.
2. Ábrala desde el menú Inicio (carpeta BUHO_CURRU).
3. Para el video hace falta `ffmpeg.exe` (no viene en el instalador): pídalo al responsable técnico.

Más detalle (desinstalar, comprobar la instalación) en el [manual de instalación](../08-Deployment/Main_Executable.md).

## 3. Ventana de inicio

| Opción | Qué abre |
|---|---|
| Gráficas principales 2D (Operación) | Las 10 gráficas, los servos y los indicadores |
| Trayectoria 3D y cámaras | La trayectoria en 3D y las 4 cámaras |
| Mapa 3D y ángulo de ataque | Una ventana con el mapa 3D sin conexión en 2/3 y el ángulo de ataque (modelo 3D del cohete con su actitud) en el tercio restante |

Marque lo que necesite y pulse **Iniciar adquisición**. La aplicación empieza a escuchar el puerto serie
configurado (por defecto COM3). **Salir** cierra sin adquirir.

## 4. Dos formas de trabajar

- **Ventanas clásicas** (la de siempre): cada opción abre su ventana, con la barra superior de botones.
- **Ventana principal** (nueva, en prueba): una sola ventana con un menú lateral de módulos. Se activa en
  Configuración (opción «Ventana principal con módulos») o con `--set ui.shell=true`, y se aplica al
  reiniciar la aplicación.

Las dos hacen lo mismo con los mismos datos.

### 4.1 Barra superior (ventanas clásicas)

| Botón | Qué hace |
|---|---|
| ● Grabar / ■ Detener | Empieza o termina una grabación aparte en `recordings\` (la sesión se guarda siempre) |
| Ver antiguos | Reproduce un archivo guardado (§7) |
| Recibir datos / No recibir | Pausa o reanuda la recepción |
| Reiniciar | Borra las gráficas y empieza una sesión nueva (pide confirmación; los archivos quedan) |
| ☰ | Cambiar de pantalla, configurar el puerto serie, salir |

Atajos: `Ctrl+R` grabar, `Ctrl+O` reproducir, `F5` recepción, `Ctrl+Q` salir.

### 4.2 Ventana principal

- **Cabecera**: botón de grabación, tiempo de sesión, avisos sin reconocer («▲ N avisos», abre Diagnóstico) y el
  cambio de tema claro/oscuro.
- **Menú lateral**: los módulos (§5).
- **Barra de estado** (abajo): puerto serie y su estado, frecuencia y edad de la última trama, recepción (un clic
  la pausa), grabación, visores externos y clientes conectados por red. Los demás segmentos abren Diagnóstico.

| Atajo | Acción |
|---|---|
| `Ctrl+1` … `Ctrl+7` | Operación, Trayectoria, Actitud, Visores, Sesiones, Configuración, Diagnóstico |
| `Ctrl+R` | Grabar / detener |
| `Ctrl+O` | Reproducir una sesión |
| `F5` | Recibir datos / pausar |
| `F11` | Pantalla completa |
| `F1` | Lista de atajos |
| `Ctrl+Q` | Salir (pide confirmación solo si se está grabando) |
| `Espacio` (en una gráfica) | Pausar o seguir los datos |

## 5. Módulos

### Operación (gráficas 2D)

- **10 gráficas**: roll, pitch, yaw, satélites, latitud, longitud, diferencia de altitud, HDOP, presión y
  temperatura. La leyenda muestra el último valor; con el ratón encima, el valor de ese instante.
- **Mover y volver**: arrastre una gráfica para mirar atrás (deja de seguir los datos); con doble clic o
  `Espacio` vuelve a seguirlos.
- **Ventana de tiempo**: el deslizador elige cuántos segundos se ven (5 a 60 s, o «Máx» = toda la sesión). En
  sesiones largas, lo más antiguo se dibuja con el mínimo y el máximo de cada segundo: los picos siguen viéndose.
- **Alertas**: una gráfica fuera de su rango cambia de fondo y muestra «▲ Aviso» o «✖ Crítico». Los rangos de
  presión se ajustan en Configuración.
- **Tarjetas**: frecuencia de tramas, hora de inicio de la sesión, fecha GPS, fecha y hora local, puerto y
  baudios; los 4 servos; la última trama recibida.

### Trayectoria («Pantalla 3D»)

Las 4 cámaras a la izquierda y la trayectoria en 3D a la derecha.

- **Trayectoria**: longitud, latitud y altura (m). Las dos últimas posiciones se ven como el cohete (el modelo del
  visor), con la punta en la última. Arrastrar con el botón derecho la gira; la rueda acerca y aleja; un clic en
  un punto muestra su longitud, latitud, altura y tiempo. **Doble clic**: la trayectoria ocupa toda el área, con
  las 4 cámaras en miniatura encima; otro doble clic vuelve a la vista normal.
- **Cámaras**: clic en una cámara para ampliarla; las demás quedan en miniatura en un recuadro que se arrastra
  (también desde una miniatura) y cuyo clic derecho ofrece posiciones rápidas; un clic en una miniatura cambia de
  cámara y un clic en la ampliada vuelve a la vista normal. Con una cámara ampliada, la trayectoria también va en
  miniatura: un clic la pone a pantalla completa. Cada tarjeta muestra el estado, los fps y la resolución de la
  cámara; sin imagen durante 3 s muestra «✖ SIN VIDEO».
- **Probar sin las cámaras del cohete**: `python tools/webcam_cameras.py` envía la cámara del computador a las 4
  tarjetas (necesita ffmpeg; `--list` muestra las cámaras y `--device` elige una).

### Actitud

Horizonte artificial con roll y pitch, y los valores de roll, pitch y yaw («—» sin dato). La convención de ejes
está **por confirmar con el equipo de aviónica**. El modelo 3D del cohete está en el visor de mapa 3D y ángulo de ataque (módulo
Visores).

### Visores

Inicia y detiene el visor XAE_003_Visor (mapa 3D y ángulo de ataque), que se abre en su propia ventana, y el
servidor del mapa 3D, que no tiene ventana y arranca y se detiene con el visor. Muestra su estado (en marcha,
reiniciando, detenido, falló) y, si no se pueden abrir, el motivo.

En el mapa, si el cohete sale de la vista y nadie lo ha movido en los últimos 15 segundos, la vista vuelve a él a la
misma distancia. Un clic en el cohete abre su ficha y con doble clic la cámara lo sigue. «—» es un dato no recibido.

### Sesiones

Lista las sesiones y grabaciones guardadas, con fecha, tipo, estado, duración, muestras y tamaño.

- **▶ Reproducir** la seleccionada (o doble clic).
- **Exportar CSV de 17 columnas…**: el formato anterior a la modernización, con precisión completa.
- **Abrir carpeta**, **Grabar**, **Nueva sesión…**.
- **Recuperar**: una sesión «▲ interrumpida» (la aplicación se cerró de golpe) se copia, cerrada y completa, en
  `<sesión>_recuperada`, a partir de lo que llegó por el puerto; la original no se toca. Al arrancar, un aviso
  dice si hay alguna. La sesión que se está grabando aparece «● en curso».

### Configuración

Puerto y velocidad (con **Aplicar puerto**, sin reiniciar), operador, tema, ventana principal, umbrales de presión,
carpeta de datos y red. **Guardar** comprueba los valores antes de guardarlos; los marcados con * se aplican al
reiniciar.

### Diagnóstico

Contadores de la adquisición (líneas aceptadas y descartadas), frecuencia, edad de la última muestra, clientes
conectados, procesos externos y la lista de avisos con **Reconocer todo**.

## 6. Grabar

La sesión se guarda siempre. **Grabar** crea además un archivo aparte (`recordings\rec_<fecha>.csv`) con lo
recibido entre «Grabar» y «Detener», útil para entregar un tramo concreto. Mientras se graba, el botón muestra el
tiempo (● Grabando hh:mm:ss) y salir pide confirmación.

## 7. Reproducir una sesión

**Ver antiguos** (o `Ctrl+O`, o Sesiones → Reproducir) admite `samples.csv` de una sesión, una grabación
`rec_*.csv` y los CSV de los formatos anteriores. Mientras se reproduce, las gráficas solo muestran el archivo
(lo que llega en vivo no se mezcla) y aparecen la **velocidad** («Máx» o 0,5× a 10×), la **pausa** y el progreso.
Para volver a los datos en vivo, pulse **Reiniciar** (o **Nueva sesión…**): termina la reproducción y la recepción vuelve al estado que tenía antes de reproducir.

## 8. Avisos

La franja bajo la barra superior muestra el aviso más grave sin reconocer, con lo que conviene hacer; **Reconocer**
lo quita. La lista completa está en Diagnóstico. Qué significa cada aviso y qué hacer:
[Solución de problemas](../10-Maintenance/Troubleshooting.md).

## 9. Lo que todavía no hace

- Calibrar el acelerómetro o el giroscopio (las opciones existen pero no hacen nada; están ocultas).
- Mostrar el mapa o el modelo 3D dentro de la propia aplicación: van en la ventana del visor de mapa 3D y ángulo de ataque.
- El mapa 3D necesita Python con Flask y el servidor de teselas (TileServer-GL), que no vienen en el
  instalador, y el archivo del mapa (`.mbtiles`, decenas de GB): la aplicación lo busca en el **Escritorio**, así
  que basta con dejarlo ahí (otra ubicación: clave `map.mbtiles`). Sin ellos el visor se abre igual: el ángulo de ataque funciona y en el lugar del mapa
  explica qué falta. Si el mapa ya está en marcha en otro sitio (por ejemplo, en los contenedores de
  `deployment/docker`), indique su dirección en la clave `map.url`.
- No hay mapa 2D: no va en esta aplicación (decisión del equipo, 2026-12-05).
