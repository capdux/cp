[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# sentence-case

> Version: `4.0.0` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Transform into a lower case with spaces between words, then capitalize the string

## Install & Import

```bash
cap add sentence-case
```

```cp
import { sentenceCase } from "sentence-case";
```

## Core Exported API

- `export fn sentenceCase(alloc: std.mem.Allocator, input: &[]u8, options: Options): ![]u8;`
