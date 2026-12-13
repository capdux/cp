[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# merlin

> Version: `3.0.0` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Composable proof transcripts for public-coin arguments of knowledge

## Install & Import

```bash
cap add merlin
```

```cp
import { encodeU64 } from "merlin";
```

## Core Exported API

- `export class Transcript`
- `export class TranscriptRngBuilder`
- `export class TranscriptRng`
- `export fn encodeU64(x: u64): [8]u8;`
- `export fn encodeUsizeAsU32(x: usize): [4]u8;`
