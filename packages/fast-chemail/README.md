[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# fast-chemail

> Version: `0.9.6` | License: `MPL-2.0` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Fast RFC 5321/5322/3696/1034 email address validator (isValidEmail, parseEmail, ParseError) — 1:1 port of crates.io/fast_chemail

## Install & Import

```bash
cap add fast-chemail
```

```cp
import { isLocalAtomSpecial } from "fast-chemail";
```

## Core Exported API

- `export fn isLocalAtomSpecial(b: u8): bool;`
- `export fn isLetDig(b: u8): bool;`
- `export fn isValidEmail(address: &[]u8): bool;`
- `export fn is_valid_email(address: &[]u8): bool;`
- `export fn parseEmail(address: &[]u8): ParseError?;`
- `export fn parse_email(address: &[]u8): ParseError?;`

<!-- cap-source-attribution -->
## Upstream Source & License

- **Upstream**: `crates.io` (`fast_chemail@0.9.6`) (https://gitlab.com/fast_chemail/fast_chemail-rs), License: MPL-2.0
