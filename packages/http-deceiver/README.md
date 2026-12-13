[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# http-deceiver

> Version: `1.2.7` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

HTTP/1.1 request & response header/chunk packet emitter and parser deceiver

## Install & Import

```bash
cap add http-deceiver
```

```cp
import { methodToCode } from "http-deceiver";
```

## Core Exported API

- `export class HeaderPair`
- `export class DeceiverOptions`
- `export class RequestInfo`
- `export class ResponseInfo`
- `export class HeadersCompleteEvent`
- `export class HttpEvent`
- `export class Deceiver`
- `export fn methodToCode(method: &[]u8): u8?;`
- `export fn codeToMethod(code: u8): (&[]u8)?;`
- `export fn isWordChar(c: u8): bool;`
- `export fn containsUpgradeToken(val: &[]u8): bool;`
- `export fn isUpgradeRequest(method: &[]u8, headers: &[]HeaderPair): bool;`
- `export fn toHeaderList(allocator: std.mem.Allocator, headers: &[]HeaderPair): !&[]&[]u8;`
