[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# reborrow

> Version: `0.5.5` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Emulate explicit reborrowing for generalized reference types (Ref, RefMut, OptRef, OptRefMut, SliceRef, SliceRefMut, Reborrow, ReborrowMut, IntoConst, Coerce) — 1:1 port of crates.io/reborrow

## Install & Import

```bash
cap add reborrow
```

```cp
import { Ref } from "reborrow";
```

## Core Exported API

- `export fn Ref(comptime T: type): type;`
- `export fn RefMut(comptime T: type): type;`
- `export fn OptRef(comptime T: type): type;`
- `export fn OptRefMut(comptime T: type): type;`
- `export fn SliceRef(comptime T: type): type;`
- `export fn SliceRefMut(comptime T: type): type;`
- `export fn reborrow(x: auto): @TypeOf(x.rb());`
- `export fn reborrowMut(x: auto): @TypeOf(x.rbMut());`
- `export fn intoConst(x: auto): @TypeOf(x.intoConst());`
- `export fn asGeneralizedRef(x: auto): @TypeOf(x.asGeneralizedRef());`
- `export fn asGeneralizedMut(x: auto): @TypeOf(x.asGeneralizedMut());`

<!-- cap-source-attribution -->
## Upstream Source & License

- **Upstream**: `crates.io` (`reborrow@0.5.5`) (https://github.com/sarah-ek/reborrow/), License: MIT
