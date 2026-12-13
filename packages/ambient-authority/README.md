[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# ambient-authority

> Version: `0.0.2` | License: `Apache-2.0 WITH LLVM-exception OR Apache-2.0 OR MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Capability-oriented AmbientAuthority token and ambient_authority() constructor (1:1 port of crates.io/ambient-authority)

## Install & Import

```bash
cap add ambient-authority
```

```cp
import { ambient_authority } from "ambient-authority";
```

## Core Exported API

- `export class AmbientAuthority`
- `export fn ambient_authority(): AmbientAuthority;`
- `export fn ambientAuthority(): AmbientAuthority;`
- `export fn ambient_authority_known_at_compile_time(): AmbientAuthority;`
- `export fn ambientAuthorityKnownAtCompileTime(): AmbientAuthority;`

<!-- cap-source-attribution -->
## Upstream Source & License

- **Upstream**: `crates.io` (`ambient-authority@0.0.2`) (https://github.com/sunfishcode/ambient-authority), License: Apache-2.0 WITH LLVM-exception OR Apache-2.0 OR MIT
