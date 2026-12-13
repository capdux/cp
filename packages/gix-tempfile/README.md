[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# gix-tempfile

> Version: `27.0.0` | License: `MIT OR Apache-2.0` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Git-style registered temporary files removed on drop or termination signals — pure CP port of crates.io/gix-tempfile

## Install & Import

```bash
cap add gix-tempfile
```

```cp
import { new } from "gix-tempfile";
```

## Core Exported API

- `export fn new(alloc: std.mem.Allocator, containing_directory: &[]u8, directory: ContainingDirectory, cleanup: AutoRemove): !WritableHandle;`
- `export fn newWithPermissions(alloc: std.mem.Allocator, containing_directory: &[]u8, directory: ContainingDirectory, cleanup: AutoRemove, perm_mode: u32): !WritableHandle;`
- `export fn writableAt(alloc: std.mem.Allocator, path: &[]u8, directory: ContainingDirectory, cleanup: AutoRemove): !WritableHandle;`
- `export fn writableAtWithPermissions(alloc: std.mem.Allocator, path: &[]u8, directory: ContainingDirectory, cleanup: AutoRemove, perm_mode: u32): !WritableHandle;`
- `export fn markAt(alloc: std.mem.Allocator, path: &[]u8, directory: ContainingDirectory, cleanup: AutoRemove): !ClosedHandle;`
- `export fn markAtWithPermissions(alloc: std.mem.Allocator, path: &[]u8, directory: ContainingDirectory, cleanup: AutoRemove, perm_mode: u32): !ClosedHandle;`

<!-- cap-source-attribution -->
## Upstream Source & License

- **Upstream**: `crates.io` (`gix-tempfile@27.0.0`) (https://github.com/GitoxideLabs/gitoxide), License: MIT OR Apache-2.0
