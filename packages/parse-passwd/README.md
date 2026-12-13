[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# parse-passwd

> Version: `1.0.0` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Parse a passwd file into a list of user objects

## Install & Import

```bash
cap add parse-passwd
```

```cp
import { parseUserLine } from "parse-passwd";
```

## Core Exported API

- `export class PasswdEntry`
- `export fn parseUserLine(line: &[]u8): PasswdEntry?;`
- `export fn parsePasswd(alloc: std.mem.Allocator, content: &[]u8): ![]PasswdEntry;`

<!-- cap-source-attribution -->
## Upstream Source & License

- **Upstream**: `npm` (`parse-passwd@1.0.0`) (https://github.com/doowb/parse-passwd), License: MIT
