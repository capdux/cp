[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# is-absolute

> Version: `1.0.0` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

POSIX and Windows absolute, relative, and UNC path checker in pure CP (port of jonschlinkert/is-absolute)

## Install & Import

```bash
cap add is-absolute
```

```cp
import { posix } from "is-absolute";
```

## Core Exported API

- `export fn posix(fp: &[]u8): bool;`
- `export fn isUnc(fp: &[]u8): bool;`
- `export fn isRelative(fp: &[]u8): bool;`
- `export fn isRelativePosix(fp: &[]u8): bool;`
- `export fn win32(fp: &[]u8): bool;`
- `export fn isAbsolute(fp: &[]u8): bool;`

<!-- cap-source-attribution -->
## Upstream Source & License

- **Upstream**: `npm` (`is-absolute@1.0.0`) (https://github.com/jonschlinkert/is-absolute), License: MIT
