# serde-big-array@0.5.1 (Agent Quickref)

> Fixed-size big array [N]T serialization/deserialization & Array(N, T) wrapper for CP — pure CP port of crates.io/serde-big-array | License: MIT OR Apache-2.0
> Import: `import { ... } from "serde-big-array";` | Full types: `src/index.d.cp`

## Types & Constants
- `export enum BigArrayError`

## Functions
- `export fn PartiallyInitialized(comptime T: type, comptime N: usize): type;`
- `export fn writeJsonElement(comptime T: type, allocator: std.mem.Allocator, out: &mut std.ArrayList(u8), val: T): !void;`
- `export fn decodeJsonElement(comptime T: type, allocator: std.mem.Allocator, jv: JsonValue): !T;`
- `export fn BigArray(comptime N: usize, comptime T: type): type;`
- `export fn Array(comptime N: usize, comptime T: type): type;`
- `export fn serializeBigArray(comptime N: usize, comptime T: type, allocator: std.mem.Allocator, arr: &[N]T): ![]u8;`
- `export fn deserializeBigArray(comptime N: usize, comptime T: type, allocator: std.mem.Allocator, src: &[]u8): ![N]T;`
