// Type definitions for CP

import { randomInt } from "cap:crypto";
import { toLowerByte, toUpperByte, isDigit, hexVal } from "cap:ascii";
export class CharRange {
    bits: [256]bool,
    fn empty(): CharRange;
    fn init(lo: u8, hi: u8): CharRange;
    fn add(_: auto, lo: u8, hi: u8);
    fn remove(_: auto, ch: u8);
    fn count(): usize;
    fn nth(target: usize): u8;
}

export fn flipCase(ch: u8): u8;
export fn addShorthand(set: &mut CharRange, esc: u8): bool;
export fn decodeEscape(pat: string, idx: &mut usize): u8;
export class GroupStore {
    starts: [10]usize,
    lens: [10]usize,
    has: [10]bool,
    count: usize,
}

export class RandExp {
    pattern: string,
    ignoreCase: bool,
    multiline: bool,
    max: usize,
    defaultRange: CharRange,
    customRandInt: RandIntFn?,
    fn init(pattern: string, flags: string): RandExp;
    fn randInt(a: i64, b: i64): i64;
    fn emitSet(alloc: std.mem.Allocator, set: CharRange, reps: usize, out: &mut std.ArrayList(u8)): !void;
    fn parseQuantifier(pat: string, pos: &mut usize): usize;
    fn genAlternation(alloc: std.mem.Allocator, pat: string, out: &mut std.ArrayList(u8), groups: &mut GroupStore): !void;
    fn genSeq(alloc: std.mem.Allocator, pat: string, out: &mut std.ArrayList(u8), groups: &mut GroupStore): !void;
    fn gen(alloc: std.mem.Allocator): ![]u8;
}

export fn randexp(alloc: std.mem.Allocator, pattern: string, flags: string): ![]u8;
