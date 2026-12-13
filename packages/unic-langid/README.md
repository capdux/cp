[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# unic-langid

> Version: `0.9.6` | License: `MIT OR Apache-2.0` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Unicode Language Identifier (BCP 47 / UTS #35) parser, canonicalizer, matcher, and character direction detector (LanguageIdentifier, Language, Script, Region, Variant) — 1:1 port of crates.io/unic-langid

## Install & Import

```bash
cap add unic-langid
```

```cp
import { sortAndDedupVariants } from "unic-langid";
```

## Core Exported API

- `export class SubtagIter`
- `export class Parts`
- `export class LanguageIdentifier`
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
## Upstream Source & License

- **Upstream**: `crates.io` (`unic-langid@0.9.6`) (https://github.com/zbraniecki/unic-locale), License: MIT OR Apache-2.0
