[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# error-code

> Version: `3.4.0` | License: `BSL-1.0` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Generic errno/winapi error wrapper with extensible error categories in pure CP (ported 1:1 from Rust error-code 3.4.0)

## Install & Import

```bash
cap add error-code
```

```cp
import { genericMapErrorCode } from "error-code";
```

## Core Exported API

- `export class FmtCursor`
- `export class Category`
- `export class ErrorCode`
- `export class CategoryVariant`
- `export class CustomCategoryDef`
- `export class CustomErrorCode`
- `export class ErrorResult`
- `export fn genericMapErrorCode(code: CInt): &[]u8;`
- `export fn writeMessageBuf(out: &mut MessageBuf, text: &[]u8): &[]u8;`
- `export fn writeFallbackCode(out: &mut MessageBuf, code: CInt): &[]u8;`
- `export fn newMessageBuf(): MessageBuf;`
- `export fn sliceEq(a: &[]u8, b: &[]u8): bool;`
- `export fn mapPosixCode(code: CInt): (&[]u8)?;`
- `export fn setLastPosixError(code: CInt);`
- `export fn getLastPosixError(): CInt;`
- `export fn setLastSystemError(code: CInt);`
- `export fn getLastSystemError(): CInt;`
- `export fn posixMessage(code: CInt, out: &mut MessageBuf): &[]u8;`
- `export fn posixIsWouldBlock(code: CInt): bool;`
- `export fn windowsIsWouldBlock(code: CInt): bool;`
- `export fn posixEquivalent(code: CInt, other: ErrorCode): bool;`
- `export fn systemEquivalent(code: CInt, other: ErrorCode): bool;`
- `export fn nextCategoryId(): u64;`
- `export fn posixError(code: CInt): ErrorCode;`
- `export fn systemError(code: CInt): ErrorCode;`
- `export fn isWouldBlockForPlatform(code: CInt, is_windows: bool, is_darwin: bool): bool;`
