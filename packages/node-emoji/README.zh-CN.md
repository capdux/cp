[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# node-emoji

> 版本：`2.2.0` | 许可证：`MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Friendly emoji lookups and parsing utilities (:shortcode: <-> Unicode emoji: get, which, has, find, emojify, unemojify, strip, replace, search, random)

## 安装与导入

```bash
cap add node-emoji
```

```cp
import { normalizeName } from "node-emoji";
```

## 核心导出 API

- `export fn normalizeName(name: &[]u8): &[]u8;`
- `export fn stripModifiersBuf(code: &[]u8, buf: []u8): &[]u8;`
- `export fn findByName(name: &[]u8): EmojiMatch?;`
- `export fn findByCode(code: &[]u8): EmojiMatch?;`
- `export fn find(code_or_name: &[]u8): EmojiMatch?;`
- `export fn get(code_or_name: &[]u8): (&[]u8)?;`
- `export fn has(code_or_name: &[]u8): bool;`
- `export fn which(alloc: std.mem.Allocator, emoji: &[]u8, markdown: bool): !([]u8)?;`
- `export fn random(seed: u64): EmojiMatch;`
- `export fn isShortcodeChar(c: u8): bool;`
- `export fn emojify(alloc: std.mem.Allocator, input: &[]u8, fallback: (&[]u8)?): ![]u8;`
- `export fn nextEmojiClusterLen(input: &[]u8, start: usize): usize;`
- `export fn replace(alloc: std.mem.Allocator, input: &[]u8, replacement: &[]u8, preserve_spaces: bool): ![]u8;`
- `export fn strip(alloc: std.mem.Allocator, input: &[]u8, preserve_spaces: bool): ![]u8;`
- `export fn unemojify(alloc: std.mem.Allocator, input: &[]u8): ![]u8;`
- `export fn search(alloc: std.mem.Allocator, keyword: &[]u8): ![]EmojiMatch;`

<!-- cap-source-attribution -->
## 上游来源与许可证说明

- **上游生态**：`npm` (`node-emoji@2.2.0`)，许可证：MIT
