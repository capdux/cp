[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# shallow-clone

> Version: `3.0.1` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Creates a shallow clone of any JSON or structured value

## Install & Import

```bash
cap add shallow-clone
```

```cp
import { kindOf } from "shallow-clone";
```

## Core Exported API

- `export class DateValue`
- `export class RegExpValue`
- `export class TypedArraySlice`
- `export fn kindOf(val: JsonValue): &[]u8;`
- `export fn shallowClone(alloc: std.mem.Allocator, val: JsonValue): !JsonValue;`
- `export fn freeShallowClone(alloc: std.mem.Allocator, val: JsonValue);`
- `export fn cloneDate(val: DateValue): DateValue;`
- `export fn cloneRegExp(val: RegExpValue): RegExpValue;`
- `export fn cloneBuffer(alloc: std.mem.Allocator, buf: &[]u8): ![]u8;`
- `export fn cloneArrayBuffer(alloc: std.mem.Allocator, buf: &[]u8): ![]u8;`
- `export fn cloneTypedArray(val: TypedArraySlice): TypedArraySlice;`
