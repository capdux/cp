[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# safemem

> Version: `0.3.3` | License: `MIT OR Apache-2.0` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Safe wrappers for memory-accessing functions, like std::ptr::copy().

## Install & Import

```bash
cap add safemem
```

```cp
import { idxCheck } from "safemem";
```

## Core Exported API

- `export fn idxCheck(slice_len: usize, idx: usize);`
- `export fn lenCheck(slice_len: usize, start: usize, count: usize);`
- `export fn copyOver(slice: []T, src_idx: usize, dest_idx: usize, count: usize);`
- `export fn tryCopyOver(slice: []T, src_idx: usize, dest_idx: usize, count: usize): !void;`
- `export fn writeBytes(slice: []u8, byte: u8);`
- `export fn prepend(alloc: std.mem.Allocator, elems: &[]T, vec: &mut std.ArrayList(T)): !void;`
