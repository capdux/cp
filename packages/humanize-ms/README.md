[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# humanize-ms

> Version: `2.0.0` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Transform human-readable duration strings into milliseconds (npm humanize-ms 1:1 port in pure CP)

## Install & Import

```bash
cap add humanize-ms
```

```cp
import { ms } from "humanize-ms";
```

## Core Exported API

- `export fn ms(t: &[]u8): i64?;`
- `export fn humanizeMs(t: &[]u8): i64?;`
- `export fn msNumber(t: i64): i64;`
- `export fn msValue(t: HumanizeInput): i64?;`

<!-- cap-source-attribution -->
## Upstream Source & License

- **Upstream**: `npm` (`humanize-ms@2.0.0`) (https://github.com/node-modules/humanize-ms), License: MIT
