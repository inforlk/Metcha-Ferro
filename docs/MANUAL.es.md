# Metcha Ferro: Manual

[English](MANUAL.md) · [Volver al README](../README.md)

Metcha Ferro es un ordenador musical de cinta y microsonido, estéreo, para VCV
Rack 2. Graba sonido en un **carrete**, corta el carrete en **empalmes** y
reproduce un empalme como un bucle de cinta o como una corriente de trocitos
llamados **genes**. Velocidad, dirección, tamaño del gen, posición y solape se
pueden tocar a mano o con CV.

## 1. Conceptos

* **Carrete (reel):** una grabación de hasta 2,9 minutos en estéreo. Cada carrete es
  un archivo WAV en `MetchaFerro/reels` dentro de la carpeta de usuario de Rack, y
  también se guarda dentro del patch.
* **Empalme (splice):** un trozo del carrete entre dos marcas. Un carrete admite hasta
  300 empalmes. Suena uno cada vez; ORGANIZE y SHIFT lo eligen.
* **Gen (gene):** un trozo del empalme actual. GENE SIZE fija su duración (desde el
  empalme entero hasta pocos milisegundos), SLIDE dónde empiezan dentro del empalme
  y MORPH cómo se solapan.

## 2. Paneles

Botón derecho → **Panel**:

* **Classic** (por defecto): el panel con las ventanas de actividad (luces).
* **Ferro**: un panel más limpio con una pantalla que dibuja la onda del carrete,
  sus empalmes y las cabezas de lectura.

Los dos tienen los mismos controles; al cambiar se conservan cables y perillas.

## 3. Entradas, salidas y niveles

* **IN L[M] / IN R:** entradas de audio. Con solo L conectada, la entrada es mono en
  los dos lados. Botón derecho → **Input level**.
  Las cuatro ganancias de entrada son −3 dB, 0 dB (modular), +6 dB y +12 dB (línea).
  **Auto-nivel:** mantén REC y pulsa SHIFT. Ferro escucha la entrada mientras sigas
  pulsando REC (mínimo 1 segundo) y elige la mayor de las cuatro ganancias que deja
  los picos dentro de ±5 V. Mientras escucha, la luz de REC parpadea con el color de
  la ganancia que va eligiendo, y al terminar muestra la elegida durante 2 segundos:
  azul −3 dB, verde 0 dB, naranja +6 dB, morado +12 dB.
* **OUT L / OUT R:** salidas de audio, con saturación suave a ±10 V.
* **S.O.S. (perilla y CV):** sonido sobre sonido. Todo a la izquierda oyes (y grabas)
  solo la entrada; todo a la derecha solo el bucle. En medio se mezclan. Con un cable
  en S.O.S. CV la perilla atenúa el CV, que está normalizado a 8 V.

## 4. Controles de reproducción

### VARI-SPEED

Velocidad y dirección. El centro es parado. A la derecha la cinta va hacia
delante, a la izquierda al revés. A las 2:30 (y a las 9:30 al revés) va a la
velocidad original. Más hacia fuera sube hasta +12 semitonos; hacia el centro
la cinta se frena hasta unos −26 semitonos antes de pararse.

La entrada de CV tiene atenuversor. Botón derecho → **Vari-Speed mode**:

* *Classic (bipolar):* el CV se suma a la perilla.
* *Bipolar, CV 1 V/oct:* el CV transporta en voltios por octava alrededor de la perilla.
* *Forward only, CV 1 V/oct:* la perilla va de ¼ a 2× hacia delante y el CV es 1 V/oct.

### GENE SIZE

Todo a la izquierda el gen es el empalme entero y Ferro funciona como un bucle de
cinta. Girando a la derecha el empalme se divide en genes cada vez más cortos,
hasta el microsonido. Los genes suenan uno tras otro a lo largo del empalme.
Atenuversor y CV.

### SLIDE

Mueve el punto de inicio de los genes dentro del empalme. Si lo giras mientras
suena, mueve todas las cabezas a la vez (scrub). Atenuversor y CV.

### MORPH

Cómo se solapan los genes:

| Posición | Resultado |
|---|---|
| Todo a la izquierda | Genes cortos con silencio entre ellos |
| 9:00 | Continuo: un gen detrás de otro |
| 12:00 | Siempre se solapan dos genes |
| 1:00 | Tres copias repartidas en estéreo |
| 2:30 en adelante | Cuatro copias; los genes 2, 3 y 4 toman al azar su propio tono, más a menudo cuanto más giras |

MORPH CV: 0 a 5 V.

Los tonos de los genes 2, 3 y 4 se eligen en el menú (**Morph gene 2/3/4 pitch**). Por defecto son +1 octava (×2), +1 octava y quinta (×3) y +2 octavas (×4). Los valores negativos reproducen ese gen al revés.

### ORGANIZE

Elige el empalme. El recorrido de la perilla (más el CV, 0 a 5 V) se reparte por
igual entre los empalmes. El nuevo empalme entra cuando termina el gen actual, o
al instante si activas **Organize / Shift change immediately** en el menú.

## 5. Botones

| Acción | Resultado |
|---|---|
| **REC** | Empieza a grabar en el empalme actual. Se graba la mezcla S.O.S., así que el bucle se puede ir acumulando por capas. Pulsa REC otra vez para parar. Con el carrete vacío, la primera grabación crea el empalme 1. La grabación va siempre a velocidad y dirección fijas, hagan lo que hagan VARI-SPEED y GENE SIZE: los cambios se oyen en la siguiente pasada. Cuando el carrete se llena (2,9 minutos) la grabación para sola con un fundido corto y las ventanas REEL y SPLICE parpadean. |
| **REC + SPLICE** | Mantén REC y pulsa SPLICE: graba en un empalme nuevo al final del carrete. |
| **SPLICE** | Pone una marca donde está la cabeza: el empalme actual se parte en dos. |
| **SHIFT** | Pasa al siguiente empalme. |
| **SHIFT + SPLICE** | Borra la marca del final del empalme actual (se une con el siguiente). Manteniendo los dos 3 s: borra todas las marcas. |
| **SHIFT + REC** | Borra el audio del empalme actual. Manteniendo los dos 3 s: vacía el carrete. |
| **REC + SHIFT** | Mantén REC y pulsa SHIFT: auto-nivel de la entrada (2 s). |
| **SPLICE + REC** | Mantén SPLICE y pulsa REC: modo carrete (ver abajo). |

La opción de menú **Swap REC / REC+SPLICE** hace que REC solo cree un empalme nuevo.

### Modo carrete

En modo carrete ORGANIZE elige uno de los carretes guardados en la carpeta, o un
carrete nuevo vacío (la última posición). La ventana REEL parpadea. Pulsa otra vez
SPLICE + REC para cargar el elegido. SHIFT + REC en modo carrete mueve el carrete
elegido a `reels/deleted` (nunca se borra del disco).

## 6. Gates y reloj

* **Entradas REC, SPLICE, SHIFT:** un flanco de subida hace lo mismo que pulsar el botón.
* **CLK:** con un reloj conectado, Ferro lo sigue:
  * MORPH hasta las 12:00: cada pulso empieza un gen nuevo (**gene shift**).
  * MORPH pasadas las 12:00: los genes se estiran al periodo del reloj (**time
    stretch**), así VARI-SPEED cambia el tono y el tempo se queda fijo.
  * REC empieza y para en el siguiente pulso.
  * Botón derecho → **Clock input**: *Hybrid* (decide MORPH, como arriba), *Gene shift
    only* o *Time stretch only*.
* **PLAY:** normalizada a alto. Botón derecho → **Play input**:
  * *Classic:* en alto repite; al bajar, el empalme llega a su final y se para. Un
    flanco de subida reinicia el empalme.
  * *Momentary:* suena solo mientras está en alto.
  * *Trigger loop:* cada flanco de subida reinicia el empalme; el nivel bajo se ignora.

## 7. Salidas

* **EOSG:** disparo corto al final de cada empalme o gen.
* **CV OUT:** seguidor de envolvente de la salida (0 a 8 V), o una rampa que sube en
  cada gen (botón derecho → **CV output** → *Gene ramp*).

## 8. Luces (panel Classic)

* **Arcos de VARI-SPEED:** el arco del lado de la dirección muestra la velocidad:
  rojo parado, verde a 1:1, azul claro a +1 octava, melocotón a −1 octava. El otro
  arco muestra MORPH: ámbar a 1/1 (continuo), rojo con huecos, solapes o gene shift
  con reloj, morado con MORPH alto (copias con otro tono), azul en time stretch.
  Los colores cambian poco a poco.
* **Ventana REEL:** un color por carrete. Destella con el reloj, parpadea en modo
  carrete y se ve rosa / blanca en el carrete nuevo vacío.
* **Ventana SPLICE:** muestra siempre el color del empalme actual (rosa, azul claro,
  verde, lila, amarillo, naranja, rojo, blanco y vuelta a empezar). Destella en
  blanco al borrar audio o marcas, y junto con REEL cuando el carrete se llena.
* **Luz del botón SPLICE:** destella en blanco al final de cada empalme o gen.
* **Luz del botón REC:** roja al grabar, parpadea en rojo esperando al reloj; azul,
  verde, naranja o morada durante el auto-nivel (ver sección 3).
* **Luz de SHIFT:** fija cuando está listo, parpadea mientras se carga o guarda un carrete.
* **Ventana de CV OUT:** se ilumina entera con CV OUT: rojo tenue con poco nivel,
  naranja y casi amarillo con mucho, apagada a 0 V.

## 9. Carretes y archivos

Botón derecho → **Reel**:

* **Load reel (WAV)…:** cualquier WAV (8, 16, 24, 32 bits entero o float, mono o
  estéreo, cualquier frecuencia). Se convierte a la frecuencia de Rack. Las marcas
  cue se convierten en empalmes.
* **Save reel as (WAV)…:** float de 32 bits estéreo con los empalmes como marcas cue.
* **Open reels folder** y **Clear reel**.

El carrete también se guarda dentro del patch (`reel.wav` en el almacenamiento del
patch), así un patch siempre se abre con su sonido.

## 10. Otras opciones

* **Record input only (not the S.O.S. mix):** graba solo la entrada, aunque oigas la mezcla.
* **Smoother gene windows:** fundidos más largos en cada gen, más suave para nubes.
* **Phase modulation from IN R (IN L empty):** con IN L sin conectar, IN R mueve la
  posición de lectura de las cabezas en vez de grabarse.

## 11. Ideas de patch

* **Looper de cinta:** GENE SIZE todo a la izquierda, MORPH a las 9:00. Graba una frase
  y luego añade capas con S.O.S. sobre la 1:00.
* **Nube granular:** GENE SIZE sobre las 2:00, MORPH pasada la 1:00, un LFO lento en SLIDE.
* **Troceador rítmico:** reloj en CLK, MORPH bajo, GENE SIZE a las 12:00.
* **Time stretch:** reloj en CLK, MORPH pasadas las 12:00, transporta con VARI-SPEED.
* **Secuenciador de empalmes:** CV escalonado en ORGANIZE, EOSG a un módulo de batería.

El patch de ejemplo `patches/Ferro Basic.vcv` trae un carrete con cuatro empalmes.
