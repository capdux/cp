# use-isomorphic-layout-effect@1.2.1 (Agent Quickref)

> useLayoutEffect that does not warn during server-side rendering (ported from npm/use-isomorphic-layout-effect@1.2.1) | License: MIT
> Import: `import { ... } from "use-isomorphic-layout-effect";` | Full types: `src/index.d.cp`

## Types & Constants
- `export class DomEnvironment`
- `export enum EffectKind`

## Functions
- `export fn selectIsomorphicLayoutEffect(env: DomEnvironment): EffectKind;`
- `export fn runIsomorphicLayoutEffect(env: DomEnvironment, cb: &(usize) => bool, dep_hash: usize): EffectKind;`
