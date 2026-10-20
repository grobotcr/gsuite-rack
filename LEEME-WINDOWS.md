# GSUITE RACK — Windows Alpha 0.4

Descomprime y abre GSUITE RACK.exe. Aplicacion portable x64, sin firma digital.
Esta version incorpora una vista OVERVIEW de 16 canales por banco y una vista
RACK para ocho efectos, ruteo, ganancia, mute y bypass.

## Abrir plugins
Editor seguro esta activado al arrancar y abre los parametros genericos.
PARAM siempre abre esos parametros. Para ver la interfaz del fabricante,
desactiva Editor seguro y pulsa Abrir. Las ventanas originales siguen
procesandose dentro del host; un fallo nativo puede cerrar la app.
Se ha revisado el ciclo de vida y el escalado de ventanas. La compatibilidad
con cada plugin comercial necesita pruebas, incluidos los CLA de Waves.

## Waves y CLA V15
Escanea C:\Program Files\Common Files\VST3, donde se instalan los archivos
WaveShell...VST3...x64.vst3. No cargues los componentes internos de
C:\Program Files (x86)\Waves\Plug-Ins V15 como si fueran VST3.
Si WaveShell pide localizar la carpeta Waves, entonces indica Plug-Ins V15.
Escanea todos los WaveShell V15 instalados: distintos shells pueden contener
distintos plugins. Activa las licencias con Waves Central.
Si un escaneo anterior fallo, reintenta los archivos excluidos desde Opciones
en Escanear VST3. Cada shell tiene hasta cinco minutos para terminar.
Selecciona la variante Mono/Stereo compatible con el rack.
En Waves / CLA elige Buscar todos los WaveShell instalados. Esta busqueda fuerza\nla lectura incluso si una busqueda anterior habia excluido un shell.\nEl resultado muestra cuantos efectos devolvio cada WaveShell y cuantos\nnombres CLA se detectaron. Tambien puedes seleccionar un WaveShell VST3\nen otra ubicacion. Se guarda waves-ultimo-escaneo.txt en Diagnostico.

## Audio
Para probar con el PC, selecciona Windows Audio/WASAPI en Dispositivo.
Para X32 Rack, XR18, WING, Ui24R o Qu-32, instala el controlador oficial de
Windows del modelo/interfaz y selecciona ASIO. No se incluyen controladores.
En Qu-32 utiliza 48 kHz. Comienza con un buffer de 256 muestras.
Revisa entradas, salidas y envios/retornos antes de activar audio.
La app arranca silenciada. Los cambios de ruteo/plugins vuelven a silenciarla.

## Diagnostico
El boton Diagnostico abre la carpeta de datos. diagnostico.log registra
escaneo, numero de efectos encontrados, carga y apertura de editores.
En Windows tambien se intenta guardar ultimo-fallo.dmp ante un fallo nativo.
Si sigue cerrandose, envia el registro y el nombre exacto del plugin.
Los registros pueden contener rutas y nombres de usuario: revisalos antes de compartirlos.

## Limites
Sin PDC entre racks, instrumentos, MIDI externo, sidechain externo ni
redundancia. El escaneo esta aislado; el procesamiento y los editores no.
La compilacion comprueba ruteo y arranque del escaner. Ademas se prueba un
VST3 interno: escaneo, carga, procesamiento, guardar/abrir sesion y 24 ciclos
de ventanas nativas/genericas. No sustituye la prueba con consolas y Waves.
Los plugins comerciales y sus licencias no estan incluidos.

Proyecto JUCE 8.0.12. Conserva sus licencias. Para compilar utiliza CMake,
Visual Studio C++ y PowerShell 7 con Compilar-Windows.ps1.
