[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# path-root-regex

> Version: `0.1.2` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Regular expression for getting the root of a posix or windows filepath.

## Install & Import

```bash
cap add path-root-regex
```

```cp
import { isSlash } from "path-root-regex";
```

## Core Exported API

- `export class PathRootMatch`
- `export fn isSlash(c: u8): bool;`
- `export fn pathRootRegex(): &[]u8;`
- `export fn matchPathRoot(filepath: &[]u8): PathRootMatch;`
- `export fn execPathRoot(filepath: &[]u8): &[]u8;`

<!-- cap-source-attribution -->
## Upstream Source & License

- **Upstream**: `npm` (`path-root-regex@0.1.2`) (https://github.com/regexhq/path-root-regex), License: MIT
