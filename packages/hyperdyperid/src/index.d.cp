// Type definitions for CP

import { fillRandom } from "cap:crypto";
export fn seedNonZeroU32(): u32;
export fn map1(n: u32): u8;
export fn map2(n: u32): [2]u8;
export fn map3(n: u32): [3]u8;
export class Xorshift32 {
    state: u32,
    fn init(): Xorshift32;
    fn initSeed(seed: u32): Xorshift32;
    fn nextSigned(_: auto): i32;
    fn nextUnsigned(_: auto): u32;
    fn nextInRange(_: auto, min: u32, max: u32): u32;
}

export fn makexorshift32(): Xorshift32;
export fn xorshift32(): i32;
export fn randomU32(min: u32, max: u32): u32;
export fn strInto(out: []u8, alphabet: (&[]u8)?): []u8;
export fn str(allocator: std.mem.Allocator, length: usize, alphabet: (&[]u8)?): ![]u8;
export class Str3Gen {
    rng: Xorshift32,
    fn init(): Str3Gen;
    fn next(_: auto): [3]u8;
}

export class Str5Gen {
    rng: Xorshift32,
    fn init(): Str5Gen;
    fn next(_: auto): [5]u8;
}

export class Str6Gen {
    rng: Xorshift32,
    fn init(): Str6Gen;
    fn next(_: auto): [6]u8;
}

export class Str10Gen {
    gen1: Str5Gen,
    gen2: Str5Gen,
    fn init(): Str10Gen;
    fn next(_: auto): [10]u8;
}

export fn makestr3_36(): Str3Gen;
export fn makestr5_36(): Str5Gen;
export fn makestr6_36(): Str6Gen;
export fn makestr10_36(): Str10Gen;
export fn str3_36(): [3]u8;
export fn str5_36(): [5]u8;
export fn str6_36(): [6]u8;
export fn str10_36(): [10]u8;
export class HyperId {
    prefix: [23]u8,
    count: u64,
    fn init(): HyperId;
    fn next(_: auto, allocator: std.mem.Allocator): ![]u8;
}

export fn hyperid(): HyperId;
