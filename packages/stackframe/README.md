[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# stackframe

> Version: `1.3.4` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

JS Object representation of a stack frame (npm stackframe 1:1 port in pure CP)

## Install & Import

```bash
cap add stackframe
```

```cp
import { isNumberString } from "stackframe";
```

## Core Exported API

- `export class StackFrameOptions`
- `export class ParsedStackFrame`
- `export class StackFrame`
- `export class TrailingColonMatch`
- `export fn isNumberString(s: &[]u8): bool;`
- `export fn capitalize(allocator: std.mem.Allocator, s: &[]u8): ![]u8;`
- `export fn parseTrailingDigitsColon(s: &[]u8): TrailingColonMatch?;`
