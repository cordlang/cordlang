# Economía de tokens de Cordlang

Este plan combina el estudio de rendimiento sobre 0b498eab con las propuestas de componentes semánticos, edición local y contexto selectivo. Mantenemos C17, IR compartido, el subconjunto 1.0 y compilación local. Las funciones experimentales necesitan evidencia de paridad antes de estabilizarse.

## Qué conseguimos en Loma

| Medición o200k_base | Base Cord | Cord actual | Referencia JSX | Ahorro actual frente a JSX |
|---|---:|---:|---:|---:|
| Interfaz | 806 | 770 | 1.353 | 43,1 % |
| Interfaz, CSS y catálogo | 2.392 | 2.356 | 2.939 | 19,8 % |

La diferencia incremental es de 36 tokens. CSS y datos comunes suman 1.586. La meta del 80 % exige un máximo de 587 tokens para toda la tienda frente a esta referencia. Priorizar un sistema de diseño reutilizable y medir también React con las mismas facilidades. Declarar el coste de crear esos recursos y cuántas veces se reutilizan. Los precios, nombres y reglas específicas deben contabilizarse simétricamente.

Para consultar la estructura de Shop, el resumen cuesta 65 tokens frente a 611 al leer el archivo. El 89,4 % se aplica exclusivamente a esa consulta. El resumen omite expresiones y contenido visual. Incluir lecturas posteriores en la evaluación del agente.

[Reproducción y límites](../bench/storefront/README.md) · [Sintaxis experimental](SPEC.md#experimental-ui-directives)

## Seguimiento por ticket

| Ticket | Avance | Pendiente para cerrar |
|---|---|---|
| C01 | Captura de mensajes PowerShell sin formato de tabla y búsqueda literal | Confirmar en Windows |
| C02 | Conjuntos dinámicos de nombres y contextos, rutas dinámicas, análisis sin tope de 256 | Ampliar pruebas de contextos anidados |
| C03 | Conjunto de rutas visitadas con hash, prueba hasta 1.000 imports directos | Grafo de ciclos, diamantes y alias |
| C04 | Manifiesto de fuentes, recuentos por archivo y hashes de Loma | Incluir todos los casos y fijar entorno CI |
| C05 | Medianas y p95 de procesos completos | Desglosar memoria y tiempos por fase |
| C06 | Loma y casos pequeños existentes | Corpus de reserva de 60 aplicaciones y 20 ediciones |
| C07 | Lexer con reserva proporcional | Prototipo de arena condicionado a perfiles |
| C08 | Snapshots independientes con propiedad de memoria explícita | Internado, FileId y spans |
| C09 | Pendiente | IR tipado de expresiones, lecturas y escrituras |
| C10 | Pendiente | Actualizaciones de estado y orden de eventos |
| C11 | Pendiente | Estilos y variantes sin colisiones con props |
| C12 | Migración de pares canónicos verificando cuatro salidas | Reescritura por AST con comentarios y mapas |
| C13 | Pendiente | Esquema de diseño, slots y componentes tipados |
| C14 | Campos de texto y correo, avisos y validación HTML | Validación de tipos, comparación con formularios React reutilizables |
| C15 | Pendiente | Tablas, identidad y estados de recursos |
| C16 | Caché opcional de AST sin resolver en WASM | Sesión con grafo y diagnósticos persistentes |
| C17 | Comparación de contenido y 500 llamadas WASM frente a respuestas sin caché | Secuencias de proyectos diversos e invalidación transitiva |
| C18 | Playground activa la sesión y preview compara el contenido en caché | LSP incremental, cancelación y perfiles de latencia |
| C19 | Se conserva el paso opcional compact-flags | Nuevas optimizaciones seguras de IR y medición de renders |
| C20 | Resumen de declaraciones y guía breve de formularios | Generación desde esquema, paginación y presupuesto |
| C21 | Rechazo de opciones inválidas con posición | Diagnósticos diferenciales y correcciones locales |
| C22 | Edición textual por componente con revisión y reemplazo de un archivo | Operaciones AST tipadas y transacciones multiarchivo |
| C23 | Agregador de sesiones con distribución y coste por éxito | Ejecutar ensayos independientes con telemetría real |
| C24 | Documentación y ejemplos bilingües de resultados | Migración completa, ABI, publicación y validación multiplataforma |

## Cómo usar los prototipos

- Ejecutar `python3 scripts/cord_edit.py bench/storefront/cord Shop` para consultar la revisión y las declaraciones. Crear un JSON con `revision`, `before` y `after`. Añadir `--patch cambio.json` para obtener el diff y `--apply` para guardar. Requiere un proyecto convencional en src/ y una definición explícita de primer nivel. Comprueba la revisión de fuentes y cordlang.json, valida una copia temporal con check y reemplaza un archivo. No coordina escritores simultáneos ni valida dependencias externas a esa copia.
- En WASM llamar a `_cordlang_session(1)` para iniciar o reiniciar la caché y `_cordlang_session(0)` para liberar las copias. Consultar `_cordlang_session_hits()` para observar aciertos. Se guardan hasta 16 árboles de fuentes de hasta 16 KiB cada una por hilo. En cada petición se vuelven a resolver los imports y se genera la salida. Medir el coste de clonar árboles antes de ampliar el límite.
- Ejecutar `python3 tests/compact_scale.py` y `python3 tests/cord_edit.py`. La primera prueba incluye equivalencia de los cuatro emisores y errores de sintaxis. La segunda comprueba cambios rechazados, simulación, guardado y revisión obsoleta.

## Decisiones de investigación

1. Medir creación y mantenimiento en grupos separados desde el primer ensayo. Fijar tarea, modelo, herramientas, límites de reintentos, presupuesto, entorno y criterios de aceptación. Alternar el orden de los controles. Mantener casos de reserva sin usar para diseñar sintaxis.
2. Comparar con JSX manual y con React reutilizable. Probar componentes parametrizados, temas, formularios, tablas y recursos antes de añadir abreviaturas. Evaluar extracción automática de repeticiones mediante propuestas reversibles. Descartar cambios de sintaxis con menos del 5 % de ganancia en casos frecuentes o que aumenten el coste total de reparación.
3. Separar tokens de fuente, tokens consumidos, precio, tiempo y memoria. Sumar entradas y salidas de todos los intentos y dividir por tareas aprobadas. Las entradas en caché ya forman parte de las entradas. Publicar también éxito, mediana, p10 y p90. Usar pruebas independientes de comportamiento, estilo, teclado, red y tamaños de pantalla.
4. Buscar primero una mediana del 60–70 % de ahorro de fuente. Para publicar 80 % en una categoría exigir mediana y ahorro ponderado de al menos 80 % con éxito comparable en reserva. Reservar el 90 % para tareas concretas medidas por éxito con contexto y reparaciones incluidos. Evitar sumar ahorros de experimentos solapados.
