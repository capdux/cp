// Type definitions for CP

import { encodeCodepoint } from "cap:utf8";
import { LETTER_NUMBER_MODIFIER, BK, CR, LF, CM, NL, SG, WJ, ZW, GL, SP, ZWJ, B2, BA, BB, HY, CB, CL, CP, EX, IN, NS, OP, QU, IS, NU, PO, PR, SY, AI, AL, CJ, EB, EM, H2, H3, HL, ID, JL, JV, JT, RI, SA, XX, toCodePoints, fromCodePoint, lookupClassWithCategory } from "./util.cp";
export enum BreakDecision {
    mandatory,
    not_allowed,
    allowed
}

export enum LineBreakStyle {
    strict,
    normal,
    auto,
    loose
}

export enum WordBreakStyle {
    normal,
    break_all,
    break_word,
    keep_all
}

export class Options {
    lineBreak: LineBreakStyle,
    wordBreak: WordBreakStyle,
}

export class CharacterClasses {
    indices: []usize,
    types: []u8,
    categories: []bool,
    fn deinit(allocator: std.mem.Allocator);
}

export fn isAlphabetic(c: u8): bool;
export fn isHardLineBreak(c: u8): bool;
export fn isSpace(c: u8): bool;
export fn isPrefixPostfix(c: u8): bool;
export fn isLineBreak(c: u8): bool;
export fn isKoreanSyllableBlock(c: u8): bool;
export fn isHyphen(c: u8): bool;
export fn isEastAsianOp(cp: u32): bool;
export fn codePointsToCharacterClasses(allocator: std.mem.Allocator, codePoints: &[]u32, lineBreak: LineBreakStyle): !CharacterClasses;
export fn matchesPair(c: u8, a1: u8, a2: u8): bool;
export fn isAdjacentWithSpaceIgnored(a1: u8, a2: u8, b: u8, currentIndex: usize, classTypes: &[]u8): bool;
export fn previousNonSpaceClassType(currentIndex: usize, classTypes: &[]u8): u8;
export fn evalLineBreakAtIndex(codePoints: &[]u32, classTypes: &[]u8, indices: &[]usize, index: usize, forbiddenBreaks: (&[]bool)?): BreakDecision;
export fn lineBreakAtIndex(allocator: std.mem.Allocator, codePoints: &[]u32, index: usize): !BreakDecision;
export class CssClasses {
    indices: []usize,
    types: []u8,
    forbidden: ([]bool)?,
    fn deinit(allocator: std.mem.Allocator);
}

export fn cssFormattedClasses(allocator: std.mem.Allocator, codePoints: &[]u32, options: Options): !CssClasses;
export fn inlineBreakOpportunities(allocator: std.mem.Allocator, str: &[]u8, options: Options): ![]u8;
export class Break {
    codePoints: &[]u32,
    required: bool,
    start: usize,
    end: usize,
    fn slice(allocator: std.mem.Allocator): ![]u8;
}

export class LineBreaker {
    allocator: std.mem.Allocator,
    codePoints: []u32,
    css: CssClasses,
    lastEnd: usize,
    nextIndex: usize,
    fn init(allocator: std.mem.Allocator, str: &[]u8, options: Options): !LineBreaker;
    fn deinit();
    fn next(_: auto): Break?;
}

