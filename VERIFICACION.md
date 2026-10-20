# Estado de verificación — GSUITE RACK 0.2 — 19 de octubre de 2026

## Ejecutado

- Pruebas C++ de ruteo compiladas con g++ en Linux x86_64 usando C++17,
  `-Wall -Wextra -Werror -fsanitize=address,undefined`.
  Resultado: `Routing tests passed`, salida 0, sin avisos de los sanitizadores.
- Casos cubiertos: puertos desconectados, fuera de rango e inactivos; copia de
  entrada; suma de varios racks; detección de un pico combinado superior a
  0 dBFS; conservación de amplitud sin limitación; saneamiento de NaN/Inf;
  bloque de cero muestras y bloque más corto.
- Comprobación de sintaxis de Engine.cpp, MainComponent.cpp, Main.cpp y
  PluginScanner.cpp contra las cabeceras oficiales de JUCE 8.0.6 con g++,
  C++17 y `-Wall -Wextra -Werror -fsyntax-only`: sin errores ni advertencias.
- Script de compilación: comprobación de sintaxis con `bash -n`.

Las comprobaciones de sintaxis no compilan ni enlazan los módulos completos de
JUCE y no validan las ramas específicas de Core Audio/macOS. No se presenta
ninguno de esos resultados como prueba de funcionamiento de la aplicación.

## Pendiente

- Compilación universal y enlace de la aplicación en macOS; no existe una .app
  o un .dmg generado. No hay un Mac conectado en los dispositivos disponibles.
- Workflow de GitHub Actions preparado pero no ejecutado.
- Abrir la interfaz y probar permiso de micrófono en macOS.
- Probar procesos de escaneo, timeout, cancelación y plugin que se cierra.
- Probar Waves/WaveShell y al menos un VST3 de otro fabricante.
- Verificar ruteo real con X32 Rack, XR18, WING y Soundcraft Ui24R.
- Verificar orden de plugins, editores, sesiones y recuperación de parámetros.
- Medir latencia real, probar desconexiones, cambios de buffer y carga sostenida.

El script para Mac ejecuta CTest y detiene el empaquetado si falla una prueba.
