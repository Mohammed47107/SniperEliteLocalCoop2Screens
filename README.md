# SniperEliteLocalCoop2Screens — coop local de Sniper Elite (2005, PC Steam) en dos monitores

> [!IMPORTANT]
> **Sin Ultimate ASI Loader el mod no hace nada.** Descarga la versión de 32 bits (x86) [aquí](https://github.com/ThirteenAG/Ultimate-ASI-Loader/releases) y copia su `dinput8.dll` junto a `SniperElite.exe`.
>
> **The mod does nothing without Ultimate ASI Loader.** Get the 32-bit (x86) version [here](https://github.com/ThirteenAG/Ultimate-ASI-Loader/releases) and copy its `dinput8.dll` next to `SniperElite.exe`.

Juega el coop local de Sniper Elite **con un monitor para cada jugador**, los dos a pantalla completa, en un solo PC y con una sola copia del juego abierta.

No contiene ni distribuye archivos del juego: todo es código propio.

## Qué hace

- Cada jugador ve su vista completa en su monitor, con su HUD, en vez de media pantalla.
- Menús, cinemáticas y cámara de bala se ven a la vez en los dos monitores.
- El jugador 2 usa **su propio perfil**, con su sensibilidad.
- El ratón del jugador 1 no se escapa al otro monitor mientras se juega.
- Si un objetivo se queda esperando a los dos jugadores, lo anota en el registro. Con `ZonasConUno=1` basta con que llegue uno.

## Requisitos

- Dos monitores. Probado con dos de 1920×1080; con otras resoluciones o tamaños distintos no se ha probado.
- `SniperElite.exe` original de Steam. El plugin comprueba los bytes antes de tocar nada: o se instala entero o no cambia nada.
- [Ultimate ASI Loader](https://github.com/ThirteenAG/Ultimate-ASI-Loader) como `dinput8.dll` en la carpeta del juego.
- Un mando XInput para el jugador 2.

El `.zip` de [Releases](../../releases) ya incluye los otros dos plugins que hacen falta: el coop de dos jugadores ([SniperEliteLocalCoopMod](https://github.com/Mohammed47107/SniperEliteLocalCoopMod)) y el mando ([SniperEliteXInputPad](https://github.com/Mohammed47107/SniperEliteXInputPad)).

Para que la imagen no salga estirada en pantalla ancha se recomienda un parche de pantalla ancha.

## Instalación

1. Instala Ultimate ASI Loader, si no lo tienes.
2. Descarga el `.zip` de [Releases](../../releases) y descomprímelo en la carpeta del juego (donde está `SniperElite.exe`).
3. En Windows, configura los monitores como **escritorio extendido**.
4. Abre el juego. Pasa a modo ventana sin bordes y usa los dos monitores. Se crea `scripts\SniperElite.DosPantallas.ini`.

## Cómo jugar

1. Con el coop activado (**F9** en el menú lo alterna), entra en **Single Player Game** y empieza o carga una misión.
2. Jugador 1: monitor principal, teclado y ratón. Jugador 2: el otro monitor, con el mando.

Para que el jugador 2 tenga su propia sensibilidad, crea un segundo perfil en el juego. Se usa el primero distinto al del jugador 1, o el que pongas en `Perfil=`.

## Cambiar entre dos pantallas y pantalla dividida

Haz doble clic en `CambiarPantallas.bat`, en la carpeta del juego: cada vez cambia entre las dos pantallas y la pantalla dividida normal, y te dice cuál queda. Se aplica al abrir el juego.

## Opciones (`SniperElite.DosPantallas.ini`)

| Opción | Qué hace |
|---|---|
| `Activado` | `0` = pantalla dividida normal, en un monitor |
| `Intercambiar` | `1` = jugador 1 en el monitor secundario |
| `MonitorSecundario` | Con más de dos monitores, cuál usa el jugador 2 |
| `MenusEnAmbos` | `0` = pausa y mapa solo en el monitor del jugador 1 |
| `AtraparRaton` | Mantiene el ratón en el monitor del jugador 1 mientras se juega |
| `Perfil` | Nombre del perfil del jugador 2 |
| `ZonasConUno` | `1` = las zonas que esperan a los dos se cumplen con uno |

## Por comprobar

- Algunos subtítulos o avisos podrían salir solo en el monitor del jugador 1.
- Al apuntar puede verse una zona algo más oscura en el centro, en proporción 4:3 (solo visual).

## Compilar

MinGW de 32 bits en `C:\MinGW`: ejecuta `build.bat`. Cómo funciona por dentro: [NOTAS-TECNICAS.md](NOTAS-TECNICAS.md).

## Aviso

Mod no oficial, sin relación con Rebellion. Necesitas tu propia copia de Sniper Elite (Steam).

## Hecho por amor al juego

Este proyecto es **gratuito y sin ánimo de lucro**. Está hecho por aficionados, por puro amor a Sniper Elite: no se vende ni se gana dinero con él.

**Si tienes derechos sobre el juego** y crees que algo de este repositorio cruza un límite, avísanos abriendo un [issue](../../issues), por favor. Lo revisaremos y retiraremos lo que haga falta lo antes posible, sin necesidad de llegar a una reclamación formal (DMCA).

*This is a **free, non-profit** fan project, made purely out of love for Sniper Elite. It is not sold and makes no money. **If you hold rights to the game** and believe anything here crosses a line, please let us know by opening an [issue](../../issues). We will review it and remove whatever is needed as soon as possible, with no need for a formal DMCA claim.*

## Créditos

- **Mohammed47107**: idea del proyecto, pruebas, investigación del juego y dirección del mod.
- **Claude (Anthropic)**: asistente de IA; código del plugin e ingeniería inversa del ejecutable, hecho junto al autor.

## Licencia

MIT (ver [LICENSE](LICENSE)).
