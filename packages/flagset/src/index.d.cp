// Type definitions for CP

import { Vec } from "cap:collections";
export class InvalidBits {
    raw_bits: u64,
    message: string,
    fn init(raw_bits: u64): InvalidBits;
    fn description(): string;
    fn equals(other: InvalidBits): bool;
}

export trait Flags {
    fn toBits(): u64;
}

export class FlagDef {
    name: string,
    bits: u64,
    fn init(name: string, bits: u64): FlagDef;
    fn toBits(): u64;
}

export class FlagSchema {
    list: &[]FlagDef,
    fn init(defs: &[]FlagDef): FlagSchema;
    fn empty(): FlagSchema;
    fn allBits(): u64;
    fn len(): usize;
    fn truncateBits(raw_bits: u64): u64;
    fn isValidBits(raw_bits: u64): bool;
}

export fn popcountU64(v: u64): u32;
export fn popcountU32(v: u32): u32;
export fn popcountU16(v: u16): u32;
export fn popcountU8(v: u8): u32;
export fn lowestBitU64(v: u64): u64;
export class FlagSetIter {
    mask: u64,
    schema: FlagSchema,
    cursor: usize,
    fn init(mask: u64, schema: FlagSchema): FlagSetIter;
    fn next(_: auto): FlagDef?;
    fn collect(_: auto): []FlagDef;
}

export class BitIter {
    remaining: u64,
    fn init(mask: u64): BitIter;
    fn next(_: auto): u64?;
    fn len(): usize;
    fn isEmpty(): bool;
    fn collect(_: auto): []u64;
}

export class FlagSetResult {
    ok: bool,
    value: FlagSet,
    err: InvalidBits,
}

export class FlagSet8Result {
    ok: bool,
    value: FlagSet8,
    err: InvalidBits,
}

export class FlagSet16Result {
    ok: bool,
    value: FlagSet16,
    err: InvalidBits,
}

export class FlagSet32Result {
    ok: bool,
    value: FlagSet32,
    err: InvalidBits,
}

export class FlagSet64Result {
    ok: bool,
    value: FlagSet64,
    err: InvalidBits,
}

export class FlagSet {
    raw: u64,
    fn empty(): FlagSet;
    fn default(): FlagSet;
    fn full(schema: FlagSchema): FlagSet;
    fn fromFlag(flag: FlagDef): FlagSet;
    fn newUnchecked(raw_bits: u64): FlagSet;
    fn newTruncated(raw_bits: u64, schema: FlagSchema): FlagSet;
    fn tryNew(raw_bits: u64, schema: FlagSchema): FlagSetResult;
    fn fromOption(opt: FlagSet?): FlagSet;
    fn bits(): u64;
    fn equals(other: FlagSet): bool;
    fn equalsBits(other_bits: u64): bool;
    fn isEmpty(): bool;
    fn isFull(schema: FlagSchema): bool;
    fn isDisjoint(rhs: FlagSet): bool;
    fn isDisjointBits(rhs_bits: u64): bool;
    fn contains(rhs: FlagSet): bool;
    fn containsBits(rhs_bits: u64): bool;
    fn containsFlag(flag: FlagDef): bool;
    fn containsAny(rhs: FlagSet): bool;
    fn complement(): FlagSet;
    fn complementIn(schema: FlagSchema): FlagSet;
    fn unionWith(rhs: FlagSet): FlagSet;
    fn unionAssign(_: auto, rhs: FlagSet);
    fn intersection(rhs: FlagSet): FlagSet;
    fn intersectAssign(_: auto, rhs: FlagSet);
    fn toggle(rhs: FlagSet): FlagSet;
    fn toggleAssign(_: auto, rhs: FlagSet);
    fn difference(rhs: FlagSet): FlagSet;
    fn diffAssign(_: auto, rhs: FlagSet);
    fn symmetricDifference(rhs: FlagSet): FlagSet;
    fn symDiffAssign(_: auto, rhs: FlagSet);
    fn insert(_: auto, rhs: FlagSet);
    fn insertBits(_: auto, flag_bits: u64);
    fn remove(_: auto, rhs: FlagSet);
    fn removeBits(_: auto, flag_bits: u64);
    fn set(_: auto, rhs: FlagSet, enabled: bool);
    fn clear(_: auto);
    fn drain(_: auto, schema: FlagSchema): FlagSetIter;
    fn drainBits(_: auto): BitIter;
    fn extend(_: auto, items: &[]FlagSet);
    fn extendDefs(_: auto, defs: &[]FlagDef);
    fn retainMask(_: auto, keep_mask: u64);
    fn countBits(): u32;
    fn iter(schema: FlagSchema): FlagSetIter;
    fn iterBits(): BitIter;
    fn formatDebug(schema: FlagSchema): []u8;
}

export fn appendStr(out: &mut []u8, s: string);
export class FlagSet8 {
    raw: u8,
    fn empty(): FlagSet8;
    fn full(all_mask: u8): FlagSet8;
    fn newUnchecked(raw_bits: u8): FlagSet8;
    fn newTruncated(raw_bits: u8, all_mask: u8): FlagSet8;
    fn tryNew(raw_bits: u8, all_mask: u8): FlagSet8Result;
    fn bits(): u8;
    fn equals(other: FlagSet8): bool;
    fn isEmpty(): bool;
    fn isFull(all_mask: u8): bool;
    fn isDisjoint(rhs: FlagSet8): bool;
    fn contains(rhs: FlagSet8): bool;
    fn unionWith(rhs: FlagSet8): FlagSet8;
    fn unionAssign(_: auto, rhs: FlagSet8);
    fn intersection(rhs: FlagSet8): FlagSet8;
    fn intersectAssign(_: auto, rhs: FlagSet8);
    fn toggle(rhs: FlagSet8): FlagSet8;
    fn toggleAssign(_: auto, rhs: FlagSet8);
    fn difference(rhs: FlagSet8): FlagSet8;
    fn diffAssign(_: auto, rhs: FlagSet8);
    fn symmetricDifference(rhs: FlagSet8): FlagSet8;
    fn complement(): FlagSet8;
    fn clear(_: auto);
    fn countBits(): u32;
    fn iterBits(): BitIter;
}

export class FlagSet16 {
    raw: u16,
    fn empty(): FlagSet16;
    fn full(all_mask: u16): FlagSet16;
    fn newUnchecked(raw_bits: u16): FlagSet16;
    fn newTruncated(raw_bits: u16, all_mask: u16): FlagSet16;
    fn tryNew(raw_bits: u16, all_mask: u16): FlagSet16Result;
    fn bits(): u16;
    fn equals(other: FlagSet16): bool;
    fn isEmpty(): bool;
    fn isFull(all_mask: u16): bool;
    fn isDisjoint(rhs: FlagSet16): bool;
    fn contains(rhs: FlagSet16): bool;
    fn unionWith(rhs: FlagSet16): FlagSet16;
    fn unionAssign(_: auto, rhs: FlagSet16);
    fn intersection(rhs: FlagSet16): FlagSet16;
    fn intersectAssign(_: auto, rhs: FlagSet16);
    fn toggle(rhs: FlagSet16): FlagSet16;
    fn toggleAssign(_: auto, rhs: FlagSet16);
    fn difference(rhs: FlagSet16): FlagSet16;
    fn diffAssign(_: auto, rhs: FlagSet16);
    fn symmetricDifference(rhs: FlagSet16): FlagSet16;
    fn complement(): FlagSet16;
    fn clear(_: auto);
    fn countBits(): u32;
    fn iterBits(): BitIter;
}

export class FlagSet32 {
    raw: u32,
    fn empty(): FlagSet32;
    fn full(all_mask: u32): FlagSet32;
    fn newUnchecked(raw_bits: u32): FlagSet32;
    fn newTruncated(raw_bits: u32, all_mask: u32): FlagSet32;
    fn tryNew(raw_bits: u32, all_mask: u32): FlagSet32Result;
    fn bits(): u32;
    fn equals(other: FlagSet32): bool;
    fn isEmpty(): bool;
    fn isFull(all_mask: u32): bool;
    fn isDisjoint(rhs: FlagSet32): bool;
    fn contains(rhs: FlagSet32): bool;
    fn unionWith(rhs: FlagSet32): FlagSet32;
    fn unionAssign(_: auto, rhs: FlagSet32);
    fn intersection(rhs: FlagSet32): FlagSet32;
    fn intersectAssign(_: auto, rhs: FlagSet32);
    fn toggle(rhs: FlagSet32): FlagSet32;
    fn toggleAssign(_: auto, rhs: FlagSet32);
    fn difference(rhs: FlagSet32): FlagSet32;
    fn diffAssign(_: auto, rhs: FlagSet32);
    fn symmetricDifference(rhs: FlagSet32): FlagSet32;
    fn complement(): FlagSet32;
    fn clear(_: auto);
    fn countBits(): u32;
    fn iterBits(): BitIter;
}

export class FlagSet64 {
    raw: u64,
    fn empty(): FlagSet64;
    fn full(all_mask: u64): FlagSet64;
    fn newUnchecked(raw_bits: u64): FlagSet64;
    fn newTruncated(raw_bits: u64, all_mask: u64): FlagSet64;
    fn tryNew(raw_bits: u64, all_mask: u64): FlagSet64Result;
    fn bits(): u64;
    fn equals(other: FlagSet64): bool;
    fn isEmpty(): bool;
    fn isFull(all_mask: u64): bool;
    fn isDisjoint(rhs: FlagSet64): bool;
    fn contains(rhs: FlagSet64): bool;
    fn unionWith(rhs: FlagSet64): FlagSet64;
    fn unionAssign(_: auto, rhs: FlagSet64);
    fn intersection(rhs: FlagSet64): FlagSet64;
    fn intersectAssign(_: auto, rhs: FlagSet64);
    fn toggle(rhs: FlagSet64): FlagSet64;
    fn toggleAssign(_: auto, rhs: FlagSet64);
    fn difference(rhs: FlagSet64): FlagSet64;
    fn diffAssign(_: auto, rhs: FlagSet64);
    fn symmetricDifference(rhs: FlagSet64): FlagSet64;
    fn complement(): FlagSet64;
    fn clear(_: auto);
    fn countBits(): u32;
    fn iterBits(): BitIter;
}

