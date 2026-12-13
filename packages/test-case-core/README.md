[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# test-case-core

> Version: `3.4.1` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Core parser, complex expectation DSL, test-matrix Cartesian product, and Rust test renderer for test-case (CP port of crates.io/test-case-core)

## Install & Import

```bash
cap add test-case-core
```

```cp
import { renderSingleTestCase } from "test-case-core";
```

## Core Exported API

- `export fn renderSingleTestCase(allocator: std.mem.Allocator, raw_attr_args: &[]u8, fn_info: TestFnInfo, test_number: usize): ![]u8;`
- `export fn renderTestMatrix(allocator: std.mem.Allocator, raw_matrix_args: &[]u8, fn_info: TestFnInfo): ![]u8;`
