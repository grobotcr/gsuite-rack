# G-RACK — macOS 0.4 (código listo para revisión)

Proyecto nativo de un host VST3 para audio en vivo. Este paquete contiene el
código fuente y el proceso de compilación; **no contiene una aplicación .app ya
compilada**. No ha sido ejecutado ni probado con hardware de audio en macOS.

## Funciones escritas

- 8, 16, 24 o 32 canales activos, mono o estéreo, con 8 efectos VST3 en serie por canal.
- Escaneo VST3 en un proceso separado por candidato, incluyendo Waves/WaveShell,
  con tiempo límite y cancelación. Su funcionamiento en macOS sigue pendiente
  de probar.
- Ventanas originales de plugins o editor genérico cuando no hay interfaz.
- Selección independiente de entradas y salidas físicas por rack.
- En Overview: bancos de hasta 16 canales, búsqueda de VST3 agrupados por función,
  editor de plugin integrado con ajuste proporcional en macOS y panel lateral en Windows, rutas L/R, controles separados de entrada
  y salida y medidores de señal para ambas etapas.
- Menú contextual de Overview para copiar y pegar cadenas de efectos entre racks.
- Indicador de CPU del sistema para macOS.
- Control MIDI opcional desde acciones MIDI personalizadas de Mixing Station;
  requiere un puerto MIDI configurado. No es integración nativa ProLink.
- Medidores por rack, ganancia con suavizado, mute y bypass por rack/plugin.
- Medidor de la suma de salidas y aviso de CLIP que permanece hasta borrarlo.
- Reordenar plugins con las flechas arriba/abajo sin volver a cargarlos.
- Sesiones .gsrack con ruteo, nombres, ganancia, bypass y estado binario VST3;
  admite también las primeras sesiones .gasrack del nombre anterior.
- Carga de sesión por etapas: si falla un plugin, conserva la sesión anterior.
- Inicio silenciado; cambiar dispositivo, rutas o cargar/guardar sesiones
  desactiva la salida. Hay que volver a pulsar ACTIVAR AUDIO.
- Indicador de carga del callback, bloques omitidos y latencia declarada.

La implementación admite efectos con entrada y salida mono o estéreo.
"VST3 de cualquier fabricante" no significa compatibilidad garantizada con
todos los plugins. Los plugins deben ser versiones para macOS, estar instalados
y activados y admitir el formato de canales elegido. Los .vst3 para Windows no
se pueden cargar en Mac. Un proceso arm64 requiere plugins arm64; para plugins
solo Intel se debe ejecutar la aplicación universal mediante Rosetta si está
disponible en ese Mac. No hay puente interno entre arquitecturas.

## Compilar en un Mac

Necesitas herramientas de línea de comandos de Apple, Git, CMake 3.22 o posterior
y conexión a Internet para descargar JUCE. La configuración apunta a macOS 11
o posterior y produce un binario universal arm64/x86_64. Es un objetivo de
compilación, no una matriz de sistemas ya verificada.

1. Descomprime el paquete en el Mac.
2. Instala las herramientas de Apple si faltan: `xcode-select --install`.
3. Instala CMake desde https://cmake.org/download/ o con Homebrew si ya lo usas:
   `brew install cmake`.
4. Abre Terminal. Escribe `cd `, arrastra la carpeta del proyecto a Terminal y
   pulsa Enter.
5. Ejecuta `bash Compilar-Mac.command`.

Si compila y pasan las pruebas, Finder mostrará `G-RACK.app` dentro de
`build-mac/GSuiteRack_artefacts/Release/`. El ZIP de la app se crea en `dist/`.
El ZIP no está firmado por un desarrollador Apple ni notarizado; macOS puede pedir autorización para abrirlo.
Un fallo de compilación debe corregirse antes de continuar con pruebas de audio.

También se incluye un workflow manual de GitHub Actions para compilar y guardar el
paquete en un runner Mac. Está preparado pero no ha sido ejecutado. Para usarlo,
el contenido de esta carpeta debe estar en la raíz de un repositorio GitHub.
Los cambios están guardados en una rama de revisión; el flujo de Mac solo se inicia manualmente.

## Ajustar cantidad de canales

El selector superior permite elegir 8, 16, 24 o 32 canales en Mac y Windows.
Con 24 o 32 canales, usa los botones de bancos para ver el resto.
Al reducir la cantidad se silencia el audio; los canales ocultos dejan de procesar
audio, pero conservan sus plugins y rutas si luego vuelves a ampliarla.
La cantidad activa se guarda con la sesión; las sesiones anteriores usan 32.

## Primera prueba con tus consolas

X32 Rack, XR18, WING y Soundcraft Ui24R se usarán como dispositivos de audio
cuando su conexión/interfaz aparezca en macOS. La app no controla los previos,
faders ni escenas de la consola. No configura automáticamente envíos/retornos,
tarjetas de expansión ni redes de audio.

1. Conecta una consola al Mac por su interfaz de audio y confirma que aparece
   en Configuración de Audio MIDI. El puerto de control/red de una consola no
   equivale automáticamente a una interfaz de audio.
2. Abre G-RACK y acepta el permiso de micrófono de macOS cuando aparezca.
3. En **Dispositivo**, selecciona la consola y activa las entradas y salidas que
   vas a usar. Para empezar puedes probar 48 kHz y 128 o 256 muestras, según lo
   que soporte el dispositivo; ajusta después con mediciones reales.
4. Cierra ese panel. En un rack asigna una entrada y una salida. Para estéreo,
   selecciona Estéreo antes de cargar plugins y asigna L y R por separado.
5. En la consola, configura el envío al ordenador y el retorno correspondiente.
   El retorno procesado no debe volver a alimentar su propio envío. Empieza
   con el retorno bajo y los altavoces silenciados mientras revisas las rutas.
6. Pulsa **Escanear VST3**, después **Opciones / Buscar VST3** y escanea las
   carpetas instaladas. Habitualmente están en `/Library/Audio/Plug-Ins/VST3`
   y `~/Library/Audio/Plug-Ins/VST3`. Cierra el panel al terminar.
7. Carga un efecto en el primer espacio, abre su ventana y pulsa
   **ACTIVAR AUDIO**. Prueba primero un solo canal.
8. Guarda una sesión .gsrack. Al abrirla, revisa el dispositivo y los números
   de puerto antes de activar audio: esos números pueden significar cosas
   distintas en otra consola.

Los racks asignados a la misma salida se suman. El indicador **SUMA** muestra
el mayor pico de las salidas combinadas. **CLIP** queda encendido al llegar a
0 dBFS; usa **Borrar CLIP** para reiniciarlo. Es un aviso, no un limitador.
SILENCIAR TODO silencia las salidas de esta app; no sustituye un mute físico
de la consola.

## Límites actuales

- Código macOS 0.4 sin aplicación compilada/enlazada ni pruebas de audio, carga o latencia.
  Se ha comprobado sintaxis del código común contra JUCE 8.0.12 en Linux; la rama de
  las API de macOS y el paquete universal requieren un Mac para verificarse.
- No promete la estabilidad ni todas las funciones de SuperRack Performer.
- El escaneo se implementa en procesos auxiliares. La ejecución de los plugins
  cargados sigue dentro del proceso del host: un plugin que falle durante el
  procesamiento puede cerrar la app. No hay redundancia ni recuperación de audio
  automática. No se ha probado todavía el aislamiento del escaneo en macOS.
- Sin compensación de latencia entre racks, sidechain externo, instrumentos,
  MIDI de plugins, sincronización de tempo del host, buses surround, snapshots instantáneos
  ni redundancia.
- El bypass no compensa latencia y puede producir cambios audibles; no es un
  bypass físico ni una conmutación garantizada sin clics.
- Cambios de estructura, orden de plugins y sesiones silencian el audio. Los parámetros dentro
  del editor del plugin se pueden ajustar durante el procesamiento.
- El indicador de latencia usa valores declarados, no una medición del trayecto
  consola → Mac → consola. No incluye todas las conversiones o transportes.
- La capacidad de 32 racks no garantiza que el Mac pueda ejecutar 256 plugins.
- No incluye plugins comerciales ni sus licencias.
- La versión de Windows queda pendiente; el enfoque actual es macOS/Core Audio.

## Verificación pendiente en Mac

Compilar universal, ejecutar CTest, abrir la app, comprobar permiso de micrófono,
probar audio sin plugins, escanear Waves y al menos otro fabricante, abrir sus
editores, guardar/recuperar parámetros, probar mono/estéreo, puertos inactivos,
desconexión de consola, cambio de frecuencia/buffer, sesiones con plugins
ausentes y una sesión larga con la carga real. Medir latencia de ida y vuelta
y respuesta ante sobrecarga antes de considerar uso en un servicio.

## Dependencias y licencia

JUCE se descarga del repositorio oficial en la etiqueta 8.0.6. Esa dependencia
conserva sus propias licencias; revisa las condiciones de JUCE y VST3 antes de
distribuir la app. El código propio de este paquete se publica bajo MIT, según
LICENSE. Este proyecto es independiente de Waves y de los fabricantes de
consolas. No es SuperRack Performer ni un producto oficial de esas marcas.

Documentación de referencia:

- https://docs.juce.com/master/classjuce_1_1AudioIODeviceCallback.html
- https://docs.juce.com/master/classjuce_1_1PluginListComponent.html
- https://github.com/juce-framework/JUCE/tree/8.0.6


## Seguimiento de canal por red con Mixing Station (Windows y macOS)

1. Abre **Mixing Station de escritorio** en el mismo PC/Mac que G-RACK (o en otro equipo de la red local). Conéctalo a la consola.
2. En los ajustes globales de Mixing Station, activa **HTTP REST** y consulta el puerto configurado (habitualmente 8080).
3. En G-RACK abre **Ajustes / Red → Mixing Station / Red...**. Si ambas aplicaciones están en el mismo equipo, usa `http://127.0.0.1:8080`; en otro equipo, sustituye 127.0.0.1 por su IP y usa su puerto REST.
4. Activa **Seguir canal por red**, asigna cada canal al rack deseado y pulsa **Aplicar**. Los primeros 32 canales se asignan inicialmente 1 a 1. Puedes seleccionar **No seguir** para cualquier canal.
5. Selecciona otro canal en Mixing Station. G-RACK seleccionará el rack asignado y cambiará al banco correspondiente. Con **Abrir último plugin del rack**, abre el último slot usado; si está vacío, abre el primer plugin disponible. En Overview, macOS ajusta el editor al espacio disponible dentro de la misma ventana.
6. Para seguir botones de selección físicos de la consola, activa en Mixing Station el seguimiento de canal de la consola cuando esté disponible. En los modelos que lo requieran, utiliza seguimiento de Solo/PAFL. La disponibilidad depende del modelo y sus ajustes.

Los números de la tabla corresponden al índice global de canal de la API de Mixing Station más uno. Los canales de entrada suelen ocupar los primeros índices; después pueden venir buses/retornos. Deja sin asignar los que no quieras seguir. Los racks fuera del tamaño activo (8/16/24/32) no se seleccionan y conservan su asignación para cuando vuelvan a estar activos.

El estado de conexión se ve en este cuadro y al colocar el puntero sobre **Ajustes / Red**. G-RACK reintenta la conexión cuando Mixing Station o la consola se desconectan. Los ajustes se guardan para el siguiente inicio.

Esta implementación usa peticiones HTTP de lectura a `/app/state` y `/app/ui/selectedChannel`, fuera del hilo de audio. **No usa ProLink, no aparece en la opción SuperRack de Mixing Station y no necesita su licencia de integración SuperRack.** La licencia habitual de Mixing Station para la consola sigue siendo independiente. Requiere la versión de escritorio con la API: la app de iPad/iPhone/Android por sí sola no proporciona este enlace. No transmite audio por Wi-Fi ni controla parámetros de plugins ni recupera snapshots.

Pruebas automatizadas: conexión HTTP local, índices de canales, errores de respuesta, cambios entre bancos, conservación de Overview, último plugin, racks inactivos, desconexión y reconexión. La prueba con una consola física y Mixing Station real queda pendiente; no se garantiza compatibilidad de todos los modelos sin esa prueba.


### Behringer WING por USB (macOS)

1. Conecta el puerto USB de audio de la WING al Mac. En G-RACK, abre **Dispositivo**, elige la interfaz USB de la WING como entrada y salida y activa los puertos que utilizarás.
2. En la WING, asigna el envío de un insert externo a una salida USB libre (por ejemplo, USB 1) y el retorno del insert a la entrada USB correspondiente. En G-RACK, selecciona esa entrada y salida en un rack mono y carga un VST3 mono. Para estéreo, reserva dos puertos.
3. Verifica primero un canal con el insert en bypass y el nivel bajo. Activa el procesamiento y compara la señal. Evita reenviar el retorno USB a su propio envío.
4. Si quieres seguimiento de canal, conecta Mixing Station de escritorio a la WING por red y configura **Ajustes / Red** en G-RACK. La conexión USB lleva el audio; Mixing Station solo comunica la selección de canal.

La WING ofrece hasta 48 entradas y 48 salidas USB; G-RACK conserva su límite de 32 racks. El ruteo debe comprobarse en la consola antes de usarlo en vivo.
