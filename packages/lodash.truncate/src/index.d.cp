// Type definitions for CP

import { isSpace, isAlnum, isDigit, isHexDigit, trim, strEq } from "cap:ascii";
import { decodeCodepoint } from "cap:utf8";
export enum SeparatorKind {
    none,
    literal,
    regex
}

export class Separator {
    kind: SeparatorKind,
    value: &[]u8,
    fn none(): Separator;
    fn fromString(s: &[]u8): Separator;
    fn fromRegex(pattern: &[]u8): Separator;
}

export class TruncateOptions {
    length: i64,
    omission: &[]u8,
    separator: Separator,
    fn defaults(): TruncateOptions;
}

export fn isComboMark(cp: u32): bool;
export fn isVariationSelector(cp: u32): bool;
export fn isFitzpatrick(cp: u32): bool;
export fn isRegionalIndicator(cp: u32): bool;
export fn hasUnicode(input: &[]u8): bool;
export fn nextUnicodeSymbolEnd(input: &[]u8, offset: usize): usize;
export fn asciiSize(input: &[]u8): usize;
export fn unicodeSize(input: &[]u8): usize;
export fn stringSize(input: &[]u8): usize;
export fn asciiToArray(allocator: std.mem.Allocator, input: &[]u8): ![]&[]u8;
export fn unicodeToArray(allocator: std.mem.Allocator, input: &[]u8): ![]&[]u8;
export fn stringToArray(allocator: std.mem.Allocator, input: &[]u8): ![]&[]u8;
export fn baseSlice(allocator: std.mem.Allocator, items: &[]&[]u8, start_in: i64, end_in: i64): ![]&[]u8;
export fn castSlice(allocator: std.mem.Allocator, items: &[]&[]u8, start: i64, end_opt: i64?): ![]&[]u8;
export fn isBadHex(s: &[]u8): bool;
export fn isBinaryStr(s: &[]u8): bool;
export fn isOctalStr(s: &[]u8): bool;
export fn toNumberFromString(input: &[]u8): f64;
export fn toFinite(value: f64): f64;
export fn toInteger(value: f64): i64;
export class Atom {
    kind: AtomKind,
    ch: u8,
    class_start: usize,
    class_end: usize,
    negated: bool,
}

export enum AtomKind {
    literal,
    any_char,
    space,
    not_space,
    word,
    not_word,
    digit,
    not_digit,
    char_class
}

export class ParsedAtom {
    atom: Atom,
    next_idx: usize,
    quantifier: u8,
}

export fn parseAtom(pat: &[]u8, idx: usize): ParsedAtom;
export fn matchAtom(pat: &[]u8, atom: Atom, c: u8): bool;
export fn matchBranchHere(pat: &[]u8, p_idx: usize, p_end: usize, text: &[]u8, t_idx: usize): usize?;
export class RegexMatch {
    start: usize,
    end: usize,
}

export fn regexExecFrom(pattern: &[]u8, text: &[]u8, start_at: usize): RegexMatch?;
export fn regexSearch(pattern: &[]u8, text: &[]u8): usize?;
export fn regexLastMatchIndex(pattern: &[]u8, text: &[]u8): usize?;
export fn joinSlices(allocator: std.mem.Allocator, slices: &[]&[]u8): ![]u8;
export fn truncate(allocator: std.mem.Allocator, input: &[]u8, options: TruncateOptions): ![]u8;
export fn truncateDefault(allocator: std.mem.Allocator, input: &[]u8): ![]u8;
