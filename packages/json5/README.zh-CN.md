[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# json5

> 版本：`1.3.8` | 许可证：`MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

JSON5 parser, DOM, and serializer (comments, trailing commas, unquoted keys, single-quoted strings, hex numbers, Infinity/NaN, +/- signs) — 1:1 port of crates.io/json5

## 安装与导入

```bash
cap add json5
```

```cp
import { errorCodeMessage } from "json5";
```

## 核心导出 API

- `export enum ErrorCode`
- `export enum Json5Kind`
- `export fn errorCodeMessage(code: ErrorCode): string;`
- `export fn decodeUtf8Char(input: &[]u8, pos: usize): DecodedChar;`
- `export fn encodeUtf8Char(cp: u32, out: []u8): usize;`
- `export fn rangeTableContains(table: &[][2]u32, cp: u32): bool;`
- `export fn isJson5Whitespace(c: u32): bool;`
- `export fn isJson5LineTerminator(c: u32): bool;`
- `export fn isJson5IdentifierStart(c: u32): bool;`
- `export fn isJson5Identifier(c: u32): bool;`
- `export fn isValidUnquotedKey(s: &[]u8): bool;`
- `export fn escapeChar(delimiter: u8, c: u32): string?;`
- `export fn hexDigitValue(c: u32): u32?;`
- `export fn isAsciiDigit(c: u32): bool;`
- `export fn isF64Nan(v: f64): bool;`
- `export fn isF64Inf(v: f64): bool;`
- `export fn isF64Negative(v: f64): bool;`
- `export fn f64PosInf(): f64;`
- `export fn f64NegInf(): f64;`
- `export fn f64PosNan(): f64;`
- `export fn f64NegNan(): f64;`
- `export fn f64NegZero(): f64;`
- `export fn fromStr(input: string): ParseResult;`
- `export fn decodeHexBytes(s: &[]u8, out: []u8): usize?;`
- `export fn toString(doc: Json5Document, out: []u8): SerializeResult;`
- `export fn toJsonString(doc: Json5Document, out: []u8, pretty: bool): SerializeResult;`

<!-- cap-source-attribution -->
## 上游来源与许可证说明

- **上游生态**：`crates.io` (`json5@1.3.8`)，许可证：MIT
