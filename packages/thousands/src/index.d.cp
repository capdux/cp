// Type definitions for CP

import { decodeCodepoint } from "cap:utf8";
import { containsDigit } from "./digits.cp";
import { SeparatorPolicy, COMMA_SEPARATOR, SPACE_SEPARATOR, DOT_SEPARATOR, UNDERSCORE_SEPARATOR } from "./policies.cp";
import { SeparatorIterator } from "./helpers.cp";
export class DigitSpan {
    before: &[]u8,
    number: &[]u8,
    after: &[]u8,
    count: usize,
}

export fn lenNotMatching(s: &[]u8, digits: &[]u32): usize;
export class MatchResult {
    byte_len: usize,
    char_count: usize,
}

export fn lenAndCountMatching(s: &[]u8, digits: &[]u32): MatchResult;
export fn findSpan(s: &[]u8, digits: &[]u32): DigitSpan;
export fn formatByPolicy(alloc: std.mem.Allocator, s: &[]u8, policy: SeparatorPolicy): ![]u8;
export fn separateByPolicy(alloc: std.mem.Allocator, s: &[]u8, policy: SeparatorPolicy): ![]u8;
export fn separateWithCommas(alloc: std.mem.Allocator, s: &[]u8): ![]u8;
export fn separateWithSpaces(alloc: std.mem.Allocator, s: &[]u8): ![]u8;
export fn separateWithDots(alloc: std.mem.Allocator, s: &[]u8): ![]u8;
export fn separateWithUnderscores(alloc: std.mem.Allocator, s: &[]u8): ![]u8;
export fn separateI64(alloc: std.mem.Allocator, n: i64, policy: SeparatorPolicy): ![]u8;
export fn separateU64(alloc: std.mem.Allocator, n: u64, policy: SeparatorPolicy): ![]u8;
export fn separateF64(alloc: std.mem.Allocator, n: f64, policy: SeparatorPolicy): ![]u8;
export class Separable {
    text: &[]u8,
    fn of(s: &[]u8): Separable;
    fn separateWithCommas(alloc: std.mem.Allocator): ![]u8;
    fn separateWithSpaces(alloc: std.mem.Allocator): ![]u8;
    fn separateWithDots(alloc: std.mem.Allocator): ![]u8;
    fn separateWithUnderscores(alloc: std.mem.Allocator): ![]u8;
    fn separateByPolicy(alloc: std.mem.Allocator, policy: SeparatorPolicy): ![]u8;
}

