# Documentación de BUHO_CURRU

Paquete documental del **Momento A — Auditoría y diseño** (línea base 2026-11-20: `develop @ 5b9843f`, `origin/main @ 2cceb50`).
Lectura recomendada: primero el diagnóstico **AS-IS** (documentos 1–10), después la **propuesta TO-BE** (11–16).

**Momento B en curso** (rama `feature/modernizacion`, sin fusionar).

- **Etapa 0:** añadió [pruebas de caracterización](../tests/README.md), [herramientas de prueba](../tools/README.md), presets de CMake y CI. Resultados en [Test_Results §3](09-Testing/Test_Results.md#3-etapa-0--red-de-pruebas-de-caracterización-2026-11-21).
- **Etapa 1:** corrigió los problemas críticos de datos, comunicación, seguridad de red e indicadores. Resultados en [Test_Results §4](09-Testing/Test_Results.md#4-etapa-1--corrección-de-problemas-críticos-2026-11-21); formatos nuevos en [Data_Dictionary §3.1](04-Data/Data_Dictionary.md#31-formatos-de-archivo-desde-la-etapa-1) y en el [ICD 0.2](05-Communication/ICD.md).
- **Etapa 2:** núcleo `buho_core` con regla de dependencias, bus de telemetría tipado, raíz de composición sin singletons, adquisición en su propio hilo con reconexión del puerto serie, configuración por capas con esquema, procesos externos supervisados (también el mapa offline), ventana principal opcional, ventana 2D dividida y contrato de telemetría v1. Queda pendiente lo que depende de hardware, de decisiones o de una sesión guiada. Resultados en [Test_Results §5](09-Testing/Test_Results.md#5-etapa-2--reorganización-arquitectónica-2026-11-22); lo hecho y lo pendiente, en el [plan](11-Roadmap/Modernization_Plan.md#etapa-2--reorganización-arquitectónica); interfaces en el [ICD 0.4](05-Communication/ICD.md).

- **Etapa 3:** reglas de calidad configurables que marcan sin corregir (rango, tasa, Hampel, sin fix) con el motivo de cada marca; sesión v1 con `manifest.json` y `events.jsonl`; reproceso determinista desde `raw.log`, conversor y exportación (`buho_data`); reproducción con reloj, velocidad y control de flujo; eje de tiempo real en las gráficas; esquemas publicados en [`04-Data/schemas`](04-Data/schemas/) con validador. Pendiente: validar las reglas con datos reales, Parquet y la CI de GitHub. Resultados en [Test_Results §6](09-Testing/Test_Results.md#6-etapa-3--modernización-de-datos-2026-11-22); formatos en [Data_Dictionary §3.2](04-Data/Data_Dictionary.md#32-sesión-v1-desde-la-etapa-3-dat-14-dat-15-dat-18) e [ICD 0.5](05-Communication/ICD.md).
- **Etapa 4:** sistema de diseño (tokens, QSS generada, tema claro y oscuro con contraste medido, fuentes en puntos), estado con icono y texto, centro de notificaciones con franja de avisos, y ventana principal por módulos (Operación, Trayectoria, Actitud nativa, Visores, Sesiones, Configuración, Diagnóstico) con atajos y todo a 2 clics como máximo; sigue siendo opcional (`ui.shell`). Pendiente: prueba con operadores, escalado en pantallas reales, trayectoria ENU, Cámaras como módulo, i18n. Resultados en [Test_Results §7](09-Testing/Test_Results.md#7-etapa-4--modernización-de-interfaces-2026-12-01).
- **Etapa 5:** gráficas con memoria acotada, reducción al ancho de pantalla y refresco agrupado (el coste ya no crece con la duración de la sesión), trayectoria 3D incremental, buzón de video con memoria acotada y mapa Cesium que solo dibuja cuando cambia algo; mediciones de coste, latencia, soak y 4 cámaras reales. Pendiente: medir en el equipo real con GPU, la vista 3D y el video dibujados, y la CPU del mapa. Resultados en [Test_Results §8](09-Testing/Test_Results.md#8-etapa-5--optimización-2026-12-02).
- **Etapa 6:** instalador Inno Setup por usuario y ZIP portable reproducibles con SHA-256, SBOM y avisos de terceros; visor FRECCIA_XAE congelado desde su bloqueo con hashes; autodiagnóstico `--self-test`; servicios del mapa en Docker (validados, sin arrancar). Los paquetes son internos: la licencia (ADR-0010) no está decidida. Resultados en [Test_Results §9](09-Testing/Test_Results.md#9-etapa-6--distribución-2026-12-02).

Estado de cada hallazgo en el [registro](01-Audit/Findings_Register.md#seguimiento-de-la-modernización).

## Diagnóstico AS-IS

| # | Documento | Contenido |
|---|---|---|
| 1 | [Informe ejecutivo](00-Overview/Executive_Summary.md) | Estado, problemas principales, recomendación y decisiones pendientes |
| 2 | [Inventario técnico y repositorio](01-Audit/Repository_Audit.md) | Git, tecnologías, puntos de entrada, clasificación de archivos, funcionalidades |
| 3 | [Arquitectura actual](01-Audit/Current_Architecture.md) | Clasificación, monolito, 12 diagramas AS-IS, acoplamientos |
| 4 | [Comunicaciones](05-Communication/Communications_Audit.md) · [ICD 0.1](05-Communication/ICD.md) | Inventario, matriz de puertos, integridad, contrato propuesto |
| 5 | [Python y Qt](01-Audit/Python_Qt_Audit.md) | Ventanas, auditoría por ventana, Qt, Python, código obsoleto |
| 6 | [Datos](04-Data/Data_Audit.md) · [Diccionario](04-Data/Data_Dictionary.md) | Pipeline, calidad, evidencia medida, arquitectura de datos |
| 7 | [Seguridad](06-Security/Security_Audit.md) | Amenazas, permisos, comunicaciones, licencias |
| 8 | [UX/UI](07-UX-UI/UX_UI_Audit_and_Redesign.md) | Auditoría, contraste medido, design system, propuesta por ventana |
| 9 | [Rendimiento](01-Audit/Performance_Audit.md) | Mediciones y plan de perfilado |
| 10 | [main vs develop y estrategia de ramas](01-Audit/Branch_Comparison_and_Strategy.md) | Divergencias y sincronización |
| 17 | [Registro de hallazgos](01-Audit/Findings_Register.md) | 105 hallazgos con evidencia, severidad, prioridad y criterio de aceptación |
| — | [Evidencias reproducibles](01-Audit/evidence/README.md) | Arnés C++/Python y salidas |

## Propuesta TO-BE (pendiente de aprobación)

| # | Documento |
|---|---|
| 11 | [Arquitectura objetivo](02-Architecture/Target_Architecture.md) · [ADR](02-Architecture/ADRs.md) |
| 12 | [Plan de modernización](11-Roadmap/Modernization_Plan.md) |
| 13 | [Plan de compilación de `main`](08-Deployment/Main_Build_Plan.md) |
| 14 | [Plan Docker de `develop`](08-Deployment/Develop_Docker_Plan.md) |
| 15 | [Estrategia de pruebas](09-Testing/Test_Strategy.md) · [Resultados](09-Testing/Test_Results.md) |
| 16 | [Plan documental](11-Roadmap/Documentation_Plan.md) |

[Glosario](00-Overview/Glossary.md)

## Convenciones

- Referencias de código como `archivo:línea` sobre `develop @ 5b9843f`.
- Los diagramas Mermaid están rotulados **AS-IS** o **PROPUESTA**.
- "Medido" = prueba ejecutada; "Código" = confirmado leyendo el código; "Hipótesis" = pendiente de validación (nunca se presenta como error confirmado).
- Las estimaciones de esfuerzo son estimaciones, no mediciones.
