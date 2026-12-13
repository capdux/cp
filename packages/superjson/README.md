[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# superjson

> Version: `2.2.7` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Safely serialize JavaScript expressions to a superset of JSON, which includes Dates, BigInts, Maps, Sets, RegExps, Errors, URLs, TypedArrays, and more

## Install & Import

```bash
cap add superjson
```

```cp
import { materializePending } from "superjson";
```

## Core Exported API

- `export class DoubleIndexedKV`
- `export class ClassRegistration`
- `export class CustomTransformer`
- `export class ParsedSuperValue`
- `export class SerializedPayload`
- `export class SuperJSONOptions`
- `export class SuperJSON`
- `export fn materializePending(arena: std.mem.Allocator, pending: PendingAnnotations, prefix: &[]u8, out: &mut std.json.ObjectMap): !void;`
- `export fn makeJsonArray1(arena: std.mem.Allocator, a: std.json.Value): !std.json.Value;`
- `export fn makeJsonArray2(arena: std.mem.Allocator, a: std.json.Value, b: std.json.Value): !std.json.Value;`
- `export fn makeCompositeTag(arena: std.mem.Allocator, kind: &[]u8, name: &[]u8): !std.json.Value;`
- `export fn setSimpleLeaf(arena: std.mem.Allocator, out_ann: &mut (&mut PendingNode)?, tag: &[]u8): !void;`
- `export fn setCompositeLeaf(arena: std.mem.Allocator, out_ann: &mut (&mut PendingNode)?, kind: &[]u8, name: &[]u8): !void;`
- `export fn setContainerAnn(arena: std.mem.Allocator, out_ann: &mut (&mut PendingNode)?, tag: std.json.Value, inner: PendingAnnotations, has_inner: bool): !void;`
- `export fn formatFloatForJson(arena: std.mem.Allocator, f: f64): !std.json.Value;`
- `export fn parseSpecialFloat(jv: std.json.Value): f64;`
- `export fn superToSimpleJson(arena: std.mem.Allocator, val: SuperValue): !std.json.Value;`
- `export fn stringify(allocator: std.mem.Allocator, val: SuperValue): ![]u8;`
- `export fn parse(allocator: std.mem.Allocator, input: &[]u8): !ParsedSuperValue;`
