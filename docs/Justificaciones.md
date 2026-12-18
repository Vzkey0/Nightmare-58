# Registro de justificaciones

Una ficha por decisión, según [Convenciones.md](Convenciones.md).

## Plantilla

```markdown
## J-000: Sistema y decisión

- **Estado:** Propuesta | Aceptada | Reemplazada por J-000
- **Código:** archivo y símbolo
- **Crítico:** Sí o No, y con qué frecuencia corre
- **Datos:** tamaño esperado y máximo
- **Operaciones:** cuáles hace y cuál domina
- **Elegida:** estructura o algoritmo y su complejidad
- **Descartadas:** cada alternativa y por qué perdió
- **Medición:** máquina, sistema, tamaños y resultados, o "No aplica"
- **Conclusión:** por qué esta opción gana en este caso
```

## Pendientes

Decisiones tomadas en el PDD que aún no tienen ficha. Cada una se justifica al
implementarse.

| Sistema | Propuesta del PDD | Ficha |
|---|---|---|
| Zonas y viaje rápido | Árbol n-ario | J-020 (`Designar::MTreeNode`) |
| Combos y estados alterados | Listas | J-016 (`SLList` para estados alterados); J-024 (`FixedArray` para combo) |
| Objeto rápido | Lista recorrida en círculo | J-013 (`FixedQueue` de capacidad 12) |
| Rastro de enemigos / arma | Lista de posiciones | J-011 (retirada: fantasma eliminado); J-023 (`FixedDeque` en `WeaponTrail`) |
| Búfer de inputs | Cola | J-004 (`FixedQueue`) |
| Menús anidados | Pila | J-014 (`FixedStack`) |
| Ataque del jefe y perfil adaptativo | Heap | J-017 (`FixedHeap` con extracción de respaldos) y J-021 (`FixedQueue` deslizante) |
| Base de objetos | Tabla hash | J-007 (`HashMap` + `DynArray`) |
| Bestiario con autocompletado | Trie | J-019 (`Designar::Trie<char>`) |
| Lock-on | `insertion_sort` | J-018 (`DynArray` + `insertion_sort` + medición de cruce vs `QuadTree`) |
| Rutas de enemigos | `NavigationAgent3D` de Godot | Malla horneada en `game/navigation/`: no se recalcula al cargar |
| Inventario | `merge_sort` | J-008 y J-009 |
| Récords por jefe | `quicksort` | J-022 (`quicksort` + `RankedAVLTree`) |
| Botín | `binary_search` | J-010: gana el recorrido lineal |
| Nivel, fase, tasa de cambio | `binary_search` | J-015 para la tasa de cambio; fases de jefe en J-017 (umbrales fijos `O(1)`) |
| Diálogos, estela, caché de audio/VFX | Contenedores DeSiGNAR (0 STL) | J-023 (`DynQueue`, `FixedDeque`, `HashMap`, `FixedArray`) |

## Fichas

## J-001: Árbol de habilidades con `MTreeNode`

- **Estado:** Aceptada
- **Código:** `src/core/progression/skill_tree.hpp`, `SkillTree::root`; el árbol del machete se arma en
  `machete_skills.cpp` y lo guarda `PlayerProgress::machete`
- **Crítico:** No. Corre al usar el menú de habilidades, no en cada frame
- **Datos:** 10 habilidades en el árbol del machete; alrededor de 20 al terminar el juego
- **Operaciones:** crear el árbol una vez, buscar por ID, consultar al padre y recorrerlo en preorden
  para la tienda y el guardado. Domina la búsqueda
- **Elegida:** `MTreeNode`. Búsqueda `O(n)`, acceso al padre `O(1)`
- **Descartadas:** `Tree` (`tree.hpp`) es un árbol binario de búsqueda: ordena por
  clave y no representa una jerarquía con varios hijos. `DynArray` con índice al
  padre representa la jerarquía, pero obliga a mantener esa relación a mano
- **Medición:** No aplica
- **Conclusión:** `MTreeNode` refleja la jerarquía real, admite cualquier cantidad de
  hijos y es de DeSiGNAR. Con pocas habilidades, buscar en `O(n)` es suficiente
- **Uso en la interfaz:** las pantallas del machete y de estadísticas dibujan el árbol tal como
  está en memoria. `SkillTree::layout` recorre el `MTreeNode` en preorden (por cada hijo,
  `get_first_child` y luego `get_right_sibling`) y devuelve un `DynArray<SkillSlot>` con la
  profundidad, la rama, el padre y el estado de cada habilidad. `SkillTreeView` saca de ahí
  la posición de cada medalla, en profundidad y columna, y la línea hacia su padre. Si se
  agrega una habilidad al árbol, aparece en pantalla sin tocar la interfaz. Recorrer el árbol
  es `O(n)` y solo se hace al abrir el menú o al aprender una habilidad

## J-002: Árbol de comportamiento con `MTreeNode`

- **Estado:** Aceptada
- **Código:** `src/core/ai/behavior_tree.hpp`, `BehaviorTree::root`
- **Crítico:** Sí. `decide` corre de forma constante: 10 veces por segundo y enemigo (J-005)
- **Datos:** 15 nodos en el árbol del PDD y 26 en el del esqueleto; máximo por definir
- **Operaciones:** crear el árbol una vez y recorrer los hijos en orden. Domina el
  recorrido
- **Elegida:** `MTreeNode`. Evaluar es `O(n)` en el peor caso y no reserva memoria
- **Descartadas:** `DynArray` con índices al primer hijo y al hermano derecho obliga a
  mantener esos índices a mano y fue más lento en esta medición. `SLList` de hijos,
  propuesta inicial del PDD, no se midió: exige una lista por nodo y `MTreeNode` ya da
  los hijos enlazados y en orden
- **Medición:** Intel Core i5-13420H, Windows 11, GCC UCRT64, modo Release, con
  `benchmarks/behavior_tree_benchmark.cpp`. Peor caso, visitando todas las ramas. Mediana
  de 101 muestras de 20 000 evaluaciones, en tres ejecuciones:

  | Nodos | `MTreeNode` | `DynArray` |
  |---|---|---|
  | 16 | 10,08 a 10,23 ns | 12,84 a 13,12 ns |
  | 151 | 109,45 a 112,15 ns | 144,62 a 164,03 ns |

- **Conclusión:** `MTreeNode` fue más rápido y refleja la jerarquía real. Con el tamaño
  esperado, una evaluación usa alrededor del 0,00006 % de un frame de 16,6 ms

## J-003: Rotación de ataques con `DynQueue`

- **Estado:** Aceptada
- **Código:** `src/core/ai/behavior_tree.hpp`, colas de ataques de `BehaviorTree`
- **Crítico:** No. `decide` solo lee el frente; la cola cambia al ejecutar un ataque
- **Datos:** pocos ataques por acción; máximo por definir
- **Operaciones:** leer el frente y mover el primero al final. Domina la lectura
- **Elegida:** `DynQueue`. Ambas operaciones son `O(1)`
- **Descartadas:** `DynArray` con un índice circular logra lo mismo, pero hay que
  mantener el índice a mano. Un heap no aplica: los ataques rotan, no compiten por
  prioridad
- **Medición:** No aplica
- **Conclusión:** la cola expresa directamente la rotación y sus operaciones cuestan
  `O(1)`

## J-004: Búfer de inputs con `FixedQueue`

- **Estado:** Aceptada
- **Código:** `src/core/player/player_actions.hpp`, `PlayerActions::buffer`
- **Crítico:** Sí. `update` lee el frente en cada tick físico
- **Datos:** 2 pulsaciones como máximo; se midió también con 20
- **Operaciones:** leer el frente en cada tick, y poner o quitar al pulsar o caducar
  una entrada. Domina la lectura
- **Elegida:** `FixedQueue`. Todas las operaciones son `O(1)` y nunca reserva memoria
- **Descartadas:** `DynQueue` rindió igual, pero puede reservar memoria durante el
  juego, algo que no hace falta porque la capacidad es fija y pequeña. Recorrer la cola
  para envejecer entradas tampoco: se guarda la hora de cada pulsación y solo se mira
  el frente
- **Medición:** Intel Core i5-13420H, Windows 11, GCC UCRT64, modo Release, con
  `benchmarks/input_buffer_benchmark.cpp`. Mediana de 101 muestras de 20 000 frames, con
  una pulsación cada 16 frames, en tres ejecuciones:

  | Capacidad | `FixedQueue` | `DynQueue` |
  |---|---|---|
  | 2 | 0,445 a 0,45 ns | 0,455 a 0,46 ns |
  | 20 | 0,455 ns | 0,455 ns |

- **Conclusión:** en tiempo es un empate. `FixedQueue` gana por no reservar memoria en
  código crítico, y su costo es despreciable frente a un frame de 16,6 ms

## J-005: Decisiones de enemigos 10 veces por segundo

- **Estado:** Aceptada
- **Código:** `src/game/enemies/melee_enemy.cpp`, `THINK_TIME`, y `src/core/ai/enemy_actions.hpp`
- **Crítico:** Sí. `EnemyActions::update` corre en cada tick físico, y `decide` 10 veces por segundo
- **Datos:** hasta 8 enemigos activos; se midió también con 80
- **Operaciones:** avanzar la acción en cada tick y recorrer el árbol al pensar. Domina el avance
- **Elegida:** pensar cada 0,1 s, desfasado entre enemigos, sin reservar memoria. El rayo de línea
  de vista se limita a 5 veces por segundo
- **Descartadas:** pensar en cada tick costó unas 4,8 veces más y se siente peor: el enemigo reacciona
  en el mismo frame. Reevaluar solo ante eventos ahorraría aún menos y agrega estado
- **Medición:** Intel Core i5-13420H, Windows 11, GCC UCRT64, modo Release, con
  `benchmarks/enemy_ai_benchmark.cpp`. Camino más largo del árbol del esqueleto. Mediana de 101
  muestras de 6000 ticks, en tres ejecuciones, en nanosegundos por tick para todos los enemigos:

  | Enemigos | En cada tick | 10 veces por segundo |
  |---|---|---|
  | 8 | 212 a 228 ns | 44 a 49 ns |
  | 80 | 2288 a 4381 ns | 479 a 992 ns |

- **Conclusión:** con 8 enemigos, decidir usa cerca del 0,0003 % de un frame de 16,6 ms. La frecuencia
  se eligió por naturalidad; el rendimiento no la limita. No se midió el costo de los rayos ni de la
  animación, que quedan fuera de esta prueba porque dependen de Godot

## J-006: Turnos de ataque con un contador

- **Estado:** Aceptada
- **Código:** `src/core/ai/attack_turns.hpp`, `AttackTurns`
- **Crítico:** Sí. Cada enemigo consulta `available` al pensar
- **Datos:** 2 turnos a la vez, para hasta 8 enemigos; se midió también con 80
- **Operaciones:** consultar si hay turno, tomarlo y devolverlo. Domina la consulta
- **Elegida:** un contador y un temporizador en el jugador. Todo es `O(1)` y no guarda ninguna lista.
  El primero en pensar con turno libre lo toma, y solo lo pide quien ya está a su alcance
- **Descartadas:** recorrer una `DynArray` de enemigos para contar turnos es `O(n)` por consulta, lo
  que da `O(n²)` por tick con todos consultando, y obliga a mantener esa lista al crear y borrar enemigos.
  Elegir siempre al más cercano con un heap da un reparto poco mejor: la espera tras cada ataque ya rota
  a los atacantes
- **Medición:** misma máquina, programa y método que J-005, en nanosegundos por tick:

  | Enemigos | Contador | Recorrer la lista |
  |---|---|---|
  | 8 | 0,05 a 0,07 ns | 25 a 27 ns |
  | 80 | 0,05 a 0,07 ns | 2167 a 3037 ns |

  El valor del contador es tan bajo porque el compilador simplifica el ciclo; indica que no pesa, no
  su costo exacto.
- **Conclusión:** el contador es más corto y soporta cualquier cantidad de enemigos sin que se conozcan

## J-007: Base de objetos con `HashMap` y `DynArray`

- **Estado:** Aceptada
- **Código:** `src/core/progression/item_catalog.hpp`, `ItemCatalog`
- **Crítico:** No. Se busca al recoger un objeto y al cargar la partida
- **Datos:** 13 objetos en el capítulo 1 (consumibles, coleccionables, arma y gorra); se midió con 30 y 300
- **Operaciones:** traducir una clave de texto a un `ItemId` y leer un objeto por `ItemId`. Domina
  la lectura por `ItemId`
- **Elegida:** `HashMap` de clave a `ItemId`, `O(1)` promedio, y `DynArray` indexado por `ItemId`,
  `O(1)`. El texto solo se usa en los bordes: escenas y partidas guardadas
- **Descartadas:** `binary_search` sobre claves ordenadas y recorrido lineal perdieron en la medición.
  Guardar solo números en las escenas ahorra la tabla, pero una partida guardada dejaría de servir al
  reordenar el catálogo
- **Medición:** Intel Core i5-13420H, Windows 11, GCC UCRT64, modo Release, con
  `benchmarks/progression_benchmark.cpp`. Mediana de 101 muestras de 200 operaciones, en tres
  ejecuciones, en nanosegundos por operación:

  | Claves | `HashMap` | `binary_search` | Lineal |
  |---|---|---|---|
  | 30 | 10 a 15,5 | 30 a 32,5 | 36,5 a 42,5 |
  | 300 | 12 a 16,5 | 64,5 a 66,5 | 258,5 a 343,5 |

- **Conclusión:** la tabla es unas 3 veces más rápida que la búsqueda binaria con 30 claves y casi no
  cambia con el tamaño

## J-008: Cantidades del inventario indexadas por `ItemId`

- **Estado:** Aceptada
- **Código:** `src/core/progression/inventory.hpp`, `Inventory::counts`
- **Crítico:** No. Cambia al recoger o usar un objeto
- **Datos:** un contador por objeto del catálogo; se midió con 30 y 300
- **Operaciones:** sumar, restar y consultar cantidades. Dominan esas tres
- **Elegida:** `DynArray` con una cantidad por `ItemId`. Todo es `O(1)` y sin búsqueda
- **Descartadas:** una lista de pilas obliga a buscar la pila en `O(n)` en cada cambio, y solo ahorraría
  unos enteros, porque el catálogo es pequeño
- **Medición:** Intel Core i5-13420H, Windows 11, GCC UCRT64, modo Release, con
  `benchmarks/progression_benchmark.cpp`. Mediana de 101 muestras de 200 operaciones, en tres
  ejecuciones, en nanosegundos por operación:

  | Objetos | Por `ItemId` | Buscando la pila |
  |---|---|---|
  | 30 | 1,5 | 4,5 a 6 |
  | 300 | 1,5 | 41,5 a 50 |

- **Conclusión:** como un `ItemId` ya es un índice, buscar sería trabajo sin ninguna ganancia

## J-009: Orden del inventario con `merge_sort`

- **Estado:** Aceptada
- **Código:** `src/core/progression/inventory.cpp`, `Inventory::sorted`
- **Crítico:** No. Corre al abrir o cambiar el menú, nunca en cada frame
- **Datos:** hasta 30 filas; se midió también con 300
- **Operaciones:** ordenar por recientes y, encima, por tipo o por valor
- **Elegida:** `merge_sort`. `O(n lg n)` siempre y estable, algo que el orden en dos pasadas necesita.
  `test_inventory_sort_is_stable` comprueba la estabilidad de la versión de DeSiGNAR
- **Descartadas:** `insertion_sort` también es estable y ganó con 30 filas, pero es `O(n²)` y pierde por
  más del doble con 300. `heap_sort` y `quicksort` no son estables
- **Medición:** Intel Core i5-13420H, Windows 11, GCC UCRT64, modo Release, con
  `benchmarks/progression_benchmark.cpp`. Mediana de 101 muestras de 200 operaciones, en tres
  ejecuciones, en nanosegundos por operación, incluida la copia del arreglo:

  | Filas | `merge_sort` | `insertion_sort` | Solo la copia |
  |---|---|---|---|
  | 30 | 153,5 a 189,5 | 126,5 a 166,5 | 29 a 40,5 |
  | 300 | 3705 a 5870,5 | 10090,5 a 10351,5 | 80 a 95 |

- **Conclusión:** con el tamaño esperado la diferencia es de unos 25 ns en un menú, sin efecto real. Se
  prefiere el peor caso garantizado, porque un inventario más grande no empeora

## J-010: Tabla de loot con recorrido lineal

- **Estado:** Aceptada. Cambia lo propuesto en el PDD (`binary_search`)
- **Código:** `src/core/progression/loot_table.hpp`, `LootTable::pick`
- **Crítico:** No. Corre una vez por enemigo muerto
- **Datos:** 8 entradas por tabla; se midió con 6 y 60
- **Operaciones:** elegir una entrada según un número al azar
- **Elegida:** pesos acumulados en un `DynArray` y recorrido lineal, `O(n)`
- **Descartadas:** `binary_search` es `O(lg n)`, pero fue más lento en los dos tamaños: sus saltos son
  impredecibles y la versión de DeSiGNAR es recursiva
- **Medición:** Intel Core i5-13420H, Windows 11, GCC UCRT64, modo Release, con
  `benchmarks/progression_benchmark.cpp`. Mediana de 101 muestras de 200 operaciones, en tres
  ejecuciones, en nanosegundos por operación:

  | Entradas | Lineal | `binary_search` |
  |---|---|---|
  | 6 | 7,5 a 8,5 | 9 a 10 |
  | 60 | 18,5 a 20 | 23,5 a 24 |

- **Conclusión:** la opción con mejor complejidad no es la mejor con este tamaño. El recorrido es más
  corto y más rápido

## J-011: Rastro del fantasma con `FixedQueue`

- **Estado:** Retirada. El fantasma se quitó del juego, así que esta estructura ya no existe. La
  medición se hizo antes de quitarlo
- **Código:** ninguno
- **Crítico:** Sí. Corría durante la partida, 5 veces por segundo
- **Datos:** 100 puntos, que son 20 s; se midió también con 1000
- **Operaciones:** agregar un punto y soltar el más viejo. Al morir se copia a un `DynArray`, que el
  fantasma lee por índice en `O(1)` en cada tick
- **Elegida:** `FixedQueue`. Todo es `O(1)` y nunca reserva memoria
- **Descartadas:** `SLList` reserva un nodo en cada punto y fue unas 10 veces más lenta. `DynQueue` rindió
  parecido, pero puede reservar memoria, algo innecesario con una capacidad fija
- **Medición:** Intel Core i5-13420H, Windows 11, GCC UCRT64, modo Release, con
  `benchmarks/progression_benchmark.cpp`. Mediana de 101 muestras de 200 operaciones, en tres
  ejecuciones, en nanosegundos por operación. El programa ya no incluye esta prueba:

  | Capacidad | `FixedQueue` | `SLList` | `DynQueue` |
  |---|---|---|---|
  | 100 | 3 | 29 a 34,5 | 4,5 |
  | 1000 | 3 | 26,5 a 39 | 4,5 |

- **Conclusión:** el rastro es una ventana de tamaño fijo, justo lo que hace una cola circular. El fantasma
  gasta lo mismo por tick sea cual sea el largo del camino

## J-012: Objetos recogidos con `DynBitSet`

- **Estado:** Aceptada
- **Código:** `src/core/progression/player_progress.hpp`, `PlayerProgress::taken`
- **Crítico:** No. Se consulta al cargar una escena y cambia al recoger
- **Datos:** hasta 256 objetos colocados en los niveles; se midió con 40 y 400
- **Operaciones:** marcar un id y consultar si está marcado. Domina la consulta
- **Elegida:** `DynBitSet`. Las dos operaciones son `O(1)` y gasta un bit por objeto
- **Descartadas:** `HashSet` fue unas 3 veces más lento y gasta memoria por nodo; un `DynArray` de ids
  recorrido en cada consulta es `O(n)` y crece mal
- **Medición:** Intel Core i5-13420H, Windows 11, GCC UCRT64, modo Release, con
  `benchmarks/progression_benchmark.cpp`. Mediana de 101 muestras de 200 operaciones, en tres
  ejecuciones, en nanosegundos por operación:

  | Objetos | `DynBitSet` | `HashSet` | Recorrer una lista |
  |---|---|---|---|
  | 40 | 1,5 a 2 | 5 a 7 | 7,5 a 9,5 |
  | 400 | 1,5 a 2 | 5 a 9 | 78 a 120,5 |

- **Conclusión:** los ids son enteros pequeños y densos, el mejor caso para un conjunto de bits

## J-013: Objeto rápido con `FixedQueue`

- **Estado:** Aceptada. Cambia lo propuesto en el PDD (lista recorrida en círculo)
- **Código:** `src/core/progression/quick_slots.hpp`, `QuickSlots::slots`
- **Crítico:** No. Corre al pulsar el botón
- **Datos:** 12 espacios como máximo (`QuickSlots::CAPACITY = 12`, cubriendo los 7 consumibles actuales del capítulo 1 con margen para capítulos futuros)
- **Operaciones:** leer el objeto actual y pasar al siguiente
- **Elegida:** `FixedQueue`. El frente es el objeto en la mano, y pasar al siguiente es sacarlo y volverlo
  a poner. Ambos pasos son `O(1)` y no reservan memoria
- **Descartadas:** una lista circular da lo mismo, pero reserva nodos y hay que mantener los enlaces. Un
  arreglo con índice obliga a mantener ese índice a mano
- **Medición:** No aplica
- **Conclusión:** la rotación ya existe en una cola, igual que en J-003

## J-014: Menús anidados con `FixedStack`

- **Estado:** Aceptada
- **Código:** `src/core/ui/menu_stack.hpp`, `MenuStack::screens`
- **Crítico:** No. Corre con la entrada del jugador
- **Datos:** hasta 4 niveles en el flujo actual (`Title → Slots → Confirm → Name` y `Pause → Bestiary/Records`); capacidad ampliada a `MAX_DEPTH = 8` con guardas `is_full()` / `is_empty()` para blindar contra desbordamientos
- **Operaciones:** abrir una pantalla, volver y leer la actual
- **Elegida:** `FixedStack`. Todo es `O(1)`, y cada entrada guarda su cursor, así que al volver se regresa
  a la fila que se dejó
- **Descartadas:** una sola variable con la pantalla actual obliga a saber a mano a dónde volver y pierde
  el cursor. `DynStack` puede reservar memoria sin necesidad
- **Medición:** No aplica
- **Conclusión:** los menús se cierran en orden inverso al que se abren, que es exactamente una pila

## J-015: Tasa de cambio con `binary_search`

- **Estado:** Aceptada
- **Código:** `src/core/progression/inflation.cpp`, `step_for`
- **Crítico:** No. Corre al mostrar o cobrar un precio: en la capilla y en la tienda
- **Datos:** 8 escalones en el capítulo 1; crecerá con cada capítulo, a unas decenas
- **Operaciones:** crear la tabla una vez y buscar el escalón vigente para un día. Domina la búsqueda
- **Elegida:** escalones `{día, tasa}` ordenados por día en un `DynArray` y `binary_search`, `O(lg n)`.
  Si el día no coincide con un escalón, DeSiGNAR devuelve el punto de inserción y se toma el anterior
- **Descartadas:** un arreglo con una tasa por día se indexa en `O(1)`, pero los días no tienen tope y
  obliga a repetir la misma tasa en cada día de un escalón. El recorrido lineal ganó en J-010 con este
  tamaño por unos pocos nanosegundos, pero crece con la tabla, y aquí la diferencia no se nota porque
  la búsqueda corre al abrir un menú. Una fórmula, como `1,1^día`, no deja diseñar los saltos de cada
  devaluación
- **Medición:** No aplica. No es código crítico; la medición de J-010 ya da el orden de magnitud
- **Conclusión:** la tasa cambia por escalones y se busca por día, que es una búsqueda en datos fijos y
  ordenados, el caso de `binary_search` en la guía de Convenciones

## J-016: Estados alterados con `SLList`

- **Estado:** Aceptada
- **Código:** `src/core/combat/status_effects.hpp`, `StatusEffects::effects`
- **Crítico:** Sí. `update` corre en cada tick físico por enemigo
- **Datos:** hasta 4 efectos por enemigo: tres quemaduras y un frío; se midió también con 40
- **Operaciones:** descontar el tiempo de cada efecto en cada tick, agregar uno por golpe con grasa y
  quitar los que se acaban. Domina el recorrido
- **Elegida:** `SLList`. Recorrer es `O(n)`, y agregar al final o quitar durante el recorrido es `O(1)`
  con el iterador, sin mover nada. Cada quemadura lleva su propio reloj y pueden acumularse
- **Descartadas:** un `FixedArray` que quita moviendo el último efecto al hueco empató con el tamaño
  real y fue más rápido con 40, pero obliga a fijar un máximo y a manejar el hueco a mano. Un arreglo
  indexado por tipo de estado es lo más simple con dos estados, pero no deja que las quemaduras se
  acumulen cada una con su tiempo
- **Medición:** Intel Core i5-13420H, Windows 11, GCC UCRT64, modo Release, con
  `benchmarks/progression_benchmark.cpp`. Mediana de 101 muestras de 200 ticks, en tres ejecuciones, en
  nanosegundos por tick para un enemigo, quitando y volviendo a aplicar los efectos que se acaban:

  | Efectos | `SLList` | `FixedArray` |
  |---|---|---|
  | 4 | 4 a 8 | 4 a 8 |
  | 40 | 80 a 110,5 | 52 a 68 |

- **Conclusión:** con el tamaño real son iguales y el costo no se nota: 8 enemigos usan menos de
  0,0004 % de un frame de 16,6 ms. La lista solo reserva memoria al recibir un golpe, nunca en el
  recorrido. Si los estados crecieran a decenas por enemigo, conviene cambiar al arreglo

## J-017: Selección de ataques y fases de El Silbón con `FixedHeap`

- **Estado:** Aceptada
- **Código:** `src/core/ai/silbon_ai.hpp` y `src/core/ai/silbon_ai.cpp` (`SilbonAI::priority_heap`,
  `SilbonAI::select_attack`, `SilbonAI::phase_for`, `SilbonAI::check_phase_transition`)
- **Crítico:** Sí. `SilbonAI::select_attack` corre dentro de `SilbonEnemy::think()` a 10 Hz durante el
  combate contra el jefe (`_physics_process`), y `SilbonAI::update` descuenta enfriamientos en cada tick físico
- **Datos:** 7 ataques en el repertorio completo de El Silbón (5 en Fase I: `SilbonRake`, `SackSweep`,
  `SackSlam`, `SilbonLunge`, `BoneThrow`; +`Flurry` en Fase II bajo 66 % de vida; +`Scream` AoE en Fase III
  bajo 33 % de vida). Se midió con `k = 7` y con `k = 70` (10×)
- **Operaciones:** limpiar el heap (`O(1)`), puntuar candidatos desbloqueados, fuera de enfriamiento y en rango
  (ajuste por distancia ideal, bono por fase, tiempo sin usarse y penalización por repetición), insertarlos en
  el heap máximo (`O(lg k)` por candidato, `O(k lg k)` en total) y leer el tope (`O(1)`). Las transiciones de
  fase (`phase_for` / `check_phase_transition`) evalúan dos umbrales fijos (`0,66` y `0,33`) en `O(1)` de forma
  monótona (no retroceden sin `reset()`) y limpian el enfriamiento del ataque recién desbloqueado
- **Elegida:** `Designar::FixedHeap<SilbonCandidate, HigherAttackPriority, 7>` con comparador de máximo y
  desempate determinista por `EnemyAction`. No reserva memoria dinámica en combate y permite extraer
  candidatos secundarios en `O(lg k)` si un ataque es descartado por el contexto
- **Descartadas:**
  - `DynHeap`: rindió casi igual con 7 candidatos, pero puede reservar memoria dinámica y fue ~27–30 % más
    lento con 70 candidatos.
  - `DynArray` + `insertion_sort`: ordena todos los candidatos (`O(k²)` en el peor caso); con 70 candidatos
    costó ~5 veces más que `FixedHeap` sin aportar ventaja cuando solo se necesita el tope o los primeros `m`.
  - Recorrido lineal del máximo: fue más rápido al pedir solo un ganador (~8–10 ns frente a ~24–25 ns con
    `k = 7`), pero no conserva una cola de prioridad para respaldos (`extract` en `O(lg k)`) y obliga a
    re-escanear si se descarta la primera opción.
  - `binary_search` para fases (propuesta inicial del PDD): con solo 3 fases fijas (2 umbrales: 66 % y 33 %),
    dos comparaciones directas son `O(1)`, sin tabla adicional y con semántica monótona explícita.
- **Medición:** Intel Core i5-13420H, Windows 11, GCC UCRT64, modo Release (`-O2 -DNDEBUG`), con
  `benchmarks/silbon_ai_benchmark.cpp`. Mediana de 101 muestras de 2 000 consultas, en tres ejecuciones, en
  nanosegundos por consulta:

  | Candidatos (`k`) | `FixedHeap` | `DynHeap` | `DynArray` + `insertion_sort` | Máximo lineal |
  |---|---|---|---|---|
  | 7 | 24,05 a 25,25 | 24,75 a 25,05 | 25,25 a 26,20 | 8,30 a 10,00 |
  | 70 | 366,25 a 373,50 | 502,90 a 525,45 | 1844,45 a 1863,45 | 140,90 a 141,35 |

  En la llamada real `SilbonAI::select_attack` en Fase III (los 7 ataques desbloqueados), la mediana fue de
  **31,05 a 31,15 ns** por decisión.
- **Conclusión:** `FixedHeap` modela directamente la competencia por prioridad dinámica del repertorio de El
  Silbón sin asignaciones en caliente, supera claramente a `DynHeap` y a ordenar un arreglo al escalar el
  conjunto de habilidades, y su costo real (~30,7 ns a 10 Hz, < 0,0002 % de un frame de 16,6 ms) hace irrelevante
  la diferencia de ~15 ns frente al máximo lineal. En `SilbonEnemy::think()` se aprovecha de forma efectiva la
  extracción sucesiva `prepare_candidates()` + `pop_next_attack()` (`O(lg k)`): si el candidato tope requiere
  encarar al jugador o línea de vista directa (`BoneThrow`, `SilbonLunge`) y es rechazado por el contexto, el
  jefe extrae el siguiente mejor ataque del heap sin re-escanear (por ejemplo, liberando `Scream` radial de 360°
  para castigar flanqueos). Para las fases del jefe, los umbrales directos en `O(1)` simplifican la transición con
  `enrage` y escalado monotónico de velocidad (`1,0×`, `1,15×`, `1,3×`) y enfriamientos (`1,0×`, `0,85×`, `0,7×`).

## J-018: Lock-on con `DynArray` + `insertion_sort` (y punto de cruce frente a `QuadTree`)

- **Estado:** Aceptada
- **Código:** `src/core/combat/lock_on.hpp` (`LockOnList`) y `src/game/player/player_combat.cpp` (`gather_lock_candidates`, `lock_nearest`, `switch_lock`)
- **Crítico:** Sí. Corre al pulsar fijado o cambiar de objetivo en combate; reutiliza `LockOnList::candidates` y compara distancias al cuadrado (`distance_squared_to`, sin `sqrt`) en una sola consulta al grupo `targets`
- **Datos:** hasta 8 enemigos activos en rango; se midió con 8, 80 (10×) y 400 objetivos en el plano XZ
- **Operaciones:** filtrar objetivos en rango y ordenar por distancia creciente para probar la línea de vista (raycast costoso de Godot) empezando por el más cercano
- **Elegida:** barrido lineal sobre el grupo de objetivos con distancia al cuadrado + `Designar::insertion_sort` sobre `Designar::DynArray<LockCandidate>` (`O(n + d)` en arreglos casi ordenados, memoria auxiliar `O(1)`)
- **Descartadas:**
  - `Designar::merge_sort`: memoria auxiliar `O(n)`; empata a 8 objetivos y solo gana a partir de decenas de objetivos.
  - `Designar::QuadTree`: aunque su consulta espacial en plano XZ escala mejor, con 8 enemigos fue ~3,6× más lento que el barrido lineal y con 80 enemigos siguió perdiendo (~2×); recién cruza y supera al barrido lineal alrededor de los 400 puntos estáticos (y además los enemigos se mueven cada frame, lo que obligaría a reconstruir o actualizar el árbol).
- **Medición:** Intel Core i5-13420H, Windows 11, GCC UCRT64, modo Release, con `benchmarks/lock_on_benchmark.cpp`. Mediana de 101 muestras de 500 operaciones, en tres ejecuciones, en nanosegundos por consulta:

  | Objetivos (`n`) | `insertion_sort` | `merge_sort` | Rango lineal | Rango `QuadTree` |
  |---|---|---|---|---|
  | 8 | 46,8 a 52,8 | 48,2 a 50,0 | 2,6 | 9,2 a 9,4 |
  | 80 | 1 090,8 a 1 144,4 | 755,8 a 771,2 | 21,8 | 43,6 a 44,6 |
  | 400 | 25 081,8 a 25 445,6 | 7 163,2 a 7 272,2 | 107,2 | 83,0 a 83,8 |

- **Conclusión:** con el tamaño real del juego (≤ 8 enemigos activos), el barrido lineal con distancia al cuadrado y `insertion_sort` minimizan tanto el tiempo (~50 ns en total) como la memoria extra (`O(1)`). La medición demuestra exactamente el punto de cruce (~400 puntos) a partir del cual convendría migrar a `QuadTree` + `merge_sort`.

## J-019: Bestiario con `Designar::Trie<char>`, ordenamiento multi-criterio y desbloqueo progresivo

- **Estado:** Aceptada
- **Código:** `src/core/progression/bestiary.hpp`, `src/core/progression/bestiary.cpp` (`Bestiary::prefix_trie`, `Bestiary::sorted`), `PlayerController::unlock_bestiary` y pantalla `MenuScreen::Bestiary` en `src/game/ui/game_menu.cpp`
- **Crítico:** No. Corre únicamente al abrir o reordenar el menú Bestiario (con el juego en pausa) o en consultas de prefijo desde el núcleo
- **Datos:** 5 criaturas combatibles en el capítulo 1 (*Esqueleto de la Avenida*, *Rata gigante*, *Perro callejero*, *Güino* y *El Silbón*, con alias normalizados sin tildes); se midió en escala base y escalando hasta 100 entradas (20×)
- **Operaciones:** indexar términos normalizados y validar prefijos en `O(L)` con `Designar::Trie<char>` + `HashMap` en el núcleo, consultar bits de desbloqueo en `DynBitSet` (`O(1)`, J-012) y ordenar la vista visible en UI con `Designar::quicksort` por *Dificultad*, *Zona*, *Descubiertos* o *A-Z* (`O(n lg n)`)
- **Elegida:** `Designar::Trie<char>` + `HashMap<std::string, Designar::DynArray<int>>` para la indexación y búsqueda por prefijo en `src/core/`, combinado con `Designar::quicksort` y bits 230–234 del `DynBitSet` para ofrecer en interfaz un bestiario desbloqueable y ordenable sin exponer jerga técnica al jugador
- **Descartadas:** recorrido lineal sobre un `DynArray` de nombres (`O(n · L)`): ganó con 10 entradas por menor constante, pero creció ~5,7× al pasar a 100 entradas y perdió frente al `Trie`; mantener un campo de texto técnico ("Trie") en la UI resultó menos útil en juego que ordenar por dificultad, zona o criaturas descubiertas
- **Medición:** Intel Core i5-13420H, Windows 11, GCC UCRT64, modo Release, con `benchmarks/bestiary_benchmark.cpp`. Mediana de 101 muestras de 500 consultas de prefijo (mezcla de prefijos existentes e inexistentes), en tres ejecuciones, en nanosegundos por consulta:

  | Entradas (`n`) | `Designar::Trie` | Barrido lineal (`DynArray`) |
  |---|---|---|
  | 10 | 111,6 a 113,0 | 31,4 a 33,4 |
  | 100 | 136,6 a 139,4 | 184,0 a 185,2 |

- **Conclusión:** al multiplicar por 10 las entradas del bestiario, el tiempo del `Trie` apenas varió (+23 %) mientras que el barrido lineal se multiplicó casi por 6 y perdió. En la interfaz de usuario se prioriza la experiencia de juego mediante desbloqueo progresivo (`???` hasta vencer cada criatura) y ordenamiento por criterios útiles.

## J-020: Jerarquía de zonas y viaje rápido con `Designar::MTreeNode`

- **Estado:** Aceptada
- **Código:** `src/core/world/world_tree.hpp`, `src/core/world/world_tree.cpp` (`WorldTree`) e integración en `src/game/player/player_interaction.cpp` (`has_chapel_teleport`, `chapel_teleport_label`, `teleport_from_chapel`)
- **Crítico:** No. Corre al acercarse o interactuar con una capilla
- **Datos:** 8 nodos en el capítulo 1 (`Capítulo 1 → Regiones → Capillas / Subzonas`); crecerá a unas decenas al añadir los capítulos siguientes
- **Operaciones:** recorrer el árbol en preorden (`O(n)`) podando ramas aún bloqueadas (como El Llano antes de descubrirlo) para listar las capillas disponibles para viaje rápido, y reconstruir la ruta jerárquica hasta la raíz subiendo por `get_parent()` (`O(h)`)
- **Elegida:** `Designar::MTreeNode<WorldZoneInfo>`, tal como se definió en `docs/PDD.md` §5. Modela directamente la contención capítulo → región → subzona/capilla con cualquier número de hijos y reemplaza condiciones `if/else` fijas al agregar nuevas regiones
- **Descartadas:** condiciones fijas entre 2 capillas en `PlayerController` (no escalan al agregar más regiones ni representan la jerarquía del mundo); un arreglo plano con índice al padre obligaría a mantener los enlaces manualmente
- **Medición:** No aplica. No es código crítico y con decenas de nodos el recorrido en preorden es despreciable (misma estructura `MTreeNode` ya medida en J-002 a ~10 ns para 16 nodos)
- **Conclusión:** cumple exactamente la propuesta de árbol n-ario de zonas del PDD con la misma estructura `MTreeNode` de DeSiGNAR que usa el árbol de habilidades (J-001).

## J-021: Ventana deslizante de telemetría adaptativa con `Designar::FixedQueue`

- **Estado:** Aceptada
- **Código:** `src/core/ai/combat_profile.hpp` y `src/core/ai/combat_profile.cpp` (`CombatProfile::recent_events`, `CombatProfile::analyze`)
- **Crítico:** Sí. `push_recent()` corre en cada acción de combate del jugador (golpes, esquives, lanzamientos, curaciones)
- **Datos:** ventana fija de los últimos 32 eventos de combate (`RECENT_WINDOW = 32`), combinada con contadores históricos persistidos en `combat_profile.json`
- **Operaciones:** insertar evento nuevo al final, expulsar el más antiguo si la ventana está llena y actualizar histogramas incrementales en `O(1)` sin recorrer la cola ni reservar memoria
- **Elegida:** `Designar::FixedQueue<CombatEvent, 32>` + histogramas de conteo por tipo de evento. Permite mezclar 55 % de hábitos recientes con 45 % de historial acumulado para que El Silbón se adapte en vivo a cambios de táctica durante la misma pelea (observable en tiempo real en el panel `F9`)
- **Descartadas:** usar solo contadores acumulados de toda la partida impedía que el jefe reaccionara a un cambio de estilo en medio del combate; una `SLList` reservaría un nodo por cada acción del jugador en código crítico
- **Medición:** No aplica medición separada: comparte exactamente la misma estructura y patrón `O(1)` sin reservas de memoria ya medida en J-004 (`FixedQueue`, ~0,45 ns por operación).
- **Conclusión:** añade reactividad en tiempo real a la IA adaptativa de El Silbón con costo constante `O(1)` y cero asignaciones dinámicas.

## J-022: Récords de jefes con `Designar::quicksort` y `Designar::RankedAVLTree`

- **Estado:** Aceptada
- **Código:** `src/core/progression/boss_records.hpp`, `src/core/progression/boss_records.cpp` (`BossRecords`), `src/game/world/boss_records_file.cpp` y pantalla `MenuScreen::Records` en `src/game/ui/game_menu.cpp`
- **Crítico:** No. Corre al derrotar a un jefe (Güino o El Silbón) y al abrir o cambiar el orden en la pantalla de Récords
- **Datos:** mejor marca única persistida por jefe en juego (`upsert_best` / `deduplicate_by_boss` con tiempo, daño recibido y muertes reales del combate); la estructura soporta además historial multi-registro y se midió con 20 y 200 registros (10×)
- **Operaciones:** registrar una marca y consultar su posición global `#k de N` y el `k`-ésimo mejor intento (`O(lg n)`), y reordenar la tabla completa por puntaje, tiempo o menor daño recibido (`O(n lg n)`)
- **Elegida:** `Designar::RankedAVLTree<BossRecord, HigherBossScore>` para estadísticas de orden (`position()` y `select()` en `O(lg n)` garantizado) + `Designar::quicksort` para las vistas multi-criterio donde cada registro lleva desempate único (`sequence`) y la estabilidad no es necesaria
- **Descartadas:** `merge_sort` (necesita memoria auxiliar `O(n)` y fue ~2× más lento con 200 registros) y `heap_sort` (fue ~2,1× más lento en ambos tamaños). Ordenar el arreglo completo solo para consultar el rango global `#k` costó > 400× más que `RankedAVLTree::position()`
- **Medición:** Intel Core i5-13420H, Windows 11, GCC UCRT64, modo Release, con `benchmarks/boss_records_benchmark.cpp`. Mediana de 101 muestras de 200 operaciones, en tres ejecuciones, en nanosegundos por operación:

  | Registros (`n`) | `quicksort` | `merge_sort` | `heap_sort` | `RankedAVLTree` (`rank` + `select`) |
  |---|---|---|---|---|
  | 20 | 703,0 a 716,0 | 695,0 a 706,5 | 1 565,5 a 1 577,5 | 23,0 a 23,5 |
  | 200 | 15 017,0 a 15 197,5 | 28 942,0 a 30 102,0 | 32 096,0 a 32 715,0 | 33,0 a 37,0 |

- **Conclusión:** `quicksort` duplica en velocidad a `merge_sort` y `heap_sort` al escalar a 200 registros sin memoria extra de mezcla, y `RankedAVLTree` responde el rango y la selección `k`-ésima en ~35 ns.

## J-023: Estructuras DeSiGNAR en la capa de motor (`DynQueue`, `FixedDeque`, `HashMap`, `FixedArray`) — 0 contenedores STL

- **Estado:** Aceptada
- **Código:**
  - `src/game/ui/dialogue_box.hpp` (`Designar::DynQueue<DialogueLine>`)
  - `src/game/weapons/weapon_trail.hpp` (`Designar::FixedDeque<Sample, 20>`)
  - `src/game/world/music_manager.hpp` (`Designar::HashMap<std::string, Ref<AudioStream>>`)
  - `src/game/world/vfx_helper.cpp` (`Designar::FixedArray<Ref<Texture2D>>` + `Designar::HashMap` + `Designar::DynArray`)
- **Crítico:** Sí en `WeaponTrail::_process` (cada frame durante ataques) y `VfxHelper` (cada impacto); no en `DialogueBox` y `MusicManager`
- **Datos:** colas de 1 a 10 líneas de diálogo; 20 muestras en la estela del machete; 20 texturas VFX y ~25 pistas de audio en caché
- **Operaciones:** consumo FIFO en diálogos (`O(1)`), ventana doble extremo push-front/pop-back sin reservas en `WeaponTrail` (`O(1)`), y caché de recursos en `O(1)` promedio (`HashMap`) o `O(1)` directo (`FixedArray`)
- **Elegida:** contenedores nativos de DeSiGNAR en toda la capa `src/game/`, eliminando el 100 % de `std::vector` y `godot::HashMap` y protegiendo las fronteras GDExtension con `N58::safe_call` (`src/game/common/safe_guard.hpp`)
- **Descartadas:** `std::vector` (prohibido por la regla de DeSiGNAR en `Convenciones.md` §6), `godot::HashMap` (dependencia de plantilla del motor en vez de DeSiGNAR), arreglo circular manual en `WeaponTrail` (propenso a errores de índice modular) y recarga repetida por `ResourceLoader::load` en cada partícula VFX
- **Medición:** No aplica (operaciones `O(1)` puras que evitan lookups repetidos de disco/recursos de Godot).
- **Conclusión:** garantiza cumplimiento estricto de 0 contenedores STL en todo `src/`, mejora la legibilidad y elimina búsquedas repetidas de texturas durante combate.

## J-024: Cadena de combo ligero con `Designar::FixedArray`

- **Estado:** Aceptada (reemplaza la propuesta inicial `SLList` en `PlayerActions::combo`)
- **Código:** `src/core/player/player_actions.hpp` y `src/core/player/player_actions.cpp` (`PlayerActions::combo`)
- **Crítico:** Sí. `next_attack()` corre en `_physics_process` al encadenar ataques
- **Datos:** cadena fija de 3 golpes ligeros (`Attack → Attack2 → Attack3`)
- **Operaciones:** inicializar los 3 pasos una vez y avanzar al siguiente paso de forma circular (`(i + 1) % size`)
- **Elegida:** `Designar::FixedArray<PlayerAction>` de tamaño 3. Memoria contigua en un solo bloque, acceso `O(1)` por índice y sin nodos enlazados dispersos
- **Descartadas:** `Designar::SLList<PlayerAction>` reservaba 3 nodos independientes en heap por instancia pese a que la cadena nunca muta durante la partida
- **Medición:** No aplica (`n = 3` contiguo en caché frente a 3 punteros).
- **Conclusión:** simplifica la estructura y elimina reservas por nodo sin perder claridad.

