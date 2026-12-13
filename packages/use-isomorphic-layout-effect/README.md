[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# use-isomorphic-layout-effect

> Version: `1.2.1` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

useLayoutEffect that does not warn during server-side rendering (ported from npm/use-isomorphic-layout-effect@1.2.1)

## Install & Import

```bash
cap add use-isomorphic-layout-effect
```

```cp
import { selectIsomorphicLayoutEffect } from "use-isomorphic-layout-effect";
```

## Core Exported API

- `export class DomEnvironment`
- `export enum EffectKind`
- `export fn selectIsomorphicLayoutEffect(env: DomEnvironment): EffectKind;`
- `export fn runIsomorphicLayoutEffect(env: DomEnvironment, cb: &(usize) => bool, dep_hash: usize): EffectKind;`

<!-- cap-source-attribution -->
## Upstream Source & License

- **Upstream**: `npm` (`use-isomorphic-layout-effect@1.2.1`) (https://github.com/Andarist/use-isomorphic-layout-effect), License: MIT
