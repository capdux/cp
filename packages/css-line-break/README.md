[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# css-line-break

> Version: `2.1.0` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

CSS Text Level 3 and UAX #14 Unicode Line Breaking Algorithm iterator

## Install & Import

```bash
cap add css-line-break
```

```cp
import { isAlphabetic } from "css-line-break";
```

## Core Exported API

- `export enum BreakDecision`
- `export enum LineBreakStyle`
- `export enum WordBreakStyle`
- `export class Options`
- `export class CharacterClasses`
- `export class CssClasses`
- `export class Break`
- `export class LineBreaker`
- `export fn isAlphabetic(c: u8): bool;`
- `export fn isHardLineBreak(c: u8): bool;`
- `export fn isSpace(c: u8): bool;`
- `export fn isPrefixPostfix(c: u8): bool;`
- `export fn isLineBreak(c: u8): bool;`
- `export fn isKoreanSyllableBlock(c: u8): bool;`
- `export fn isHyphen(c: u8): bool;`
- `export fn isEastAsianOp(cp: u32): bool;`
- `export fn codePointsToCharacterClasses(allocator: std.mem.Allocator, codePoints: &[]u32, lineBreak: LineBreakStyle): !CharacterClasses;`
- `export fn matchesPair(c: u8, a1: u8, a2: u8): bool;`
- `export fn isAdjacentWithSpaceIgnored(a1: u8, a2: u8, b: u8, currentIndex: usize, classTypes: &[]u8): bool;`
- `export fn previousNonSpaceClassType(currentIndex: usize, classTypes: &[]u8): u8;`
- `export fn evalLineBreakAtIndex(codePoints: &[]u32, classTypes: &[]u8, indices: &[]usize, index: usize, forbiddenBreaks: (&[]bool)?): BreakDecision;`
- `export fn lineBreakAtIndex(allocator: std.mem.Allocator, codePoints: &[]u32, index: usize): !BreakDecision;`
- `export fn cssFormattedClasses(allocator: std.mem.Allocator, codePoints: &[]u32, options: Options): !CssClasses;`
- `export fn inlineBreakOpportunities(allocator: std.mem.Allocator, str: &[]u8, options: Options): ![]u8;`
