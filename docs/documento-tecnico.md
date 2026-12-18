# Nightmare 58: Documento de diseño técnico

| | |
|---|---|
| **Autores** | Juan Daniel Mendoza Sánchez, Juan Enrique Uzcátegui Zambrano, Jeison David Hernández Peraza |
| **Estado** | Capítulo 1 jugable — Entrega final |
| **Versión** | 1.5, 2026-12-18 (ver [historial](#c-historial-de-versiones)) |
| **Relacionados** | [Convenciones](Convenciones.md) (estándares de código), [Justificaciones](Justificaciones.md) (por qué cada estructura), [lore](lore.md), [guía de arte](art_guide.md), [apertura](opening.md), [guía de desarrollo](guia.md) |

## 1. Introducción y visión general

### 1.1 Resumen

Nightmare 58 es un *souls-like* 3D *low poly* en **C++17** sobre **Godot 4.7.2** (GDExtension).
**Todas las estructuras de datos del juego (tanto en el núcleo como en la capa de motor, con 0
contenedores STL en todo `src/`) provienen de [DeSiGNAR](https://github.com/r3mmurd/DeSiGNAR)**
(creada por Alejandro J. Mujica, licencia MIT). La lógica vive en una librería estática sin
dependencia de Godot que se prueba y mide desde terminal; una capa delgada la conecta al motor
con fronteras protegidas contra excepciones.

**Alcance del Capítulo 1:** experiencia jugable completa: cinemática de apertura
en carro, tutorial interactivo de 3 tarjetas con placas `Enter` y `H`, Avenida Devastada
(capilla con El Padre, Bachaquero con tienda y árbol del machete, combate, viaje rápido
jerárquico mediante `WorldTree` y minijefe Güino), transición a El Llano (camino nocturno
con perros y capilla avanzada), jefe final El Silbón con 3 fases, silbido invertido,
selección de ataques por prioridad (`FixedHeap`) con extracción de respaldos y adaptación en
vivo mediante ventana deslizante (`FixedQueue` + `combat_profile.json`), bestiario con
desbloqueo por combate, tabla de récords de jefes (`quicksort` + `RankedAVLTree`), visor
interactivo de la foto familiar y secuencia de victoria con cierre del prototipo.

### 1.2 Objetivos y no objetivos

**Objetivos**

- Que las estructuras de datos de DeSiGNAR impulsen cada subsistema real del juego, todas
  documentadas en fichas (`J-001` a `J-024`) y respaldadas por 8 benchmarks en Release.
- Separar reglas (`src/core/`) de motor (`src/game/`) para compilar, probar y medir sin abrir Godot.
- Mantener **0 contenedores STL** (`std::vector`, `std::map`, `std::queue`, etc.) y **0 GDScript**
  en toda la lógica del juego.
- Compilar y pasar pruebas en Linux, Windows y macOS en cada pull request.
- Correr en hardware modesto: renderer Compatibility y presupuesto de 16,6 ms por frame.

**No objetivos**

- Contenedores de la STL o `Array`/`Dictionary` de Godot en la lógica.
- GDScript: toda la lógica del juego se implementa en C++17.
- Capítulos posteriores al 1, finales múltiples o árboles de diálogo ramificados.

### 1.3 Contenido y trazabilidad

Este documento explica **cómo está construido** el juego, su arquitectura y su evolución semanal.
Las secciones 1 a 8 siguen el formato de documento de diseño de software; los anexos
recogen pruebas y benchmarks, el avance semana tras semana y el historial de versiones.

Cada decisión técnica es trazable en tres pasos: **requisito de diseño** → **decisión y
medición** (ficha `J-xxx` en [Justificaciones.md](Justificaciones.md)) → **código**
(comentario `// J-xxx:` junto a la declaración).

## 2. Arquitectura del sistema

```mermaid
flowchart TD
  G["Godot 4.7.2<br/>render, físicas, audio, escenas .tscn"]
  E["src/game/ — nightmare58_ext (librería dinámica)<br/>nodos C++ protegidos con N58::safe_call + contenedores DeSiGNAR (J-023)"]
  C["src/core/ — nightmare58_core (librería estática)<br/>reglas puras: IA, perfil adaptativo, combate, progreso, bestiario, récords, mundo"]
  D["extern/DeSiGNAR<br/>estructuras de datos y algoritmos"]
  T["tests/test_core, benchmarks/ (8) y nightmare58_cli"]
  G <-->|GDExtension / godot-cpp| E
  E -->|pregunta reglas| C
  C --> D
  E -.->|J-023: 0 STL| D
  T --> C
```

**Estilo:** arquitectura en capas estricta. `src/core/` jamás incluye encabezados de Godot;
`src/game/` traduce tipos del motor y protege los puntos de entrada con `N58::safe_call`.

**Decisiones clave y sus costos**

| Decisión | Ganamos | Pagamos |
|---|---|---|
| Núcleo (`src/core/`) libre de Godot | Pruebas unitarias y 8 benchmarks nativos en segundos | `src/game/` traduce tipos (`Vector3` ↔ escalares) |
| Excepciones de DeSiGNAR atrapadas con `N58::safe_call` | Un fallo no tumba Godot ni cierra el juego | Habilitar excepciones en `godot-cpp` desde CMake |
| Cero reservas de memoria por frame en código crítico | Sin tirones ni fragmentación en combate | Contenedores fijos (`FixedQueue`, `FixedHeap`, `FixedDeque`, `FixedArray`) dimensionados a mano |
| 0 contenedores STL también en `src/game/` (J-023) | Coherencia total con DeSiGNAR y cachés `O(1)` | Sustituir contenedores estándar en audio, VFX, estela y diálogos |
| Enemigos deciden a 10 Hz, raycast a 5 Hz (J-005) | Costo de IA < 0,0003 % de un frame | Hasta 0,1 s de latencia de reacción (más natural) |
| `PlayerController` dividido en 3 unidades (`controller`, `combat`, `interaction`) | Mantenimiento claro y compilación incremental rápida | Encabezado interno compartido (`player_internal.hpp`) |
| Arte modelado en Blender 5.2 LTS y exportado a `.glb` | Estética low poly consistente y reproducible | Reexportación e importación en Godot ante cambios |

## 3. Diseño de datos

### 3.1 Marco teórico: estructuras de DeSiGNAR utilizadas

Todos los subsistemas del Capítulo 1 están implementados y justificados sobre
[DeSiGNAR](https://r3mmurd.github.io/DeSiGNAR/) (fichas `J-001` a
`J-024`; `J-011` fue retirada al eliminarse la mecánica del fantasma). Complejidades,
alternativas descartadas y resultados de benchmark viven en [Justificaciones.md](Justificaciones.md).

| Sistema | Estructura / Algoritmo (DeSiGNAR) | Por qué, en una línea | Ficha |
|---|---|---|---|
| Árbol de habilidades | `MTreeNode` | Jerarquía real padre-hijos; la UI dibuja recorriendo el nodo | J-001 |
| IA de enemigos comunes | Árbol de comportamiento sobre `MTreeNode` | Recorrido determinista `O(n)` sin reservar memoria | J-002 |
| Rotación de ataques | `DynQueue` | El ataque usado pasa al final en `O(1)` | J-003 |
| Búfer de inputs | `FixedQueue` (cap. 2) | FIFO `O(1)` sin reservas en `_physics_process` | J-004 |
| Frecuencia de IA | Reloj 10 Hz + raycast 5 Hz | Acota el costo de decisiones y da reacción natural | J-005 |
| Turnos de ataque | Contador (`AttackTurns`) | `O(1)` sin que los enemigos mantengan listas entre sí | J-006 |
| Catálogo de objetos | `HashMap` + `DynArray` | Clave de texto → `ItemId` `O(1)` promedio → acceso `O(1)` | J-007 |
| Cantidades del inventario | `DynArray` por `ItemId` | Acceso directo `O(1)`, sin búsqueda lineal | J-008 |
| Orden del inventario | `merge_sort` | `O(n lg n)` estable (verificado en `test_core`) | J-009 |
| Tabla de botín | Pesos acumulados + recorrido lineal | Con `n` pequeño supera a `binary_search` en medición | J-010 |
| Estado del mundo y bestiario | `DynBitSet` (256 bits) | 1 bit por pickup, portón, consejo, capilla y bestia derrotada (`O(1)`) | J-012 |
| Ranura de objeto rápido | `FixedQueue` (cap. 12) | El frente es el objeto en mano; rotar es `O(1)` sin reservas | J-013 |
| Menús anidados | `FixedStack` (cap. 8) | Volver atrás restaura pantalla y fila con guardas de borde | J-014 |
| Tasa de cambio por día | `DynArray` + `binary_search` | Tabla de escalones ordenada, `O(lg n)` | J-015 |
| Estados alterados | `SLList` | Quemaduras acumulables; borrar al recorrer en `O(1)` | J-016 |
| IA de El Silbón | `FixedHeap` (cap. 7) + fases `O(1)` | Prioridad dinámica + extracción de respaldos `O(lg k)` sin reservas | J-017 |
| Lock-on | `DynArray` + `insertion_sort` | Óptimo para ≤ 8 objetivos; punto de cruce medido vs `QuadTree` (~400) | J-018 |
| Bestiario | `Trie<char>` + `HashMap` + `quicksort` | Prefijos en `O(L)` en núcleo; vistas ordenadas en UI y desbloqueo por combate | J-019 |
| Zonas y viaje rápido | `WorldTree` sobre `MTreeNode` | Jerarquía capítulo → región → capilla con poda de ramas bloqueadas | J-020 |
| Telemetría adaptativa viva | `FixedQueue` deslizante (cap. 32) | Mezcla 55 % hábitos recientes y 45 % historial en `O(1)` sin reservas | J-021 |
| Récords de jefes | `RankedAVLTree` + `quicksort` | Rango global y `k`-ésimo mejor en `O(lg n)`; vistas ordenadas `O(n lg n)` | J-022 |
| Capa de motor (0 STL) | `DynQueue`, `FixedDeque` (20), `HashMap`, `FixedArray` | Diálogos, estela del arma y cachés de audio/VFX sin STL | J-023 |
| Combo ligero del jugador | `FixedArray` (3) | Bloque contiguo `O(1)` sin nodos dispersos (reemplaza `SLList`) | J-024 |

### 3.2 Flujo de datos

```mermaid
flowchart LR
  I[Input] --> PC[PlayerController] --> PA["PlayerActions<br/>FixedQueue J-004 + FixedArray J-024"] --> PC
  PC -->|eventos de combate| CP["CombatProfile<br/>FixedQueue 32 J-021"] --> CPF[(combat_profile.json)]
  CP -->|bonos adaptativos| SAI
  S["MeleeEnemy.sense()"] --> TH["think() 10 Hz"] --> BT["BehaviorTree<br/>MTreeNode J-002"] --> EA[EnemyActions]
  SB["SilbonEnemy.sense()"] --> STH["think() 10 Hz"] --> SAI["SilbonAI<br/>FixedHeap J-017 + 3 fases"] --> EA
  SB -->|defeated| VS["SilbonVictorySequence<br/>amanecer, gaita, foto, cierre"]
  TH --> AT[AttackTurns J-006]
  STH --> AT
  SB & S -->|victoria jefe| BR["BossRecords<br/>RankedAVLTree + quicksort J-022"] --> BRF[(boss_records.txt)]
  PC -->|muerte, compra, descanso, bestias| PP["PlayerProgress<br/>DynBitSet J-012 + WorldTree J-020"]
  PP -->|"to_text() / from_text()"| SF[(save_N.txt)]
  GM["GameMenu (FixedStack J-014)"] --> BEST["Bestiary<br/>Trie J-019 + quicksort"]
  GM --> BR
```

### 3.3 Almacenamiento e integridad

- **Partida (`save_<N>.txt`):** todo el estado persistente vive en `PlayerProgress`. La
  primera línea declara cabecera y versión (`1` a `3`), permitiendo cargar partidas previas.
  `from_text()` valida por completo antes de sustituir el estado en memoria.
- **Identidad estable de objetos:** escenas y archivos usan claves de texto (`"hallaca"`,
  `"family_photo"`), traducidas por `HashMap` a `ItemId` en memoria (J-007).
- **Bits de mundo y progreso (`DynBitSet` de 256 bits, J-012):** unifica pickups del mapa,
  portones atajo, diálogos únicos de NPCs, tarjetas/consejos del tutorial, capillas
  descubiertas y criaturas desbloqueadas en el bestiario (bits 230–234) sin romper el
  formato de guardado.
- **Perfil adaptativo (`combat_profile.json`):** `CombatProfileFile` escribe de forma atómica
  por ranura (`user://combat_profile_slot_<N>.json`) y refleja una copia en
  `game/combat_profile.json` con contadores, ventana reciente, estilo detectado y bonos de
  El Silbón. Soporta recarga en caliente (`F10`) desde el panel `F9`.
- **Récords de jefes (`boss_records.txt`):** `BossRecordsFile` persiste la mejor marca única
  por jefe (Güino y El Silbón) mediante `upsert_best()` y `deduplicate_by_boss()`, midiendo
  tiempo, daño recibido y muertes reales de cada combate, con validación estricta en
  `BossRecords::from_text()` y reconstrucción del `RankedAVLTree` (J-022).
- **Opciones (`settings.cfg`):** volumen, sensibilidad y preferencia de guía, independientes
  de las ranuras de partida.

## 4. Diseño de interfaces

No hay red ni servicios externos: todas las interfaces son internas.

| Interfaz | Cómo se comunican |
|---|---|
| Godot ↔ `src/game/` | GDExtension (`register_types.cpp`). Las escenas `.tscn` instancian nodos C++ y fijan sus propiedades exportadas |
| `src/game/` → `src/core/` | Llamadas directas en C++. El motor arma contextos (`EnemyContext`, `CombatProfile`) y el núcleo responde; `src/core/` nunca conoce Godot |
| Fronteras seguras (`safe_guard.hpp`) | `N58::safe_call` / `safe_call_or` envuelven callbacks críticos para atrapar excepciones de DeSiGNAR sin cerrar el motor |
| Animación → código | `AnimationPlayer` invoca métodos del nodo (`cut`, `say`, `send`, `finish` en `OpeningCutscene`) |
| Blender → Godot | Modelos y clips `.glb` exportados desde Blender 5.2 LTS hacia `game/models/` |
| Persistencia de datos | `SaveFile`, `CombatProfileFile` y `BossRecordsFile` leen/escriben archivos atómicos en `user://` |

**Errores, memoria y seguridad:** los nodos Godot se liberan exclusivamente con `queue_free()`;
archivos dañados se descartan sin mutar el estado en memoria (§3.3). Seguridad de red no aplica.

## 5. Diseño de componentes

### 5.1 `src/core/` (reglas puras)

| Módulo | Responsabilidad y estructuras clave |
|---|---|
| `ai/behavior_tree` | Selector/Sequence sobre `MTreeNode` (J-002) y colas `DynQueue` de ataques (J-003). `decide()` puro; `commit()` rota |
| `ai/silbon_ai` | 3 fases (66 % / 33 %), 7 ataques con `FixedHeap` (J-017), extracción de respaldos `prepare_candidates()` / `pop_next_attack()` en `O(lg k)` y curva `smoothstep` del silbido invertido |
| `ai/combat_profile` | Clasifica 7 estilos combinando contadores históricos y ventana deslizante `FixedQueue` (32, J-021) para calcular bonos `[-8, +26]` en `O(1)` |
| `ai/enemy_actions`, `attack_turns` | Tabla de ventanas de impacto de todos los enemigos y control de máximo 2 atacantes simultáneos (J-006) |
| `player/player_actions`, `rage`, `thrown_weapon` | Búfer `FixedQueue` (J-004), combo `FixedArray` (3, J-024), i-frames, estamina, Modo Arrechera y vuelo/rebote del machete |
| `progression/player_progress` | Lochas, inflación (`binary_search` J-015), recargo del Bachaquero, recuperación al morir, `DynBitSet` (J-012) y serialización |
| `progression/bestiary` | Catálogo de 5 criaturas indexado en `Trie<char>` + `HashMap` (J-019), ordenamiento multi-criterio (`Dificultad`, `Zona`, `Descubiertos`, `A-Z`) y bits de desbloqueo por bestia |
| `progression/boss_records` | Tabla de récords por jefe con `RankedAVLTree` (`rank_of`, `kth_best` en `O(lg n)`), `upsert_best()` / `deduplicate_by_boss()` y `quicksort` (J-022) |
| `progression/*` (resto) | `item_catalog` (J-007), `inventory` (J-008/J-009), `loot_table` (J-010), `quick_slots` (J-013), `skill_tree` / `machete_skills` / `player_stats` (J-001) |
| `world/world_tree` | Jerarquía capítulo → regiones → capillas en `MTreeNode` (J-020) para viaje rápido con poda de zonas bloqueadas |
| `combat/*`, `ui/menu_stack` | `health`, `health_trail`, `stamina`, `status_effects` (`SLList` J-016), `lock_on` (`insertion_sort` J-018), `distance`, `menu_stack` (`FixedStack` 8, J-014) |

### 5.2 `src/game/` (capa de motor)

| Carpeta | Clases y responsabilidades |
|---|---|
| `common/` | `safe_guard.hpp` (`N58::safe_call` / `safe_call_or`) para aislar excepciones de DeSiGNAR en bordes GDExtension |
| `player/` | `PlayerController` modularizado en `player_controller.cpp` (ciclo, movimiento, cámara), `player_combat.cpp` (golpes, lock-on, efectos) y `player_interaction.cpp` (diálogos, capillas, viaje rápido `WorldTree`, tienda, HUD, desbloqueo de bestiario y apertura del visor de foto) |
| `enemies/` | `CombatTarget` → `MeleeEnemy` → `SkeletonEnemy`, `RatEnemy`, `DogEnemy`, `GuinoEnemy` (minijefe con recompensa de 400 lochas, Hallaca y +1 Café permanente o Agua bendita); `SilbonEnemy` (jefe adaptativo de 3 fases con `SilbonAI`, extracción de respaldos del heap y señal `defeated`), `BoneProjectile`, `TrainingDummy` |
| `npcs/` | `DialogueNpc` (El Padre en la capilla) y `Merchant` (El Bachaquero con introducción y tienda) |
| `weapons/` | `ThrownMachete` y `WeaponTrail` (`FixedDeque` de 20 muestras, J-023) |
| `world/` | `Chapel`, `ShortcutGate`, `LevelTransition`, `BossArenaTrigger` (cinemática limpia de entrada con silencio, silbido y tarjeta de título), `SilbonVictorySequence` (amanecer, gaita/cuatro, monólogo, foto familiar y hoja final), `MusicManager` (`HashMap` caché J-023), `VfxHelper` (`FixedArray`/`HashMap` J-023 con liberación en `terminate()`), `LootPickup`, `LostLochas`, `OpeningCutscene`; `save_file`, `combat_profile_file`, `boss_records_file` |
| `ui/` | `TitleScreen`, `GameMenu` (capilla, inventario, pausa, bestiario desbloqueable y ordenable, récords limpios, opciones, tienda del Bachaquero con detalle en vivo y visor interactivo de la Foto familiar), `DialogueBox` (`DynQueue` J-023), `TutorialOverlay` (placas reales `Enter` / `H`), `CombatProfileOverlay` (`F9`/`F10`), `SkillTreeView`, `StatBar`, `ItemSlot`, `FacetPlate` (bandera de Venezuela en `STYLE_SELECTED` y filas oscuras `STYLE_LOCKED`), `KeyButton`, `game_settings`, `ui_sounds` |
| `debug/` | `DesignarCheck` (verificación rápida de enlace con DeSiGNAR) |

### 5.3 Escenario de El Llano, El Silbón adaptativo y cierre del prototipo

- **Escenario (`llano.tscn` / `llano.glb`):** camino nocturno de sabana con malla de
  navegación horneada (`game/navigation/llano.tres`), perros patrullando, capilla avanzada
  (`Chapel2`, `Zone::Plain`) enlazada al viaje rápido bidireccional de `WorldTree` (J-020) y
  arena circular de 28 m de radio.
- **Entrada y silbido invertido (`BossArenaTrigger` + `SilbonEnemy`):** al cruzar el umbral,
  se cierra la barrera y corre la cinemática de presentación limpia (silencio, pasos, silbido,
  animación de El Silbón y tarjeta de título `"EL SILBÓN"`, sin subtítulos pequeños que
  distraigan). En combate, el silbido respeta el mito (`docs/lore.md`): tenue cerca (~−25 dB)
  y fuerte lejos (~−1 dB).
- **Combate adaptativo de 3 fases:** `SilbonEnemy` combina `SilbonAI` (`FixedHeap` J-017 con
  extracción de respaldos `O(lg k)`) y la ventana deslizante de `CombatProfile` (J-021),
  sincronizando bonos al inicio y cada 4 s para castigar hábitos sin sacrificar variedad.
- **Victoria y Foto familiar (`SilbonVictorySequence` + visor de foto):** al caer El Silbón
  aparece el banner limpio `"EL SILBÓN DERROTADO"` (sin duplicar los datos del resumen final),
  se frena la inflación en ciudad y llano, se entregan 600 lochas y el `gaita_vinyl`, el cielo
  transiciona a un amanecer cálido con cuatro/gaita (`distant_gaita.ogg`) y el monólogo revela
  la pista única de la madre (`MotherClue` / `family_photo`) al norte de la arena. La hoja
  final resume recompensas y estilo de combate con guardia de entrada (`0,45 s`) y botones
  inequívocos (`E  Explorar` / `E  Ir al menú`). Al recoger la **Foto familiar** (eliminada de
  los drops aleatorios para que sea única) se abre el visor con la ilustración sepia de la
  madre y su nota al reverso, accesible en cualquier momento desde el inventario.

## 6. Diseño de la interfaz de usuario

El estilo visual (placas de yeso rasgado, paleta de calle y fuente) vive en
[art_guide.md#interfaz](art_guide.md#interfaz).

```mermaid
flowchart LR
  T[Título] -->|Nueva partida| N[Ranura y nombre] --> O[Apertura] --> A["Avenida + Tutorial"]
  T -->|Continuar / Cargar| A
  T -->|Capilla de El Llano| L[El Llano]
  A <-->|LlanoExit / WorldTree viaje rápido| L
  A -->|pausa, bolso, capilla, bachaquero| M["GameMenu<br/>FixedStack J-014"]
  M -->|Foto familiar| FV["Visor de Foto<br/>ilustración + nota"]
  M -->|atrás| A
  L -->|victoria sobre El Silbón| V["Cinemática de victoria<br/>y hoja de cierre"]
  V -->|Continuar explorando| L
  V -->|Volver al menú principal| T
```

- **Identidad visual tricolor (`FacetPlate`):** todas las placas seleccionadas (`STYLE_SELECTED`)
  muestran la **bandera de Venezuela** (3 franjas horizontales iguales amarillo/azul/rojo con
  el arco de 8 estrellas blancas en el azul y texto con contorno oscuro legible).
- **Lenguaje de jugador (sin jerga técnica):** ninguna pantalla visible expone nombres de
  algoritmos o archivos (`Trie`, `quicksort`, `RankedAVLTree`, `combat_profile.json`).
- **Tutorial (`TutorialOverlay`):** 3 tarjetas progresivas que avanzan exclusivamente con
  **`Enter`** (sin `Tab`) y se ocultan o abren controles con **`H`**, ambos presentados como
  placas `KeyButton` reales y legibles.
- **Bestiario y Récords (`GameMenu`):** el Bestiario agrupa exclusivamente las 5 criaturas
  combatibles del Capítulo 1, desbloqueando cada una al derrotarla (`???` en botón oscuro antes
  de vencerla) y permitiendo ordenar por *Dificultad*, *Zona*, *Descubiertos* o *A-Z* desde `R`.
  Récords mantiene una única mejor marca por jefe con estadísticas reales del combate (sin
  duplicados ni nombre de usuario).
- **Tienda del Bachaquero:** actualizar la selección por ratón o teclado actualiza al instante
  el nombre, la descripción, la cantidad en bolso y las lochas faltantes antes de comprar.
- **Visor de Foto familiar:** modal centrado con marco de papel vintage, ilustración de la
  madre (`family_photo_full.png`) y nota manuscrita, invocado al recoger la pista en El Llano
  o desde la pestaña Coleccionables (`E  abrir foto`).

## 7. Supuestos y dependencias

| Dependencia | Versión | Nota |
|---|---|---|
| Godot | 4.7.2, renderer Compatibility | Misma versión para todo el equipo |
| `godot-cpp` | 10.0.0 (API 4.7) | Submódulo |
| DeSiGNAR | `extern/DeSiGNAR` | Submódulo, sin modificar |
| GCC 9+, CMake 3.20+, Ninja | | MSYS2 UCRT64 en Windows |
| Blender | 5.2 LTS | Modelado, rig, animación y exportación `.glb` |
| GitHub Actions | `.github/workflows/build.yml` | Compila y ejecuta `test_core` en Linux, Windows y macOS |

**Supuestos, restricciones y riesgos**

- Hardware modesto: renderer Compatibility y presupuesto de 16,6 ms por frame.
- Escala esperada de enemigos activos (≤ 8 simultáneos); en J-010 y J-018 se documentan los
  puntos de cruce empíricos por si capítulos futuros escalan a decenas o cientos de entidades.
- Mitigación de riesgos: CI multiplataforma, pruebas unitarias antes de integrar en Godot,
  fronteras `N58::safe_call` y modularización de `PlayerController`.

## 8. Glosario

| Término | Significado |
|---|---|
| DeSiGNAR | Librería C++ de estructuras de datos y algoritmos usada en todo `src/` (0 STL) |
| GDExtension | Interfaz nativa de Godot para cargar nodos C++ desde una librería compartida |
| Núcleo (`src/core/`) | Reglas puras del juego compilables y medibles sin Godot |
| Ficha `J-xxx` | Justificación formal y benchmark de una estructura en [Justificaciones.md](Justificaciones.md) |
| i-frames | Ventana de invulnerabilidad durante la esquiva |
| Lochas / Inflación | Moneda del juego; pierde valor al descansar por días hasta derrotar al jefe de la zona |
| Capilla | Punto seguro: curar, guardar, subir estadísticas y viajar entre zonas vía `WorldTree` |
| Bachaquero | Mercader sobreviviente; aplica tasa del día y recargo por muertes del jugador |
| Perfil adaptativo | Telemetría en ventana deslizante + JSON que ajusta las prioridades de El Silbón |

## Anexos

### A. Pruebas, diagnóstico CLI y mediciones

- **Pruebas unitarias (`tests/test_core.cpp`, `ctest --test-dir build`):** cubre todos los
  módulos de `src/core/` (árboles de habilidades y comportamiento, acciones/combos, inventario,
  inflación, `WorldTree`, `Bestiary`, `BossRecords`, `SilbonAI`, `CombatProfile` y guardas
  defensivas).
- **Diagnóstico rápido (`nightmare58_cli` / `src/main.cpp`):** ejecutable de terminal que
  ejercita en conjunto los subsistemas DeSiGNAR sin abrir Godot.
- **8 benchmarks en Release (`-O2 -DNDEBUG`, Intel Core i5-13420H, mediana de 101 muestras):**

| Benchmark | Subsistemas medidos | Hallazgo principal (ver [Justificaciones.md](Justificaciones.md)) |
|---|---|---|
| `behavior_tree_benchmark` | `MTreeNode` vs `DynArray` (J-002) | `MTreeNode` ganó en 16 (10,1 ns) y 151 nodos (110 ns) |
| `input_buffer_benchmark` | `FixedQueue` vs `DynQueue` (J-004) | Empate (~0,45 ns); `FixedQueue` garantiza 0 reservas en combate |
| `enemy_ai_benchmark` | 10 Hz vs cada tick; contador vs lista (J-005/J-006) | 10 Hz ahorra ~4,8×; contador `O(1)` evita `O(n²)` en turnos |
| `progression_benchmark` | `HashMap`, `DynArray`, `merge_sort`, lineal, `DynBitSet`, `SLList` (J-007..J-016) | `HashMap` 3× más rápido que binaria; lineal gana en botín pequeño; `DynBitSet` 3× sobre `HashSet` |
| `silbon_ai_benchmark` | `FixedHeap` vs `DynHeap` vs `insertion_sort` (J-017) | ~31 ns en decisión real Fase III; `FixedHeap` 5× más rápido que ordenar en `k = 70` |
| `lock_on_benchmark` | `insertion_sort` vs `merge_sort`; lineal vs `QuadTree` (J-018) | Barrido + `insertion_sort` (~50 ns en `n = 8`); `QuadTree` cruza recién en `n ≈ 400` |
| `bestiary_benchmark` | `Trie<char>` vs barrido lineal (J-019) | Al crecer 10× (`n = 100`), `Trie` varía solo +23 % (~138 ns) y vence al lineal (~185 ns) |
| `boss_records_benchmark` | `quicksort` vs `merge_sort`/`heap_sort` + `RankedAVLTree` (J-022) | `quicksort` ~2× más rápido en `n = 200`; `RankedAVLTree` da rango y `k`-ésimo en ~35 ns |

### B. Avance semana tras semana

Resumen conciso del avance alcanzado cada semana (26 de octubre al 18 de diciembre de 2026) y las
decisiones técnicas que dejó cada iteración. El detalle por commit vive en el historial de git.

#### Semana 1 (26 oct – 1 nov) — Base arquitectónica, combate inicial y guardado
- **Avance:** integración Godot + GDExtension + DeSiGNAR; modelo y animaciones iniciales del
  protagonista y avenida de Caracas; combate con combo ligero de 3 golpes, golpe pesado y
  esquiva; primer enemigo (esqueleto con IA y turnos); sistema base de progreso (inventario,
  lochas, loot, capilla, guardado por ranuras) y pantallas de título, opciones y pausa.
- **Estructuras y decisiones:** separación estricta `src/core/` vs `src/game/`; fichas
  `J-001` a `J-010` y `J-012` a `J-014`; benchmarks iniciales (`behavior_tree`, `input_buffer`,
  `enemy_ai`, `progression`).

#### Semana 2 (2 – 8 nov) — Economía con inflación, tienda del Bachaquero y ruta a la Catedral
- **Avance:** malla de navegación horneada en la avenida; inflación por días con tasa de cambio
  y congelamiento por zona; Bachaquero con compra, venta de coleccionables, recargo por muertes
  y árbol de mejoras del machete (filo, grasas de fuego/hielo, lanzar machete y Modo Arrechera);
  gorra equipable; enemigos rata gigante y perro callejero; ruta a la Catedral y minijefe Güino.
- **Estructuras y decisiones:** `J-015` (`binary_search` en tabla de inflación por escalones) y
  `J-016` (`SLList` para quemaduras acumulables y frío).

#### Semana 3 (9 – 15 nov) — Interfaz "de la calle", árboles vivos y uso de coleccionables
- **Avance:** rediseño completo de menús y HUD con placas de yeso rasgado (`FacetPlate`,
  `KeyButton`, `StatBar`, números de daño y barra de jefe); redibujo del protagonista con
  proporciones finales y textura 4K; uso jugable para recuerdos (vinilo, cromo, dominó) y
  consumibles nuevos (hallaca, papelón con limón y agua bendita); soporte real de hover.
- **Estructuras y decisiones:** ampliación de `J-001` — `SkillTreeView` posiciona medallas y
  enlaces recorriendo directamente el `MTreeNode` del núcleo sin coordenadas fijas.

#### Semana 4 (16 – 22 nov) — Cinemática de apertura y pipeline de personajes
- **Avance:** cinemática de apertura completa en carro (Luis, interior del vehículo, avenida en
  movimiento, choque, esqueletos y despertar), animaciones de pasajero, paquete de audio de
  apertura y kit reutilizable de personajes en Blender (`char_kit.py` + `render_preview.py`);
  primer modelo y animaciones de El Silbón.
- **Estructuras y decisiones:** calle reciclada en cinta en lugar de escenario kilométrico;
  `AnimationPlayer` dirigiendo el guion mediante callbacks a `OpeningCutscene`.

#### Semana 5 (23 – 29 nov) — NPCs interactivos, diálogos y modularización
- **Avance:** modelado y animación de El Padre (capilla) y El Bachaquero (avenida); sistema de
  diálogos con cámara dedicada (`DialogueBox`, `DialogueNpc`, `Merchant`); reorganización del
  proyecto en carpetas por dominio (`npcs/`, `enemies/`, `world/`, `player/`, `ui/`).
- **Estructuras y decisiones:** `DialogueBox` reutilizable para NPCs y secuencias narrativas;
  ajuste formal del alcance del prototipo del capítulo 1.

#### Semana 6 (30 nov – 6 dic) — El Llano, jefe final El Silbón y cierre del bucle de juego
- **Avance:** escenario de El Llano (`llano.glb`, `llano.tscn` y navmesh), transición desde la
  avenida (`LevelTransition`) y `Chapel2`; modelo, audio y combate completo de El Silbón
  (3 fases, 7 ataques, `BoneProjectile`, grito AoE y silbido invertido); `BossArenaTrigger`,
  cinemática de victoria (`SilbonVictorySequence`), `MusicManager` dinámico y `VfxHelper`.
- **Estructuras y decisiones:** `J-017` (`FixedHeap` de DeSiGNAR en `SilbonAI` + fases en `O(1)`
  + benchmark `silbon_ai_benchmark`); desacople jefe/cinemática vía señal `defeated`.

#### Semana 7 (7 – 11 dic) — Accesibilidad, IA adaptativa en JSON y pulido de gameplay
- **Avance:** tutorial interactivo de 3 tarjetas (`TutorialOverlay`) con avisos contextuales;
  pantalla de muerte con resurrección en capilla y fundido de 2 s; viaje rápido bidireccional;
  soporte de ratón y teclado en menús/diálogos; ampliación de `QuickSlots` a 12 consumibles con
  indicador en HUD; perfil adaptativo de combate persistido en `combat_profile.json` con panel
  inspector `F9`/`F10`; optimización de escenarios y animaciones.
- **Estructuras y decisiones:** `CombatProfile` en núcleo puro acoplado al `FixedHeap` de
  `SilbonAI`; ampliación de `J-013` (`FixedQueue` cap. 12); limpieza de dependencias.

#### Semana 8 (12 – 17 dic) — Estructuras faltantes (0 STL), benchmarks y pulido final tras playtest
- **Avance de estructuras y arquitectura:** cierre al 100 % de las estructuras planificadas con
  **0 contenedores STL en todo `src/`**: `WorldTree` para viaje rápido (`MTreeNode`), `Bestiary`
  (`Trie<char>` + ordenamiento `quicksort`), `BossRecords` (`RankedAVLTree` + `quicksort`),
  ventana deslizante de 32 eventos en `CombatProfile` (`FixedQueue`), extracción de respaldos
  `O(lg k)` en `SilbonAI`, `PlayerActions::combo` en `FixedArray`, sustitución de STL en motor
  (`DialogueBox`, `WeaponTrail`, `MusicManager`, `VfxHelper`), guardas `N58::safe_call`,
  modularización de `PlayerController` en 3 archivos y binario diagnóstico `nightmare58_cli`.
- **Pulido de UX/UI tras playtest completo:**
  - Bandera de Venezuela real (3 franjas iguales + arco de 8 estrellas blancas) en todas las
    placas seleccionadas (`FacetPlate`).
  - Tienda del Bachaquero con detalle de ítems en vivo al mover/hover antes de comprar y
    tooltips del árbol acotados al tablero.
  - Tutorial con botones `KeyButton` reales para `Enter` y `H` (eliminando `Tab`).
  - Bestiario con desbloqueo al derrotar criaturas (filas oscuras `???`), ordenamiento útil
    (*Dificultad*, *Zona*, *Descubiertos*, *A-Z*) y récords limpios sin nombre de usuario ni
    tecnicismos en ninguna UI.
  - Recompensa mejorada de Güino (400 lochas + Hallaca + +1 Café permanente / Agua bendita),
    `Foto familiar` como recompensa única de El Silbón con nueva ilustración de la madre y visor
    interactivo abrible al recogerla o desde el inventario.
  - Cinemática inicial de El Silbón sin subtítulos pequeños, banner de victoria sin redundancia
    y hoja final reordenada con guardia de entrada y acciones claras (`E  Explorar` / `E  Ir al menú`).
- **Estructuras y decisiones:** fichas `J-018` a `J-024`, ampliación de `J-014` (`FixedStack`
  cap. 8) y 3 nuevos benchmarks (`lock_on_benchmark`, `bestiary_benchmark`,
  `boss_records_benchmark`).

### C. Historial de versiones

| Versión | Fecha | Cambio |
|---|---|---|
| 1.0 | 2026-11-19 | Primera versión completa |
| 1.1 | 2026-11-19 | Formato de documento de diseño; flujo de datos, interfaz de usuario, errores y trazabilidad |
| 1.2 | 2026-12-03 | Arquitectura de El Silbón (`SilbonAI` + `FixedHeap` J-017), El Llano, silbido invertido y cierre jugable |
| 1.3 | 2026-12-11 | Desarrollo semanal (semanas 5–7), música dinámica/VFX, tutorial, `QuickSlots` (12) y perfil adaptativo en JSON |
| 1.4 | 2026-12-17 | Cierre total de estructuras DeSiGNAR (`J-018` a `J-024`, 0 STL en `src/`), 8 benchmarks con resumen empírico, avance detallado semana tras semana (semanas 1–8) y pulido final de UX/UI tras playtest (bandera de Venezuela, tutorial `Enter`/`H`, bestiario desbloqueable, récords limpios, Bachaquero en vivo, recompensa de Güino y visor de Foto familiar) |
| 1.5 | 2026-12-18 | Consolidación documental del repositorio: eliminación del borrador obsoleto (`PDD.md`), actualización de `README.md`, `lore.md` y guías al alcance real del Capítulo 1, y créditos completos a DeSiGNAR |
