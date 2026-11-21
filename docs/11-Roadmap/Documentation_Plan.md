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

## 3. Reglas de mantenimiento

1. Todo PR que cambie comportamiento actualiza el documento afectado (casilla en la plantilla de PR).
2. Diagramas en Mermaid dentro del Markdown (versionables y revisables en el diff).
3. Diagramas **AS-IS** y **PROPUESTA** siempre rotulados; al implementarse una propuesta, el diagrama pasa a AS-IS en el mismo PR.
4. La documentación de configuración y puertos se **genera** desde `config/defaults.json` para evitar inconsistencias como 5603/5616 (DOC-02).
5. Coherencia `main`/`develop`: la documentación vive en el mismo árbol; las diferencias de distribución se describen en `08-Deployment/` (Manual A vs Manual B).
