[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# bindings

> Version: `1.5.0` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Helper module for loading a native module's .node addon file across standard node-gyp, node-pre-gyp, and compiled build paths.

## Install & Import

```bash
cap add bindings
```

```cp
import { getEnv } from "bindings";
```

## Core Exported API

- `export class BindingsOptions`
- `export class BindingsResult`
- `export fn getEnv(key: [*:0]&u8!): (&[]u8)?;`
- `export fn pathExists(p: &[]u8): bool;`
- `export fn join2(alloc: std.mem.Allocator, a: &[]u8, b: &[]u8): []u8 ! BindingsError;`
- `export fn ensureNodeExtension(alloc: std.mem.Allocator, name: &[]u8): []u8 ! BindingsError;`
- `export fn hexVal(ch: u8): u8?;`
- `export fn decodeFileUri(alloc: std.mem.Allocator, uri: &[]u8): []u8 ! BindingsError;`
- `export fn getFileName(alloc: std.mem.Allocator, stack_frames: &[]&[]u8, current_file: &[]u8, calling_file: (&[]u8)?): []u8 ! BindingsError;`
- `export fn getRoot(alloc: std.mem.Allocator, file: &[]u8): []u8 ! BindingsError;`
- `export fn substituteSegment(seg: &[]u8, module_root: &[]u8, bindings_name: &[]u8, compiled: &[]u8, version: &[]u8, platform: &[]u8, arch: &[]u8, node_pre_gyp: &[]u8): &[]u8;`
- `export fn resolveBindings(alloc: std.mem.Allocator, opts: BindingsOptions): BindingsResult ! BindingsError;`
- `export fn bindings(alloc: std.mem.Allocator, opts: BindingsOptions): []u8 ! BindingsError;`
