// Type definitions for CP

export trait Default {
    fn defaultVal(): Self;
}

export trait DebugFmt {
    fn fmtDebug(out: []u8): usize;
}

export trait BinaryFmt {
    fn fmtBinary(out: []u8, alternate: bool): usize;
}

export trait OctalFmt {
    fn fmtOctal(out: []u8, alternate: bool): usize;
}

export trait LowerHexFmt {
    fn fmtLowerHex(out: []u8, alternate: bool): usize;
}

export trait UpperHexFmt {
    fn fmtUpperHex(out: []u8, alternate: bool): usize;
}

export trait BitOr {
    fn bitOr(other: Self): Self;
}

export trait BitOrAssign {
    fn bitOrAssign(_: auto, other: Self);
}

export trait BitAnd {
    fn bitAnd(other: Self): Self;
}

export trait BitAndAssign {
    fn bitAndAssign(_: auto, other: Self);
}

export trait BitXor {
    fn bitXor(other: Self): Self;
}

export trait BitXorAssign {
    fn bitXorAssign(_: auto, other: Self);
}

export trait Sub {
    fn bitSub(other: Self): Self;
}

export trait SubAssign {
    fn bitSubAssign(_: auto, other: Self);
}

export trait Not {
    fn bitNot(): Self;
}

export trait PartialOrd {
    fn cmpOrder(other: Self): i8;
}

export trait ExtendSlice {
    fn extendFrom(_: auto, items: &[]Self);
}

export trait FromSlice {
    fn fromSlice(items: &[]Self): Self;
}

export fn bfCopyBytes(dst: []u8, offset: usize, src: string): usize;
export fn bfCopyByte(dst: []u8, offset: usize, ch: u8): usize;
export fn bfStrEq(a: string, b: string): bool;
export fn bfTrim(s: string): string;
export fn formatRadixU128(val: u128, radix: u8, alternate: bool, upper: bool, out: []u8): usize;
export fn formatRadixU64(val: u64, radix: u8, alternate: bool, upper: bool, out: []u8): usize;
export fn parseU128Literal(s: string): u128?;
export class Flags64 {
    bits: u64,
}

export fn empty(): Flags64;
export fn fromBits(raw: u64): Flags64;
export fn fromBitIndex(idx: u8): Flags64;
export fn isEmpty(f: Flags64): bool;
export fn contains(f: Flags64, other: Flags64): bool;
export fn intersects(f: Flags64, other: Flags64): bool;
export fn unionFlags(a: Flags64, b: Flags64): Flags64;
export fn intersection(a: Flags64, b: Flags64): Flags64;
export fn difference(a: Flags64, b: Flags64): Flags64;
export fn symmetricDifference(a: Flags64, b: Flags64): Flags64;
export fn insert(f: &mut Flags64, other: Flags64);
export fn remove(f: &mut Flags64, other: Flags64);
export fn toggle(f: &mut Flags64, other: Flags64);
export fn setCond(f: &mut Flags64, other: Flags64, enabled: bool);
export fn truncate(raw: u64, valid_mask: u64): Flags64;
export fn countBits(f: Flags64): u32;
export fn lowestBitIndex(f: Flags64): i32;
export fn formatHex(f: Flags64, out: []u8): usize;
export class FlagDescriptor {
    name: string,
    bits: u128,
    cfg_enabled: bool,
    fn new(flag_name: string, flag_bits: u128): FlagDescriptor;
    fn withCfg(flag_name: string, flag_bits: u128, enabled: bool): FlagDescriptor;
    fn matchesDebug(value: u128): bool;
}

export fn computeAllBitsU128(entries: &[]FlagDescriptor): u128;
export fn computeAllBits(comptime T: type, entries: &[]FlagDescriptor): T;
export fn formatDebugWithSchema(raw_bits: u128, entries: &[]FlagDescriptor, out: []u8): usize;
export fn parseNamedFlags(spec: string, entries: &[]FlagDescriptor): u128?;
export class FlagSchema {
    entries: [64]FlagDescriptor,
    count: usize,
    all_mask: u128,
    fn empty(): FlagSchema;
    fn addFlag(_: auto, flag_name: string, flag_bits: u128): bool;
    fn addCfgFlag(_: auto, flag_name: string, flag_bits: u128, enabled: bool): bool;
    fn allBits(): u128;
    fn flagCount(): usize;
    fn lookupByName(flag_name: string): u128?;
    fn formatDebug(raw_bits: u128, out: []u8): usize;
    fn parse(spec: string): u128?;
}

export fn genericFromBits(comptime T: type, raw: T, all_mask: T): T?;
export fn genericFromBitsTruncate(comptime T: type, raw: T, all_mask: T): T;
export fn genericComplement(comptime T: type, raw: T, all_mask: T): T;
export fn genericIsAll(comptime T: type, raw: T, all_mask: T): bool;
export fn genericContains(comptime T: type, raw: T, other: T): bool;
export fn genericIntersects(comptime T: type, raw: T, other: T): bool;
export class MaskedFlags32 {
    bits: u32,
    all_mask: u32,
    fn emptyWithMask(valid_mask: u32): MaskedFlags32;
    fn allWithMask(valid_mask: u32): MaskedFlags32;
    fn rawBits(): u32;
    fn fromBitsChecked(raw: u32, valid_mask: u32): MaskedFlags32?;
    fn fromBitsTruncate(raw: u32, valid_mask: u32): MaskedFlags32;
    fn fromBitsUnchecked(raw: u32, valid_mask: u32): MaskedFlags32;
    fn isEmptyFlag(): bool;
    fn isAll(): bool;
    fn intersectsWith(other: MaskedFlags32): bool;
    fn containsAll(other: MaskedFlags32): bool;
    fn insertInPlace(_: auto, other: MaskedFlags32);
    fn removeInPlace(_: auto, other: MaskedFlags32);
    fn toggleInPlace(_: auto, other: MaskedFlags32);
    fn setFlag(_: auto, other: MaskedFlags32, value: bool);
    fn intersectionWith(other: MaskedFlags32): MaskedFlags32;
    fn unionWith(other: MaskedFlags32): MaskedFlags32;
    fn differenceWith(other: MaskedFlags32): MaskedFlags32;
    fn symmetricDifferenceWith(other: MaskedFlags32): MaskedFlags32;
    fn complementBits(): MaskedFlags32;
}

export class Flags128 {
    bits: u128,
    all_mask: u128,
    fn emptyWithMask(valid_mask: u128): Flags128;
    fn allWithMask(valid_mask: u128): Flags128;
    fn fromBitIndex128(idx: u8, valid_mask: u128): Flags128;
    fn fromBitsChecked(raw: u128, valid_mask: u128): Flags128?;
    fn fromBitsTruncate(raw: u128, valid_mask: u128): Flags128;
    fn fromBitsUnchecked(raw: u128, valid_mask: u128): Flags128;
    fn rawBits(): u128;
    fn isEmptyFlag(): bool;
    fn isAll(): bool;
    fn intersectsWith(other: Flags128): bool;
    fn containsAll(other: Flags128): bool;
    fn insertInPlace(_: auto, other: Flags128);
    fn removeInPlace(_: auto, other: Flags128);
    fn toggleInPlace(_: auto, other: Flags128);
    fn setFlag(_: auto, other: Flags128, value: bool);
    fn complementBits(): Flags128;
    fn countOnes(): u32;
}

export class SignedFlags8 {
    bits: i8,
    all_mask: i8,
    fn emptyWithMask(valid_mask: i8): SignedFlags8;
    fn allWithMask(valid_mask: i8): SignedFlags8;
    fn fromBitsChecked(raw: i8, valid_mask: i8): SignedFlags8?;
    fn fromBitsTruncate(raw: i8, valid_mask: i8): SignedFlags8;
    fn isEmptyFlag(): bool;
    fn isAll(): bool;
    fn containsAll(other: SignedFlags8): bool;
    fn intersectsWith(other: SignedFlags8): bool;
}

export class ExampleFlags {
    bits: u32,
    fn flagA(): ExampleFlags;
    fn flagB(): ExampleFlags;
    fn flagC(): ExampleFlags;
    fn flagABC(): ExampleFlags;
    fn emptyFlags(): ExampleFlags;
    fn allFlags(): ExampleFlags;
    fn rawBits(): u32;
    fn fromBitsChecked(raw: u32): ExampleFlags?;
    fn fromBitsTruncate(raw: u32): ExampleFlags;
    fn fromBitsUnchecked(raw: u32): ExampleFlags;
    fn isEmptyFlag(): bool;
    fn isAll(): bool;
    fn intersectsWith(other: ExampleFlags): bool;
    fn containsAll(other: ExampleFlags): bool;
    fn insertInPlace(_: auto, other: ExampleFlags);
    fn removeInPlace(_: auto, other: ExampleFlags);
    fn toggleInPlace(_: auto, other: ExampleFlags);
    fn setFlag(_: auto, other: ExampleFlags, value: bool);
    fn intersectionWith(other: ExampleFlags): ExampleFlags;
    fn unionWith(other: ExampleFlags): ExampleFlags;
    fn differenceWith(other: ExampleFlags): ExampleFlags;
    fn symmetricDifferenceWith(other: ExampleFlags): ExampleFlags;
    fn complementBits(): ExampleFlags;
}

export class Flags64Iter {
    remaining: u64,
    fn new(flags: Flags64): Flags64Iter;
    fn next(_: auto): Flags64?;
    fn remainingCount(): u32;
}

export fn serializeBitsJson(raw: u32, out: []u8): usize;
export fn deserializeBitsJson(json: string): u32?;
