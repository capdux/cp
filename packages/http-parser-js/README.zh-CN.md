[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# http-parser-js

> 版本：`0.5.10` | 许可证：`MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

A pure JS HTTP parser for node (npm http-parser-js@0.5.10 1:1 port in pure CP)

## 安装与导入

```bash
cap add http-parser-js
```

```cp
import { methodIndex } from "http-parser-js";
```

## 核心导出 API

- `export enum ParserType`
- `export enum ParserState`
- `export fn methodIndex(name: &[]u8): i32;`
- `export fn methodName(idx: usize): (&[]u8)?;`
- `export fn parseErrorCode(code: &[]u8): ParseError;`
- `export fn isAsciiDigit(ch: u8): bool;`
- `export fn isMethodChar(ch: u8): bool;`
- `export fn matchRequestLine(line: &[]u8): RequestLineMatch?;`
- `export fn matchResponseLine(line: &[]u8): ResponseLineMatch?;`
- `export fn matchHeaderLine(line: &[]u8): HeaderLineMatch?;`
- `export fn matchHeaderContinue(line: &[]u8): (&[]u8)?;`
- `export fn asciiEqlLower(a: &[]u8, lower_b: &[]u8): bool;`
- `export fn parseJsHexInt(s: &[]u8): i64;`
- `export fn parseJsDecimalInt(s: &[]u8): i64?;`
