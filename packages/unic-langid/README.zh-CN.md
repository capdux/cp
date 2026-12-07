[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# unic-langid

> 版本：`0.9.6` | 许可证：`MIT OR Apache-2.0` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Unicode Language Identifier (BCP 47 / UTS #35) parser, canonicalizer, matcher, and character direction detector (LanguageIdentifier, Language, Script, Region, Variant) — 1:1 port of crates.io/unic-langid

## 安装与导入

```bash
cap add unic-langid
```

```cp
import { sortAndDedupVariants } from "unic-langid";
```

## 核心导出 API

- `export fn sortAndDedupVariants(items: []Variant): usize;`
- `export fn optScriptEql(a: Script?, b: Script?): bool;`
- `export fn optRegionEql(a: Region?, b: Region?): bool;`
- `export fn variantSlicesEql(a: &[]Variant, b: &[]Variant): bool;`
- `export fn optScriptMatches(a: Script?, b: Script?, as_range1: bool, as_range2: bool): bool;`
- `export fn optRegionMatches(a: Region?, b: Region?, as_range1: bool, as_range2: bool): bool;`
- `export fn variantSlicesMatch(a: &[]Variant, b: &[]Variant, as_range1: bool, as_range2: bool): bool;`
- `export fn parseLanguageIdentifierFromIter(alloc: std.mem.Allocator, iter: &mut SubtagIter, allow_extension: bool): LanguageIdentifier ! LanguageIdentifierError;`
- `export fn parseLanguageIdentifier(alloc: std.mem.Allocator, input: &[]u8): LanguageIdentifier ! LanguageIdentifierError;`
- `export fn canonicalize(alloc: std.mem.Allocator, input: &[]u8): []u8 ! LanguageIdentifierError;`
- `export fn langid(alloc: std.mem.Allocator, s: &[]u8): LanguageIdentifier ! LanguageIdentifierError;`
- `export fn lang(s: &[]u8): Language ! ParserError;`
- `export fn script(s: &[]u8): Script ! ParserError;`
- `export fn region(s: &[]u8): Region ! ParserError;`
- `export fn variant(s: &[]u8): Variant ! ParserError;`

<!-- cap-source-attribution -->
## 上游来源与许可证说明

- **上游生态**：`crates.io` (`unic-langid@0.9.6`)，许可证：MIT OR Apache-2.0
