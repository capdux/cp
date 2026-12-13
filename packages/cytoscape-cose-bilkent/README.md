[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# cytoscape-cose-bilkent

> Version: `4.1.0` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

CoSE-Bilkent compound spring embedder layout extension for Cytoscape.js in pure CP

## Install & Import

```bash
cap add cytoscape-cose-bilkent
```

```cp
import { defaultOptions } from "cytoscape-cose-bilkent";
```

## Core Exported API

- `export enum CoseQuality`
- `export enum CoseAnimateMode`
- `export class CoSEConstants`
- `export class CoseBilkentOptions`
- `export class CyNode`
- `export class CyEdge`
- `export class CoSENode`
- `export class CoSEEdge`
- `export enum LayoutEventKind`
- `export class LayoutResult`
- `export class CoSEBilkentLayout`
- `export class LayoutExtension`
- `export fn defaultOptions(): CoseBilkentOptions;`
- `export fn applyUserOptions(options: CoseBilkentOptions): CoSEConstants;`
- `export fn register(): LayoutExtension;`

<!-- cap-source-attribution -->
## Upstream Source & License

- **Upstream**: `npm` (`cytoscape-cose-bilkent@4.1.0`) (https://github.com/cytoscape/cytoscape.js-cose-bilkent), License: MIT
