# Notas técnicas

Direcciones del `SniperElite.exe` de Steam. Una sola copia del juego y dos ventanas, una por monitor: no importa el orden ni la posición de los monitores.

## Dibujo
- El juego dibuja las dos vistas intercaladas por pasadas: mundo y efectos (`0x423000`) y después el HUD de cada jugador (bucle `0x4a20e5`). Todo cambio de vista pasa por `0x48b270` → `0x485200`.
- Ahí se cambia de lienzo: la vista 0 va a la imagen del juego y la vista 1 a un lienzo propio con su profundidad, que al presentar (`0x4859c0`) se copia a la segunda ventana.
- Los efectos de pantalla (`0x41f500`) y el de la mira (`0x41ff40`) se aplican una vez por lienzo, y su copia del fotograma anterior se guarda por separado para cada vista.
- Con una sola imagen (menús, cinemáticas, vídeos) se copia la misma a los dos monitores.
- El reparto de la pantalla (`0x4a1580`), el HUD y las miras miran `0x7adb14` (número de jugadores) para encogerse. Se les hace leer una variable propia que vale 1.
- El juego se fuerza a modo ventana (`0x622b00`) y los lienzos se liberan antes de cada reinicio de Direct3D (`0x487b90`).

## Perfil del jugador 2
Los identificadores de perfil están en `*(0x7e2e58)[0]` y `[1]`. En PC el segundo nunca se elige, así que los dos jugadores compartían la ranura 0. Se le asigna otra al crear los jugadores locales (`0x4a0f00`).

## Zonas de la misión
Algunas zonas esperan a los dos jugadores: volumen (`0x594c40`, comprobado en `0x594d39`) y proximidad (`0x593580` con +0x34 = 0).
