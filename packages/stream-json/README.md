[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# stream-json

> Version: `3.9.0` | License: `BSD-3-Clause` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Incremental streaming JSON/JSONC/JSONL tokenizer, assembler, disassembler, stringer, path filters (pick/filter/ignore/replace), streamers (array/object/values), and RFC 8259 verifier

## Install & Import

```bash
cap add stream-json
```

```cp
import { parseTokens } from "stream-json";
```

## Core Exported API

- `export fn parseTokens(alloc: std.mem.Allocator, json_src: &[]u8, opts: ParserOptions): ![]Token;`
- `export fn parseJsoncTokens(alloc: std.mem.Allocator, jsonc_src: &[]u8, opts: JsoncOptions): ![]Token;`
- `export fn assembleJson(alloc: std.mem.Allocator, json_src: &[]u8, opts: AssemblerOptions): !StreamValue;`
- `export fn disassembleValue(alloc: std.mem.Allocator, val: StreamValue, opts: DisassemblerOptions): ![]Token;`
- `export fn stringifyTokens(alloc: std.mem.Allocator, tokens: &[]Token, opts: StringerOptions): ![]u8;`
- `export fn verifyJson(alloc: std.mem.Allocator, json_src: &[]u8, opts: VerifierOptions): !VerifyReport;`
- `export fn verifyJsonc(alloc: std.mem.Allocator, jsonc_src: &[]u8, opts: JsoncVerifierOptions): !JsoncVerifyReport;`
- `export fn pickJson(alloc: std.mem.Allocator, json_src: &[]u8, path_pattern: &[]u8): ![]u8;`
- `export fn ignoreJson(alloc: std.mem.Allocator, json_src: &[]u8, path_pattern: &[]u8): ![]u8;`
- `export fn replaceJson(alloc: std.mem.Allocator, json_src: &[]u8, path_pattern: &[]u8, replacement: &[]Token): ![]u8;`
- `export fn streamArrayJson(alloc: std.mem.Allocator, json_src: &[]u8): ![]StreamArrayItem;`
- `export fn streamObjectJson(alloc: std.mem.Allocator, json_src: &[]u8): ![]StreamObjectItem;`
- `export fn streamValuesJson(alloc: std.mem.Allocator, json_src: &[]u8): ![]StreamValueItem;`
