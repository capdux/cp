[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# is-url

> Version: `1.2.4` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Check whether a string is a URL.

## Install & Import

```bash
cap add is-url
```

```cp
import { isWordByte } from "is-url";
```

## Core Exported API

- `export fn isWordByte(c: u8): bool;`
- `export fn isAsciiWhitespace(c: u8): bool;`
- `export fn isLocalhostPortOrQueryChar(c: u8): bool;`
- `export fn extractAfterProtocol(input: &[]u8): (&[]u8)?;`
- `export fn isLocalhostDomain(s: &[]u8): bool;`
- `export fn isNonLocalhostDomain(s: &[]u8): bool;`
- `export fn isUrl(input: &[]u8): bool;`
- `export fn isUrlOpt(input: (&[]u8)?): bool;`
