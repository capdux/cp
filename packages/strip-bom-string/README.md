[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# strip-bom-string

> Version: `1.0.0` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Strip a UTF-8 byte order mark (BOM) from a string.

## Install & Import

```bash
cap add strip-bom-string
```

```cp
import { stripBomString } from "strip-bom-string";
```

## Core Exported API

- `export fn stripBomString(str: string): string;`
- `export fn stripBomOptional(str: string?): string?;`
- `export fn hasBomString(str: string): bool;`

<!-- cap-source-attribution -->
## Upstream Source & License

- **Upstream**: `npm` (`strip-bom-string@1.0.0`) (https://github.com/jonschlinkert/strip-bom-string), License: MIT
