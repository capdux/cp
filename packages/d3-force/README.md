[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# d3-force

> Version: `3.0.1` | License: `ISC` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Force-directed graph layout using velocity Verlet integration. (npm d3-force 1:1 port in pure CP)

## Install & Import

```bash
cap add d3-force
```

```cp
import { jiggle } from "d3-force";
```

## Core Exported API

- `export class Lcg`
- `export class SimNode`
- `export class ForceCenter`
- `export class ForceCollide`
- `export class SimLink`
- `export class ForceLink`
- `export class ForceManyBody`
- `export class ForceRadial`
- `export class ForceX`
- `export class ForceY`
- `export class NamedForce`
- `export class ForceSimulation`
- `export fn jiggle(rng: &mut Lcg): f64;`
- `export fn forceCenter(x: f64, y: f64): Force;`
- `export fn forceCollide(radius: f64): Force;`
- `export fn forceLink(): Force;`
- `export fn forceManyBody(): Force;`
- `export fn forceRadial(radius: f64, x: f64, y: f64): Force;`
- `export fn forceX(x: f64): Force;`
- `export fn forceY(y: f64): Force;`
- `export fn forceSimulation(nodes: []SimNode): ForceSimulation;`
