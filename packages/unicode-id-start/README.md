[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# unicode-id-start

> Version: `1.5.0` | License: `(MIT OR Apache-2.0) AND Unicode-3.0` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Determine whether characters have the ID_Start or ID_Continue properties according to Unicode Standard Annex #31.

## Install & Import

```bash
cap add unicode-id-start
```

```cp
import { isIdStartAscii } from "unicode-id-start";
```

## Core Exported API

- `export fn isIdStartAscii(b: u8): bool;`
- `export fn isIdContinueAscii(b: u8): bool;`
- `export fn isIdStartUnicode(ch: u21): bool;`
- `export fn isIdStart(ch: u21): bool;`
- `export fn isIdContinueUnicode(ch: u21): bool;`
- `export fn isIdContinue(ch: u21): bool;`
- `export fn is_id_start(ch: u21): bool;`
- `export fn is_id_start_unicode(ch: u21): bool;`
- `export fn is_id_continue(ch: u21): bool;`
- `export fn is_id_continue_unicode(ch: u21): bool;`
- `export fn isValidIdent(s: &[]u8): bool;`
- `export fn scanIdentPrefix(s: &[]u8): usize;`
- `export fn isJsIdStart(ch: u21): bool;`
- `export fn isJsIdContinue(ch: u21): bool;`
- `export fn countIdStart(s: &[]u8): usize?;`
- `export fn countIdContinue(s: &[]u8): usize?;`
