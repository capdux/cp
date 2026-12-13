[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# mac

> Version: `0.1.1` | License: `MIT OR Apache-2.0` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Collection of ubiquitous control-flow, pattern-matching, conditional-formatting, inspection, cfg, memory-address, and test utility helpers (migrated from crates.io/mac)

## Install & Import

```bash
cap add mac
```

```cp
import { unwrapOr } from "mac";
```

## Core Exported API

- `export class CowStr`
- `export class InspectRecord`
- `export class TargetCfg`
- `export class Span`
- `export class SpanDiagnostic`
- `export class ExtCtxt`
- `export fn unwrapOr(comptime T: type, opt: T?, fallback: T): T;`
- `export fn unwrapOrElse(comptime T: type, opt: T?, on_none: &() => T): T;`
- `export fn doWhile(comptime Ctx: type, ctx: &mut Ctx, body: &(&mut Ctx) => void, cond: &(&Ctx) => bool): usize;`
- `export fn matchesAny(comptime T: type, value: T, candidates: &[]T): bool;`
- `export fn matchesRange(comptime T: type, value: T, lo: T, hi: T): bool;`
- `export fn matchesSome(comptime T: type, opt: T?, pred: &(T) => bool): bool;`
- `export fn matchesNone(comptime T: type, opt: T?): bool;`
- `export fn matchesBytePrefix(s: &[]u8, prefixes: &[]u8): bool;`
- `export fn formatIf(allocator: std.mem.Allocator, enabled: bool, fallback: &[]u8, comptime fmt: &[]u8, args: auto): !CowStr;`
- `export fn inspectFormat(allocator: std.mem.Allocator, file: &[]u8, line: u32, prefix: &[]u8, value: auto): !InspectRecord;`
- `export fn inspectTap(comptime T: type, allocator: std.mem.Allocator, sink: (&mut std.ArrayListUnmanaged(u8))?, prefix: &[]u8, value: T): !T;`
- `export fn addrOf(ptr_val: auto): usize;`
- `export fn fieldOffset(comptime T: type, comptime field_name: &[]u8): usize;`
- `export fn layoutsMatchField(comptime A: type, comptime B: type, comptime field_a: &[]u8, comptime field_b: &[]u8): bool;`
- `export fn addrsOfPair(ptr_a: auto, ptr_b: auto): [2]usize;`
- `export fn ifCfg(comptime T: type, comptime cond: bool, when_true: T, when_false: T): T;`
- `export fn matchOsCfg(comptime T: type, on_linux: T, on_macos: T, on_windows: T, fallback: T): T;`
- `export fn extBail(allocator: std.mem.Allocator, cx: &mut ExtCtxt, sp: Span, msg: &[]u8): !void;`
- `export fn extBailIf(allocator: std.mem.Allocator, cond: bool, cx: &mut ExtCtxt, sp: Span, msg: &[]u8): !void;`
- `export fn extExpect(comptime T: type, allocator: std.mem.Allocator, cx: &mut ExtCtxt, sp: Span, opt: T?, msg: &[]u8): !T;`
- `export fn testEq(comptime T: type, left: T, right: T): !void;`
- `export fn testEqSlices(left: &[]u8, right: &[]u8): !void;`
- `export fn testNe(comptime T: type, left: T, right: T): !void;`
- `export fn testTrue(cond: bool): !void;`
- `export fn testFalse(cond: bool): !void;`
- `export fn matchesNoneOf(comptime T: type, value: T, excluded: &[]T): bool;`
- `export fn matchesAll(comptime T: type, items: &[]T, pred: &(T) => bool): bool;`
- `export fn formatIfNonEmpty(allocator: std.mem.Allocator, input: &[]u8, fallback: &[]u8, comptime fmt: &[]u8, args: auto): !CowStr;`
