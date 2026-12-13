[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# peg-runtime

> Version: `0.8.6` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Support types for rust-peg parsers

## Install & Import

```bash
cap add peg-runtime
```

```cp
import { Matched } from "peg-runtime";
```

## Core Exported API

- `export class LineCol`
- `export class ExpectedSet`
- `export class ErrorState`
- `export class StrInput`
- `export class ByteSliceInput`
- `export fn Matched(comptime T: type): type;`
- `export fn RuleResult(comptime T: type): type;`
- `export fn ParseError(comptime L: type): type;`
- `export fn SliceInput(comptime T: type): type;`
- `export fn callCustomClosure(comptime I: type, comptime T: type, f: (I, usize) => RuleResult(T), input: I, pos: usize): RuleResult(T);`
