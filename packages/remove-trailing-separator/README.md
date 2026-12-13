[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# remove-trailing-separator

> Version: `1.1.0` | License: `ISC` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Removes separators from the end of the string

## Install & Import

```bash
cap add remove-trailing-separator
```

```cp
import { isSeparator } from "remove-trailing-separator";
```

## Core Exported API

- `export fn isSeparator(str: &[]u8, i: usize, is_win: bool): bool;`
- `export fn removeTrailingSeparatorWith(str: &[]u8, is_win: bool): &[]u8;`
- `export fn removeTrailingSeparator(str: &[]u8): &[]u8;`

<!-- cap-source-attribution -->
## Upstream Source & License

- **Upstream**: `npm` (`remove-trailing-separator@1.1.0`) (https://github.com/darsain/remove-trailing-separator), License: ISC
