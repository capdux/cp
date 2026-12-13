[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# string-argv

> Version: `0.4.0` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Parses a string into an argument array to mimic process.argv (bash-compatible quoting)

## Install & Import

```bash
cap add string-argv
```

```cp
import { isWhitespaceByte } from "string-argv";
```

## Core Exported API

- `export class ArgvResult`
- `export fn isWhitespaceByte(ch: u8): bool;`
- `export fn parseArgsStringToArgv(alloc: std.mem.Allocator, value: &[]u8, env: (&[]u8)?, file: (&[]u8)?): !ArgvResult;`
- `export fn stringArgv(alloc: std.mem.Allocator, value: &[]u8): !ArgvResult;`

<!-- cap-source-attribution -->
## Upstream Source & License

- **Upstream**: `npm` (`string-argv@0.4.0`) (https://github.com/mccormicka/string-argv), License: MIT
