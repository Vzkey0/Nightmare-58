# Nightmare 58

## Resumen

**Nightmare 58** es un *souls-like* 3D *low poly* ambientado en una Venezuela distópica entre 2015 y 2018. El protagonista recorre un país golpeado por los apagones, la escasez y la hiperinflación, enfrentando amenazas callejeras y leyendas urbanas venezolanas como **Güino** y **El Silbón**.

Es el proyecto de **Programación 3 (Estructuras de Datos)** (Universidad de Los Andes, B-2026): todas las estructuras de datos de los sistemas del juego —árbol de habilidades, inventario, bestiario, récords de jefes, economía inflacionaria, grafo de niveles, árboles de comportamiento e IA adaptativa de El Silbón— están implementadas estrictamente con **DeSiGNAR** en **C++17**, integrado en **Godot 4.7.2** mediante **GDExtension** (sin GDScript). Soporta **GNU/Linux**, **Windows** y **macOS**.

- Diseño del juego: [docs/PDD.md](docs/PDD.md)
- Documento técnico y evolución semanal: [docs/documento-tecnico.md](docs/documento-tecnico.md) ([PDF](docs/documento-tecnico.pdf))
- Justificaciones de estructuras (`J-001`–`J-024`): [docs/Justificaciones.md](docs/Justificaciones.md)

---

## DeSiGNAR

Todas las estructuras de datos del proyecto provienen de [DeSiGNAR](https://r3mmurd.github.io/DeSiGNAR/) (C++17), incluida como submódulo de Git en `extern/DeSiGNAR`:

- Los encabezados se incluyen directamente (`#include <list.hpp>`, `#include <avltree.hpp>`, etc.).
- Todo vive en el espacio de nombres `Designar` (ej. `Designar::DynArray`, `Designar::HashMap`, `Designar::RankedAVLTree`).
- **Cero contenedores de la STL** en `src/` (`std::vector`, `std::map`, etc.): únicamente DeSiGNAR.

---

## Requisitos

- **Compilador C++17:** GCC 9+ o Clang 13+
- **CMake:** 3.20 o superior
- **Make** (GNU Make) o **Ninja**
- **Git**
- **[Godot 4.7.2-stable](https://godotengine.org/download/archive/4.7.2-stable/)** (versión exacta)

> Las dependencias `extern/DeSiGNAR` y `extern/godot-cpp` llegan automáticamente al clonar con `--recursive`. No se instalan aparte.

---

## Compilar y ejecutar en GNU/Linux (Ubuntu / Debian)

```bash
sudo apt update
sudo apt install -y build-essential cmake make ninja-build git
git clone --recursive https://github.com/Vzkey0/Nightmare-58.git
cd Nightmare-58

# Con Make:
cmake -S . -B build -G "Unix Makefiles"
cmake --build build -j "$(nproc)"

# (O con Ninja, borrando build/ si existía):
# cmake -S . -B build -G Ninja
# cmake --build build

ctest --test-dir build --output-on-failure
./build/nightmare58_cli
```

Genera `game/bin/nightmare58.linux.template_debug.x86_64.so`.

---

## Compilar y ejecutar en Windows (64 bits)

1. Instala [MSYS2](https://www.msys2.org/).
2. Abre la terminal **MSYS2 UCRT64** desde el menú Inicio e instala las herramientas:

   ```bash
   pacman -S --needed git mingw-w64-ucrt-x86_64-gcc mingw-w64-ucrt-x86_64-cmake mingw-w64-ucrt-x86_64-ninja make
   ```

3. Clona en una ruta sin espacios ni OneDrive (ej. `C:\Nightmare-58`) y compila:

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

Genera `game/bin/nightmare58.windows.template_debug.x86_64.dll`.

---

## Compilar y ejecutar en macOS (Apple Silicon e Intel)

```bash
xcode-select --install
brew install cmake ninja git
git clone --recursive https://github.com/Vzkey0/Nightmare-58.git
cd Nightmare-58

# Con Make:
cmake -S . -B build -G "Unix Makefiles"
cmake --build build -j "$(sysctl -n hw.ncpu)"

# (O con Ninja):
# cmake -S . -B build -G Ninja
# cmake --build build

ctest --test-dir build --output-on-failure
./build/nightmare58_cli
```

Genera `game/bin/nightmare58.macos.template_debug.<arch>.dylib`.

> Si clonaste sin `--recursive`, ejecuta: `git submodule update --init --recursive`.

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
| `src/core/` | Lógica independiente del motor (IA, economía, progresión, estructuras DeSiGNAR) |
| `src/game/` | Clases C++ registradas en Godot mediante GDExtension |
| `tests/` | Pruebas unitarias de `src/core/` (`ctest`) |
| `benchmarks/` | 8 benchmarks de rendimiento para estructuras DeSiGNAR |
| `game/` | Proyecto de Godot 4.7.2: escenas, modelos `.glb`, audio, fuentes y UI |
| `art/` | Fuentes `.blend` y scripts de modelado en Blender 5.2 LTS ([guía de arte](docs/art_guide.md)) |
| `extern/` | Submódulos `DeSiGNAR` y `godot-cpp` |
| `docs/` | PDD, guía, convenciones, justificaciones (`J-001`–`J-024`) y documento técnico |

---

## Flujo de trabajo

`main` ← `development` ← `feature/*`. Cada característica se desarrolla en su propia rama y se integra mediante Pull Request con compilación y pruebas automatizadas en GitHub Actions (Linux, Windows y macOS). No se suben archivos compilados ni ejecutables al repositorio.

---

## Créditos

- **Juan Daniel Mendoza Sánchez** — C.I. V-32.269.271
- **Juan Enrique Uzcátegui Zambrano** — C.I. V-32.307.834
- **Jeison David Hernández Peraza** — C.I. V-30.331.825

**Docente:** Prof. Alejandro J. Mujica — Programación 3 (Estructuras de Datos), ULA B-2026.  
**Estructuras de datos:** [DeSiGNAR](https://r3mmurd.github.io/DeSiGNAR/), de Alejandro J. Mujica (licencia MIT).
