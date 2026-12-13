[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# test-case

> Version: `3.4.1` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Parametrized test case and Cartesian test matrix runner & generator (migrated from crates.io/test-case)

## Install & Import

```bash
cap add test-case
```

```cp
import { TestCase } from "test-case";
```

## Core Exported API

- `export class CaseRunReport`
- `export fn TestCase(comptime Input: type, comptime Expected: type): type;`
- `export fn runCases(comptime Input: type, comptime Expected: type, cases: &[]TestCase(Input, Expected), func: &(Input) => Expected, eq: &(Expected, Expected) => bool): CaseRunReport;`
- `export fn runMatrix2(comptime A: type, comptime B: type, xs: &[]A, ys: &[]B, check: &(A, B) => bool): CaseRunReport;`
- `export fn formatCaseIdentifier(allocator: std.mem.Allocator, index: usize, desc: &[]u8): ![]u8;`
