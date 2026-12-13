[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# unicode-ccc

> Version: `0.4.0` | License: `MIT/Apache-2.0` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Unicode Canonical Combining Class detection (Unicode 16.0.0) — 1:1 port of crates.io/unicode-ccc

## Install & Import

```bash
cap add unicode-ccc
```

```cp
import { to_u8 } from "unicode-ccc";
```

## Core Exported API

- `export class UnicodeVersion`
- `export enum CanonicalCombiningClass`
- `export fn to_u8(ccc: CanonicalCombiningClass): u8;`
- `export fn get_canonical_combining_class(c: u32): CanonicalCombiningClass;`
- `export fn getCanonicalCombiningClass(c: u32): CanonicalCombiningClass;`
