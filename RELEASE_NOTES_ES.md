# AimHub v1.0 — Release para Linux

Port de AimHub (entrenador de puntería para Windows) a Linux, manteniendo el
build de Windows.

## Novedades
- Backend de renderizado en Cairo + Xlib implementando la API original de Renderer.
- Ventana X11 con soporte XInput2 para movimiento relativo del ratón (con
  fallback a movimiento relativo si XInput2 raw no está disponible, p. ej. bajo
  XWayland).
- Selección CLIPBOARD de X11.
- Fuentes cargadas desde `assets/*.ttf` (fontconfig).
- Logo cargado desde `assets/aimhub_mark.raw`.
- Configuración `aimhub.ini` compartida.

## Requisitos
- Linux x86_64.
- Bibliotecas: X11, Xrandr, Xi, Cairo, fontconfig, freetype, pthread.
- XWayland soportado como fallback (el movimiento raw puede no estar disponible).

## Ejecución
Extrae el archivo y ejecuta `./aimhub` desde la carpeta que contiene `assets/`.

## Build desde código fuente
```
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build
ctest --test-dir build
```

## Limitaciones conocidas
- Bajo XWayland, el movimiento raw de XInput2 no está disponible; se usa
  movimiento relativo basado en eventos de movimiento.
- El fullscreen usa XRandR.