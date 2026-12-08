// Type definitions for CP

import { isAlpha, isDigit, isAlnum, toLowerByte } from "cap:ascii";
import { decodeCodepoint } from "cap:utf8";
export enum CharClass {
    break_char,
    upper,
    lower,
    digit,
    misc,
    emoji
}

export fn isComboMark(cp: u32): bool;
export fn isApostrophe(cp: u32): bool;
export fn isUnicodeSpace(cp: u32): bool;
export fn isBreakCodepoint(cp: u32): bool;
export fn isUpperCodepoint(cp: u32): bool;
export fn isLowerCodepoint(cp: u32): bool;
export fn isEmojiCodepoint(cp: u32): bool;
export fn isEmojiExtend(cp: u32): bool;
export fn classifyCodepoint(cp: u32): CharClass;
export fn deburrLetter(cp: u32): (&[]u8)?;
export fn deburr(allocator: std.mem.Allocator, input: &[]u8): ![]u8;
export fn stripApostrophes(allocator: std.mem.Allocator, input: &[]u8): ![]u8;
export fn hasUnicodeWord(input: &[]u8): bool;
export fn asciiWords(allocator: std.mem.Allocator, input: &[]u8): ![]&[]u8;
export class CpToken {
    cp: u32,
    start: usize,
    end: usize,
    cls: CharClass,
}

export fn tokenizeCodepoints(allocator: std.mem.Allocator, input: &[]u8): ![]CpToken;
export fn unicodeWords(allocator: std.mem.Allocator, input: &[]u8): ![]&[]u8;
export fn words(allocator: std.mem.Allocator, input: &[]u8): ![]&[]u8;
export fn snakeCase(allocator: std.mem.Allocator, input: &[]u8): ![]u8;
export fn snakeCaseOptional(allocator: std.mem.Allocator, input: (&[]u8)?): ![]u8;
