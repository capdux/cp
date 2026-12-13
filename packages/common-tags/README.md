[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# common-tags

> Version: `1.8.2` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

A few common utility template tags for ES2015 — 1:1 port of npm/common-tags

## Install & Import

```bash
cap add common-tags
```

```cp
import { isWhitespace } from "common-tags";
```

## Core Exported API

- `export enum SubstitutionKind`
- `export class Substitution`
- `export class InlineArrayOptions`
- `export enum ResultPatternKind`
- `export enum TransformerKind`
- `export class Transformer`
- `export class TemplateTag`
- `export fn isWhitespace(ch: u8): bool;`
- `export fn isHorizontalWhitespace(ch: u8): bool;`
- `export fn eqlIgnoreCaseAscii(a: &[]u8, b: &[]u8): bool;`
- `export fn replaceAllLiteral(allocator: std.mem.Allocator, haystack: &[]u8, needle: &[]u8, replacement: &[]u8): ![]u8;`
- `export fn splitBySlice(allocator: std.mem.Allocator, input: &[]u8, delim: &[]u8): ![]&[]u8;`
- `export fn replaceNewlineWsCollapse(allocator: std.mem.Allocator, input: &[]u8, replacement: &[]u8): ![]u8;`
- `export fn replaceAllWsCollapse(allocator: std.mem.Allocator, input: &[]u8, replacement: &[]u8): ![]u8;`
- `export fn replaceNewlineLeadingWs(allocator: std.mem.Allocator, input: &[]u8, replacement: &[]u8): ![]u8;`
- `export fn applyTrimResult(allocator: std.mem.Allocator, end_result: &[]u8, side: &[]u8): ![]u8;`
- `export fn applyStripIndent(allocator: std.mem.Allocator, end_result: &[]u8, indent_type: &[]u8): ![]u8;`
- `export fn matchTrailingIndent(result_so_far: &[]u8): (&[]u8)?;`
- `export fn applyInlineArray(allocator: std.mem.Allocator, items: &[]&[]u8, result_so_far: &[]u8, opts: InlineArrayOptions): ![]u8;`
- `export fn trimResultTransformer(side: &[]u8): Transformer;`
- `export fn stripIndentTransformer(indent_type: &[]u8): Transformer;`
- `export fn replaceResultTransformer(replace_what: (&[]u8)?, replace_with: (&[]u8)?): Transformer;`
- `export fn replaceResultPatternTransformer(pattern_kind: ResultPatternKind, replace_with: &[]u8): Transformer;`
- `export fn replaceSubstitutionTransformer(replace_what: (&[]u8)?, replace_with: (&[]u8)?): Transformer;`
- `export fn replaceStringTransformer(replace_what: (&[]u8)?, replace_with: (&[]u8)?): Transformer;`
- `export fn inlineArrayTransformer(opts: InlineArrayOptions): Transformer;`
- `export fn splitStringTransformer(split_by: (&[]u8)?): Transformer;`
- `export fn removeNonPrintingValuesTransformer(): Transformer;`
- `export fn commaListsTag(): TemplateTag;`
- `export fn commaLists(allocator: std.mem.Allocator, strings: &[]&[]u8, subs: &[]Substitution): ![]u8;`
- `export fn commaListsAndTag(): TemplateTag;`
- `export fn commaListsAnd(allocator: std.mem.Allocator, strings: &[]&[]u8, subs: &[]Substitution): ![]u8;`
- `export fn commaListsOrTag(): TemplateTag;`
- `export fn commaListsOr(allocator: std.mem.Allocator, strings: &[]&[]u8, subs: &[]Substitution): ![]u8;`
- `export fn htmlTag(): TemplateTag;`
- `export fn html(allocator: std.mem.Allocator, strings: &[]&[]u8, subs: &[]Substitution): ![]u8;`
- `export fn codeBlockTag(): TemplateTag;`
- `export fn codeBlock(allocator: std.mem.Allocator, strings: &[]&[]u8, subs: &[]Substitution): ![]u8;`
- `export fn sourceTag(): TemplateTag;`
- `export fn source(allocator: std.mem.Allocator, strings: &[]&[]u8, subs: &[]Substitution): ![]u8;`
- `export fn safeHtmlTag(): TemplateTag;`
- `export fn safeHtml(allocator: std.mem.Allocator, strings: &[]&[]u8, subs: &[]Substitution): ![]u8;`
- `export fn oneLineTag(): TemplateTag;`
- `export fn oneLine(allocator: std.mem.Allocator, strings: &[]&[]u8, subs: &[]Substitution): ![]u8;`
- `export fn oneLineTrimTag(): TemplateTag;`
- `export fn oneLineTrim(allocator: std.mem.Allocator, strings: &[]&[]u8, subs: &[]Substitution): ![]u8;`
- `export fn oneLineCommaListsTag(): TemplateTag;`
- See [src/index.d.cp](./src/index.d.cp) for full signatures.
