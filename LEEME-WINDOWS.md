# G-RACK — Windows Alpha 0.4

Descomprime y abre G-RACK.exe. Aplicación portable x64, sin firma digital.
La interfaz tiene Overview, Rack, Patch, Show, Sesiones y Ajustes. Overview
muestra hasta 16 canales por banco; puedes elegir 8, 16, 24 o 32 canales.
Patch reúne las entradas y salidas; Show muestra 16 teclas asignables y 12
plugins favoritos. Sesiones incluye notas y ocho espacios para snapshots.
En Overview, las 16 teclas y los cuatro grupos MUTE están en el panel derecho.
Clic derecho en una tecla para asignarla o en un grupo para elegir sus canales.

## Abrir plugins
Editor seguro está en Ajustes y arranca apagado. PARAM siempre abre controles
genéricos. Para evitar el editor del fabricante, activa Editor seguro en Ajustes.
Los plugins siguen procesándose dentro del host; un fallo nativo puede cerrar la app.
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
En Waves / CLA elige Buscar todos los WaveShell instalados. Esta búsqueda fuerza
la lectura incluso si una búsqueda anterior había excluido un shell. El resultado
muestra cuántos efectos devolvió cada WaveShell y cuántos nombres CLA se detectaron.
También puedes seleccionar un WaveShell VST3 en otra ubicación. Se guarda
waves-ultimo-escaneo.txt en la carpeta que abre Diagnóstico, dentro de Ajustes.

## Audio
Para probar con el PC, selecciona Windows Audio/WASAPI en Dispositivo.
Para X32 Rack, XR18, WING, Ui24R o Qu-32, instala el controlador oficial de
Windows del modelo/interfaz y selecciona ASIO. No se incluyen controladores.
En Qu-32 utiliza 48 kHz. Comienza con un buffer de 256 muestras.
Revisa entradas, salidas y envios/retornos antes de activar audio.
La app arranca silenciada. Los cambios de ruteo/plugins vuelven a silenciarla.

## Diagnostico
El botón Diagnóstico en Ajustes abre la carpeta de datos. diagnostico.log registra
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


## Seguimiento de canal por red con Mixing Station (Windows y macOS)

1. Abre **Mixing Station de escritorio** en el mismo PC/Mac que G-RACK (o en otro equipo de la red local). Conéctalo a la consola.
2. En los ajustes globales de Mixing Station, activa **HTTP REST** y consulta el puerto configurado (habitualmente 8080).
3. En G-RACK abre **Ajustes / Red → Mixing Station / Red...**. Si ambas aplicaciones están en el mismo equipo, usa `http://127.0.0.1:8080`; en otro equipo, sustituye 127.0.0.1 por su IP y usa su puerto REST.
4. Activa **Seguir canal por red**, asigna cada canal al rack deseado y pulsa **Aplicar**. Los primeros 32 canales se asignan inicialmente 1 a 1. Puedes seleccionar **No seguir** para cualquier canal.
5. Selecciona otro canal en Mixing Station. G-RACK seleccionará el rack asignado y cambiará al banco correspondiente. Con **Abrir último plugin del rack**, abre el último slot usado; si está vacío, abre el primer plugin disponible. En Overview, el editor permanece dentro de Overview.
6. Para seguir botones de selección físicos de la consola, activa en Mixing Station el seguimiento de canal de la consola cuando esté disponible. En los modelos que lo requieran, utiliza seguimiento de Solo/PAFL. La disponibilidad depende del modelo y sus ajustes.

Los números de la tabla corresponden al índice global de canal de la API de Mixing Station más uno. Los canales de entrada suelen ocupar los primeros índices; después pueden venir buses/retornos. Deja sin asignar los que no quieras seguir. Los racks fuera del tamaño activo (8/16/24/32) no se seleccionan y conservan su asignación para cuando vuelvan a estar activos.

El estado de conexión se ve en este cuadro y al colocar el puntero sobre **Ajustes / Red**. G-RACK reintenta la conexión cuando Mixing Station o la consola se desconectan. Los ajustes se guardan para el siguiente inicio.

Esta implementación usa peticiones HTTP de lectura a `/app/state` y `/app/ui/selectedChannel`, fuera del hilo de audio. **No usa ProLink, no aparece en la opción SuperRack de Mixing Station y no necesita su licencia de integración SuperRack.** La licencia habitual de Mixing Station para la consola sigue siendo independiente. Requiere la versión de escritorio con la API: la app de iPad/iPhone/Android por sí sola no proporciona este enlace. No transmite audio por Wi-Fi ni controla parámetros de plugins ni recupera snapshots.

Pruebas automatizadas: conexión HTTP local, índices de canales, errores de respuesta, cambios entre bancos, conservación de Overview, último plugin, racks inactivos, desconexión y reconexión. La prueba con una consola física y Mixing Station real queda pendiente; no se garantiza compatibilidad de todos los modelos sin esa prueba.
