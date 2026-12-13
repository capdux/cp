[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# rpassword

> Version: `7.5.5` | License: `Apache-2.0` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Cross-platform console password reading with raw TTY echo suppression, masking feedback, and secure zeroing — pure CP port of crates.io/rpassword

## Install & Import

```bash
cap add rpassword
```

```cp
import { readPasswordLoop } from "rpassword";
```

## Core Exported API

- `export fn readPasswordLoop(alloc: std.mem.Allocator, raw: &mut RawModeInput, password_feedback: PasswordFeedback): ![]u8;`
- `export fn readPasswordWithConfig(alloc: std.mem.Allocator, config: Config): ![]u8;`
- `export fn readPassword(alloc: std.mem.Allocator): ![]u8;`
- `export fn promptPasswordWithConfig(alloc: std.mem.Allocator, prompt: &[]u8, config: Config): ![]u8;`
- `export fn promptPassword(alloc: std.mem.Allocator, prompt: &[]u8): ![]u8;`
- `export fn readPasswordFromBufRead(alloc: std.mem.Allocator, input: &[]u8, cursor: &mut usize): ![]u8;`
- `export fn promptPasswordFromBufRead(alloc: std.mem.Allocator, input: &[]u8, cursor: &mut usize, writer: &mut SafeBuffer, prompt: &[]u8): ![]u8;`

<!-- cap-source-attribution -->
## Upstream Source & License

- **Upstream**: `crates.io` (`rpassword@7.5.5`) (https://github.com/conradkleinespel/rpassword), License: Apache-2.0
