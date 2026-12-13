[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# youch-core

> Version: `0.3.3` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Headless error parser that parses stack traces and reads source file chunks around error frames

## Install & Import

```bash
cap add youch-core
```

```cp
import { fsSourceLoader } from "youch-core";
```

## Core Exported API

- `export enum FrameType`
- `export enum FileType`
- `export class Chunk`
- `export class SourceContent`
- `export class SourceFile`
- `export class StackFrame`
- `export class ErrorInput`
- `export class ParsedError`
- `export class YouchParserOptions`
- `export class ErrorParser`
- `export fn fsSourceLoader(allocator: std.mem.Allocator, frame: StackFrame): SourceContent?;`
- `export fn toUnixSlash(allocator: std.mem.Allocator, file_name: &[]u8): ![]u8;`
- `export fn fileUrlToPath(allocator: std.mem.Allocator, raw_url: &[]u8): ![]u8;`
- `export fn hexVal(c: u8): u8?;`
- `export fn getFrameType(file_name: &[]u8): FrameType;`
- `export fn getFrameSourceType(file_name: &[]u8): FileType;`
