# Nightmare 58: Documento de diseño técnico

| | |
|---|---|
| **Autores** | Juan Daniel Mendoza Sanchez, Juan Enrique Uzcategui Zambrano, Jeison David Hernandez Peraza |
| **Estado** | Entrega final del prototipo del capítulo 1 |
| **Versión** | 1.3, 2026-12-11 (ver [historial](#c-historial-de-versiones)) |
| **Relacionados** | [PDD](PDD.md) (qué es el juego), [Convenciones](Convenciones.md) (cómo se escribe el código), [Justificaciones](Justificaciones.md) (por qué cada estructura), [lore](lore.md), [guía de arte](art_guide.md), [apertura](opening.md) |

## 1. Introducción y visión general

### 1.1 Resumen

Nightmare 58 es un souls-like 3D low poly en C++17 sobre Godot 4.7.2 (GDExtension).
Es el proyecto de Programación 3: todas las estructuras de datos del juego salen de
DeSiGNAR. La lógica vive en una librería sin Godot que se prueba y mide desde la
terminal; una capa delgada la conecta al motor.

**Alcance de la entrega:** prototipo jugable completo del capítulo 1: cinemática de apertura
en carro, tutorial interactivo de 3 tarjetas, avenida devastada (capilla con El Padre,
Bachaquero, combate, viaje rápido bidireccional y minijefe Güino), transición a El Llano
(camino nocturno con perros y capilla avanzada) y jefe final El Silbón con 3 fases, silbido
invertido, adaptación dinámica de ataques según el perfil de combate en JSON y cinemática de
victoria con cierre del prototipo. El proyecto continúa después con los capítulos siguientes.

### 1.2 Objetivos y no objetivos

**Objetivos**

- Que las estructuras de datos hagan funcionar el juego, cada una justificada con su
  ficha y, si es crítica, medida.
- Separar reglas (`src/core/`) de motor (`src/game/`) para probar sin abrir Godot.
- Compilar y pasar pruebas en Linux, Windows y macOS en cada pull request.
- Correr en PCs modestas: renderer Compatibility y presupuesto de 16,6 ms por frame.

**No objetivos**

- Contenedores de la STL o `Array`/`Dictionary` de Godot en la lógica.
- GDScript: toda la lógica del juego se implementa en C++17.
- Capítulos posteriores al 1, finales múltiples, árbol de diálogo.

### 1.3 Contenido y trazabilidad

Este documento explica **cómo está construido** el juego; el diseño de juego vive en
el PDD. Las secciones 1 a 8 siguen el formato de un documento de diseño de software;
los anexos llevan pruebas, el desarrollo por semana y el historial.

Cada decisión se puede rastrear en tres pasos: **requisito** (PDD) → **decisión**
(ficha J-xxx en Justificaciones) → **código** (comentario `// J-xxx:` junto a la
declaración).

## 2. Arquitectura del sistema

```mermaid
flowchart TD
  G["Godot 4.7.2<br/>render, físicas, audio, escenas .tscn"]
  E["src/game/ — nightmare58_ext (librería dinámica)<br/>nodos C++: jugador, enemigos, UI, mundo, armas"]
  C["src/core/ — nightmare58_core (librería estática)<br/>reglas: IA, perfil adaptativo, combate, progreso, economía, guardado"]
  D["extern/DeSiGNAR<br/>estructuras de datos"]
  T["tests/ y benchmarks/"]
  G <-->|GDExtension / godot-cpp| E
  E -->|pregunta reglas| C
  C --> D
  T --> C
```

**Estilo:** arquitectura en capas. Cada capa solo conoce a la de abajo.

**Decisiones clave y sus costos**

| Decisión | Ganamos | Pagamos |
|---|---|---|
| El núcleo no incluye Godot | Se prueba y mide sin el motor | `src/game/` traduce tipos (`Vector3` ↔ números) |
| Las excepciones de DeSiGNAR se atrapan en `src/game/` | Un error no tumba el editor | Activar excepciones en `godot-cpp` desde CMake |
| Nada reserva memoria por frame en código crítico | Sin tirones | Contenedores fijos con capacidad elegida a mano |
| Enemigos deciden a 10 Hz, no cada frame (J-005) | Costo de IA acotado | Hasta 0,1 s de reacción |
| El arte se modela en Blender y se exporta a `.glb` | Modelos low poly consistentes y editables | Cada cambio se reexporta y reimporta en Godot |

## 3. Diseño de datos

### 3.1 Marco teórico: estructuras de DeSiGNAR utilizadas

Cada fila enlaza su ficha en [Justificaciones.md](Justificaciones.md), que tiene
complejidades, alternativas descartadas y mediciones.

| Sistema | Estructura | Por qué, en una línea | Ficha |
|---|---|---|---|
| Árbol de habilidades | `MTreeNode` | Jerarquía real padre-hijos | J-001 |
| IA de enemigos | Árbol de comportamiento sobre `MTreeNode` | DeSiGNAR no lo trae; se guarda en sus nodos | J-002 |
| Rotación de ataques | `DynQueue` | El ataque usado pasa al final, `O(1)` | J-003 |
| Búfer de inputs | `FixedQueue` (2) | FIFO sin reservar memoria por frame | J-004 |
| Turnos de ataque | Contador | Los enemigos no necesitan conocerse | J-006 |
| Catálogo de objetos | `HashMap` + `DynArray` | Clave de texto → `ItemId` → índice `O(1)` | J-007 |
| Cantidades del inventario | `DynArray` por `ItemId` | Acceso directo, sin búsqueda | J-008 |
| Orden del inventario | `merge_sort` | Estable (probado en `test_core`) | J-009 |
| Botín | Pesos acumulados + recorrido lineal | Con `n` pequeño gana a `binary_search` | J-010 |
| Objetos recogidos | `DynBitSet` | Un bit por objeto del mundo | J-012 |
| Objeto rápido | `FixedQueue` (4) | El frente es el objeto en la mano | J-013 |
| Menús anidados | `FixedStack` (4) | Volver atrás recupera pantalla y fila | J-014 |
| Tasa de cambio por día | `binary_search` | Tabla fija ordenada, `O(lg n)` | J-015 |
| Estados alterados | `SLList` | Borrar al recorrer en `O(1)` | J-016 |
| IA de jefe (El Silbón) | `FixedHeap` (7) | Prioridad dinámica + sesgo adaptativo `CombatProfile` sin reservar memoria | J-017 |
| Lock-on | `DynArray` + `insertion_sort` | Pocos objetivos y casi ordenados | Pendiente |
| Combo del jugador | `SLList` | Las mejoras agregan pasos | Pendiente |

Pendientes del PDD sin implementar: trie del bestiario, `quicksort` de
récords, rastro de enemigos. La lista viva está en
[Justificaciones.md#pendientes](Justificaciones.md#pendientes).

### 3.2 Flujo de datos

```mermaid
flowchart LR
  I[Input] --> PC[PlayerController] --> PA["PlayerActions<br/>búfer J-004"] --> PC
  PC -->|telemetría de combate| CP["CombatProfile<br/>análisis y bonos"] --> CPF[(combat_profile.json)]
  CP -->|bonos adaptativos| SAI
  S["MeleeEnemy.sense()"] --> TH["think() a 10 Hz"] --> BT["BehaviorTree.decide()"] --> EA[EnemyActions]
  SB["SilbonEnemy.sense()"] --> STH["think() a 10 Hz"] --> SAI["SilbonAI<br/>FixedHeap J-017 + 3 fases"] --> EA
  SB -->|defeated| VS["SilbonVictorySequence<br/>niebla, música, monólogo, cierre"]
  TH --> AT[AttackTurns]
  STH --> AT
  PC -->|muerte, compra, descanso, victoria| PP[PlayerProgress]
  PP -->|"to_text()"| SF[(Archivo de ranura)]
  SF -->|"from_text()"| PP
```

### 3.3 Almacenamiento e integridad

- **Partida:** todo el estado persistente está en `PlayerProgress` y se guarda como un
  archivo de texto por ranura. La primera línea es una cabecera con versión; se aceptan
  versiones de la 1 a la actual, así las partidas viejas siguen cargando.
- **Integridad:** `from_text()` lee todo antes de aplicar. Si el archivo está dañado o
  la versión no es válida, la partida en memoria no cambia.
- **Identidad de objetos:** clave de texto en escenas y archivos, `ItemId` (índice) en
  memoria. Así renombrar un objeto en pantalla no rompe partidas.
- **Estado del mundo sin campos nuevos:** los objetos colocados y los portones atajo
  comparten el `DynBitSet` de recogidos.
- **Perfil adaptativo de combate (`combat_profile.json`):** `CombatProfileFile` guarda
  por ranura (`user://combat_profile_slot_<N>.json`) y refleja en `game/combat_profile.json`
  un archivo JSON legible con las estadísticas de combate del jugador, el estilo detectado,
  los bonos aplicados a los 7 ataques de El Silbón y el conteo de ataques ejecutados por el
  jefe. Al borrar una ranura se elimina también su perfil asociado; si el JSON se edita en
  vivo, puede recargarse al instante con `F10` desde el panel `F9`.
- **Opciones:** volumen y sensibilidad, en un archivo aparte de las partidas.

## 4. Diseño de interfaces

No hay red ni servicios externos: las interfaces son internas.

| Interfaz | Cómo se comunican |
|---|---|
| Godot ↔ `src/game/` | GDExtension. `register_types.cpp` registra cada clase; las escenas `.tscn` colocan los nodos y fijan sus propiedades exportadas |
| `src/game/` → `src/core/` | Llamadas directas en C++. El juego arma un contexto (por ejemplo `EnemyContext` o `CombatProfile`), el núcleo devuelve una decisión. El núcleo nunca llama al juego |
| Animación → código | `AnimationPlayer` llama métodos del nodo. En la apertura: `cut`, `say`, `send`, `finish` de `OpeningCutscene` ([opening.md](opening.md)) |
| Blender → Godot | `.glb` exportado desde Blender a `game/models/`; los clips se llaman igual que en el código |
| Juego ↔ `combat_profile.json` | Escritura atómica en JSON indentado desde `CombatProfileFile` y recarga en caliente en memoria para sincronizar `SilbonAI` |

**Errores y excepciones**

- DeSiGNAR lanza excepciones; se atrapan en `src/game/` y ninguna llega a Godot.
- Los nodos se liberan con `queue_free()`, nunca con `delete`. Cada puntero tiene un
  dueño claro.
- Un archivo de partida o perfil JSON inválido se rechaza sin modificar el estado (§3.3).

**Seguridad:** no aplica; el juego no usa red ni cuentas.

## 5. Diseño de componentes

### 5.1 `src/core/` (reglas)

| Módulo | Recibe | Devuelve | Lógica |
|---|---|---|---|
| `ai/behavior_tree` | `EnemyContext` (distancia, vida, visión, carga) | Acción a ejecutar | Selector para en el primer éxito, Sequence en el primer fallo. `decide()` es puro; `commit()` rota el ataque |
| `ai/silbon_ai` | Distancia, razón de vida, tiempo, `CombatProfile` | Fase (`Phase1..3`), ataque prioritario (`FixedHeap` J-017), ganancia/dB del silbido invertido | 7 ataques con enfriamientos escalados por fase, sesgo adaptativo `[-8, +26]` sobre el heap, transiciones monotónicas en 66 % y 33 %, y curva `smoothstep` del silbido invertido |
| `ai/combat_profile` | Contadores de acciones, impactos, curaciones y distancia media | `CombatAnalysis` (estilo, confianza, debilidad, contramedida, susurro y 7 bonos) | Clasifica 7 estilos de juego (`Balanced`, `LightSpammer`, `HeavyCommittal`, `DodgeReliant`, `Kiter`, `CoffeeReliant`, `Rusher`) y pondera los ataques de El Silbón en `O(1)` |
| `ai/enemy_actions` | Acción, tiempo | Estado del enemigo, ventanas de golpe | Tabla de tiempos por ataque y tipo de enemigo (incluidos los 7 ataques, `Whistle` y `Enrage` de El Silbón) |
| `ai/attack_turns` | Pedido de turno | Sí o no | Máx. 2 atacantes, 0,7 s entre ataques |
| `player/player_actions` | Intención del jugador, tiempo | Acción en curso, i-frames, ventana de golpe | Tabla de acciones, búfer de 0,45 s, cancelaciones, estamina |
| `player/rage`, `thrown_weapon` | Golpes dados y recibidos; tiempo y choques | Multiplicadores; posición del machete | Modo Arrechera; ida, regreso y rebote |
| `progression/player_progress` | Eventos: morir, comprar, descansar, aprender | Estado de la partida, texto guardado | Reglas de lochas, inflación, recargo por muertes, recuperación |
| `progression/*` (resto) | Claves, tiradas, días | Objetos, precios, multiplicadores | Catálogo, inventario, botín, inflación, estadísticas, árbol del machete, objeto rápido |
| `health`, `stamina`, `status_effects`, `lock_on`, `menu_stack`, `distance` | | | Piezas pequeñas compartidas |

### 5.2 `src/game/` (motor)

| Carpeta | Clases |
|---|---|
| `player/` | `PlayerController` (`CharacterBody3D`): cámara, movimiento, golpes, lock-on, HUD, telemetría de combate, diálogos con reencuadre, viaje rápido, mano libre para cinemáticas y guardado |
| `enemies/` | `CombatTarget` (base golpeable) → `MeleeEnemy` (bucle `sense` / `think` / acción con orientación inmediata en primer golpe) → `SkeletonEnemy`, `RatEnemy`, `DogEnemy`, `GuinoEnemy`; `SilbonEnemy` (jefe adaptativo de 3 fases con `SilbonAI`, silbido invertido y señal `defeated`), `BoneProjectile`, `TrainingDummy` |
| `npcs/` | `DialogueNpc` (El Padre en la capilla con hitbox ajustada y posición de conversación), `Merchant` (Bachaquero con introducción y tienda) |
| `weapons/` | `ThrownMachete`, `WeaponTrail` |
| `world/` | `Chapel`, `ShortcutGate`, `LevelTransition` (paso `avenue.tscn` ↔ `llano.tscn`), `BossArenaTrigger` (silencio, susurro adaptativo, barrera y reinicio de arena), `SilbonVictorySequence` (amanecer, música de gaita/cuatro, monólogo, lectura del perfil y cierre), `MusicManager` (música dinámica por zona y jefe), `VfxHelper` (partículas, chispas e impactos), `LootPickup`, `LostLochas`, `OpeningCutscene`; `save_file`, `combat_profile_file` |
| `ui/` | `TitleScreen` (reanuda en `llano.tscn` si la última capilla es `Chapel2`), `GameMenu` (soporte completo de ratón y teclado, viaje rápido entre capillas), `DialogueBox`, `TutorialOverlay` (guía de 3 tarjetas), `CombatProfileOverlay` (inspector `F9` + recarga `F10`), `SkillTreeView`, `StatBar`, `ItemSlot`, `FacetPlate`, `KeyButton`; `game_settings` y `ui_sounds` |
| `debug/` | `DesignarCheck` (prueba de integración de la fase 0) |

Toda clase nueva se agrega a `CMakeLists.txt` y a `register_types.cpp`.

### 5.3 Escenario de El Llano, El Silbón adaptativo y cierre del prototipo

- **Escenario (`llano.tscn` / `llano.glb`):** camino nocturno de sabana venezolana
  modelado en Blender con malla de navegación horneada (`game/navigation/llano.tres`),
  dos perros patrullando, capilla avanzada (`Chapel2`, `chapel_id = 1`, `Zone::Plain`) con
  viaje rápido bidireccional hacia la capilla de la Avenida, y arco de madera que abre a la
  arena circular de 28 m de radio. Se entra desde `LlanoExit` (`LevelTransition`) al final
  de `avenue.tscn`, y `TitleScreen` reanuda directamente en `llano.tscn` cuando el jugador
  descansó en `Chapel2`.
- **Encuentro y silbido invertido (`BossArenaTrigger` + `SilbonEnemy`):** al cruzar el umbral
  de la arena, `BossArenaTrigger` impone silencio total, cierra `ArenaBarrier` con colisión
  diferida y despierta a El Silbón (`whistle`, susurro personalizado según el estilo de
  combate del jugador y barra de jefe con indicador de fase). Su silbido sigue la leyenda
  (`docs/lore.md`): `SilbonAI::inverted_whistle_gain` usa una curva `smoothstep` entre 4 m y
  26 m donde **cerca suena tenue (~−25 dB)** y **lejos suena fuerte (~−1 dB)**, atenuándose
  momentáneamente durante el grito o el cambio de fase.
- **Combate adaptativo de 3 fases:** `SilbonEnemy` combina `SilbonAI` (`FixedHeap` J-017) con
  el perfil de combate acumulado durante toda la partida (`CombatProfile` / `combat_profile.json`):
  el jefe sincroniza los bonos al iniciar el encuentro y cada 4 s en combate, priorizando los
  ataques que castigan los hábitos detectados (por ejemplo `SackSweep` contra esquivas
  constantes, `BoneThrow`/`SilbonLunge` contra combate a distancia o `SilbonRake` contra
  spam ligero) sin perder variedad gracias a enfriamientos y penalización por repetición.
  Al morir el jugador, la pantalla de muerte ofrece revivir en la última capilla tras un
  fundido a negro de 2 s, abriendo la barrera y reiniciando el jefe limpio a Fase I.
- **Cinemática de victoria (`SilbonVictorySequence`):** al caer El Silbón (`defeated`), se frena
  la inflación en `Zone::Plain`, se otorgan las 600 lochas, cae el `gaita_vinyl` y arranca la
  secuencia in-game: el jugador pasa a modo cinemática, la niebla fría y la luz nocturna
  transicionan en 5 s a un amanecer ámbar cálido, entra en loop a lo lejos el cuatro/gaita
  navideña (`game/audio/llano/distant_gaita.ogg`), se reproduce el monólogo en `DialogueBox`
  revelando la pista brillante de la madre (`MotherClue` / `family_photo`) al norte de la
  arena, y se presenta el panel de cierre del prototipo con la lectura final del perfil de
  combate (*Continuar explorando* o *Volver al título*).

## 6. Diseño de la interfaz de usuario

El estilo visual (placas de yeso, íconos, fuente) está en
[art_guide.md#interfaz](art_guide.md#interfaz).

```mermaid
flowchart LR
  T[Título] -->|Nueva partida| N[Ranura y nombre] --> O[Apertura] --> A["Avenida + Tutorial"]
  T -->|Continuar / Cargar| A
  T -->|Capilla de El Llano| L[El Llano]
  A <-->|LlanoExit / Viaje rápido| L
  A -->|pausa, inventario, capilla, bachaquero| M["GameMenu<br/>pila de menús J-014"]
  M -->|atrás| A
  L -->|victoria sobre El Silbón| V["Cinemática de victoria<br/>y lectura del perfil"]
  V -->|Continuar explorando| L
  V -->|Volver al título| T
```

- **Tutorial y primera experiencia (`TutorialOverlay`):** guía accesible de 3 tarjetas al
  llegar a la Avenida que avanza a ritmo del jugador sin saltarse pasos de forma accidental,
  diseñada para ser clara para cualquier edad.
- **Menús en juego (`GameMenu`):** capilla (descansar, subir estadísticas, viaje rápido entre
  Avenida y El Llano), inventario por pestañas, pausa, opciones, tienda y árbol del machete.
  Volver atrás deja el cursor en la fila donde estaba.
- **Pantalla de muerte:** muestra el botón clicable *Revivir en la última capilla*, seguido de
  una transición a negro puro de 2 s para teletransportar limpiamente sin cortes bruscos de
  cámara.
- **HUD e inspector adaptativo:** vida con rastro de daño, estamina, Arrechera, objeto rápido,
  nivel, lochas, números de daño, barra de jefe y panel desplegable `CombatProfileOverlay`
  (`F9` para inspeccionar en vivo el perfil y las prioridades del `FixedHeap`, `F10` para
  recargar `combat_profile.json`).
- **Controles:** teclado y ratón, y mando en el mapa de entradas de Godot. Todos los menús,
  diálogos y prompts responden tanto a clic del ratón como a teclado (`E` / navegación).
- **Accesibilidad:** subtítulos con nombre de quien habla y subtítulos de sonido en
  cursiva; volumen y sensibilidad ajustables; las cinemáticas se pueden saltar.

## 7. Supuestos y dependencias

| Dependencia | Versión | Nota |
|---|---|---|
| Godot | 4.7.2, renderer Compatibility | Misma versión para todo el equipo |
| `godot-cpp` | 10.0.0 (API 4.7) | Submódulo |
| DeSiGNAR | `extern/DeSiGNAR` | Submódulo, no se modifica |
| GCC 9+, CMake 3.20+, Ninja | | MSYS2 UCRT64 en Windows |
| Blender | 5.2 LTS | Solo para editar y exportar modelos `.glb` |
| GitHub Actions | `.github/workflows/build.yml` | Compila y prueba en las tres plataformas |

**Supuestos y restricciones**

- Hardware modesto: se prioriza el renderer Compatibility sobre efectos pesados.
- Pocos enemigos activos a la vez; varias estructuras se eligieron para `n` pequeño
  (J-010, lock-on) y habría que revisarlas si eso cambia.
- Cada escena `.tscn` la edita una sola persona a la vez.

**Riesgos**

| Riesgo | Estado y mitigación |
|---|---|
| Compiladores distintos por plataforma | CI en las tres |
| Puntero mal manejado cierra el editor | Probar en el núcleo antes de llevarlo a Godot |
| Alcance grande | Capítulo 1 completo y cerrado; capítulos siguientes modulares |
| El arte consume más que el código | Sistemas con placeholders; arte optimizado e importado por separado |
| `PlayerController` crece | Reglas y telemetría desacopladas en `src/core/player/` y `src/core/ai/` |

## 8. Glosario

| Término | Significado |
|---|---|
| DeSiGNAR | Librería de estructuras de datos en C++ que usa todo el juego |
| GDExtension | Mecanismo de Godot para cargar clases C++ desde una librería dinámica |
| Núcleo | `src/core/`, lógica sin Godot |
| Crítico | Código que corre cada frame o puede causar un tirón visible |
| Ficha J-xxx | Justificación de una estructura en [Justificaciones.md](Justificaciones.md) |
| i-frames | Momento de una acción, como rodar, en que el jugador no recibe daño |
| Lock-on | Fijar la cámara y los golpes en un enemigo |
| Lochas | Moneda del juego; su precio sube con la inflación |
| Capilla | Punto de control: descansar, subir estadísticas, viajar entre zonas y avanzar el día |
| Bachaquero | Vendedor; precios según la inflación de su zona |
| Perfil adaptativo | Estadísticas de combate en `combat_profile.json` que ajustan las prioridades de El Silbón |
| `.glb` / `.tscn` | Modelo 3D exportado / escena de Godot |

## Anexos

### A. Pruebas y medición

- `tests/test_core.cpp` cubre `src/core/` (`ctest --test-dir build`), incluyendo árboles de
  comportamiento, inventario, inflación, `SilbonAI` y adaptación de `CombatProfile`. Toda
  lógica nueva del núcleo lleva prueba.
- `benchmarks/`: `behavior_tree`, `input_buffer`, `enemy_ai`, `progression`, `silbon_ai`.
  Se mide en Release, contra al menos una alternativa, con tamaño esperado y 10×; resultados
  en cada ficha de [Justificaciones.md](Justificaciones.md).
- El juego se revisa en Godot por el equipo; cambios pequeños exigen compilar y pasar
  `test_core`.

### B. Desarrollo por semana

Una entrada por semana: qué se construyó y qué decisión técnica dejó. El detalle está
en el historial de git.

| Semana | Entregado | Decisiones técnicas |
|---|---|---|
| 1 (26 oct – 1 nov) | Integración Godot + DeSiGNAR, árbol de habilidades, árbol de comportamiento, avenida y protagonista, combate con combo de 3 golpes, esqueleto con IA, base de progreso (inventario, loot, lochas, capillas, guardado), título y pausa | Capa `core`/`game`; J-001 a J-010, J-012 a J-014; `src/game/` en subcarpetas |
| 2 (2 – 8 nov) | Malla de navegación, bachaquero y tienda, inflación, árbol del machete, grasas, lanzar machete, Modo Arrechera, gorra, rata, perro, Güino, ruta a la catedral | J-015, J-016; malla de navegación horneada |
| 3 (9 – 15 nov) | Interfaz "de la calle", HUD pulido, árboles dibujados desde el `MTreeNode`, uso del loot, proporciones del protagonista | J-001 ampliada: la UI recorre el árbol del núcleo |
| 4 (16 – 22 nov) | Cinemática de apertura completa (Luis, carro, recorrido, choque, despertar), animaciones de pasajero y kit reutilizable de personajes | Cinta de calle reciclada en vez de escenario largo; un `AnimationPlayer` dirige el guion |
| 5 (23 – 29 nov) | NPCs interactivos (El Padre en la capilla y El Bachaquero en la avenida) con `DialogueBox` y cámara de diálogo; reorganización modular de escenas y núcleo en subcarpetas (`npcs/`, `enemies/`, `world/`) | Separación por dominio en escenas y código; `DialogueBox` reutilizable para NPCs y cinemáticas |
| 6 (30 nov – 6 dic) | Cierre del prototipo jugable del capítulo 1: escenario de El Llano (`llano.glb`, `llano.tscn` y navmesh), transición desde la avenida (`LevelTransition`), `Chapel2`, jefe final El Silbón (modelo, animaciones, 3 fases, silbido invertido, proyectil de hueso, grito AoE), `BossArenaTrigger`, cinemática de victoria (`SilbonVictorySequence`), música dinámica (`MusicManager`) y efectos visuales (`VfxHelper`, partículas y estelas) | J-017 (`FixedHeap` de DeSiGNAR en `SilbonAI` + fases en `O(1)` y benchmark `silbon_ai_benchmark`); señal `defeated` desacoplando jefe y cinemática; autoload `MusicManager` |
| 7 (7 – 11 dic) | Pulido final, accesibilidad e IA adaptativa: tutorial interactivo de 3 tarjetas (`TutorialOverlay`), resurrección en capilla con fundido negro de 2 s, viaje rápido bidireccional entre capillas, soporte completo de ratón y teclado en menús y diálogos, reencuadre automático con El Padre, corrección de orientación en primer golpe de enemigos, optimización/pulido de mapas (`avenue`, `route`, `llano`), pulido de animaciones y cinemáticas, y sistema adaptativo de combate en JSON para El Silbón (`CombatProfile`, `combat_profile.json`, inspector `F9`/`F10`) | Telemetría en núcleo puro (`CombatProfile`) acoplada al `FixedHeap` de `SilbonAI` sin reservar memoria; persistencia JSON legible por ranura con recarga en caliente; simplificación de dependencias |

### C. Historial de versiones

| Versión | Fecha | Cambio |
|---|---|---|
| 1.0 | 2026-11-19 | Primera versión completa |
| 1.1 | 2026-11-19 | Orden de secciones según el formato de documento de diseño; flujo de datos, interfaz de usuario, errores y trazabilidad |
| 1.2 | 2026-12-03 | Arquitectura de El Silbón (`SilbonAI` + `FixedHeap` J-017), escenario de El Llano, silbido invertido, cinemática de victoria y cierre del prototipo jugable |
| 1.3 | 2026-12-11 | Desarrollo semanal actualizado (semanas 5–7), música dinámica y VFX, tutorial interactivo, mejoras de QoL/menús y mapas, sistema adaptativo de combate en JSON para El Silbón, actualización de dependencias y limpieza de anexos |
