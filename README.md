# Nightmare 58

**Nightmare 58** es un *souls-like* 3D *low poly* ambientado en una Venezuela distópica entre 2015 y 2018. Tras regresar al país en busca de su madre, el protagonista recorre una ciudad marcada por los apagones, la escasez y la hiperinflación, enfrentando amenazas callejeras y leyendas urbanas venezolanas como **Güino** y **El Silbón**.

Todo el juego está escrito en **C++17** e integrado en **Godot 4.7.2** mediante **GDExtension** (sin GDScript), utilizando **DeSiGNAR** como biblioteca exclusiva de estructuras de datos y algoritmos. Soporta **GNU/Linux**, **Windows** y **macOS**.

---

## Características (Capítulo 1)

- **Cinemática de apertura y tutorial interactivo:** viaje nocturno en carro con Luis a través de la ciudad devastada hasta el accidente que inicia el recorrido.
- **Dos regiones jugables conectadas:**
  - **Avenida Devastada:** combate cuerpo a cuerpo con combos, esquiva y fijado de objetivo, Capilla con El Padre (descanso, mejora de estadísticas y viaje rápido), tienda del Bachaquero con economía inflacionaria y árbol de mejoras del machete, y enfrentamiento contra el minijefe **Güino**.
  - **El Llano:** transición nocturna hacia la llanura abierta, capilla avanzada y combate contra el jefe final **El Silbón** en tres fases, con silbido direccional invertido e IA adaptativa que responde al estilo de combate del jugador.
- **Progresión y narrativa ambiental:** economía con lochas y devaluación por días, consumibles y recuerdos equipables, bestiario con desbloqueo progresivo, tabla de récords de jefes y visor interactivo de la foto familiar.
- **Arquitectura modular y verificada:** núcleo C++17 independiente del motor (`src/core/`) con pruebas unitarias (`ctest`), herramienta de diagnóstico (`nightmare58_cli`) y 8 benchmarks de rendimiento en `benchmarks/`.

---

## Documentación

- [Documento técnico](docs/documento-tecnico.md) — arquitectura, subsistemas, benchmarks y evolución del proyecto
- [Justificaciones técnicas (`J-001`–`J-024`)](docs/Justificaciones.md) — selección y medición de cada estructura de datos
- [Lore y narrativa](docs/lore.md) — universo, personajes y arco del Capítulo 1
- [Guía de desarrollo](docs/guia.md) y [Convenciones](docs/Convenciones.md)
- [Guía de arte 3D](docs/art_guide.md) y [Guion de apertura](docs/opening.md)

---

## Estructuras de datos con DeSiGNAR

Todas las estructuras de datos del proyecto provienen de **[DeSiGNAR](https://r3mmurd.github.io/DeSiGNAR/)** (C++17), incluida como submódulo de Git en `extern/DeSiGNAR`:

- **Cero contenedores de la STL** en `src/` (`std::vector`, `std::map`, `std::queue`, etc.): cada sistema —árboles de comportamiento, árbol de habilidades, grafo/árbol de zonas, inventario, bestiario (`Trie`), récords de jefes (`RankedAVLTree` + `quicksort`), cola de entradas, economía inflacionaria (`binary_search`), estelas, diálogos y selección adaptativa de ataques (`FixedHeap`)— opera sobre tipos de `Designar`.
- Los encabezados se incluyen directamente (`#include <mtreenode.hpp>`, `#include <heap.hpp>`, `#include <avltree.hpp>`, etc.) desde `extern/DeSiGNAR`.

---

## Requisitos

- **Compilador C++17:** GCC 9+ o Clang 13+
- **CMake:** 3.20 o superior
- **Make** (GNU Make) o **Ninja**
- **Python 3:** 3.4 o superior *(requerido por `godot-cpp` durante CMake)*
- **Git**
- **[Godot 4.7.2-stable](https://godotengine.org/download/archive/4.7.2-stable/)** *(versión exacta para compatibilidad ABI con `godot-cpp`)*

> Las dependencias `extern/DeSiGNAR` y `extern/godot-cpp` se descargan automáticamente al clonar con `--recursive`. No requieren instalación aparte.

---

## Compilar y ejecutar en GNU/Linux (Ubuntu / Debian)

```bash
sudo apt update
sudo apt install -y build-essential cmake make ninja-build python3 git
git clone --recursive https://github.com/Vzkey0/Nightmare-58.git
cd Nightmare-58

# Con GNU Make:
cmake -S . -B build -G "Unix Makefiles"
cmake --build build -j "$(nproc)"

# (O con Ninja, borrando build/ si existía):
# cmake -S . -B build -G Ninja
# cmake --build build

ctest --test-dir build --output-on-failure
./build/nightmare58_cli
```

Al finalizar, genera `game/bin/nightmare58.linux.template_debug.x86_64.so`.

---

## Compilar y ejecutar en Windows (64 bits)

1. Instala [MSYS2](https://www.msys2.org/).
2. Abre la terminal **MSYS2 UCRT64** desde el menú Inicio e instala las herramientas:

   ```bash
   pacman -S --needed git mingw-w64-ucrt-x86_64-gcc mingw-w64-ucrt-x86_64-cmake mingw-w64-ucrt-x86_64-ninja mingw-w64-ucrt-x86_64-python make
   ```

3. Clona en una ruta corta sin espacios ni sincronización en la nube (por ejemplo `C:\Nightmare-58`) y compila:

   ```bash
   cd /c/
   git clone --recursive https://github.com/Vzkey0/Nightmare-58.git
   cd Nightmare-58

   # Con Ninja (recomendado):
   cmake -S . -B build -G Ninja
   cmake --build build

   # (O con Make):
   # cmake -S . -B build -G "MSYS Makefiles"
   # cmake --build build -j "$(nproc)"

   ctest --test-dir build --output-on-failure
   ./build/nightmare58_cli.exe
   ```

Al finalizar, genera `game/bin/nightmare58.windows.template_debug.x86_64.dll`.

---

## Compilar y ejecutar en macOS (Apple Silicon e Intel)

```bash
xcode-select --install
brew install cmake ninja python3 git
git clone --recursive https://github.com/Vzkey0/Nightmare-58.git
cd Nightmare-58

# Con GNU Make:
cmake -S . -B build -G "Unix Makefiles"
cmake --build build -j "$(sysctl -n hw.ncpu)"

# (O con Ninja):
# cmake -S . -B build -G Ninja
# cmake --build build

ctest --test-dir build --output-on-failure
./build/nightmare58_cli
```

Al finalizar, genera `game/bin/nightmare58.macos.template_debug.<arch>.dylib`.

> Si clonaste sin `--recursive`, inicializa los submódulos con:
> `git submodule update --init --recursive`

---

## Abrir y jugar en Godot 4.7.2

1. Abre **Godot 4.7.2-stable**.
2. Pulsa **Importar**, selecciona `game/project.godot` y haz clic en **Importar y editar**.
3. Pulsa **F5** para ejecutar el juego.

*(Cada modificación al código C++ requiere recompilar con `cmake --build build` y reabrir Godot).*

---

## Estructura del repositorio

| Carpeta | Contenido |
|---|---|
| `src/core/` | Lógica independiente del motor (IA, combate, economía, progresión y estructuras DeSiGNAR) |
| `src/game/` | Clases C++ registradas en Godot mediante GDExtension |
| `tests/` | Pruebas unitarias de `src/core/` (`ctest`) |
| `benchmarks/` | 8 benchmarks de rendimiento para estructuras y algoritmos de DeSiGNAR |
| `game/` | Proyecto de Godot 4.7.2: escenas, modelos `.glb`, audio, fuentes y UI |
| `art/` | Fuentes `.blend` y scripts de modelado en Blender 5.2 LTS ([guía de arte](docs/art_guide.md)) |
| `extern/` | Submódulos `DeSiGNAR` y `godot-cpp` |
| `docs/` | Documento técnico, justificaciones (`J-001`–`J-024`), lore, guías y convenciones |

---

## Flujo de trabajo

`main` ← `development` ← `feature/*`. Cada característica se desarrolla en su propia rama y se integra mediante Pull Request con compilación y pruebas automatizadas en GitHub Actions (GNU/Linux, Windows y macOS). No se suben binarios compilados al repositorio.

---

## Créditos

### Equipo de desarrollo
- **Juan Daniel Mendoza Sánchez**
- **Juan Enrique Uzcátegui Zambrano**
- **Jeison David Hernández Peraza**

### Bibliotecas, motor y recursos
- **[DeSiGNAR](https://github.com/r3mmurd/DeSiGNAR)** ([documentación](https://r3mmurd.github.io/DeSiGNAR/)) — Biblioteca de estructuras de datos y algoritmos en C++17 creada por **Alejandro J. Mujica** (licencia MIT).
- **[Godot Engine 4.7.2](https://godotengine.org/)** y **[godot-cpp](https://github.com/godotengine/godot-cpp)** (licencia MIT).
- **Audio y efectos de sonido:** ver atribuciones completas en [game/audio/CREDITS.md](game/audio/CREDITS.md).
