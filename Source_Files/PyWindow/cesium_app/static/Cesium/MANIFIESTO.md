# CesiumJS en este repositorio (DEP-04)

- **Versión:** 1.141.0 (cabecera de `Cesium.js`).
- **Origen:** <https://github.com/CesiumGS/cesium>, distribución compilada (`Build/Cesium`).
- **Licencia:** Apache-2.0, Copyright 2011-2022 Cesium Contributors; texto en `LICENSE-Apache-2.0.txt`.
- **Contenido:** `Cesium.js` (el único bundle que carga la página), `Assets/`, `ThirdParty/`, `Widgets/` y `Workers/`.
  Los otros dos bundles de la distribución, `index.js` e `index.cjs` (9,3 MB), no los usaba nadie y se retiraron el
  2026-12-12; quedan en el historial de git.
- **Pendiente:** el `LICENSE.md` de CesiumJS enumera además sus componentes de terceros; hay que añadirlo desde la
  versión 1.141.0 oficial en la revisión jurídica (SEG-02).
