[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# borrow-or-share

> Version: `0.2.4` | License: `MIT-0` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

CP package borrow-or-share

## Install & Import

```bash
cap add borrow-or-share
```

```cp
import { Ref } from "borrow-or-share";
```

## Core Exported API

- `export enum BorrowMode`
- `export class OwnedString`
- `export class CStringBuf`
- `export class PathBuf`
- `export fn Ref(comptime T: type): type;`
- `export fn CowSlice(comptime T: type): type;`
- `export fn BoxedSlice(comptime T: type): type;`
- `export fn RcSlice(comptime T: type): type;`
- `export fn ArcSlice(comptime T: type): type;`
- `export fn bos(comptime T: type, value: auto): Ref(T);`
- `export fn borrowOrShare(comptime T: type, value: auto): &[]T;`
- `export fn borrowOrShareStr(value: auto): &[]u8;`
- `export fn Text(comptime T: type): type;`

<!-- cap-source-attribution -->
## Upstream Source & License

- **Upstream**: `crates.io` (`borrow-or-share@0.2.4`) (https://github.com/yescallop/borrow-or-share), License: MIT-0
