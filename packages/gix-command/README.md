[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# gix-command

> Version: `0.12.2` | License: `MIT OR Apache-2.0` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

A crate of the gitoxide project dealing with launching commands with git-specific capabilities (1:1 port of crates.io/gix-command)

## Install & Import

```bash
cap add gix-command
```

```cp
import { prepare } from "gix-command";
```

## Core Exported API

- `export fn prepare(cmd: &[]u8): Prepare;`

<!-- cap-source-attribution -->
## Upstream Source & License

- **Upstream**: `crates.io` (`gix-command@0.12.2`) (https://github.com/GitoxideLabs/gitoxide), License: MIT OR Apache-2.0
