# Economía de tokens de Cordlang

Este plan combina el estudio de rendimiento sobre 0b498eab con las propuestas de componentes semánticos, edición local y contexto selectivo. Mantenemos C17, IR compartido, el subconjunto 1.0 y compilación local. Las funciones experimentales necesitan evidencia de paridad antes de estabilizarse.

## Qué conseguimos en Loma

| Medición o200k_base | Base Cord | Cord actual | Referencia JSX | Ahorro actual frente a JSX |
|---|---:|---:|---:|---:|
| Interfaz | 806 | 632 | 1.353 | 53,3 % |
| Interfaz, CSS y catálogo | 2.922 | 2.748 | 3.469 | 20,8 % |

La diferencia incremental es de 174 tokens. CSS y datos comunes suman 2.116. La meta del 80 % exige un máximo de 693 tokens para toda la tienda frente a esta referencia. Priorizar un sistema de diseño reutilizable y medir también React con las mismas facilidades. Declarar el coste de crear esos recursos y cuántas veces se reutilizan. Los precios, nombres y reglas específicas deben contabilizarse simétricamente.

Para consultar la estructura de Shop, el resumen cuesta 65 tokens frente a 509 al leer el archivo. El 87,2 % se aplica exclusivamente a esa consulta. El resumen omite expresiones y contenido visual. Incluir lecturas posteriores en la evaluación del agente.

[Reproducción y límites](../bench/storefront/README.md) · [Sintaxis experimental](SPEC.md#experimental-ui-directives)

## Seguimiento por ticket

[Auditoría, archivos, líneas y pendientes C01–C24](../resource.md). **C01–C10 tienen pruebas de aceptación para el alcance indicado abajo. C11–C24 siguen parciales.** [CI de C10](https://github.com/cordlang/cordlang/actions/runs/52886638578). El trabajo posterior de reserva y ediciones se comprueba en cada nuevo SHA. El resto de este párrafo corresponde al punto de partida histórico. La evidencia post-merge es del mismo árbol base, no del nuevo candidato: [Windows, goldens 116/0/0](https://github.com/cordlang/cordlang/actions/runs/52667986179/job/162992078135), [Ubuntu, goldens 127/0/0 y smoke 20/0](https://github.com/cordlang/cordlang/actions/runs/52667986179/job/162992078465) y [ASAN/UBSAN, goldens 127/0/0](https://github.com/cordlang/cordlang/actions/runs/52667986179/job/162992078431). El formato de los goldens es aprobados/fallidos/reescritos.

| Ticket | Avance | Pendiente para cerrar |
|---|---|---|
| C01 | **Verificado:** captura de stderr en PowerShell y búsqueda literal | Cerrado para la regresión de Windows indicada arriba |
| C02 | Se comprueban declaraciones y proveedores anidados en límites de 127 a 1.000, con posición del diagnóstico negativo | Cobertura en compact_scale |
| C03 | Rutas normalizadas, diferencias de mayúsculas según el volumen, enlaces, alias, ciclos, diamantes y 1.000 imports | Los enlaces que el sistema impida crear se informan como SKIP |
| C04 | Cuatro casos del manifiesto con interacción, 22 ratios reproducibles, SHA y dos encodings | Sin extrapolar al consumo de agentes |
| C05 | CPU y memoria residente al final de cinco fases en 16 compilaciones | Las muestras de RSS no son máximos por fase |
| C06 | Siete ejecuciones positivas y un mutante en lista, 26 comprobaciones en los otros casos, dos rutas y página ausente, formulario 422→200 con respuesta tardía, edición y búsqueda, 20 ediciones pareadas en navegador y [60 programas de reserva](../bench/reserve/README.md) | Los programas pequeños no tienen controles manuales. Las 20 ediciones se comparan en ESM y React manual |
| C07 | Arena, vectores bajo demanda y contabilidad de bloques, hijos, tablas, cadenas y expresiones en el corpus | Excluye AST prestado y costes internos del asignador |
| C08 | Internado por programa, identificadores de archivo, rangos estructurales en imports, liberación y clonación | Rangos por línea, no límites exactos de tokens |
| C09 | Operandos tipados y lecturas/escrituras locales en el subconjunto de expresiones, con pruebas para miembros y setters | Las expresiones de host no admitidas quedan opacas |
| C10 | Actualizaciones acumulativas de @step y @toggle, orden con reinicio e interacción en los cuatro destinos | Los setters explícitos conservan su semántica |
| C11 | Clases compactas y contenedores con prefijo propio | Estilos y variantes sin colisiones con props |
| C12 | 2.000 reescrituras canónicas verificando cuatro salidas, no 2.000 aplicaciones | Reescritura por AST con comentarios y mapas |
| C13 | Seis componentes de presentación y esquema de contexto | Esquema de diseño, slots y componentes tipados |
| C14 | Campos, avisos, @short y @submit | Validación de tipos, comparación con formularios React reutilizables |
| C15 | @search y @table con clave | Tipos y estados de recursos |
| C16 | Caché opcional de AST sin resolver en WASM | Sesión con grafo y diagnósticos persistentes |
| C17 | 500 llamadas y otras 500 ediciones con mutaciones de imports frente a una instancia fría | Grafo persistente e invalidación selectiva en proyectos diversos |
| C18 | Caché de AST en playground, preview y LSP | LSP incremental, cancelación y perfiles de latencia |
| C19 | Se conserva el paso opcional compact-flags | Nuevas optimizaciones seguras de IR y medición de renders |
| C20 | Fragmentos por componente, contexto por esquema, revisión y paginación por bytes | Presupuesto específico por tokenizador |
| C21 | Posiciones y diagnósticos diferenciales | Correcciones locales |
| C22 | Parches unificados por rango y edición por lotes con revisión, estado y reversión ante errores | Edición por AST y recuperación tras caída |
| C23 | Piloto local de OpenCode sin éxitos en ninguno de los dos lenguajes | Coste por éxito indefinido; faltan ensayos con éxitos comparables y controles reutilizables |
| C24 | Documentación y ejemplos bilingües de resultados | Migración completa, ABI, publicación y validación multiplataforma |

## Cómo usar los prototipos

- Ejecutar `python3 scripts/cord_edit.py bench/storefront/cord Shop` para consultar la revisión y las declaraciones. Crear un JSON con `revision`, `before` y `after`. Añadir `--patch cambio.json` para obtener el diff y `--apply` para guardar. Requiere un proyecto convencional en src/ y una definición explícita de primer nivel. Comprueba la revisión de fuentes y cordlang.json, valida una copia temporal con check y reemplaza los archivos afectados. No coordina escritores simultáneos ni valida dependencias externas a esa copia.
- En WASM llamar a `_cordlang_session(1)` para iniciar o reiniciar la caché y `_cordlang_session(0)` para liberar las copias. Consultar `_cordlang_session_hits()` para observar aciertos. Se guardan hasta 16 árboles de fuentes de hasta 16 KiB cada una por hilo. En cada petición se vuelven a resolver los imports y se genera la salida. Medir el coste de clonar árboles antes de ampliar el límite.
- Ejecutar `python3 tests/compact_scale.py` y `python3 tests/cord_edit.py`. La primera prueba incluye equivalencia de los cuatro emisores y errores de sintaxis. La segunda comprueba cambios rechazados, simulación, guardado y revisión obsoleta.

## Decisiones de investigación

1. Medir creación y mantenimiento en grupos separados desde el primer ensayo. Fijar tarea, modelo, herramientas, límites de reintentos, presupuesto, entorno y criterios de aceptación. Alternar el orden de los controles. Mantener casos de reserva sin usar para diseñar sintaxis.
2. Comparar con JSX manual y con React reutilizable. Probar componentes parametrizados, temas, formularios, tablas y recursos antes de añadir abreviaturas. Evaluar extracción automática de repeticiones mediante propuestas reversibles. Descartar cambios de sintaxis con menos del 5 % de ganancia en casos frecuentes o que aumenten el coste total de reparación.
3. Separar tokens de fuente, tokens consumidos, precio, tiempo y memoria. Sumar entradas y salidas de todos los intentos y dividir por tareas aprobadas. Las entradas en caché ya forman parte de las entradas. Publicar también éxito, mediana, p10 y p90. Usar pruebas independientes de comportamiento, estilo, teclado, red y tamaños de pantalla.
4. Buscar primero una mediana del 60–70 % de ahorro de fuente. Para publicar 80 % en una categoría exigir mediana y ahorro ponderado de al menos 80 % con éxito comparable en reserva. Reservar el 90 % para tareas concretas medidas por éxito con contexto y reparaciones incluidos. Evitar sumar ahorros de experimentos solapados.

## Pruebas y edición locales

- El [piloto de OpenCode](../bench/storefront/README.md#offline-pilot-on-december-28-2026) consumió 15.271 tokens con Cord y 16.513 con React contando los títulos. Ambas generaciones fallaron tras una corrección. El ahorro por éxito queda sin determinar.
- En Linux, con cinco calentamientos y 30 compilaciones de Loma por versión, la mediana de CPU de la fase de conversión a IR pasó de 37 a 32 µs. El nuevo programa reservó 15.408 bytes para 190 nodos. La cifra excluye cadenas y listas de hijos.
- Ejecuta `python3 -B scripts/cord_context.py bench/storefront/cord Shop --feature forms --bytes 256 --diagnostics`. Pasa el campo next como --offset junto con --revision para continuar. Usa --previous con el JSON anterior para ver diagnósticos nuevos y resueltos. El límite cubre las filas, sin contar metadatos ni diagnósticos.
- El editor acepta un objeto con revision y edits. Cada elemento puede indicar component, before y after. Para una declaración de estado individual añade kind igual a state y state igual al nombre de la variable. Valida el lote completo antes de aplicarlo. Cada reemplazo es atómico por archivo. La reversión ante errores no garantiza recuperación tras una interrupción del proceso.
