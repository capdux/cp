[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# web-namespaces

> Version: `2.0.1` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Map of W3C HTML, SVG, MathML, XML, XMLNS, and XLink web namespaces (npm web-namespaces 1:1 port in pure CP)

## Install & Import

```bash
cap add web-namespaces
```

```cp
import { lookup } from "web-namespaces";
```

## Core Exported API

- `export class WebNamespaces`
- `export fn lookup(name: &[]u8): (&[]u8)?;`
- `export fn prefixForUri(uri: &[]u8): (&[]u8)?;`
- `export fn isWebNamespace(uri: &[]u8): bool;`

<!-- cap-source-attribution -->
## Upstream Source & License

- **Upstream**: `npm` (`web-namespaces@2.0.1`) (https://github.com/wooorm/web-namespaces), License: MIT
