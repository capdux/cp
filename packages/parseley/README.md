[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# parseley

> Version: `0.13.1` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

CSS selectors parser, serializer, normalizer, and specificity comparator — 1:1 port of npm/parseley

## Install & Import

```bash
cap add parseley
```

```cp
import { sumSpec } from "parseley";
```

## Core Exported API

- `export enum AttrMatcher`
- `export enum AttrModifier`
- `export enum CombinatorKind`
- `export class UniversalSelector`
- `export class TagSelector`
- `export class ClassSelector`
- `export class IdSelector`
- `export class AttributePresenceSelector`
- `export class AttributeValueSelector`
- `export class PseudoClassSelector`
- `export class IsSelector`
- `export class WhereSelector`
- `export class NotSelector`
- `export class Combinator`
- `export class CompoundSelector`
- `export class ListSelector`
- `export enum NormalizeMode`
- `export class NormalizeOptions`
- `export enum TokKind`
- `export class CssToken`
- `export class QualifiedName`
- `export class AttrValPart`
- `export class Parser`
- `export fn sumSpec(a: Specificity, b: Specificity): Specificity;`
- `export fn maxSpec(a: Specificity, b: Specificity): Specificity;`
- `export fn compareSpecificity(a: Specificity, b: Specificity): i8;`
- `export fn compareSelectors(a: SimpleSelector, b: SimpleSelector): i8;`
- `export fn compareCompoundSelectors(a: CompoundSelector, b: CompoundSelector): i8;`
- `export fn isCssWs(c: u8): bool;`
- `export fn isHexDigit(c: u8): bool;`
- `export fn hexVal(c: u8): u32;`
- `export fn isNonAscii(c: u8): bool;`
- `export fn matchUnicodeEscape(s: &[]u8, pos: usize): usize;`
- `export fn matchSimpleEscape(s: &[]u8, pos: usize): usize;`
- `export fn matchNmStart(s: &[]u8, pos: usize): usize;`
- `export fn matchNmChar(s: &[]u8, pos: usize): usize;`
- `export fn matchIdent(s: &[]u8, pos: usize): usize;`
- `export fn matchHash(s: &[]u8, pos: usize): usize;`
- `export fn matchQuotedString(s: &[]u8, pos: usize, quote: u8): usize;`
- `export fn tokenizeSelector(allocator: std.mem.Allocator, input: &[]u8): []CssToken ! AnyErr;`
- `export fn unescapeCss(allocator: std.mem.Allocator, escaped: &[]u8): []u8 ! AnyErr;`
- `export fn prettyPrintPosition(allocator: std.mem.Allocator, str: &[]u8, offset: usize, len: usize): []u8 ! AnyErr;`
- `export fn parse(allocator: std.mem.Allocator, str: &[]u8): ListSelector ! AnyErr;`
- `export fn parse1(allocator: std.mem.Allocator, str: &[]u8): CompoundSelector ! AnyErr;`
- `export fn appendCodePointEscape(allocator: std.mem.Allocator, out: &mut std.ArrayList(u8), byte_val: u8): usize ! AnyErr;`
- `export fn serIdent(allocator: std.mem.Allocator, str: &[]u8): []u8 ! AnyErr;`
- `export fn serStr(allocator: std.mem.Allocator, str: &[]u8): []u8 ! AnyErr;`
- `export fn serNs(allocator: std.mem.Allocator, ns_opt: (&[]u8)?): []u8 ! AnyErr;`
- `export fn serializeSimple(allocator: std.mem.Allocator, node: SimpleSelector): []u8 ! AnyErr;`
- `export fn serializeFpc(allocator: std.mem.Allocator, name: &[]u8, list: &[]CompoundSelector): []u8 ! AnyErr;`
- `export fn serializeCompound(allocator: std.mem.Allocator, comp: CompoundSelector): []u8 ! AnyErr;`
- `export fn serializeList(allocator: std.mem.Allocator, list_sel: ListSelector): []u8 ! AnyErr;`
- `export fn serialize(allocator: std.mem.Allocator, selector: Selector): []u8 ! AnyErr;`
- `export fn allocLower(allocator: std.mem.Allocator, s: &[]u8): []u8 ! AnyErr;`
- `export fn containsAttrIgnoreCase(list: &[]&[]u8, target: &[]u8): bool;`
- `export fn selectorPriorityRank(node: SimpleSelector): u8;`
- `export fn selectorPriorityKey(allocator: std.mem.Allocator, node: SimpleSelector): ([]u8)? ! AnyErr;`
- `export fn compareSimplePriority(allocator: std.mem.Allocator, a: SimpleSelector, b: SimpleSelector): bool ! AnyErr;`
- `export fn sortCompoundSlice(allocator: std.mem.Allocator, items: []CompoundSelector): usize ! AnyErr;`
- `export fn sortSimpleSlice(allocator: std.mem.Allocator, items: []SimpleSelector): usize ! AnyErr;`
- `export fn normalizeSimple(allocator: std.mem.Allocator, node: &mut SimpleSelector, options: NormalizeOptions): bool ! AnyErr;`
- `export fn normalizeCompound(allocator: std.mem.Allocator, comp: &mut CompoundSelector, options: NormalizeOptions): bool ! AnyErr;`
- `export fn normalize(allocator: std.mem.Allocator, selector: &mut Selector, options: NormalizeOptions): &mut Selector ! AnyErr;`
