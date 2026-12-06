[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# @cap/purgecss

> 版本：`1.0.0` | 许可证：`MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Fast pure-CP CSS tree-shaker (PurgeCSS replacement) & cap:task plugin for CP

## 安装与导入

```bash
cap add @cap/purgecss
```

```cp
import { isIdentChar } from "@cap/purgecss";
```

## 核心导出 API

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
## 上游来源与许可证说明

- **上游生态**：`npm` (`purgecss@1.0.0`)，许可证：MIT
