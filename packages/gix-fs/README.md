[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# gix-fs

> Version: `1.0.0` | License: `MIT OR Apache-2.0` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Gitoxide filesystem utilities: capabilities, dir create/remove, read_dir, walkdir, snapshot, stack, symlink, permissions — 1:1 port of crates.io/gix-fs

## Install & Import

```bash
cap add gix-fs
```

```cp
import { currentDir } from "gix-fs";
```

## Core Exported API

- `export fn currentDir(alloc: std.mem.Allocator, precompose_unicode: bool): (&[]u8)?;`

<!-- cap-source-attribution -->
## Upstream Source & License

- **Upstream**: `crates.io` (`gix-fs@1.0.0`) (https://github.com/GitoxideLabs/gitoxide), License: MIT OR Apache-2.0
