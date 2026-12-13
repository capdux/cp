[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# assert-plus

> Version: `1.0.0` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Extra assertions on top of node's assert module

## Install & Import

```bash
cap add assert-plus
```

```cp
import { isHexDigit } from "assert-plus";
```

## Core Exported API

- `export class AssertionFailure`
- `export enum TypeKind`
- `export class AssertPlus`
- `export fn isHexDigit(c: u8): bool;`
- `export fn isUuid(s: &[]u8): bool;`
- `export fn capitalize(allocator: std.mem.Allocator, str: &[]u8): ![]u8;`
- `export fn formatAssertionMessage(allocator: std.mem.Allocator, name: &[]u8, expected: &[]u8): ![]u8;`
- `export fn setExports(ndebug: bool): AssertPlus;`
- `export fn ok(arg: bool, msg: &[]u8): bool ! AssertError;`
- `export fn equal(a: Value, b: Value, msg: &[]u8): bool ! AssertError;`
- `export fn notEqual(a: Value, b: Value, msg: &[]u8): bool ! AssertError;`
- `export fn strictEqual(a: Value, b: Value, msg: &[]u8): bool ! AssertError;`
- `export fn notStrictEqual(a: Value, b: Value, msg: &[]u8): bool ! AssertError;`
- `export fn fail(msg: &[]u8): bool ! AssertError;`
- `export fn assertBool(arg: Value, msg: &[]u8): bool ! AssertError;`
- `export fn func(arg: Value, msg: &[]u8): bool ! AssertError;`
- `export fn assertString(arg: Value, msg: &[]u8): bool ! AssertError;`
- `export fn object(arg: Value, msg: &[]u8): bool ! AssertError;`
- `export fn number(arg: Value, msg: &[]u8): bool ! AssertError;`
- `export fn finite(arg: Value, msg: &[]u8): bool ! AssertError;`
- `export fn buffer(arg: Value, msg: &[]u8): bool ! AssertError;`
- `export fn array(arg: Value, msg: &[]u8): bool ! AssertError;`
- `export fn stream(arg: Value, msg: &[]u8): bool ! AssertError;`
- `export fn date(arg: Value, msg: &[]u8): bool ! AssertError;`
- `export fn regexp(arg: Value, msg: &[]u8): bool ! AssertError;`
- `export fn uuid(arg: Value, msg: &[]u8): bool ! AssertError;`
- `export fn optionalBool(arg: Value, msg: &[]u8): bool ! AssertError;`
- `export fn optionalFunc(arg: Value, msg: &[]u8): bool ! AssertError;`
- `export fn optionalString(arg: Value, msg: &[]u8): bool ! AssertError;`
- `export fn optionalObject(arg: Value, msg: &[]u8): bool ! AssertError;`
- `export fn optionalNumber(arg: Value, msg: &[]u8): bool ! AssertError;`
- `export fn optionalFinite(arg: Value, msg: &[]u8): bool ! AssertError;`
- `export fn optionalBuffer(arg: Value, msg: &[]u8): bool ! AssertError;`
- `export fn optionalArray(arg: Value, msg: &[]u8): bool ! AssertError;`
- `export fn optionalStream(arg: Value, msg: &[]u8): bool ! AssertError;`
- `export fn optionalDate(arg: Value, msg: &[]u8): bool ! AssertError;`
- `export fn optionalRegexp(arg: Value, msg: &[]u8): bool ! AssertError;`
- `export fn optionalUuid(arg: Value, msg: &[]u8): bool ! AssertError;`
- `export fn arrayOfBool(arg: Value, msg: &[]u8): bool ! AssertError;`
- `export fn arrayOfFunc(arg: Value, msg: &[]u8): bool ! AssertError;`
- `export fn arrayOfString(arg: Value, msg: &[]u8): bool ! AssertError;`
- `export fn arrayOfObject(arg: Value, msg: &[]u8): bool ! AssertError;`
- `export fn arrayOfNumber(arg: Value, msg: &[]u8): bool ! AssertError;`
- See [src/index.d.cp](./src/index.d.cp) for full signatures.
