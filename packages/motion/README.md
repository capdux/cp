[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# motion

> Version: `15.0.2` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

A simple and powerful animation library for DOM, React, Three.js, and WebGPU (1:1 port of npm/motion)

## Install & Import

```bash
cap add motion
```

```cp
import { mix } from "motion";
```

## Core Exported API

- `export enum MotionEntry`
- `export class MotionValue`
- `export fn mix(start_val: f64, end_val: f64, progress: f64): f64;`
- `export fn progressOf(start_val: f64, end_val: f64, value: f64): f64;`

<!-- cap-source-attribution -->
## Upstream Source & License

- **Upstream**: `npm` (`motion@15.0.2`) (https://github.com/motiondivision/motion), License: MIT
