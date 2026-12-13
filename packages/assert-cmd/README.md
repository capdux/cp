[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# assert-cmd

> Version: `2.2.2` | License: `MIT OR Apache-2.0` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Test CLI Applications — pure CP port of crates.io/assert_cmd

## Install & Import

```bash
cap add assert-cmd
```

```cp
import { commandWithArgs } from "assert-cmd";
```

## Core Exported API

- `export class BinFixtureConfig`
- `export fn commandWithArgs(alloc: std.mem.Allocator, program: &[]u8, arg_list: &[]&[]u8): !Command;`
- `export fn runAndAssert(alloc: std.mem.Allocator, program: &[]u8, arg_list: &[]&[]u8): !Assert;`
