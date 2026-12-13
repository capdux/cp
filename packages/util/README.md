[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# util

> Version: `0.12.5` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Node.js util module (format, inspect, debuglog, deprecate, types) in pure CP

## Install & Import

```bash
cap add util
```

```cp
import { valueToString } from "util";
```

## Core Exported API

- `export class DeprecateGuard`
- `export fn valueToString(allocator: std.mem.Allocator, v: JsValue): ![]u8;`
- `export fn valueToJson(allocator: std.mem.Allocator, v: JsValue, seen: &mut std.ArrayList(usize)): ![]u8;`
- `export fn format(allocator: std.mem.Allocator, args: &[]JsValue): ![]u8;`
- `export fn matchWildcardCI(pattern: &[]u8, text: &[]u8): bool;`
- `export fn debuglogEnabled(node_debug_env: &[]u8, section: &[]u8): bool;`
- `export fn formatDebuglog(allocator: std.mem.Allocator, node_debug_env: &[]u8, section: &[]u8, pid: u32, args: &[]JsValue): !([]u8)?;`
- `export fn timestamp(allocator: std.mem.Allocator, day: u8, month_zero_indexed: u8, hour: u8, minute: u8, second: u8): ![]u8;`
- `export fn extendProps(allocator: std.mem.Allocator, origin: &[]JsProp, add: &[]JsProp): ![]JsProp;`
- `export fn callbackifyWrapReason(reason: (&[]u8)?): &[]u8;`
