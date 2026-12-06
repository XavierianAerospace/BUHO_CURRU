; Sección añadida al instalador de Inno Setup (CPACK_INNOSETUP_EXTRA_SCRIPTS en
; cmake/BuhoPackaging.cmake). Limpia lo que deja una versión anterior al actualizar.
;
; Actualizar desde 0.6.0 dejaba GUI_FRECCIA.exe (el ejecutable con su nombre
; antiguo) y su acceso «BUHO_CURRU» en el menú Inicio, que seguía abriendo la 0.6.0
; junto al nuevo «BUHO_CURRU XAE» (Test_Results R-176). El visor congelado se
; borra entero antes de copiar el nuevo: entre versiones cambian sus archivos (p. ej.
; ya no trae Leaflet) y no deben quedar restos. Los datos y la configuración del
; usuario no están en {app} y no se tocan.

[InstallDelete]
Type: files; Name: "{app}\GUI_FRECCIA.exe"
Type: files; Name: "{group}\BUHO_CURRU.lnk"
Type: filesandordirs; Name: "{app}\viewers\FRECCIA_XAE"
