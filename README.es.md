# Cordlang

[English](README.md) · **Español** · [Playground](docs/PLAYGROUND.md) · [Guía](docs/GUIDE.md) · [Ejemplos](docs/EXAMPLES.md) · [Roadmap](ROADMAP.md)

**Un lenguaje compacto para crear interfaces con agentes de IA.** Escribe un componente en `.cord`, valídalo en local y pruébalo sin Node.js. El mismo código permite generar un proyecto de React, Svelte 5 o Vue 3. El compilador está escrito en C y funciona sin consultar modelos de IA.

[Prueba la tienda Loma](bench/storefront/README.md) · La interfaz usó 770 tokens de Cord frente a 1.353 de JSX con o200k_base. Al incluir el CSS y el catálogo compartidos, la reducción fue del 19,8 %.

## Un contador, cuatro formas de ejecutarlo

En este ejemplo, el agente escribe **116 tokens** de Cordlang. La versión manual en JSX ocupa **197** con el mismo tokenizador (`o200k_base`).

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

<p align="center">
  <img src="assets/cord-counter.png" width="480" alt="Vista previa nativa tras pulsar + dos veces. El contador marca 2.">
</p>

La captura muestra el [componente de la comparativa](bench/compare/cases/counter/app.cord) dentro de la plantilla del contador. La plantilla original usa una versión más sencilla.

<details>
<summary>Ver la versión manual en JSX</summary>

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

### ¿Cuánto código escribe el agente?

| Tokenizador | Cordlang | JSX | Svelte | Reducción frente a JSX | Frente a Svelte |
| --- | ---: | ---: | ---: | ---: | ---: |
| `o200k_base` | 116 | 197 | 189 | 41,1 % | 38,6 % |
| `cl100k_base` | 116 | 185 | 189 | 37,3 % | 38,6 % |

El recuento incluye los [tres archivos fuente](bench/compare/cases/counter/) con saltos de línea LF. Excluye instrucciones, reintentos, dependencias y código generado. Un componente resulta insuficiente para estimar el coste de una aplicación completa.

<details>
<summary>Reproducir el recuento y las pruebas de navegador</summary>

Desde la raíz del repositorio con Node.js y npm

```sh
npm install --no-save --package-lock=false gpt-tokenizer@3.4.0
node bench/compare/tokens.cjs
```

Tras compilar la CLI, usa Bash, Python en un entorno virtual y Node.js/npm. Deja libres los puertos 4173–4176. El script crea un proyecto temporal, instala dependencias y verifica la secuencia 0 → 1 → 2 → 1 → 0 en ESM, React, Svelte y Vue.

```sh
python3 -m pip install playwright
python3 -m playwright install chromium
bash tests/run_counter_browser.sh
```

</details>

Para cambios pequeños, prueba `cordlang ai context --mini`. Esta rama también admite `h2=item.name bold` como abreviatura de `h2 "#{item.name}" bold`. [Compara el código y prueba un catálogo de 100 productos](bench/compare/README.md).

## Ejecuta tu primer proyecto

Consulta [Releases](https://github.com/cordlang/cordlang/releases) para ver si hay un binario para tu plataforma. Si la CLI ya está en tu PATH, omite la compilación. Conserva el repositorio para acceder a las plantillas.

```sh
git clone https://github.com/cordlang/cordlang.git
cd cordlang
```

**Linux / macOS** · Compilador C17 y Make

```sh
make
export PATH="$PWD:$PATH"
```

**Windows** · PowerShell + MinGW GCC

```powershell
.\build.bat
$env:Path = "$PWD;$env:Path"
```

Desde la raíz del repositorio, crea un proyecto y abre la [vista previa local](http://127.0.0.1:4173).

```sh
cordlang init demo --template counter
cd demo
cordlang check
cordlang run
```

Edita `src/components/Counter.cord` y guarda el archivo. Prueba a cambiar el incremento de 1 a 2. Detén el servidor con Ctrl+C. Para un ejemplo más completo, prueba la [plantilla de panel](templates/dashboard/).

### Exporta un proyecto

Dentro de `demo`, elige un destino. La verificación de la compilación requiere Node.js y npm.

```sh
cordlang run react --check
```

Sustituye `react` por `svelte` o `vue`. Para explorar el proyecto React, ejecuta `cd dist/react` y luego `npm run dev`. Edita los archivos `src/**/*.cord` porque la generación puede sobrescribir archivos de `dist/`.

## Trabajar con un agente de IA

El agente puede empezar con la [guía breve](docs/AI_CONTEXT.md) y el [esquema de atributos](docs/schema/attrs.json). Si admite skills, instala en tu proyecto las instrucciones de escritura y corrección.

```sh
npx skills add cordlang/cordlang -s write-cord -s fix-cord-check -y
```

> Añade un botón para reiniciar el contador. Edita solo archivos .cord. Ejecuta `cordlang check --json`, corrige los errores y verifica que, tras pulsar + dos veces y reiniciar, el contador vuelva a cero. Indica qué probaste.

Usa `cordlang analyze` si quieres una evaluación heurística. Aunque el diagnóstico salga limpio, comprueba la interacción. Consulta el [flujo para agentes](docs/AI_WORKFLOW.md) y la [configuración del editor](docs/LSP.md).

## Compatibilidad actual

La sintaxis y la semántica del [subconjunto 1.0](docs/SPEC.md) están congeladas. La [CLI y el servidor de lenguaje](docs/VERSIONING.md) siguen en alfa. Los destinos oficiales comparten estado, propiedades, eventos, condicionales, listas, diseños, rutas y contexto.

| Destino oficial | Uso y límites |
| --- | --- |
| [ESM](docs/PREVIEW.md) | Vista previa sin Node.js. Soporte parcial de formularios y sustitutos para iconos, animaciones y gráficos. |
| [React](docs/REACT.md) | Proyecto Vite con JSX y React Router. |
| [Svelte 5](docs/SVELTE.md) | Proyecto Vite con runas. Algunos enlaces y límites de error tienen soporte parcial. |
| [Vue 3](docs/VUE.md) | Componentes de archivo único, rutas con hash y soporte parcial de acciones de formulario. |

**Experimentales** · Solid, HTML heredado, correo y HTML para conversión externa a PDF. Next.js y SvelteKit integran una aplicación de página única. El renderizado completo en servidor y las rutas por archivos quedan fuera de esas integraciones. Consulta la [matriz de soporte](docs/BACKENDS.md).

## Cómo funciona

El compilador en C analiza `.cord`, construye un árbol de sintaxis y lo convierte en una [representación intermedia común](docs/IR.md). Cada generador lee esa representación. [Runix](docs/RUNIX.md) es un framework independiente para ejecución web, SEO y despliegue.

[Sintaxis rápida](docs/CHEATSHEET.md) · [Arquitectura](docs/ARCHITECTURE.md) · [Contribuir](CONTRIBUTING.md) · [Autores](AUTHORS.md)

**Licencia** · [Cordlang Attribution License 1.0](LICENSE). Consulta las condiciones de redistribución y el crédito «Built with Cordlang» exigido para usos públicos.
