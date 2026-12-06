# Documento 16 — Plan documental (Fase XVI)

> Principio: la documentación es un entregable con criterios de aceptación; **no se crean documentos vacíos**. Cada documento se crea cuando existe el contenido real que describe (columna "Etapa").

## 1. Estado del paquete documental

| Documento | Ruta | Estado | Etapa de consolidación |
|---|---|---|---|
| Índice de documentación | `docs/README.md` | ✅ Creado | Continua |
| Informe ejecutivo (Doc 1) | `00-Overview/Executive_Summary.md` | ✅ | — |
| Glosario | `00-Overview/Glossary.md` | ✅ (inicial) | Continua |
| Inventario técnico (Doc 2) | `01-Audit/Repository_Audit.md` | ✅ | — |
| Auditoría arquitectónica (Doc 3) | `01-Audit/Current_Architecture.md` | ✅ | Pasa a histórico tras E2 |
| Python/Qt (Doc 5) | `01-Audit/Python_Qt_Audit.md` | ✅ | — |
| Rendimiento (Doc 9) | `01-Audit/Performance_Audit.md` | ✅ | Se amplía en E5 |
| Main vs develop (Doc 10) | `01-Audit/Branch_Comparison_and_Strategy.md` | ✅ | — |
| Registro de hallazgos (Doc 17) | `01-Audit/Findings_Register.md` | ✅ | Se actualiza el estado por etapa |
| Evidencias reproducibles | `01-Audit/evidence/` | ✅ | Se convierten en `tests/` en E0 |
| Arquitectura objetivo (Doc 11) | `02-Architecture/Target_Architecture.md` | ✅ Propuesta | Se integra en el SAD en E7 |
| ADR | `02-Architecture/ADRs.md` | ✅ Propuestas (12) | Una ADR por decisión nueva |
| Datos (Doc 6) y diccionario | `04-Data/` | ✅ AS-IS | Esquemas JSON en E3 |
| Comunicaciones (Doc 4) e ICD 0.1 | `05-Communication/` | ✅ AS-IS | ICD 1.0 en E3 |
| Seguridad (Doc 7) | `06-Security/Security_Audit.md` | ✅ | Matriz y modelo de amenazas por release |
| UX/UI (Doc 8) | `07-UX-UI/UX_UI_Audit_and_Redesign.md` | ✅ | Design System detallado en E4 |
| Plan de compilación (Doc 13) | `08-Deployment/Main_Build_Plan.md` | ✅ | Manual de instalación en E6 |
| Plan Docker (Doc 14) | `08-Deployment/Develop_Docker_Plan.md` | ✅ Diseño | Manual Docker en E6 |
| Estrategia de pruebas (Doc 15) | `09-Testing/Test_Strategy.md` | ✅ | Casos detallados por etapa |
| Resultados de pruebas | `09-Testing/Test_Results.md` | ✅ (auditoría) | Por etapa |
| Plan de modernización (Doc 12) | `11-Roadmap/Modernization_Plan.md` | ✅ | — |
| Plan documental (Doc 16) | `11-Roadmap/Documentation_Plan.md` | ✅ | — |

## 2. Documentos a producir en el Momento B

| Documento | Ruta prevista | Contenido mínimo | Referencia | Etapa | Criterio de aceptación |
|---|---|---|---|---|---|
| README principal | `/README.md` | Identidad, objetivo, alcance, características, arquitectura general, tecnologías, requisitos, instalación, ejecución, compilación, Docker, estructura, documentación, pruebas, configuración, troubleshooting, licencia, contribuciones; **ambas modalidades** | Encargo §19.1 | E0 (mínimo) → E7 | Un integrante nuevo compila y ejecuta siguiendo solo el README |
| **SAD** | `02-Architecture/SAD.md` | 27 secciones del encargo §19.2; vistas: contexto, lógica (componentes), procesos, desarrollo (paquetes), despliegue (desktop y Docker), datos, seguridad; *concerns* por *stakeholder*; trazabilidad RAS→decisión→componente | ISO/IEC/IEEE 42010 (edición vigente a verificar, 2022 al redactar; **sin afirmar conformidad**) + C4 | E2 (borrador) → E7 | Cada vista corresponde al código (revisión cruzada) |
| **SDD** | `02-Architecture/SDD.md` | Diseño de módulos, clases, interfaces (puertos), algoritmos (parser, calidad, Hampel, unwrap, ENU), flujos, eventos, excepciones, recursos/hilos, contratos, patrones | IEEE 1016 como guía | E2 → E7 | Cada clase pública documentada con responsabilidad y dependencias |
| C4 | `02-Architecture/C4/` | Contexto, contenedores, componentes (Mermaid) | — | E2 | Sin contradicciones con el código |
| ICD 1.0 | `05-Communication/ICD.md` | Contrato v1, puertos, mensajes, formatos, tipos, frecuencia, errores, timeouts, reintentos, dependencias | Este ICD 0.1 | E3 | Pruebas de contrato derivadas del ICD |
| Esquemas | `05-Communication/schemas/*.json`, `04-Data/schemas/` | JSON Schema de mensajes y CSV v1 | — | E3 | Validados en CI |
| Arquitectura de datos y validación | `04-Data/Data_Architecture.md`, `Data_Validation.md`, `Data_Pipeline.md` | Capas, reglas por campo, trazabilidad, formatos, almacenamiento | Doc 6 | E3 | Reglas versionadas = documentadas |
| Seguridad | `06-Security/Threat_Model.md`, `Permissions_Matrix.md` | Activos, superficie, límites de confianza, secretos, riesgos residuales | Doc 7 | E6 | Revisado por release |
| Design System | `07-UX-UI/Design_System.md` | Tokens, componentes, estados, accesibilidad | Doc 8 | E4 | Tokens = QSS generado |
| Manual A — Ejecutable `main` | `08-Deployment/Main_Executable.md` | Instalar, ejecutar, actualizar, desinstalar | Doc 13 | E6 | Probado en equipo limpio |
| Manual B — Docker `develop` | `08-Deployment/Develop_Docker.md` | Instalación, perfiles, comandos, diagnóstico | Doc 14 | E6 | Probado desde clon limpio |
| Manual C — Compilación | `08-Deployment/Build_Guide.md` | Presets, toolchains, empaquetado | Doc 13 | E0 → E6 | CI = manual |
| Manual D — Configuración | `08-Deployment/Configuration.md` | Generado desde `config/defaults.json` + esquema | ADR-0008 | E2 | Generación automática en CI |
| Manual E — Actualización | `08-Deployment/Upgrade.md` | Migraciones de config y sesiones | — | E6 | — |
| Manual F — Recuperación | `10-Maintenance/Troubleshooting.md` | Errores frecuentes, sesiones `.partial`, logs | — | E6 | Cubre todas las notificaciones de la app |
| Manual de usuario | `12-User/User_Manual.md` | Interfaz, módulos, navegación, funciones, configuración, procesamiento, visualización, exportación, errores habituales (sin conocimientos de programación) | Doc 8 | E4 → E7 | Validado con operadores |
| Documentación de desarrollo | `10-Maintenance/Contribution_Guide.md`, `Development.md` | Entorno, convenciones (C++/Python), estructura, estilo (`.clang-format`, `ruff`), pruebas, debugging, Git/branching, CI/CD, cómo crear módulos/ventanas/servicios, modificar esquemas, generar ejecutables | Doc 10 | E0 → E2 | Revisión por pares |
| Pruebas | `09-Testing/Test_Plan.md`, `Test_Cases.md` | Plan, casos, cobertura, errores conocidos, evidencias | Doc 15 | Por etapa | Trazabilidad requisito→caso→resultado |
| Complementos | `10-Maintenance/Versioning.md`, `/CHANGELOG.md`, `11-Roadmap/Risk_Register.md`, `Technical_Debt.md`, matriz de trazabilidad | SemVer, Keep a Changelog, riesgos y deuda viva | — | E0 → continua | Actualizados en cada release |

## 2.1 Estado tras la Etapa 7 (2026-12-02)

| Documento previsto | Resultado | Nota |
|---|---|---|
| SAD | ✅ [02-Architecture/SAD.md](../02-Architecture/SAD.md) | Vistas AS-IS de la rama y trazabilidad RAS → ADR → componente → prueba. Con 7 apartados, no las 27 secciones del encargo: las que faltan no tendrían contenido propio todavía |
| SDD | ✅ [02-Architecture/SDD.md](../02-Architecture/SDD.md) | Inventario de clases **generado** (`tools/gen_class_index.py`): 56 de 56 con responsabilidad |
| C4 | Dentro del SAD (§5.1–§5.3) | No se creó una carpeta aparte para no duplicar diagramas |
| ICD | Vigente como [ICD](../05-Communication/ICD.md) con versiones 0.1–0.5 | El contrato v1 tiene pruebas de contrato en C++ y Python; la numeración «1.0» se fija con la primera versión publicada |
| Datos | [Diccionario](../04-Data/Data_Dictionary.md) y esquemas | `Data_Architecture`, `Data_Validation` y `Data_Pipeline` no se crearon: su contenido está en el Diccionario §1.2 y §3 y en el SDD §3–§4 |
| Seguridad | Vista de seguridad del SAD (§5.7), [auditoría](../06-Security/Security_Audit.md), [modelo de amenazas](../06-Security/Threat_Model.md) y [matriz de permisos](../06-Security/Permissions_Matrix.md) | ✅ 2026-12-05 (R-174); revisar en cada versión |
| Design System | ✅ [07-UX-UI/Design_System.md](../07-UX-UI/Design_System.md) | **Generado** desde `Theme.cpp` |
| Manual A — Ejecutable | ✅ [08-Deployment/Main_Executable.md](../08-Deployment/Main_Executable.md) | Instalar, comprobar y desinstalar comprobados; actualizar sin probar |
| Manual B — Docker | Estado y comandos en el [Documento 14](../08-Deployment/Develop_Docker_Plan.md) | Sin manual aparte: los servicios no se han arrancado |
| Manual C — Compilación | [Guía de desarrollo §2 y §5](../10-Maintenance/Development.md) | |
| Manual D — Configuración | ✅ [08-Deployment/Configuration.md](../08-Deployment/Configuration.md) | **Generado** desde el esquema, los valores por defecto y `AppConfig.cpp` |
| Manual E — Actualización | [Manual A §7](../08-Deployment/Main_Executable.md#7-actualizar) | Sin probar (no hay segunda versión) |
| Manual F — Recuperación | ✅ [10-Maintenance/Troubleshooting.md](../10-Maintenance/Troubleshooting.md) | Cubre todos los orígenes de aviso del código (lo comprueba `test_docs.py`) |
| Manual de usuario | ✅ [12-User/User_Manual.md](../12-User/User_Manual.md) | ⏳ Falta validarlo con operadores |
| Desarrollo y contribución | ✅ [10-Maintenance/Development.md](../10-Maintenance/Development.md) | Una sola guía |
| Pruebas | [Test_Strategy](../09-Testing/Test_Strategy.md), [tests/README](../../tests/README.md), [Test_Results](../09-Testing/Test_Results.md) | `Test_Plan` y `Test_Cases` no se crearon: repetirían esos tres |
| CHANGELOG | ✅ [/CHANGELOG.md](../../CHANGELOG.md) | |
| Riesgos y deuda | ✅ [11-Roadmap/Technical_Debt.md](Technical_Debt.md) | **Generado** desde el registro y los pendientes de Test_Results; los riesgos de cada etapa siguen en el [plan](Modernization_Plan.md) |
| Versionado | ⏳ | Depende de la decisión de numeración (informe ejecutivo, decisión 8) |

Revisión cruzada: `tools/check_docs.py` comprueba en cada `pytest` que lo citado en los Markdown existe (enlaces,
anclas, rutas, claves de configuración, variables de entorno, presets y pruebas), y los generadores comprueban que
sus documentos están al día. Los documentos de la auditoría (01-Audit y los AS-IS de 04–07) se conservan como
**históricos**: describen `develop @ 5b9843f`; sus rutas desaparecidas se informan aparte (38 referencias, la
mayoría a archivos que conserva la etiqueta `archive/legacy-2026-11`).

## 3. Reglas de mantenimiento

1. Todo PR que cambie comportamiento actualiza el documento afectado (casilla en la plantilla de PR).
2. Diagramas en Mermaid dentro del Markdown (versionables y revisables en el diff).
3. Diagramas **AS-IS** y **PROPUESTA** siempre rotulados; al implementarse una propuesta, el diagrama pasa a AS-IS en el mismo PR.
4. La documentación de configuración y puertos se **genera** desde `config/defaults.json` para evitar inconsistencias como 5603/5616 (DOC-02).
5. Coherencia `main`/`develop`: la documentación vive en el mismo árbol; las diferencias de distribución se describen en `08-Deployment/` (Manual A vs Manual B).
