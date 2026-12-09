# Task: Sistema de cache de iconos para .3dsx

- Date: 2026-12-08
- Requested by: user
- Status: completed

## Tasks
- [x] Analizar cómo funciona el formato 3DSX y dónde están los iconos
- [x] Crear sistema global de cache de iconos (include/icon_cache.h, source/shell/icon_cache.cpp)
- [x] Implementar extracción de iconos desde archivos .3dsx
- [x] Implementar guardado de iconos en archivo cache en la SD (/3ds/.iconcache/)
- [x] Implementar carga de iconos desde cache
- [x] Actualizar app_drawer_panel.h para usar el nuevo sistema de cache
- [x] Verificar que el código compila correctamente

## Descripción

Se ha creado un sistema global de cache de iconos que:
1. Extrae iconos desde archivos .3dsx (formato SMDH embebido)
2. Convierte los iconos de RGB565 tiled a RGBA8 lineal
3. Guarda los iconos en archivos cache en /3ds/.iconcache/
4. Carga los iconos desde cache cuando sea necesario
5. Muestra los iconos en el app drawer

El sistema usa un hash de la ruta del archivo .3dsx para nombrar los archivos de cache, evitando colisiones.