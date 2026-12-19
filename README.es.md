# lego-movie-tweaks

> **Hecho con IA.** Todo lo técnico de este repositorio lo hizo Claude, el asistente de IA de Anthropic: la
> ingeniería inversa, el código y la documentación. Trabajamos juntos sobre el juego en vivo: yo probé cada paso y
> decidí cómo tenía que quedar, y el resultado es el que buscaba. No revisé el código en detalle; soy programador,
> pero no especialista en bajo nivel/x86 ni en modding de juegos. Por eso dejé aquí todo lo necesario para comprobar,
> recompilar o mejorar el trabajo, por si alguien con esa experiencia quiere revisarlo o llevarlo más lejos. Ver
> [docs/RESEARCH.md](docs/RESEARCH.md) (en inglés).

[English](README.md) · **Español**

**lego-movie-tweaks** es un mod para **The LEGO Movie Videogame** (PC, versión de Steam, `LEGOEMMET.exe`). Por
ahora quita los **tirones que aparecen cuando un dispositivo de construcción sale del suelo o se esconde** y los
**tirones al pasar de una zona a otra dentro de un nivel**.

Es el comienzo del mod: más adelante se sumarán otras mejoras, como la corrección para pantallas panorámicas.

## Qué corrige

### Tirones (stuttering)

> [!NOTE]
> **Los tirones no tienen que ver con la tasa de FPS en sí**, sino con cómo trabaja el juego por dentro: hace
> demasiado trabajo de una sola vez, y su limitador de FPS baja el objetivo mientras se carga algo. Eso es lo que
> corrige el mod. Juegues a 60, a 200 o a 400 FPS, ocurren igual; solo que mientras más alta es la tasa, más se notan.
>
> Probado entre 60 y 120 FPS. A tasas mayores debería funcionar igual, siempre que el juego las soporte: no conocemos
> un límite documentado, y si alguna tasa muy alta da problemas, dependerá del juego y no de esta corrección.

#### Tirones con los dispositivos de construcción

Al acercarte a una zona de construcción, el dispositivo sale del suelo para que puedas entrar a armar, y al alejarte
se vuelve a esconder. Justo en ese momento el juego daba un tirón fuerte. Había dos causas, y el mod corrige las dos:

1. **La animación del dispositivo se adelantaba de golpe.** Cuando el dispositivo cambia de estado, el juego avanza
   su animación de 2 en 2 fotogramas, todo dentro de un mismo fotograma, y en cada paso recalcula la escena entera.
   Eso son 100-200 ms de CPU de una sola vez. El mod se salta esos pasos intermedios: el propio juego, justo después,
   ya deja la animación en su estado final, así que el dispositivo se ve y funciona igual.
2. **El limitador de FPS bajaba a 30 mientras cargaba.** El limitador del juego, mientras se está cargando algo,
   cambia su objetivo a 60 FPS, y en la práctica a 30. Al aparecer el dispositivo se carga contenido, así que el juego
   caía de golpe a 30. Mientras más alta sea tu tasa de FPS, más se nota esa caída. El mod hace que el limitador ya no
   cambie su objetivo durante las cargas. La carga sigue igual; solo que el juego ya no se frena mientras tanto.

Probado a 120 FPS: sin tirones, completamente fluido, y el dispositivo sube, baja y se puede usar con normalidad.

#### Tirones al cambiar de zona dentro de un nivel

Al pasar de una sección del nivel a la siguiente, el juego carga la zona nueva en segundo plano y, por la misma regla
del limitador, caía a 30 FPS durante la carga. Con la segunda corrección de arriba esos tirones también desaparecen.

También se probó a 120 FPS: las transiciones entre zonas son fluidas.

## Problemas conocidos (no corregidos)

### Bloqueo tras un diálogo en el primer nivel

En el primer nivel, arriba del edificio, cuando vas a buscar la segunda parte del plano de la bola de demolición, un
personaje te pide que saques a los obreros de su descanso para el café. A veces, al terminar ese diálogo, el juego se
queda bloqueado: la cámara se fija en el personaje, no se puede hacer nada y hay que cerrar el juego. Está descrito
en [este hilo de Steam](https://steamcommunity.com/app/267530/discussions/0/3386168507499972175/), y también ocurre en consola (Xbox 360).

Intentamos reproducirlo para corregirlo, con y sin el mod, a 120 Hz, pero no volvió a ocurrir, así que todavía no se
sabe qué lo provoca (quizás depende de la resolución, de la tasa de fotogramas o simplemente de los tiempos). Este mod
**no** lo corrige.

Si te pasa, la solución temporal del hilo es: justo antes de ese diálogo, pausar el juego, poner Video y Efectos al
mínimo y desactivar los Extras; después del diálogo se pueden volver a subir.

## Próximamente

- Corrección para pantallas panorámicas.
- Un ajuste del **campo de visión (FOV)** de la cámara. En pantallas muy panorámicas el juego puede sentirse como
  con zoom; el ajuste de FOV aleja un poco la cámara para que veas más a tu alrededor.

## Versiones de las tiendas

El objetivo es que funcione con las versiones de **Steam** y de **GOG**. Por ahora solo está probado con la de Steam.
La de GOG suele traer el mismo juego sin la protección de Steam, pero su ejecutable no tiene por qué ser idéntico, así
que está pendiente de comprobar.

Para que eso no sea un problema, el mod **no usa posiciones fijas del ejecutable**: al arrancar busca el código que
tiene que corregir por su forma (su "huella" de bytes) y lo parchea esté donde esté. Si la huella no aparece, no toca
nada y el registro lo indica.

Para cualquier otra versión, el código está abierto: las direcciones y cómo se encontró cada una están en
[docs/RESEARCH.md](docs/RESEARCH.md) (en inglés), así que se puede adaptar, a mano o con ayuda de una IA.

## Instalación

Por ahora no hay releases para descargar: hay que compilarlo (ver
[Compilar desde el código fuente](#compilar-desde-el-código-fuente)). Más adelante se publicarán releases listas para
usar.

Requisitos:
- La versión de **Steam** de The LEGO Movie Videogame.
- Un cargador de ASI: [Ultimate ASI Loader](https://github.com/ThirteenAG/Ultimate-ASI-Loader), compilación Win32,
  renombrado a **`dinput8.dll`** (el juego carga DirectInput 8).

Pasos:
1. Copia `dinput8.dll`, `LegoMovieTweaks.asi` y `LegoMovieTweaks.ini` a la carpeta del juego, junto a
   `LEGOEMMET.exe`.
2. **Linux / Steam Deck (Proton):** Wine solo usa un `dinput8.dll` propio si se lo indicas. Añade esto a las
   opciones de lanzamiento del juego en Steam:
   ```
   WINEDLLOVERRIDES="dinput8=n,b" %command%
   ```
3. Inicia el juego. Junto al `.asi` aparece `LegoMovieTweaks.log`, por ejemplo:
   ```
   LegoMovieTweaks 0.1
   Stutter fix, frame limiter: on (found at 0x005BF522)
   Stutter fix, build-device animation: on (found at 0x00780255)
   ```

Para desinstalarlo, borra `LegoMovieTweaks.asi`.

## Configuración (`LegoMovieTweaks.ini`)

```ini
[LegoMovieTweaks]
FixStutter = on
```

| Clave | Significado |
|---|---|
| `FixStutter` | `on` (por defecto): sin tirones con los dispositivos de construcción ni al cambiar de zona, porque el juego ya no cae a 30 FPS mientras carga. `off`: como el juego original. |

## Compilar desde el código fuente

En Arch / CachyOS:

```sh
sudo pacman -S mingw-w64-gcc
make          # genera LegoMovieTweaks.asi
```

En otros sistemas sirve cualquier toolchain MinGW-w64 de 32 bits (`i686-w64-mingw32-gcc`).

## Cómo funciona (versión corta)

- Los `.asi` son DLL de Windows normales con otra extensión. El juego carga el cargador de ASI (`dinput8.dll`) como
  si fuera DirectInput, y el cargador carga todos los `.asi` de la carpeta.
- El ejecutable de Steam está protegido con SteamStub, que descifra el código al arrancar. El mod busca las huellas
  durante hasta 60 segundos, hasta que el código está descifrado.
- Cada corrección cambia un solo byte: un salto condicional pasa a ser incondicional (`EB`). En el exe de Steam están
  en `0x5BF52F` (limitador) y `0x78027E` (animación del dispositivo).

La historia completa está en [docs/RESEARCH.md](docs/RESEARCH.md) (en inglés).

## Errores y colaboración

Si encuentras un error, algo que no funciona bien o un problema nuevo del juego, por ejemplo a tasas de FPS altas, abre
un [issue](https://github.com/MathiusSolis/lego-movie-tweaks/issues) en este repositorio. Ayuda mucho que indiques:
- en qué nivel y en qué momento ocurre;
- a cuántos FPS juegas, y si es en Windows o Linux;
- si también pasa sin el mod;
- el archivo de registro del mod (`LegoMovieTweaks.log`).

Si quieres corregirlo tú, las pull requests son bienvenidas. La idea es reunir las mejoras aquí, para que les sirvan a
todos.

## Relacionado

El mismo tipo de correcciones para otros juegos LEGO:
- LEGO Batman 2: DC Super Heroes: [lego-batman2-tweaks](https://github.com/MathiusSolis/lego-batman2-tweaks).
- LEGO Indiana Jones 2: The Adventure Continues: [indy-adventures-tweaks](https://github.com/MathiusSolis/indy-adventures-tweaks).
- LEGO Indiana Jones: The Original Adventures: [indy-tweaks](https://github.com/MathiusSolis/indy-tweaks).
- LEGO Pirates of the Caribbean: [pirates-tweaks](https://github.com/MathiusSolis/pirates-tweaks).
- LEGO Star Wars: The Complete Saga: [complete-tweaks](https://github.com/MathiusSolis/complete-tweaks).
- LEGO Star Wars II: [trilogy-tweaks](https://github.com/MathiusSolis/trilogy-tweaks).
- LEGO Star Wars (2005): [lsw-tweaks](https://github.com/MathiusSolis/lsw-tweaks).
- LEGO Jurassic World: [lego-jurassic-world-tweaks](https://github.com/MathiusSolis/lego-jurassic-world-tweaks).
- LEGO Marvel's Avengers: [lego-marvel-avengers-tweaks](https://github.com/MathiusSolis/lego-marvel-avengers-tweaks).
- LEGO Marvel Super Heroes: [lego-marvel-super-heroes-tweaks](https://github.com/MathiusSolis/lego-marvel-super-heroes-tweaks).
- LEGO Harry Potter: Years 5-7: [lego-harry-potter-years-5-7-tweaks](https://github.com/MathiusSolis/lego-harry-potter-years-5-7-tweaks).
- LEGO Harry Potter Collection: [lego-harry-potter-collection-tweaks](https://github.com/MathiusSolis/lego-harry-potter-collection-tweaks).

## Créditos

- [PCGamingWiki](https://www.pcgamingwiki.com/wiki/The_LEGO_Movie_Videogame): la pista de que el juego pone casi todo
  su trabajo en un solo núcleo y da tirones al entrar en zonas nuevas.
- [Ultimate ASI Loader](https://github.com/ThirteenAG/Ultimate-ASI-Loader), de ThirteenAG.
- Herramientas: Linux `perf`, GNU binutils / MinGW-w64.

## Licencia

GPL-3.0-only, ver [LICENSE](LICENSE). LEGO, The LEGO Movie y el juego pertenecen a sus respectivos dueños. Este
repositorio no contiene archivos del juego.
