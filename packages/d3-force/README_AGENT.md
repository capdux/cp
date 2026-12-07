# d3-force@3.0.1 (Agent Quickref)

> Force-directed graph layout using velocity Verlet integration. (npm d3-force 1:1 port in pure CP) | License: ISC
> Import: `import { ... } from "d3-force";` | Full types: `src/index.d.cp`

## Functions
- `export fn jiggle(rng: &mut Lcg): f64;`
- `export fn forceCenter(x: f64, y: f64): Force;`
- `export fn forceCollide(radius: f64): Force;`
- `export fn forceLink(): Force;`
- `export fn forceManyBody(): Force;`
- `export fn forceRadial(radius: f64, x: f64, y: f64): Force;`
- `export fn forceX(x: f64): Force;`
- `export fn forceY(y: f64): Force;`
- `export fn forceSimulation(nodes: []SimNode): ForceSimulation;`
