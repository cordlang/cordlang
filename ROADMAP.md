# Cordlang · Plan de ingeniería

[Plan de economía de tokens y avance de C01–C24](docs/TOKEN_ECONOMY.md)


[English README](README.md) · [README en español](README.es.md) · [Historial y horizontes del proyecto](docs/ROADMAP.md) · [Contrato de producto](docs/AI_CONTEXT.md)

**Objetivo** — Reducir los tokens que necesita un agente para entregar una interfaz que funciona. La unidad de éxito es una tarea que supera la validación y las pruebas de usuario. Una reducción de tokens pierde valor si obliga a repetir la tarea.

Este plan complementa el historial de `docs/ROADMAP.md`. Los hitos abiertos son propuestas ordenadas por dependencias. No fijan fechas de publicación. El [subconjunto 1.0](docs/SPEC.md) permanece estable y [Runix](docs/RUNIX.md) mantiene la responsabilidad sobre el producto web, SEO y despliegue.

## 0 · Punto de partida comprobado

Base de la revisión: [1f11cf8](https://github.com/cordlang/cordlang/tree/1f11cf84304a4532db04d21846a2b6d66990d923). Entorno de prueba local en Linux con CLI 0.0.013, Node 24.24.0 y Chromium 131. Las versiones siguientes describen una ejecución, sin imponer versiones mínimas.

| Prueba | Resultado | Cómo repetirla desde la raíz |
| --- | --- | --- |
| Compilador y regresiones | 95 correctas, 0 fallos, 0 archivos de referencia reescritos | `make && bash tests/run_tests.sh` |
| Diagnósticos para agentes | 11 correctas, 0 fallos, sin consultar un modelo | `bash bench/ai_eval/run_ai_eval.sh` |
| Tamaño del contador | Cordlang 116, JSX 197, Svelte 189 con o200k_base | [Script de recuento](bench/compare/tokens.cjs) |
| Interacción | ESM, React 19.3.1, Svelte 5.63.0 y Vue 3.5.48 pasaron la misma secuencia | [Prueba de navegador](tests/run_counter_browser.sh) |

Los tres proyectos Vite 6.4.6 pasaron `--check`. La prueba instala el [contador comparado](bench/compare/cases/counter/) en la plantilla, abre cada destino, pulsa +, +, − y Reset, y comprueba las dos representaciones del valor. Los requisitos están en el README. No se midieron igualdad visual entre destinos, rendimiento en producción, coste de agentes reales ni compatibilidad en otros sistemas operativos.

### Corte del 29 de diciembre de 2026: qué falta en `dev`

La [base de este corte](https://github.com/cordlang/cordlang/tree/4c42baf1c3adce4215279ab989ccc1a424cafd0b) tiene el mismo árbol que el [merge en master](https://github.com/cordlang/cordlang/commit/d1145317bc25bfea7a1b74af35363dbb0f6382ea). Su [CI post-merge](https://github.com/cordlang/cordlang/actions/runs/52667986179) comprobó los goldens de Windows, Ubuntu y ASAN; no fue una prueba de selección de listas. El [plan de esta entrega](resource.md) cubre únicamente `list_if.selection` de PR 2–3. No sustituye el histórico ni cierra C06.

### Decisiones para la próxima revisión

1. Conservar cuatro destinos [oficiales](docs/BACKENDS.md). Congelar la incorporación de destinos mientras haya diferencias importantes en formularios y ciclo de vida.
2. Mantener `.cord` como fuente editable y el [IR común](docs/IR.md) como contrato de los generadores. Cada cambio semántico debe tener prueba positiva, prueba de error y una decisión explícita para cada destino.
3. Tratar el renombrado y las referencias como funciones existentes del [LSP](docs/LSP.md). Extender sus pruebas. El registro remoto sigue pendiente y los paquetes [locales](docs/PACKAGES.md) siguen siendo la base.
4. Revisar con el titular la URL de atribución de [LICENSE](LICENSE). Apunta a `cordlangorg/cordlang` mientras la URL actual del proyecto usa `cordlang/cordlang`. Mantener intacto el texto legal hasta confirmar la dirección.

## 1 · Orden de trabajo

| Prioridad | Entrega | Depende de | Se acepta cuando |
| --- | --- | --- | --- |
| P0 · PR 1 | README bilingüe, captura, recuento y prueba del contador | Base actual | Un checkout limpio reproduce ambas tablas y la interacción. Los archivos se incluyen en esta propuesta. |
| P0 · PR 2 | Contrato de medición y caso de lista corregido | PR 1 | Las fuentes manuales comparten datos, acciones y verificaciones. CI publica resultados por caso. |
| P0 · PR 3 | Contrato de comportamiento por destino | PR 1 | Cada prueba distingue un fallo de compilación, un fallo de ejecución y una función parcial documentada. |
| P1 · PR 4 | Formularios, listas, efectos y navegación | PR 3 | Los escenarios prioritarios pasan en los cuatro destinos o muestran un diagnóstico explícito de incompatibilidad. |
| P1 · PR 5 | Esquema, diagnósticos y edición asistida | PR 2 y 3 | CLI, editor y playground coinciden en los casos de referencia. |
| P1 · PR 6 | Evaluación con agentes reales | PR 2, 4 y 5 | Se publican resultados por tarea, fallos incluidos, con versiones y costes reproducibles. |
| P2 · PR 7 | Instalación y paquetes reproducibles | PR 3 | Una instalación limpia funciona fuera del repositorio y las dependencias locales se restauran sin red. |
| P2 · PR 8 | Piloto del registro remoto | PR 7 y revisión del diseño | El usuario puede fijar versiones, verificar contenido y volver al modo local. |

**Avance comprobado:** PR 1 ya entregó el README, el recuento y la prueba del contador. PR 2–3 siguen parciales: el informe de CI ahora valida los cuatro casos del manifiesto y los flujos adicionales tienen pruebas de comportamiento. PR 4–5 tienen prototipos y pruebas parciales; PR 6 tuvo cero tareas resueltas en ambos brazos del piloto. PR 7–8 siguen sin demostrar sus criterios de aceptación.

## 2 · Medición justa del ahorro

### PR 2 · Hacer comparables las fuentes

- [x] **Selección hijo → padre en `list_if`.** En la integración preliminar local, siete implementaciones mostraron los IDs correctos con ratón y teclado y el mutante reveló el ID incorrecto. El gate `c06-behavior` vuelve a verificar el SHA publicado. [Comandos y contrato](bench/compare/README.md#list-selection-in-chromium).
- [ ] Resolver por separado si el lenguaje permite referencias externas no declaradas antes de cambiar el checker. Pasar la prueba de `items` y `selectItem` declarados no resuelve esa decisión.
- [ ] Completar las referencias Vue manuales del corpus. Esta entrega añade solo la de [lista](bench/compare/cases/list_if/ListIf.vue), con los mismos datos y acciones, no estilos idénticos.
- [x] [Flujo de desarrollo](tests/flows_browser.py) de acceso simulado, dos rutas, formulario con 422, reintento y respuesta tardía, historial y CRUD local con búsqueda y fila secundaria. Sin ratios de tokens para este flujo.
- [x] Publicar CSV verificado para los cuatro casos del manifiesto de desarrollo. El [reporte de fuentes](bench/compare/source-report.cjs) separa componente y fixture con padre/datos, registra SHA, tokens y hashes; cada caso exige evidencia propia del mismo SHA. Las muestras de reserva se validan por separado y no generan ratios.
- [x] Separar [tiempo del compilador](bench/README.md), [bytes de fuente y de salida](bench/compare/README.md) y [consumo de sesión](docs/TOKEN_ECONOMY.md). Los tiempos ruidosos no son un gate obligatorio por PR.

### PR 6 · Del archivo al coste por tarea resuelta

Ejecutar los mismos requisitos y pruebas ocultas con dos estrategias. Una genera directamente el framework elegido y la otra genera Cordlang para ese mismo destino. Fijar modelo, versión, herramientas, límites de tiempo, reintentos y versiones de paquetes. Aleatorizar el orden y conservar el identificador de cada ejecución.

| Medición | Regla propuesta |
| --- | --- |
| Primera sesión y sesión recurrente | Registrar el coste completo de cargar instrucciones, esquema y ejemplos. Publicar aparte las ejecuciones con caché. |
| Calidad | Informar éxitos al primer intento y tras correcciones, fallos de interacción, errores de consola y diferencias visuales revisadas. |
| Coste por éxito | Sumar el gasto de todos los intentos, incluidos los fallidos, y dividir por tareas resueltas. Si ninguna se resuelve, declarar el resultado sin éxitos. |
| Tiempo y tokens | Contabilizar entrada, salida, herramientas, correcciones y caché según el proveedor. Publicar mediana, percentil 90 y dispersión. |
| Repetición | Piloto de 10 ejecuciones por tarea, estrategia y modelo. Publicar tamaño de muestra e incertidumbre. Ampliar si el resultado es ambiguo. |

**Criterio de publicación** — Solo afirmar una ventaja global cuando la tasa de éxito se mantenga dentro del margen fijado antes del experimento y el coste por éxito baje. Hasta entonces, citar cada medición junto a su caso.

## 3 · Contrato entre el lenguaje y los frameworks

### PR 3 · Convertir comportamientos en pruebas

La prueba de lista aplica los tres niveles a una sola operación en Chromium; no cierra la matriz global, los otros escenarios ni Firefox/WebKit.

Partir de [la arquitectura](docs/ARCHITECTURE.md) y de `src/domain/ir/ir.h`. Para cada operación documentar qué se lee, qué cambia, qué evento la inicia, qué estado se conserva y cuándo se libera un recurso. Localizar cada diagnóstico en el archivo y rango originales. Evitar E/S dentro del dominio.

- [ ] Crear una matriz de capacidades versionada que alimente la documentación y los tests. Estados propuestos: completo, parcial, incompatible y pendiente de verificar. Registrar el motivo y el caso que lo demuestra.
- [ ] Probar en tres niveles: diagnóstico y volcado de IR, salida esperada por generador y comportamiento en navegador. Una diferencia de sintaxis generada puede ser válida si conserva el contrato.
- [ ] Conservar una regresión mínima en [tests/regression](tests/regression/) por cada defecto. Requerir revisión del cambio antes de actualizar las salidas esperadas.
- [ ] Ejecutar las pruebas del contador en CI con Node y navegador fijados. Guardar consola, fuente y captura cuando falle. Usar [Playwright](https://playwright.dev/python/docs/intro) para extender la ejecución periódica a Firefox y WebKit.

### PR 4 · Prioridades por destino oficial

| Destino y documentación | Trabajo en Cordlang | Prueba que decide la aceptación |
| --- | --- | --- |
| [React](docs/REACT.md) · [estado](https://react.dev/reference/react/useState), [efectos](https://react.dev/reference/react/useEffect), [claves](https://react.dev/learn/rendering-lists) | Distinguir asignaciones de actualizaciones que dependen del estado anterior. Mantener los hooks en orden estable. Revisar dependencias y limpieza al desmontar. | Dos actualizaciones acumulativas conservan ambas. Reordenar una fila conserva su edición. Con Strict Mode, montar y desmontar deja cero suscripciones activas. |
| [Svelte 5](docs/SVELTE.md) · [$state](https://svelte.dev/docs/svelte/$state), [$derived](https://svelte.dev/docs/svelte/$derived), [$effect](https://svelte.dev/docs/svelte/$effect), [bind](https://svelte.dev/docs/svelte/bind), [each](https://svelte.dev/docs/svelte/each) | Separar cálculo puro y sincronización externa. Revisar propiedades enlazables, bloques con clave y limpieza de efectos. Explicitar los límites de `bindable` y recuperación de errores. | Un total derivado cambia sin bucle. Reordenar conserva el foco. Desmontar cancela la escucha. Una edición del hijo actualiza al padre solo cuando el enlace está permitido. |
| [Vue 3](docs/VUE.md) · [reactividad](https://vuejs.org/guide/essentials/reactivity-fundamentals.html), [formularios](https://vuejs.org/guide/essentials/forms.html), [watchers](https://vuejs.org/guide/essentials/watchers.html), [listas](https://vuejs.org/guide/essentials/list.html) | Distinguir el acceso a referencias en script y plantilla. Revisar la emisión de `v-model`, claves y limpieza de solicitudes obsoletas. Mantener explícito el alcance SPA. | Texto, casilla y selector conservan el tipo esperado. Cambiar la consulta dos veces solo muestra la última respuesta. Una fila mantiene su identidad tras filtrar. |
| [ESM](docs/PREVIEW.md) · [módulos del navegador](https://developer.mozilla.org/en-US/docs/Web/JavaScript/Guide/Modules), [cancelación](https://developer.mozilla.org/en-US/docs/Web/API/AbortController) | Validar resolución de imports, invalidación de módulos, limpieza de listeners y formularios. Indicar qué presets usan sustitutos. | Editar un módulo compartido actualiza ambos consumidores. Tras cinco recargas, un clic produce un cambio. La vista avisa si hay sustitutos. |

#### Escenarios compartidos de mayor impacto

1. **Formulario accesible.** Vincular etiquetas y controles según [WAI](https://www.w3.org/WAI/tutorials/forms/labels/). Enviar por teclado, impedir doble envío, anunciar errores, conservar valores y restaurar el foco. Probar vacío, error, reintento y éxito con respuestas locales controladas.
2. **Lista editable.** Editar B en una lista A/B/C, reordenar, eliminar A y filtrar. El texto y el foco siguen asociados a B. Cubrir claves repetidas y ausentes con diagnóstico según la especificación.
3. **Navegación.** Probar enlace directo, atrás, adelante, parámetros y ruta inexistente. [React Router](https://reactrouter.com/6.30.1/router-components/browser-router) usa historial del navegador en el proyecto generado. [Vue Router](https://router.vuejs.org/guide/essentials/history-mode.html) usa hash en Cordlang. Comparar página y parámetros, documentar las URL y los requisitos del servidor por separado.
4. **Datos asíncronos.** Retrasar la primera respuesta, devolver antes la segunda y navegar fuera de la página. El resultado visible permanece actualizado y el trabajo pendiente se cancela o se descarta.
5. **CSS y compilación.** Verificar el resultado en producción con [Vite](https://vite.dev/guide/) y la [detección de clases de Tailwind](https://tailwindcss.com/docs/detecting-classes-in-source-files). Generar nombres completos para variantes conocidas. Probar móvil y escritorio, temas y estados de foco con fuentes y datos fijos. Respetar la versión mayor instalada por cada plantilla.

## 4 · Editor, agentes y distribución

### PR 5 · Reducir errores repetidos

- [ ] Cargar [attrs.json](docs/schema/attrs.json) en el editor con validación y una copia integrada para uso sin conexión. Añadir una prueba que detecte divergencias entre sugerencias y atributos admitidos.
- [ ] Comparar el mismo archivo en CLI, [LSP](docs/LSP.md) y [playground WASM](docs/PLAYGROUND.md). Normalizar rangos con tildes y emoji. Verificar códigos, severidad y ubicación. Incluir cambios sin guardar.
- [ ] Añadir correcciones automáticas solo si la transformación es inequívoca. Aplicarlas dos veces debe producir el mismo archivo. Probar referencias y renombrado en importaciones y rutas con símbolos homónimos.
- [ ] Mantener [AI_CONTEXT](docs/AI_CONTEXT.md) breve. Validar los ejemplos de [skills](skills/) en CI y ampliar [ai_eval](bench/ai_eval/) con casos válidos emparejados con cada error.

### PR 7 y 8 · De las plantillas locales al registro

- [ ] Probar instalación en Windows, Linux y macOS desde un directorio sin checkout. Verificar versión, resolución de plantillas, creación, diagnóstico y vista previa. Publicar una matriz de binarios realmente disponibles.
- [ ] Diseñar un manifiesto versionado, archivo de bloqueo con integridad y caché local. Probar paquetes transitivos, duplicados, ciclos, archivos dañados y restauración sin conexión. Preservar `cordlang add` con rutas locales.
- [ ] Abrir el piloto remoto solo después de revisar propiedad de nombres, autorización de publicación, revocación, procedencia y recuperación. No ejecutar scripts de instalación de terceros. Una descarga incompleta debe dejar intacta la versión anterior.

## 5 · Mantenimiento de destinos experimentales

| Integración | Alcance y prueba mínima |
| --- | --- |
| [Solid](docs/SOLID.md) · [señales](https://docs.solidjs.com/reference/solid-js/types/reactive-types/) y [onCleanup](https://docs.solidjs.com/reference/solid-js/advanced/specialized-reactivity/on-cleanup/) | Comprobar que la transformación de lecturas a accesores respeta nombres locales y valores de función. Probar un contador, un parámetro homónimo y limpieza al desmontar. |
| [Next.js](docs/NEXT.md) · [componentes de servidor y cliente](https://nextjs.org/docs/app/getting-started/server-and-client-components) | Mantener el contenedor SPA. Revisar la frontera de cliente para eventos y estado. Compilar y abrir la página sin errores de hidratación. RSC y rutas nativas no forman parte de esta entrega. |
| [SvelteKit](docs/SVELTEKIT.md) · [load](https://svelte.dev/docs/kit/load) y [opciones de página](https://svelte.dev/docs/kit/page-options) | Verificar dónde se ejecuta el código y qué pasa en recarga directa. Mantener documentado el contenedor SPA. Exigir un diseño independiente antes de prometer SSR, prerenderizado o rutas por archivo. |
| HTML heredado, [correo](docs/EMAIL.md) y [PDF](docs/PDF.md) | Validar contenido escapado y salida estática sin eventos activos para correo y PDF. Comprobar que el resultado PDF se identifica como HTML para conversión externa. |

Los [destinos nativos](docs/NATIVE.md) siguen en investigación. Para promover cualquier integración, exigir responsables, contrato de capacidades, ejemplos, pruebas de comportamiento y compilación continua en una instalación limpia.

## 6 · Regla de cierre

Cada PR debe indicar qué caso fallaba, qué cambió, qué destinos se probaron y qué límite permanece. Actualizar los dos README cuando cambien los comandos, las cifras o el alcance público. Conservar la evidencia anterior junto al commit que la produjo. Si un experimento no reduce el coste total o deteriora la calidad, publicar el resultado y revisar la prioridad antes de ampliar el lenguaje.

## Entrega de la tienda Loma

- P0 · Reacción a cambios de estado y propiedades, cálculos sobre colecciones, campos obligatorios, validación de negocio y estilos compartidos.
- P1 · Variantes de componentes, vistas de una a tres columnas, animación con movimiento reducido, pruebas de teclado y carga de JSON público con caché y reintentos.
- P2 · Paso opcional `compact-flags`, [comparación reproducible](bench/storefront/README.md) y agregación de registros de consumo. Falta medir sesiones independientes de agentes con sus reintentos y costes. Los porcentajes publicados corresponden a archivos fuente.
- WASM · Compilación del proyecto de tres archivos en Chromium para ESM, React, Svelte y Vue.
