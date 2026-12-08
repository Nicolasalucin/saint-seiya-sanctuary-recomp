# Pruebas manuales antes de publicar la 0.6

Solo lo que las pruebas automáticas no cubren. Hacelas **en este orden** (la 1 deja instalado lo que usan las demás) y anotá el
resultado en la tabla del final. Si algo falla, anotá qué viste y guardá `D:\ss-candidata\launcher.ini.log` **antes de cerrar y volver a
abrir** (el registro se pisa en cada arranque).

## Antes de empezar

- El paquete candidato `D:\ss-candidata.zip`, con `--light-particles` y el arreglo de F-0109 (no es una versión publicada). No trae
  `ps2run`: lo compila la prueba 1 desde tu imagen. Si cambia el código antes de que pruebes, se rehace desde el repo con `tools/release/package.py` (las opciones están en su cabecera).
- Tu imagen `.iso`, al menos 5 GB libres en `D:`, internet, y unos 45 minutos la prueba 1.
- Descomprimí el paquete en `D:\ss-candidata`. La carpeta ya existe y solo tiene `saves\audio` con tus ocho clips: dejalos.
- Abrí el launcher **siempre** así, en PowerShell:

  ```powershell
  New-Item -ItemType Directory -Force D:\ss-tmp | Out-Null
  $env:TEMP = 'D:\ss-tmp'; $env:TMP = 'D:\ss-tmp'
  $env:SS_ROOT = 'D:\ss-limpio\ps2-native-recomp'
  $env:PS2_AFS_LOG = 'D:\ss-tmp\audios-leidos.txt'
  cd D:\ss-candidata; .\launcher.exe
  ```

  `SS_ROOT` hace falta en esta PC: sin él el launcher toma la carpeta de desarrollo (`C:\ss-exp`) y no estarías probando el paquete.
  `D:\ss-limpio` no tiene que existir antes de la primera vez.

## 1. Preparación desde cero con el botón del launcher

1. Pestaña **Preparación**: «Carpeta del runtime» tiene que decir `D:\ss-limpio\ps2-native-recomp`.
2. Pestaña **Jugar**: elegí la ISO, «Verificar la imagen» y «Extraer archivos». En «Rutas», `ps2run` y «Carpeta del juego» tienen que
   apuntar dentro de `D:\ss-limpio`.
3. Pestaña **Preparación**: «Preparar el juego». No cierres el launcher.
4. Al terminar: **Jugar** (modo `normal`, FPS `native`, en ventana). Llegá al menú principal.
5. Después de preparar, en **Preparación** cambiá «Carpeta del runtime» a `D:\ss-otra` y mirá en **Jugar**, «Rutas»: `ps2run` y
   «Carpeta del juego» tienen que pasar a esa carpeta (y Jugar deshabilitarse). Volvé a poner `D:\ss-limpio\ps2-native-recomp`:
   tienen que volver y Jugar habilitarse.

**Pasa si:** termina sin que tengas que tocar nada a mano, el registro dice que terminó con código 0, el botón Jugar se habilita solo y el
juego arranca con imagen y sonido. Anotá cuánto tardó.

## 2. Las voces en japonés quedan guardadas

1. La memory card es nueva y sin formatear. **Los avisos del juego arrancan con el cursor en `No`: subí a `Yes` antes de confirmar.**
   - Al arrancar puede hacer una o más preguntas sobre la tarjeta (p. ej. si querés continuar): `Yes`.
   - En el menú: `Options -> Sound -> Voice Selection -> Japanese`.
2. Volvé al menú de opciones y entrá a `Options -> Save/Load -> Save`.
   - Si pregunta por formatear («Memory card slot 1 is unformatted. Format memory card (PS2)?»): `Yes`. **Formatear desde el juego no se
     probó nunca**: es parte de la prueba.
   - En «Would you like to create a save file…?»: `Yes`. Tiene que decir «Save successful!». Si respondés `No` dice «Save failed!».
   - Si el formateo falla («Format failed!»), anotalo, cerrá el juego, formateá la tarjeta de prueba desde PowerShell y repetí desde el
     punto 1 (con la tarjeta ya formateada las preguntas pueden cambiar y no debería ofrecer formatear; `--force` borra lo que haya):

     ```powershell
     python D:\ss-limpio\ps2-native-recomp\scripts\mcformat.py D:\ss-candidata\saves\memcard.ps2 --force
     ```
3. Cerrá el juego **y el launcher**. Volvé a abrir con las líneas de arriba y entrá a `Options -> Sound`.
4. Entrá a `12 Gold Palaces` y escuchá la primera escena; cerrá el juego.

**Pasa si:** `Voice Selection` sigue en `Japanese`, la escena suena en japonés y `D:\ss-tmp\audios-leidos.txt` tiene números entre 3345 y
3355 (en francés serían 3312 a 3322). Ese archivo se pisa en cada arranque del juego.

Si no se guarda: anotá si `Save/Load` mostró algún error y si `D:\ss-candidata\saves\memcard.ps2` cambió de fecha.

## 3. Se escuchan tus audios (`--custom-audio`)

Tus ocho clips en latino (`3733`, `3792`, `3870`, `4363`, `4717`, `4779`, `4961`, `5263`) ya están en `D:\ss-candidata\saves\audio`.
Son voces japonesas del modo historia desde `comic/main/12`: se oyen con `Voice Selection: Japanese` al llegar a esas escenas. Para no
depender de llegar tan lejos:

1. En `D:\ss-candidata\saves\audio` agregá tres grabaciones tuyas, bien distintas entre sí y de lo original:

   | Archivo | Reemplaza | Cuándo se oye |
   |---|---|---|
   | `61.ogg` | música del menú | en el menú principal |
   | `3312.wav` | una línea en francés de la primera escena | `12 Gold Palaces`, con `Voice Selection: French` |
   | `3345.wav` | una línea en japonés de la misma escena | la misma, con `Japanese` |

   El `.ogg` tiene que ser Vorbis (no Opus). Para las voces conviene respetar la duración del original (unos 2 segundos la 3312).
2. Pestaña **Jugar**: marcá «Audio propio». Escuchá el menú y la escena con cada voz.
3. Desmarcá la casilla y volvé a escuchar.

**Pasa si:** con la casilla se oyen tus tres audios enteros, sin ruidos ni cortes, la música se repite al terminar y la escena avanza bien;
sin la casilla vuelve a sonar el original. En el registro, las líneas `[audio-files]` no tienen avisos.
Reemplazar voces japonesas dentro del juego (3345) no se probó nunca, ni nadie escuchó un reemplazo.

## 4. FPS suavizados (`--smooth-fps`)

Un combate en `1,000-Day War`, tres veces, con «Contador de FPS» marcado:

| Corrida | FPS | «FPS Suavizados» | Qué se espera |
|---|---|---|---|
| A | `native` | (no actúa) | la referencia |
| B | `60` | marcado (se marca solo) | igual de rápido que A |
| C | `60` | destildado a mano | todo acelerado (es lo esperado) |

En cada una, cronometrá con el celular cuántos segundos reales tarda el reloj del combate en bajar 20 unidades.

**Pasa si:** B tarda lo mismo que A (margen de 1 segundo), el sonido no se corta, los botones y las secuencias de pulsar a tiempo (si
aparece alguna) responden como en A, y C se nota más rápido (solo si el contador pasa de 50: si la PC no llega, C puede verse igual y
no es una falla). B **no** se ve más fluido que A: no agrega cuadros.

## 5. Modo `fast` en la ruptura de pilares

0. **Volvé «FPS» a `native`** (la prueba 4 lo deja en `60` sin suavizar).
1. `1,000-Day War`, en `Stage Selection` elegí `Taurus Palace`. Jugá rompiendo pilares con el modo `normal` y el contador de FPS.
2. Repetí lo mismo con el modo `fast`.

**Pasa si:** con `fast` las rupturas se sienten iguales o mejores, y la diferencia de imagen te parece aceptable. Anotá el contador en la
peor ruptura de cada modo y cualquier defecto visible (texturas que titilan o se ven toscas; el destello del sol aparece siempre).
Referencia con entrada automática en la 940MX: peor tramo 31 cuadros por segundo en `normal`, 39 en `fast`.

## 6. Partículas livianas (`--light-particles`, solo si querés probarla)

Con FPS `native` y modo `normal`, rompé pilares en `Taurus Palace` con la casilla «Partículas livianas» marcada y sin marcar.

**Pasa si:** marcada, el polvo se ve más ralo pero sin parpadeos molestos, y armaduras, personajes y menús se ven igual. La mejora de cuadros
medida es chica (940MX, ruptura de pilar: 31 a 34).

## Resultados

| Prueba | Pasa / falla | Qué anotaste |
|---|---|---|
| 1. Preparación desde cero | | tiempo: / paso 5 (cambio de carpeta): |
| 2. Voces en japonés guardadas | | |
| 3. Audios propios | | 61: / 3312: / 3345: |
| 4. FPS suavizados | | segundos A: / B: / C: |
| 5. Modo `fast` | | contador `normal`: / `fast`: |
| 6. Partículas livianas | | contador sin / con: |

## Fuera de esta lista

Siguen sin probar con una persona: el modo Historia completo y un mando físico. Tampoco es una prueba en una PC limpia: la 1 usa las
herramientas ya instaladas en esta.
