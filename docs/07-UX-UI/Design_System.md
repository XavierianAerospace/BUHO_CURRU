# Sistema de diseño

> **Generado** por `tools/gen_design_system.py` desde `Source_Files/Theme.cpp` y `Header_Files/Theme.h`.
> No se edita a mano. La hoja de estilo (QSS) de toda la aplicación se construye con estos tokens
> (`Theme::styleSheet`); la propuesta original está en el [Documento 8 §3](UX_UI_Audit_and_Redesign.md#3-design-system-propuesto).

## Tokens de color

| Token | Oscuro | Claro | Nota |
|---|---|---|---|
| `bg` | `#0D1117` | `#F6F8FA` |  |
| `surface` | `#161B22` | `#FFFFFF` |  |
| `surface2` | `#1F2630` | `#EEF1F4` |  |
| `border` | `#2D3643` | `#D0D7DE` |  |
| `text` | `#E6EDF3` | `#1F2328` |  |
| `textMuted` | `#9DA7B3` | `#59636E` |  |
| `accent` | `#4AA3FF` | `#0969DA` |  |
| `onAccent` | `#0D1117` | `#FFFFFF` |  |
| `ok` | `#3FB950` | `#197A35` | claro: #1A7F37 del Documento 8 da 4,48:1 sobre surface2 (medido) |
| `warn` | `#D29922` | `#8F5F00` | claro: #9A6700 del Documento 8 da 4,29:1 sobre surface2 (medido) |
| `crit` | `#F85149` | `#CF222E` |  |
| `onCrit` | `#0D1117` | `#FFFFFF` | oscuro: el blanco sobre este rojo no llega a 4,5:1 |
| `focus` | `#79C0FF` | `#0550AE` |  |
| `warnTint` | `#3F3722` | `#E9DEC7` |  |
| `critTint` | `#48272B` | `#F4CED1` |  |

### Familias de las gráficas

| Familia | Oscuro | Claro |
|---|---|---|
| Actitud | `#56B4E9` | `#1F6FA8` |
| GNSS | `#E69F00` | `#9A6200` |
| Ambiente | `#009E73` | `#007A5A` |
| Actuadores | `#CC79A7` | `#A3487E` |

## Contraste (WCAG 2.x, calculado de los tokens)

Texto normal: mínimo 4,5:1. Series de las gráficas: mínimo 3:1 sobre la superficie.

| Par | Oscuro | Claro |
|---|---|---|
| `text` sobre `bg` | 16,02:1 | 14,84:1 |
| `text` sobre `surface` | 14,64:1 | 15,80:1 |
| `text` sobre `surface2` | 12,90:1 | 13,93:1 |
| `textMuted` sobre `surface` | 7,09:1 | 6,11:1 |
| `textMuted` sobre `surface2` | 6,25:1 | 5,39:1 |
| `ok` sobre `surface2` | 6,00:1 | 4,78:1 |
| `warn` sobre `surface2` | 6,04:1 | 4,87:1 |
| `crit` sobre `surface2` | 4,55:1 | 4,72:1 |
| `onAccent` sobre `accent` | 7,19:1 | 5,19:1 |
| `onCrit` sobre `crit` | 5,65:1 | 5,36:1 |
| Actitud sobre `surface` | 7,50:1 | 5,39:1 |
| GNSS sobre `surface` | 7,68:1 | 5,10:1 |
| Ambiente sobre `surface` | 5,06:1 | 5,34:1 |
| Actuadores sobre `surface` | 5,65:1 | 5,55:1 |

## Tipografía (puntos)

Tamaños en puntos (escalan con los ppp de la pantalla; UI-08). Ningún archivo de la interfaz fija fuentes en píxeles (lo comprueba `tst_theme`).

| Uso | Tamaño |
|---|---|
| `caption` | 9.0 pt |
| `body` | 10.5 pt |
| `subtitle` | 12.0 pt |
| `title` | 15.0 pt |
| `metric` | 19.0 pt |
| `display` | 24.0 pt |

## Niveles de estado

El estado nunca va solo con color (UI-06): cada nivel tiene icono y nombre.

| Nivel | Icono | Nombre | Color |
|---|---|---|---|
| `Ok` | ✔ | Normal | `ok` |
| `Warn` | ▲ | Aviso | `warn` |
| `Crit` | ✖ | Crítico | `crit` |
| `Off` | ○ | Sin dato | `textMuted` |

## Propiedades de estilo de los widgets

Los componentes no son clases nuevas: son widgets de Qt con una propiedad que la QSS reconoce (`setProperty("role", "card")`).

| Propiedad | Valores |
|---|---|
| `role` | `banner`, `card`, `heading`, `hero`, `heroMono`, `metric`, `mono`, `muted`, `nav`, `pill`, `startupAnimation`, `title`, `value`, `videoOverlay` |
| `variant` | `danger`, `ghost`, `primary` |
| `level` | `crit`, `off`, `ok`, `warn` |

Tema: oscuro por defecto; claro con `ui.theme` (o el botón de la cabecera, que lo guarda). Ver [la referencia de configuración](../08-Deployment/Configuration.md).
