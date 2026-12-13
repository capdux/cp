[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# w3c-keyname

> Version: `2.2.8` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Get a KeyboardEvent.key-style string from a key event (npm w3c-keyname 1:1 port in pure CP)

## Install & Import

```bash
cap add w3c-keyname
```

```cp
import { buildBaseTable } from "w3c-keyname";
```

## Core Exported API

- `export class KeyEvent`
- `export class PlatformFlags`
- `export fn buildBaseTable(): [256](&[]u8)?;`
- `export fn buildShiftTable(): [256](&[]u8)?;`
- `export fn strEq(a: &[]u8, b: &[]u8): bool;`
- `export fn baseKeyName(code: u16): (&[]u8)?;`
- `export fn shiftKeyName(code: u16): (&[]u8)?;`
- `export fn keyNameWithPlatform(event: KeyEvent, platform: PlatformFlags): &[]u8;`
- `export fn keyName(event: KeyEvent): &[]u8;`

<!-- cap-source-attribution -->
## Upstream Source & License

- **Upstream**: `npm` (`w3c-keyname@2.2.8`) (https://github.com/marijnh/w3c-keyname), License: MIT
