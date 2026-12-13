[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# path-root

> Version: `0.1.1` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Get the root of a posix or windows filepath.

## Install & Import

```bash
cap add path-root
```

```cp
import { pathRoot } from "path-root";
```

## Core Exported API

- `export error PathRootError { ExpectedString }`
- `export fn pathRoot(filepath: &[]u8): &[]u8;`
- `export fn pathRootOpt(filepath: (&[]u8)?): !&[]u8;`
- `export fn pathRootParts(filepath: &[]u8): PathRootMatch;`
- `export fn hasPathRoot(filepath: &[]u8): bool;`

<!-- cap-source-attribution -->
## Upstream Source & License

- **Upstream**: `npm` (`path-root@0.1.1`) (https://github.com/jonschlinkert/path-root), License: MIT
