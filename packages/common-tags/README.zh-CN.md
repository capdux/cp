[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# common-tags

> 版本：`1.8.2` | 许可证：`MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

A few common utility template tags for ES2015 — 1:1 port of npm/common-tags

## 安装与导入

```bash
cap add common-tags
```

```cp
import { isWhitespace } from "common-tags";
```

## 核心导出 API

- `export enum SubstitutionKind`
- `export enum ResultPatternKind`
- `export enum TransformerKind`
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
- 完整签名请参阅 [src/index.d.cp](./src/index.d.cp)
