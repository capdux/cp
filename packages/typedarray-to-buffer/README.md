[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# typedarray-to-buffer

> Version: `4.0.0` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Convert a typed array to a Buffer without a copy (npm typedarray-to-buffer 1:1 port in pure CP)

## Install & Import

```bash
cap add typedarray-to-buffer
```

```cp
import { typedarrayToBuffer } from "typedarray-to-buffer";
```

## Core Exported API

- `export class TypedArrayView`
- `export fn typedarrayToBuffer(view: TypedArrayView): []u8;`
- `export fn sliceToBuffer(comptime T: type, arr: []T): []u8;`
- `export fn constSliceToBuffer(comptime T: type, arr: &[]T): &[]u8;`
