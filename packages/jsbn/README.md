[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# jsbn

> Version: `1.1.0` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Arbitrary-precision BigInteger arithmetic library (RSA, modular exponentiation, primality)

## Install & Import

```bash
cap add jsbn
```

```cp
import { nbi } from "jsbn";
```

## Core Exported API

- `export class DivRemResult`
- `export class BigInteger`
- `export fn nbi(allocator: std.mem.Allocator): !BigInteger;`
- `export fn nbv(allocator: std.mem.Allocator, v: i32): !BigInteger;`
