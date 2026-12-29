<p align="center">
  <picture>
    <source media="(prefers-color-scheme: dark)" srcset="assets/brand/logo-wordmark-dark.svg">
    <img src="assets/brand/logo-wordmark.svg" width="250" alt="Cordlang">
  </picture>
</p>

<h1 align="center">Un lenguaje compacto de interfaces para agentes de IA</h1>

<p align="center">Escribe un componente en <code>.cord</code>. Valídalo y pruébalo en local, luego expórtalo a React, Svelte 5 o Vue 3.</p>

<p align="center">
  <a href="docs/PLAYGROUND.md">Playground</a> ·
  <a href="docs/GUIDE.md">Inicio rápido</a> ·
  <a href="docs/EXAMPLES.md">Ejemplos</a> ·
  <a href="ROADMAP.md">Roadmap</a>
</p>

<p align="center"><strong>Compilador C17</strong> · <strong>Vista previa local sin Node.js</strong> · <strong>Sin llamadas a modelos</strong></p>

---

## Escribe una vez. Genera para cuatro destinos.

Cordlang mantiene el código de interfaces compacto y legible para personas y agentes de programación. Un compilador local en C valida los archivos `.cord`, inicia una vista previa y puede generar proyectos para los frameworks que ya usa tu equipo.

<p align="center">
  <img src="assets/cord-counter.png" width="600" alt="Contador de Cordlang en la vista previa local">
</p>

## Un contador en Cord

Este componente reúne estado, propiedades, diseño, estilos y eventos de clic en un archivo breve.

```cord
def Counter
  state count=0
  props label="Counter"

  col gap=16 p=24 center
    h1 "#{label}" size=2xl bold
    p "Count: #{count}" size=lg muted
    row gap=8 center
      btn "-" @click=setCount(count - 1) variant=outline
      span "#{count}" size=4xl bold
      btn "+" @click=setCount(count + 1) variant=primary
    btn "Reset" @click=setCount(0) variant=ghost
```

<details>
<summary>Ver el equivalente escrito a mano en JSX</summary>

```jsx
export default function Counter({ label = "Counter" }) {
  const [count, setCount] = React.useState(0);
  return (
    <div className="flex flex-col gap-4 p-6 items-center">
      <h1 className="text-2xl font-bold">{label}</h1>
      <p className="text-lg text-gray-500">Count: {count}</p>
      <div className="flex gap-2 items-center">
        <button className="btn outline" onClick={() => setCount(count - 1)}>-</button>
        <span className="text-4xl font-bold">{count}</span>
        <button className="btn primary" onClick={() => setCount(count + 1)}>+</button>
      </div>
      <button className="btn ghost" onClick={() => setCount(0)}>Reset</button>
    </div>
  );
}
```

</details>

## Consumo de código, medido

En este contador, el agente escribe 116 tokens de Cordlang. La versión manual en JSX usa 197 con `o200k_base`. Las mediciones usan el mismo tokenizador y los mismos saltos de línea.

| Tokenizador | Cordlang | JSX | Svelte | Menos frente a JSX | Menos frente a Svelte |
| --- | ---: | ---: | ---: | ---: | ---: |
| `o200k_base` | 116 | 197 | 189 | 41,1 % | 38,6 % |
| `cl100k_base` | 116 | 185 | 189 | 37,3 % | 38,6 % |

El recuento cubre los [tres archivos fuente](bench/compare/cases/counter/) y excluye instrucciones, reintentos, dependencias y código generado. Un componente no predice el coste de una aplicación completa.

[Consulta la comparativa de la tienda Loma](bench/storefront/README.md). Su interfaz usó 632 tokens de Cord frente a 1.353 de JSX con `o200k_base`. Al incluir el CSS y los datos de productos compartidos, la reducción medida fue del 20,8 %.

<details>
<summary>Reproducir el recuento y la prueba de navegador</summary>

Desde la raíz del repositorio con Node.js y npm:

```sh
npm install --no-save --package-lock=false gpt-tokenizer@3.4.0
node bench/compare/tokens.cjs
```

Después de compilar la CLI, instala Playwright para Python y Chromium. El script crea un proyecto temporal y comprueba 0 → 1 → 2 → 1 → 0 en ESM, React, Svelte y Vue. Deja libres los puertos 4173–4176.

```sh
python3 -m pip install playwright
python3 -m playwright install chromium
bash tests/run_counter_browser.sh
```

</details>

## Empieza un proyecto

Usa una compilación de Releases si hay una disponible para tu plataforma. Si no, clona el repositorio y compila la CLI en C17. Conserva el checkout para usar las plantillas.

```sh
git clone https://github.com/cordlang/cordlang.git
cd cordlang
make
export PATH="$PWD:$PATH"
```

En Windows, compila con PowerShell y MinGW GCC:

```powershell
.\build.bat
$env:Path = "$PWD;$env:Path"
```

Crea un proyecto e inicia la vista previa local en [127.0.0.1:4173](http://127.0.0.1:4173):

```sh
cordlang init demo --template counter
cd demo
cordlang check
cordlang run
```

Edita `src/components/Counter.cord` y guarda. Prueba a cambiar el incremento de 1 a 2. Detén la vista previa con Ctrl+C. Para un ejemplo más amplio, abre la [plantilla de panel](templates/dashboard/).

### Exporta a un framework

Dentro de `demo`, compila y valida un destino. Este paso usa Node.js y npm.

```sh
cordlang run react --check
```

Sustituye `react` por `svelte` o `vue`. Edita los archivos `src/**/*.cord`; la generación puede sobrescribir archivos en `dist/`.

## Trabaja con un agente de IA

Empieza por la [guía breve para agentes](docs/AI_CONTEXT.md) y el [esquema de atributos](docs/schema/attrs.json). Si tu agente admite skills, instala las instrucciones de escritura y reparación de Cordlang:

```sh
npx skills add cordlang/cordlang -s write-cord -s fix-cord-check -y
```

> Añade un botón para reiniciar el contador. Edita solo archivos `.cord`. Ejecuta `cordlang check --json`, corrige los errores y verifica que, tras pulsar + dos veces y reiniciar, el contador vuelva a cero. Indica qué probaste.

Usa `cordlang analyze` para obtener heurísticas opcionales. Aunque el diagnóstico salga limpio, comprueba la interacción. Consulta el [flujo para agentes](docs/AI_WORKFLOW.md) y la [configuración del editor](docs/LSP.md).

## Destinos y estado actual

El [subconjunto de lenguaje 1.0](docs/SPEC.md) está congelado. La [CLI y el servidor de lenguaje](docs/VERSIONING.md) siguen en alfa.

| Destino | Qué ofrece |
| --- | --- |
| [ESM](docs/PREVIEW.md) | Vista previa local sin Node.js. Formularios parciales y sustitutos para iconos, animaciones y gráficos. |
| [React](docs/REACT.md) | Proyecto Vite con JSX y React Router. |
| [Svelte 5](docs/SVELTE.md) | Proyecto Vite con runas. Algunas funciones de enlace y límites de error son parciales. |
| [Vue 3](docs/VUE.md) | Componentes de archivo único, rutas con hash y acciones de formulario parciales. |

Las funciones compartidas incluyen estado, propiedades, eventos, condicionales, listas, diseños, rutas y contexto.

**Destinos experimentales** incluyen Solid, HTML heredado, correo y HTML para conversión externa a PDF. Next.js y SvelteKit integran una aplicación de página única. El renderizado completo en servidor y las rutas por archivos quedan fuera de esas integraciones. Consulta la [matriz de soporte](docs/BACKENDS.md).

## Cómo funciona

El compilador en C analiza `.cord`, construye un árbol de sintaxis y lo convierte en una [representación intermedia compartida](docs/IR.md). Cada destino lee esa representación. [Runix](docs/RUNIX.md) es un framework web independiente para ejecución, SEO y despliegue.

[Referencia de sintaxis](docs/CHEATSHEET.md) · [Arquitectura](docs/ARCHITECTURE.md) · [Contribuir](CONTRIBUTING.md) · [Autores](AUTHORS.md)

## Licencia

Cordlang usa la [Cordlang Attribution License 1.0](LICENSE). Revisa las condiciones de redistribución y el crédito «Built with Cordlang» requerido para usos públicos.