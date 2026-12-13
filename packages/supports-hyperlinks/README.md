[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# supports-hyperlinks

> Version: `3.2.0` | License: `Apache-2.0` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Detects whether a terminal supports rendering hyperlinks — 1:1 port of crates.io/supports-hyperlinks

## Install & Import

```bash
cap add supports-hyperlinks
```

```cp
import { getEnv } from "supports-hyperlinks";
```

## Core Exported API

- `export enum Stream`
- `export class HyperlinkEnv`
- `export fn getEnv(name: [*:0]&u8!): (&[]u8)?;`
- `export fn supportsHyperlinksWithEnv(env: HyperlinkEnv): bool;`
- `export fn supports_hyperlinks(): bool;`
- `export fn supportsHyperlinks(): bool;`
- `export fn isATty(stream: Stream): bool;`
- `export fn onWithEnv(env: HyperlinkEnv, is_tty: bool): bool;`
- `export fn on(stream: Stream): bool;`
