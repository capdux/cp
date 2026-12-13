[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# uname

> Version: `0.1.1` | License: `MIT/Apache-2.0` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

POSIX uname(2) system information wrapper (sysname, nodename, release, version, machine) — 1:1 port of crates.io/uname reusing cap:sys

## Install & Import

```bash
cap add uname
```

```cp
import { uname } from "uname";
```

## Core Exported API

- `export class Info`
- `export fn uname(allocator: std.mem.Allocator): !Info;`

<!-- cap-source-attribution -->
## Upstream Source & License

- **Upstream**: `crates.io` (`uname@0.1.1`) (https://github.com/icorderi/rust-uname), License: MIT/Apache-2.0
