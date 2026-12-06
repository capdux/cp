# http-parser-js@0.5.10 (Agent Quickref)

> A pure JS HTTP parser for node (npm http-parser-js@0.5.10 1:1 port in pure CP) | License: MIT
> Import: `import { ... } from "http-parser-js";` | Full types: `src/index.d.cp`

## Types & Constants
- `export enum ParserType`
- `export enum ParserState`

## Functions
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
