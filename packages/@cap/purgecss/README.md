[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# @cap/purgecss

> Version: `1.0.0` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Fast pure-CP CSS tree-shaker (PurgeCSS replacement) & cap:task plugin for CP

## Install & Import

```bash
cap add @cap/purgecss
```

```cp
import { isIdentChar } from "@cap/purgecss";
```

## Core Exported API

- `export class PurgeOptions`
- `export fn isIdentChar(c: u8): bool;`
- `export fn isCssIdentChar(c: u8): bool;`
- `export fn collectContentTokens(alloc: std.mem.Allocator, contents: &[]&[]u8, safelist: &[]&[]u8): !std.StringHashMap(void);`
- `export fn isSingleSelectorUsed(sel: &[]u8, tokens: &std.StringHashMap(void)): bool;`
- `export fn filterSelectorList(alloc: std.mem.Allocator, selector_list: &[]u8, tokens: &std.StringHashMap(void)): ![]u8;`
- `export fn findMatchingBrace(css: &[]u8, open_idx: usize): usize?;`
- `export fn purgeBlock(alloc: std.mem.Allocator, css: &[]u8, tokens: &std.StringHashMap(void), opts: PurgeOptions, out: &mut std.ArrayList(u8)): !void;`
- `export fn purge(alloc: std.mem.Allocator, css: &[]u8, contents: &[]&[]u8, opts: PurgeOptions): ![]u8;`
- `export fn purgeBundleHook(alloc: std.mem.Allocator, files: &mut std.ArrayList(VinylFile)): void ! AnyErr;`
- `export fn purgeCssPlugin(): TaskPlugin;`

<!-- cap-source-attribution -->
## Upstream Source & License

- **Upstream**: `npm` (`purgecss@1.0.0`) (https://github.com/FullHuman/purgecss), License: MIT
