[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# dataloader

> Version: `2.2.3` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

DataLoader is a generic utility for batching and caching data fetches as part of an application's data fetching layer

## Install & Import

```bash
cap add dataloader
```

```cp
import { LoadResult } from "dataloader";
```

## Core Exported API

- `export class LoaderStats`
- `export fn LoadResult(comptime V: type): type;`
- `export fn LoadCell(comptime V: type): type;`
- `export fn Options(comptime K: type): type;`
- `export fn getValidMaxBatchSize(comptime K: type, opts: Options(K)): !usize;`
- `export fn getValidName(comptime K: type, opts: Options(K)): (&[]u8)?;`
- `export fn KeyMapType(comptime K: type, comptime V: type): type;`
- `export fn CacheHitEntry(comptime V: type): type;`
- `export fn Batch(comptime K: type, comptime V: type): type;`
- `export fn BatchLoadFn(comptime K: type, comptime V: type): type;`
- `export fn DataLoader(comptime K: type, comptime V: type): type;`
- `export fn StringDataLoader(comptime V: type): type;`
- `export fn IntDataLoader(comptime V: type): type;`
