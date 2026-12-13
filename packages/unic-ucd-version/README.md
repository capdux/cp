[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# unic-ucd-version

> Version: `0.9.0` | License: `MIT/Apache-2.0` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

UNIC — UCD — Version (Unicode Character Database version constant) — 1:1 port of crates.io/unic-ucd-version

## Install & Import

```bash
cap add unic-ucd-version
```

```cp
import { unicodeVersion } from "unic-ucd-version";
```

## Core Exported API

- `export fn unicodeVersion(): UnicodeVersion;`
- `export fn isAtLeast(major: u16, minor: u16, micro: u16): bool;`
- `export fn compareVersion(other: UnicodeVersion): Ordering;`
- `export fn isValidUnicodeVersion(ver: UnicodeVersion): bool;`
- `export fn matchesTuple(major: u16, minor: u16, micro: u16): bool;`

<!-- cap-source-attribution -->
## Upstream Source & License

- **Upstream**: `crates.io` (`unic-ucd-version@0.9.0`) (https://github.com/open-i18n/rust-unic/), License: MIT/Apache-2.0
