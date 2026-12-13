[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# lower-case

> Version: `3.0.0` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Transform into a lower cased string with Unicode SpecialCasing locale support (npm lower-case 1:1 port in pure CP)

## Install & Import

```bash
cap add lower-case
```

```cp
import { eqlIgnoreCaseAscii } from "lower-case";
```

## Core Exported API

- `export enum SupportedLocale`
- `export fn eqlIgnoreCaseAscii(a: &[]u8, b: &[]u8): bool;`
- `export fn resolveLocale(locale: &[]u8): SupportedLocale?;`
- `export fn isSupportedLocale(locale: &[]u8): bool;`
- `export fn toLowerCodepoint(cp: u21): u21;`
- `export fn appendCodepoint(allocator: std.mem.Allocator, out: &mut std.ArrayList(u8), cp: u21): !void;`
- `export fn lowerCase(allocator: std.mem.Allocator, str: &[]u8): ![]u8;`
- `export fn lowerCaseBuf(str: &[]u8, out: []u8): usize;`
- `export fn localeLowerCase(allocator: std.mem.Allocator, str: &[]u8, locale: &[]u8): ![]u8;`

<!-- cap-source-attribution -->
## Upstream Source & License

- **Upstream**: `npm` (`lower-case@3.0.0`) (https://github.com/blakeembrey/change-case), License: MIT
