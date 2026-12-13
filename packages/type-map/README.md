[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# type-map

> Version: `0.5.1` | License: `MIT/Apache-2.0` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

A typesafe store which can store one value of each type — 1:1 port of crates.io/type-map

## Install & Import

```bash
cap add type-map
```

```cp
import { typeIdOf } from "type-map";
```

## Core Exported API

- `export class FxTypeIdContext`
- `export class BoxedAny`
- `export class KvPair`
- `export class TypeMap`
- `export class ConcurrentTypeMap`
- `export fn typeIdOf(comptime T: type): TypeId;`
- `export fn OccupiedEntry(comptime T: type): type;`
- `export fn VacantEntry(comptime T: type): type;`
- `export fn Entry(comptime T: type): type;`
