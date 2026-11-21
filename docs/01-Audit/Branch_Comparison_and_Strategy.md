# Documento 10 — Comparación `main` vs `develop` y estrategia de compatibilidad entre ramas (Fases I.1 y XIV)

> Restricción respetada durante la auditoría: **no se ejecutó rebase, reset, force push, push ni eliminación de ramas**. Solo `git fetch` (lectura).

## 1. Modelo declarado vs. realidad

| | Modelo declarado en el encargo | Realidad observada |
|---|---|---|
| `main` | Aplicación de escritorio compilable y distribuible sin Docker | Versión **anterior** de la misma app (sin video). No tiene empaquetado. |
| `develop` | Modalidad dockerizada | Versión más reciente de la app. **No contiene Docker** (ni ninguna rama/commit del historial). |
| Diferencia esperada | Infraestructura | **Funcionalidad** (19 archivos fuente) + ruido de IDE/build |

### Diferencias intencionales vs. deuda técnica

| Diferencia | ¿Intencional? | Clasificación |
|---|---|---|
| Subsistema de video solo en `develop` | Sí (desarrollo posterior no liberado) | Pendiente de release |
| `Graph3DWindow` distinta | Sí (evolución) | Pendiente de release |
| Ruta del CSV raw distinta | Probablemente sí | Deuda (rutas relativas, ARQ-04) |
| `tileserver-gl.log` con 626 líneas en `main` | No | Deuda (artefacto versionado) |
| `CMakeLists.txt.user`, `.pyc` distintos | No | Deuda (GIT-03) |
| Merge local `c5bd8d1` no publicado | — | Riesgo de divergencia (GIT-02) |
| PR #14 → `main` y PR #24 → `develop` desde la **misma** rama de feature | No | Proceso: una feature debe entrar por una sola ruta |

## 2. Alternativas evaluadas

| Alternativa | Ventajas | Desventajas | Veredicto |
|---|---|---|---|
| **Dos ramas de larga vida con contenido distinto** (Docker solo en `develop`) | Separación visual | Cada merge `develop→main` arrastra los archivos Docker; excluirlos exige borrarlos manualmente tras cada merge (los *merge drivers* de `.gitattributes` solo actúan en conflictos, no en archivos añadidos) → deriva garantizada | **Rechazada** |
| Cherry-picking selectivo `develop→main` | Control fino | Duplica commits, pierde trazabilidad, conflictos repetidos; funcionalidades "olvidadas" en `main` | Rechazada como práctica habitual (solo *hotfix* excepcional) |
| PRs entre ramas sin reglas | Simple | Es lo que ocurre hoy (divergencia) | Insuficiente |
| **Un solo árbol de código; modalidades en directorios + perfiles; `develop` = integración, `main` = releases** | Sin duplicación de lógica; ambas modalidades se construyen y prueban desde el **mismo commit**; merges triviales | Requiere CI con dos *jobs* y una regla explícita "main no depende de Docker" | **Recomendada** |
| Ramas de feature + PR (GitHub Flow sobre `develop`) | Revisión y CI por cambio | Disciplina | **Recomendada** (complemento) |
| Configuración por perfiles (`config/profiles/desktop.json`, `docker.json`, variables `BUHO_*`) | Mismo binario/código, distinto comportamiento de despliegue | Requiere esquema de configuración | **Recomendada** |
| Sincronización automatizada (bot que abre PR `develop→main`) | Evita olvidos | Puede liberar sin control | Opcional: PR automático de *release candidate*, merge manual |

## 3. Estrategia recomendada

```mermaid
gitGraph
    commit id: "baseline-2026-11"
    branch develop
    checkout develop
    commit id: "feat: core"
    branch feature-serial-thread
    checkout feature-serial-thread
    commit id: "feat"
    commit id: "tests"
    checkout develop
    merge feature-serial-thread id: "PR + CI(win+docker)"
    commit id: "feat: docker map"
    checkout main
    merge develop id: "release v1.0.0" tag: "v1.0.0"
    branch hotfix-101
    commit id: "fix"
    checkout main
    merge hotfix-101 tag: "v1.0.1"
    checkout develop
    merge main id: "back-merge"
```

### 3.1 Reglas

1. **Código funcional compartido** (`src/`, `config/defaults`, `resources/`, `tests/`, `docs/`): idéntico en ambas ramas; nunca se edita directamente en `main`.
2. **Configuraciones específicas**: perfiles `desktop` y `docker` leídos por el mismo código; diferencias solo en valores (rutas, *bind*, puertos).
3. **Recursos compartidos**: un único `resources.qrc` y carpeta `resources/`.
4. **Archivos exclusivos de Docker**: `deployment/docker/**`, `.dockerignore`. Pueden existir en `main`; **ningún paso del build/instalador de `main` los referencia** (verificado por CI).
5. **Archivos exclusivos del empaquetado**: `packaging/windows/**` + reglas CMake bajo `option(BUHO_PACKAGE_WINDOWS)`. Pueden existir en `develop`; no afectan a Docker.
6. **Versiones de dependencias**: un único conjunto de *pins* (Qt en `CMakePresets.json`/CI, `requirements*.txt` con hashes, `package-lock.json` de herramientas) usado por ambas modalidades.
7. **Cambios funcionales**: rama `feature/*` → PR a `develop` con CI verde (Windows + Docker).
8. **Correcciones**: en `develop`; si urgen en producción, `hotfix/*` desde `main` + *back-merge* a `develop` en el mismo día.
9. **Versiones de lanzamiento**: PR `develop → main` (*release*), tag SemVer `vX.Y.Z` en `main`; el instalador y las imágenes Docker llevan la misma versión + SHA.
10. **Integración y regresión**: la misma suite de pruebas corre en ambos *jobs*; un release exige regresión completa + prueba en equipo limpio.

### 3.2 Cómo se evita cada riesgo

| Riesgo | Control |
|---|---|
| Funcionalidad de `develop` que no llega a `main` | `main` solo avanza por merge de `develop` (no hay commits exclusivos salvo *hotfix* con back-merge); verificación `git log main..develop` en el PR de release |
| Docker se vuelve requisito de `main` | *Job* `windows-installer` corre en un runner **sin Docker**, construye el instalador e instala/arranca la app en una VM limpia |
| Divergencia de dependencias | *Pins* únicos + job que compara versiones declaradas en ambos perfiles |
| Merges conflictivos | Ramas de feature cortas (< 1 semana), CI por PR |

### 3.3 Protección de ramas (configurar en GitHub, requiere permisos de administrador del repo)

| Rama | Reglas |
|---|---|
| `main` | PR obligatorio, 1 aprobación, CI verde (Windows + Docker + pruebas), sin *force push*, sin borrado, historial lineal **no** exigido (merges de release) |
| `develop` | PR obligatorio, CI verde, sin *force push* |

## 4. Plan para normalizar el estado actual (requiere aprobación; no ejecutado)

| Paso | Acción | Comando (referencia) | Reescribe historia |
|---|---|---|---|
| 1 | Etiquetar la línea base auditada | `git tag -a baseline-2026-11-develop 5b9843f -m "Auditoría AS-IS"` · `git tag -a baseline-2026-11-main 2cceb50 -m "Auditoría AS-IS"` | No |
| 2 | Publicar el merge local de `main` **vía PR** (no push directo) | `git push origin main:sync/main-2026-11-20` → PR `sync/main-2026-11-20 → main` | No |
| 3 | Tras fusionar en GitHub, alinear `main` local | `git pull --ff-only` (avance rápido: `c5bd8d1` es ancestro del merge) | No |
| 4 | Retirar artefactos del índice (archivos locales intactos) | `git rm -r --cached build .qtcreator CMakeLists.txt.user* Source_Files/PyWindow/__pycache__ Source_Files/PyWindow/backend/__pycache__ Others/.idea` + `.gitignore` | No (nuevo commit) |
| 5 | Activar protección de ramas | Ajustes de GitHub | No |
| 6 | Añadir CI (`.github/workflows`) | PR a `develop` | No |

Nota: el tamaño del historial (91,6 MiB) no se reduce sin reescritura; **no se recomienda** reescribir (regla del encargo). El crecimiento futuro se detiene con el paso 4.
