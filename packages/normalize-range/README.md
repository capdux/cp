[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# normalize-range

> Version: `0.1.2` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Wrap, limit, test, validate, and format numbers against bounded numeric ranges

## Install & Import

```bash
cap add normalize-range
```

```cp
import { wrapRange } from "normalize-range";
```

## Core Exported API

- `export class Range`
- `export fn wrapRange(min: f64, max: f64, value: f64): f64;`
- `export fn limitRange(min: f64, max: f64, value: f64): f64;`
- `export fn testRange(min: f64, max: f64, value: f64, minExcl: bool, maxExcl: bool): bool;`
- `export fn validateRange(min: f64, max: f64, value: f64, minExcl: bool, maxExcl: bool): !f64;`
- `export fn formatRange(allocator: std.mem.Allocator, min: f64, max: f64, minExcl: bool, maxExcl: bool): ![]u8;`
- `export fn wrap(min: f64, max: f64, value: f64): f64;`
- `export fn limit(min: f64, max: f64, value: f64): f64;`
- `export fn validate(min: f64, max: f64, value: f64, minExcl: bool, maxExcl: bool): !f64;`
- `export fn name(allocator: std.mem.Allocator, min: f64, max: f64, minExcl: bool, maxExcl: bool): ![]u8;`
- `export fn curry(min: f64, max: f64, minExcl: bool, maxExcl: bool): Range;`

<!-- cap-source-attribution -->
## Upstream Source & License

- **Upstream**: `npm` (`normalize-range@0.1.2`) (https://github.com/jamestalmage/normalize-range), License: MIT
