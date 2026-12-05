# Carmesí · cadena vocal VST3

Toda la cadena de voces en un plugin, con interfaz en rojo y negro. Código y diseño propios.

![Interfaz](docs/interfaz.png)

## Plugins incluidos

| Plugin | Contenido |
|---|---|
| Carmesi | Cadena completa |
| Carmesi Tune | Afinación, armonías |
| Carmesi EQ | EQ de voz + Air |
| Carmesi Dynamics | Compresor, de-esser, gate, cinta, color |
| Carmesi Space | Reverb, delay, ducking |
| Carmesi FX | Filtros, formante, modulación, eco, recetas |

## Orden de la señal

Entrada → Tune → Preamp → EQ → Dynamics → Air → FX → Space → Salida

## Funciones

- **Tune:** modos Lead y Dubs; Retune, Humanize, Flex, Vibrato; 12 tonalidades y 9 escalas.
- **Harmony:** dos voces que siguen la escala, con nivel y apertura estéreo.
- **Preamp:** 6 modelos de color (Terciopelo, Consola, Cristal, Bulbo, FET, Moderno).
- **EQ:** Sub, 40, 160, 650, 2.5k, Trim, Low Cut y Hi Cut.
- **Dynamics:** 3 caracteres (Carmesí, Punch, Clean), cinta, color, de-esser 3–8 kHz y gate.
- **Air:** 2.5k, 5k, 10k, 20k y 40k. Las dos últimas actúan como una pendiente limitada por la frecuencia de muestreo.
- **FX:** filtros, saturación, crush, formante con Move, chorus, flanger, doubler, autopan, eco y recetas.
- **Space:** reverb Hall, Plate, Room, Chamber y Ambiente; delay Tape o Digital, Ping-Pong, 1/16 a 1/1 y ducking.
- **Presets:** 16 de fábrica en 4 carpetas, y los tuyos organizados por carpeta.
- **General:** entrada y salida con medidores, botón ON/OFF para comparar, modo de baja latencia (~6 ms; normal ~36 ms) y sincronía con el tempo del DAW.

Los presets no cambian la tonalidad, la escala, la baja latencia ni las ganancias de entrada y salida.

## Compilar en GitHub (sin instalar nada)

1. Crea un repositorio vacío en GitHub.
2. Sube **todo** el contenido de esta carpeta, incluida `.github` (es una carpeta oculta). Con git:
   ```
   git init -b main
   git add .
   git commit -m "Carmesi 1.0"
   git remote add origin https://github.com/TU_USUARIO/carmesi.git
   git push -u origin main
   ```
3. Abre la pestaña **Actions** y espera a que termine *Compilar VST3 (Windows)*.
4. Descarga el artefacto **Carmesi-VST3-Windows** y sigue `INSTALAR.txt`.

Para publicar una versión descargable en *Releases*: `git tag v1.0.0 && git push origin v1.0.0`.

## Compilar en tu PC

Requiere Visual Studio 2022 (C++), CMake 3.22+ y Git.

```
cmake -S . -B build -A x64
cmake --build build --config Release --parallel
ctest --test-dir build -C Release --output-on-failure
```

## Licencia

Usa [JUCE 9](https://juce.com), con licencia AGPLv3 o comercial. Si distribuyes el plugin sin publicar tu código bajo AGPLv3, necesitas revisar las condiciones de la licencia de JUCE.
