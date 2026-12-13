[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# deltae

> Version: `0.3.2` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

CIE76, CIE94 (Graphics & Textiles), CIEDE2000, and CMC(l:c) perceptual color difference (Delta E) calculator with CIE Lab, Lch, and XYZ conversions for CP

## Install & Import

```bash
cap add deltae
```

```cp
import { delta } from "deltae";
```

## Core Exported API

- `export enum Ordering`
- `export class DeltaE`
- `export fn delta(reference: LabValue, sample: LabValue, method: DEMethod): DeltaE;`

<!-- cap-source-attribution -->
## Upstream Source & License

- **Upstream**: `crates.io` (`deltae@0.3.2`) (https://gitlab.com/ryanobeirne/deltae.git), License: MIT
