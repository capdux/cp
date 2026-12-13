[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# @cap/icu-locale

> Version: `2.4.0` | License: `Unicode-3.0` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

ICU4X icu_locale native Rust C-ABI bindings (BCP-47 canonicalization, maximize/minimize likely subtags) for CP

## Install & Import

```bash
cap add @cap/icu-locale
```

```cp
import { version } from "@cap/icu-locale";
```

## Core Exported API

- `export error IcuLocaleError { InvalidLocale, OutOfMemory }`
- `export fn version(): &[]u8;`
- `export fn canonicalize(alloc: std.mem.Allocator, tag: &[]u8): ![]u8;`
- `export fn maximize(alloc: std.mem.Allocator, tag: &[]u8): ![]u8;`
- `export fn minimize(alloc: std.mem.Allocator, tag: &[]u8): ![]u8;`

<!-- cap-source-attribution -->
## Upstream Source & License

- **Upstream**: `crates.io` (`icu_locale@2.4.0`) (https://github.com/unicode-org/icu4x), License: Unicode-3.0
