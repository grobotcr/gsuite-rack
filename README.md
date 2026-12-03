# gsuite-rack
GSUITE RACK — host VST3 para audio en vivo. Compilaciones de prueba para macOS y Windows.

## Interfaz 0.4 (rama `nueva-apariencia`)

- **Mezcla:** 16 canales por banco con celdas de efectos de color, ruteo, volumen con
  triángulo junto a medidores continuos, botón numerado de encendido (mute) y **S** para
  seleccionar. Abajo, la cadena de efectos del canal seleccionado y un vúmetro de salida.
- **Rack:** cadena compacta de 8 espacios y la interfaz del plugin seleccionado dentro de la
  ventana. "Controles genéricos" y "Editor seguro" siguen disponibles; una interfaz que no
  cabe se abre en una ventana aparte.
- Pantalla de inicio, ícono nuevo y tipografía Roboto Condensed (licencia SIL OFL, ver
  `Assets/RobotoCondensed-OFL.txt`).

Los recursos binarios se guardan en `Assets/*.base64` y `Assets/decode_icon.py` los
decodifica al configurar CMake.

Compilar: `bash Compilar-Mac.command` en macOS o `./Compilar-Windows.ps1` en Windows.
Los workflows de GitHub Actions generan la app para ambos sistemas.
