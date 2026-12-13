[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# spdx-correct

> Version: `4.0.0` | License: `Apache-2.0` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Correct invalid SPDX license expressions (spdx-correct 1:1 port in pure CP)

## Install & Import

```bash
cap add spdx-correct
```

```cp
import { valid } from "spdx-correct";
```

## Core Exported API

- `export class CorrectOptions`
- `export class ReplacementPair`
- `export fn valid(s: &[]u8): bool;`
- `export fn trimSlice(s: &[]u8): &[]u8;`
- `export fn eqlIgnoreCase(a: &[]u8, b: &[]u8): bool;`
- `export fn replaceFirst(alloc: std.mem.Allocator, s: &[]u8, needle: &[]u8, repl: &[]u8): ![]u8;`
- `export fn replaceWhitespaceRuns(alloc: std.mem.Allocator, s: &[]u8, repl: &[]u8): ![]u8;`
- `export fn replaceVersionPrefix(alloc: std.mem.Allocator, s: &[]u8, append_dot0: bool): ![]u8;`
- `export fn replaceCommaSpaceDigit(alloc: std.mem.Allocator, s: &[]u8, append_dot0: bool): ![]u8;`
- `export fn replaceBsdVariant(alloc: std.mem.Allocator, s: &[]u8, keywords: &[]&[]u8, repl: &[]u8, include_kw: bool): ![]u8;`
- `export fn transformAttribution(alloc: std.mem.Allocator, s: &[]u8, wrap_cc: bool): ![]u8;`
- `export fn applyTransform(alloc: std.mem.Allocator, idx: usize, arg: &[]u8): ![]u8;`
- `export fn validTransformation(alloc: std.mem.Allocator, identifier: &[]u8): !([]u8)?;`
- `export fn validLastResort(alloc: std.mem.Allocator, identifier: &[]u8): !([]u8)?;`
- `export fn anyCorrectionTransform(alloc: std.mem.Allocator, identifier: &[]u8): !([]u8)?;`
- `export fn anyCorrectionLastResort(alloc: std.mem.Allocator, identifier: &[]u8): !([]u8)?;`
- `export fn upgradeGPLs(alloc: std.mem.Allocator, value: &[]u8): ![]u8;`
- `export fn postprocess(alloc: std.mem.Allocator, owned_val: []u8, upgrade: bool): ![]u8;`
- `export fn spdxCorrect(alloc: std.mem.Allocator, identifier_in: &[]u8, options: CorrectOptions): !([]u8)?;`
- `export fn correct(alloc: std.mem.Allocator, identifier_in: &[]u8): !([]u8)?;`

<!-- cap-source-attribution -->
## Upstream Source & License

- **Upstream**: `npm` (`spdx-correct@4.0.0`) (https://github.com/jslicense/spdx-correct.js), License: Apache-2.0
