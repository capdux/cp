[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# append-field

> Version: `2.0.0` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

A W3C HTML JSON forms spec compliant field appender for form-urlencoded and multipart/form-data parsers.

## Install & Import

```bash
cap add append-field
```

```cp
import { valueType } from "append-field";
```

## Core Exported API

- `export enum StepType`
- `export class PathStep`
- `export enum ValueKind`
- `export fn valueType(val: &FieldValue): ValueKind;`
- `export fn makeFailurePath(alloc: std.mem.Allocator, key: &[]u8): ![]PathStep;`
- `export fn parsePath(alloc: std.mem.Allocator, key: &[]u8): ![]PathStep;`
- `export fn ensureSlot(alloc: std.mem.Allocator, context: &mut FieldValue, step: PathStep): !&mut FieldValue;`
- `export fn setLastValue(alloc: std.mem.Allocator, context: &mut FieldValue, step: PathStep, entry_value: &[]u8): !&mut FieldValue;`
- `export fn setValue(alloc: std.mem.Allocator, context: &mut FieldValue, step: PathStep, entry_value: &[]u8): !&mut FieldValue;`
- `export fn appendField(alloc: std.mem.Allocator, store: &mut FieldValue, key: &[]u8, value: &[]u8): !void;`
