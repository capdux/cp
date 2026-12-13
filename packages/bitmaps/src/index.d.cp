// Type definitions for CP

export class BitOpsBool {
    fn get(bits: bool, index: usize): bool;
    fn set(bits: &mut bool, index: usize, value: bool): bool;
    fn len(bits: bool): usize;
    fn firstIndex(bits: bool): usize?;
    fn firstFalseIndex(bits: bool): usize?;
    fn lastIndex(bits: bool): usize?;
    fn lastFalseIndex(bits: bool): usize?;
    fn nextIndex(bits: bool, index: usize): usize?;
    fn nextFalseIndex(bits: bool, index: usize): usize?;
    fn prevIndex(bits: bool, index: usize): usize?;
    fn prevFalseIndex(bits: bool, index: usize): usize?;
    fn bitAnd(bits: &mut bool, other_bits: bool);
    fn bitOr(bits: &mut bool, other_bits: bool);
    fn bitXor(bits: &mut bool, other_bits: bool);
    fn invert(bits: &mut bool);
    fn makeMask(shift: usize): bool;
    fn bitSize(): usize;
    fn toHex(allocator: std.mem.Allocator, bits: bool): ![]u8;
}

export class BitOpsU8 {
    fn get(bits: u8, index: usize): bool;
    fn set(bits: &mut u8, index: usize, value: bool): bool;
    fn len(bits: u8): usize;
    fn firstIndex(bits: u8): usize?;
    fn firstFalseIndex(bits: u8): usize?;
    fn lastIndex(bits: u8): usize?;
    fn lastFalseIndex(bits: u8): usize?;
    fn nextIndex(bits: u8, index: usize): usize?;
    fn nextFalseIndex(bits: u8, index: usize): usize?;
    fn prevIndex(bits: u8, index: usize): usize?;
    fn prevFalseIndex(bits: u8, index: usize): usize?;
    fn bitAnd(bits: &mut u8, other_bits: u8);
    fn bitOr(bits: &mut u8, other_bits: u8);
    fn bitXor(bits: &mut u8, other_bits: u8);
    fn invert(bits: &mut u8);
    fn makeMask(shift: usize): u8;
    fn bitSize(): usize;
    fn toHex(allocator: std.mem.Allocator, bits: u8): ![]u8;
}

export class BitOpsU16 {
    fn get(bits: u16, index: usize): bool;
    fn set(bits: &mut u16, index: usize, value: bool): bool;
    fn len(bits: u16): usize;
    fn firstIndex(bits: u16): usize?;
    fn firstFalseIndex(bits: u16): usize?;
    fn lastIndex(bits: u16): usize?;
    fn lastFalseIndex(bits: u16): usize?;
    fn nextIndex(bits: u16, index: usize): usize?;
    fn nextFalseIndex(bits: u16, index: usize): usize?;
    fn prevIndex(bits: u16, index: usize): usize?;
    fn prevFalseIndex(bits: u16, index: usize): usize?;
    fn bitAnd(bits: &mut u16, other_bits: u16);
    fn bitOr(bits: &mut u16, other_bits: u16);
    fn bitXor(bits: &mut u16, other_bits: u16);
    fn invert(bits: &mut u16);
    fn makeMask(shift: usize): u16;
    fn bitSize(): usize;
    fn toHex(allocator: std.mem.Allocator, bits: u16): ![]u8;
}

export class BitOpsU32 {
    fn get(bits: u32, index: usize): bool;
    fn set(bits: &mut u32, index: usize, value: bool): bool;
    fn len(bits: u32): usize;
    fn firstIndex(bits: u32): usize?;
    fn firstFalseIndex(bits: u32): usize?;
    fn lastIndex(bits: u32): usize?;
    fn lastFalseIndex(bits: u32): usize?;
    fn nextIndex(bits: u32, index: usize): usize?;
    fn nextFalseIndex(bits: u32, index: usize): usize?;
    fn prevIndex(bits: u32, index: usize): usize?;
    fn prevFalseIndex(bits: u32, index: usize): usize?;
    fn bitAnd(bits: &mut u32, other_bits: u32);
    fn bitOr(bits: &mut u32, other_bits: u32);
    fn bitXor(bits: &mut u32, other_bits: u32);
    fn invert(bits: &mut u32);
    fn makeMask(shift: usize): u32;
    fn bitSize(): usize;
    fn toHex(allocator: std.mem.Allocator, bits: u32): ![]u8;
}

export class BitOpsU64 {
    fn get(bits: u64, index: usize): bool;
    fn set(bits: &mut u64, index: usize, value: bool): bool;
    fn len(bits: u64): usize;
    fn firstIndex(bits: u64): usize?;
    fn firstFalseIndex(bits: u64): usize?;
    fn lastIndex(bits: u64): usize?;
    fn lastFalseIndex(bits: u64): usize?;
    fn nextIndex(bits: u64, index: usize): usize?;
    fn nextFalseIndex(bits: u64, index: usize): usize?;
    fn prevIndex(bits: u64, index: usize): usize?;
    fn prevFalseIndex(bits: u64, index: usize): usize?;
    fn bitAnd(bits: &mut u64, other_bits: u64);
    fn bitOr(bits: &mut u64, other_bits: u64);
    fn bitXor(bits: &mut u64, other_bits: u64);
    fn invert(bits: &mut u64);
    fn makeMask(shift: usize): u64;
    fn bitSize(): usize;
    fn toHex(allocator: std.mem.Allocator, bits: u64): ![]u8;
}

export class BitOpsU128 {
    fn get(bits: u128, index: usize): bool;
    fn set(bits: &mut u128, index: usize, value: bool): bool;
    fn len(bits: u128): usize;
    fn firstIndex(bits: u128): usize?;
    fn firstFalseIndex(bits: u128): usize?;
    fn lastIndex(bits: u128): usize?;
    fn lastFalseIndex(bits: u128): usize?;
    fn nextIndex(bits: u128, index: usize): usize?;
    fn nextFalseIndex(bits: u128, index: usize): usize?;
    fn prevIndex(bits: u128, index: usize): usize?;
    fn prevFalseIndex(bits: u128, index: usize): usize?;
    fn bitAnd(bits: &mut u128, other_bits: u128);
    fn bitOr(bits: &mut u128, other_bits: u128);
    fn bitXor(bits: &mut u128, other_bits: u128);
    fn invert(bits: &mut u128);
    fn makeMask(shift: usize): u128;
    fn bitSize(): usize;
    fn toHex(allocator: std.mem.Allocator, bits: u128): ![]u8;
}

export class BitOpsWords {
    fn get(words: &[]u128, index: usize): bool;
    fn set(words: []u128, index: usize, value: bool): bool;
    fn fillMask(words: []u128, shift: usize);
    fn len(words: &[]u128): usize;
    fn firstIndex(words: &[]u128): usize?;
    fn lastIndex(words: &[]u128): usize?;
    fn nextIndex(words: &[]u128, index: usize): usize?;
    fn prevIndex(words: &[]u128, index: usize): usize?;
    fn firstFalseIndex(words: &[]u128): usize?;
    fn lastFalseIndex(words: &[]u128): usize?;
    fn nextFalseIndex(words: &[]u128, index: usize): usize?;
    fn prevFalseIndex(words: &[]u128, index: usize): usize?;
    fn bitAnd(words: []u128, other_words: &[]u128);
    fn bitOr(words: []u128, other_words: &[]u128);
    fn bitXor(words: []u128, other_words: &[]u128);
    fn invert(words: []u128);
    fn toHex(allocator: std.mem.Allocator, words: &[]u128): ![]u8;
}

export class BitOpsBig2 {
    fn makeMask(shift: usize): [2]u128;
    fn bitSize(): usize;
}

export class BitOpsBig3 {
    fn makeMask(shift: usize): [3]u128;
    fn bitSize(): usize;
}

export class BitOpsBig4 {
    fn makeMask(shift: usize): [4]u128;
    fn bitSize(): usize;
}

export class BitOpsBig5 {
    fn makeMask(shift: usize): [5]u128;
    fn bitSize(): usize;
}

export class BitOpsBig6 {
    fn makeMask(shift: usize): [6]u128;
    fn bitSize(): usize;
}

export class BitOpsBig7 {
    fn makeMask(shift: usize): [7]u128;
    fn bitSize(): usize;
}

export class BitOpsBig8 {
    fn makeMask(shift: usize): [8]u128;
    fn bitSize(): usize;
}

export enum StoreKind {
    Bool,
    U8,
    U16,
    U32,
    U64,
    U128,
    U128x2,
    U128x3,
    U128x4,
    U128x5,
    U128x6,
    U128x7,
    U128x8
}

export class BitsImpl {
    value: usize,
    store_kind: StoreKind,
    store_bits: usize,
    store_bytes: usize,
    word_count: usize,
    fn forSize(size: usize): BitsImpl;
    fn correctedFirstFalse(raw: usize?): usize?;
    fn correctedNextFalse(raw: usize?): usize?;
}

export fn storeKindForSize(size: usize): StoreKind;
export fn storeBitSizeForKind(kind: StoreKind): usize;
export fn storeByteSizeForKind(kind: StoreKind): usize;
export fn wordCountForKind(kind: StoreKind): usize;
export enum BitmapOrdering {
    Less,
    Equal,
    Greater
}

export class M128i {
    lo: u64,
    hi: u64,
    fn fromU128(v: u128): M128i;
    fn toU128(): u128;
    fn eql(other: M128i): bool;
}

export class M256i {
    lanes: [4]u64,
    fn fromU128x2(v: [2]u128): M256i;
    fn toU128x2(): [2]u128;
    fn eql(other: M256i): bool;
}

export class Bitmap {
    size: usize,
    words: [8]u128,
    fn new(size: usize): Bitmap;
    fn mask(size: usize, bits: usize): Bitmap;
    fn fromU128(size: usize, val: u128): Bitmap;
    fn fromWords(size: usize, src: &[]u128): Bitmap;
    fn tryFromBytes(size: usize, bytes: &[]u8): Bitmap?;
    fn bitsMeta(): BitsImpl;
    fn writeBytes(out: []u8): usize;
    fn len(): usize;
    fn isEmpty(): bool;
    fn isFull(): bool;
    fn get(index: usize): bool;
    fn set(_: auto, index: usize, value: bool): bool;
    fn firstIndex(): usize?;
    fn lastIndex(): usize?;
    fn nextIndex(index: usize): usize?;
    fn prevIndex(index: usize): usize?;
    fn firstFalseIndex(): usize?;
    fn lastFalseIndex(): usize?;
    fn nextFalseIndex(index: usize): usize?;
    fn prevFalseIndex(index: usize): usize?;
    fn invert(_: auto);
    fn bitAnd(rhs: Bitmap): Bitmap;
    fn bitOr(rhs: Bitmap): Bitmap;
    fn bitXor(rhs: Bitmap): Bitmap;
    fn bitNot(): Bitmap;
    fn bitAndAssign(_: auto, rhs: Bitmap);
    fn bitOrAssign(_: auto, rhs: Bitmap);
    fn bitXorAssign(_: auto, rhs: Bitmap);
    fn eql(other: Bitmap): bool;
    fn cmp(other: Bitmap): BitmapOrdering;
    fn toHex(allocator: std.mem.Allocator): ![]u8;
    fn iter(): BitmapIter;
}

export class BitmapIter {
    head: usize?,
    tail: usize?,
    data: Bitmap,
    fn next(_: auto): usize?;
    fn nextBack(_: auto): usize?;
}

export class Bitmap1 {
    data: bool,
    fn new(): Bitmap1;
    fn mask(bits: usize): Bitmap1;
    fn fromValue(val: bool): Bitmap1;
    fn intoValue(): bool;
    fn len(): usize;
    fn isEmpty(): bool;
    fn isFull(): bool;
    fn get(index: usize): bool;
    fn set(_: auto, index: usize, value: bool): bool;
    fn firstIndex(): usize?;
    fn lastIndex(): usize?;
    fn firstFalseIndex(): usize?;
    fn lastFalseIndex(): usize?;
    fn nextIndex(index: usize): usize?;
    fn prevIndex(index: usize): usize?;
    fn nextFalseIndex(index: usize): usize?;
    fn prevFalseIndex(index: usize): usize?;
    fn invert(_: auto);
    fn bitAnd(rhs: Bitmap1): Bitmap1;
    fn bitOr(rhs: Bitmap1): Bitmap1;
    fn bitXor(rhs: Bitmap1): Bitmap1;
    fn bitNot(): Bitmap1;
    fn eql(other: Bitmap1): bool;
}

export class Bitmap8 {
    data: u8,
    fn new(): Bitmap8;
    fn mask(bits: usize): Bitmap8;
    fn fromValue(val: u8): Bitmap8;
    fn intoValue(): u8;
    fn len(): usize;
    fn isEmpty(): bool;
    fn isFull(): bool;
    fn get(index: usize): bool;
    fn set(_: auto, index: usize, value: bool): bool;
    fn firstIndex(): usize?;
    fn lastIndex(): usize?;
    fn firstFalseIndex(): usize?;
    fn lastFalseIndex(): usize?;
    fn nextIndex(index: usize): usize?;
    fn prevIndex(index: usize): usize?;
    fn nextFalseIndex(index: usize): usize?;
    fn prevFalseIndex(index: usize): usize?;
    fn invert(_: auto);
    fn bitAnd(rhs: Bitmap8): Bitmap8;
    fn bitOr(rhs: Bitmap8): Bitmap8;
    fn bitXor(rhs: Bitmap8): Bitmap8;
    fn bitNot(): Bitmap8;
    fn eql(other: Bitmap8): bool;
    fn toHex(allocator: std.mem.Allocator): ![]u8;
}

export class Bitmap16 {
    data: u16,
    fn new(): Bitmap16;
    fn mask(bits: usize): Bitmap16;
    fn fromValue(val: u16): Bitmap16;
    fn intoValue(): u16;
    fn len(): usize;
    fn isEmpty(): bool;
    fn isFull(): bool;
    fn get(index: usize): bool;
    fn set(_: auto, index: usize, value: bool): bool;
    fn firstIndex(): usize?;
    fn lastIndex(): usize?;
    fn firstFalseIndex(): usize?;
    fn lastFalseIndex(): usize?;
    fn nextIndex(index: usize): usize?;
    fn prevIndex(index: usize): usize?;
    fn nextFalseIndex(index: usize): usize?;
    fn prevFalseIndex(index: usize): usize?;
    fn invert(_: auto);
    fn bitAnd(rhs: Bitmap16): Bitmap16;
    fn bitOr(rhs: Bitmap16): Bitmap16;
    fn bitXor(rhs: Bitmap16): Bitmap16;
    fn bitNot(): Bitmap16;
    fn eql(other: Bitmap16): bool;
    fn toHex(allocator: std.mem.Allocator): ![]u8;
}

export class Bitmap32 {
    data: u32,
    fn new(): Bitmap32;
    fn mask(bits: usize): Bitmap32;
    fn fromValue(val: u32): Bitmap32;
    fn intoValue(): u32;
    fn len(): usize;
    fn isEmpty(): bool;
    fn isFull(): bool;
    fn get(index: usize): bool;
    fn set(_: auto, index: usize, value: bool): bool;
    fn firstIndex(): usize?;
    fn lastIndex(): usize?;
    fn firstFalseIndex(): usize?;
    fn lastFalseIndex(): usize?;
    fn nextIndex(index: usize): usize?;
    fn prevIndex(index: usize): usize?;
    fn nextFalseIndex(index: usize): usize?;
    fn prevFalseIndex(index: usize): usize?;
    fn invert(_: auto);
    fn bitAnd(rhs: Bitmap32): Bitmap32;
    fn bitOr(rhs: Bitmap32): Bitmap32;
    fn bitXor(rhs: Bitmap32): Bitmap32;
    fn bitNot(): Bitmap32;
    fn eql(other: Bitmap32): bool;
    fn toHex(allocator: std.mem.Allocator): ![]u8;
}

export class Bitmap64 {
    data: u64,
    fn new(): Bitmap64;
    fn mask(bits: usize): Bitmap64;
    fn fromValue(val: u64): Bitmap64;
    fn intoValue(): u64;
    fn len(): usize;
    fn isEmpty(): bool;
    fn isFull(): bool;
    fn get(index: usize): bool;
    fn set(_: auto, index: usize, value: bool): bool;
    fn firstIndex(): usize?;
    fn lastIndex(): usize?;
    fn firstFalseIndex(): usize?;
    fn lastFalseIndex(): usize?;
    fn nextIndex(index: usize): usize?;
    fn prevIndex(index: usize): usize?;
    fn nextFalseIndex(index: usize): usize?;
    fn prevFalseIndex(index: usize): usize?;
    fn invert(_: auto);
    fn bitAnd(rhs: Bitmap64): Bitmap64;
    fn bitOr(rhs: Bitmap64): Bitmap64;
    fn bitXor(rhs: Bitmap64): Bitmap64;
    fn bitNot(): Bitmap64;
    fn eql(other: Bitmap64): bool;
    fn toHex(allocator: std.mem.Allocator): ![]u8;
}

export class Bitmap128 {
    data: u128,
    fn new(): Bitmap128;
    fn mask(bits: usize): Bitmap128;
    fn fromValue(val: u128): Bitmap128;
    fn fromM128i(vec: M128i): Bitmap128;
    fn intoValue(): u128;
    fn loadM128i(): M128i;
    fn len(): usize;
    fn isEmpty(): bool;
    fn isFull(): bool;
    fn get(index: usize): bool;
    fn set(_: auto, index: usize, value: bool): bool;
    fn firstIndex(): usize?;
    fn lastIndex(): usize?;
    fn firstFalseIndex(): usize?;
    fn lastFalseIndex(): usize?;
    fn nextIndex(index: usize): usize?;
    fn prevIndex(index: usize): usize?;
    fn nextFalseIndex(index: usize): usize?;
    fn prevFalseIndex(index: usize): usize?;
    fn invert(_: auto);
    fn bitAnd(rhs: Bitmap128): Bitmap128;
    fn bitOr(rhs: Bitmap128): Bitmap128;
    fn bitXor(rhs: Bitmap128): Bitmap128;
    fn bitNot(): Bitmap128;
    fn eql(other: Bitmap128): bool;
    fn toHex(allocator: std.mem.Allocator): ![]u8;
}

export class Bitmap256 {
    data: [2]u128,
    fn new(): Bitmap256;
    fn mask(bits: usize): Bitmap256;
    fn fromValue(val: [2]u128): Bitmap256;
    fn fromM256i(vec: M256i): Bitmap256;
    fn intoValue(): [2]u128;
    fn loadM128i(): [2]M128i;
    fn loadM256i(): M256i;
    fn len(): usize;
    fn isEmpty(): bool;
    fn isFull(): bool;
    fn get(index: usize): bool;
    fn set(_: auto, index: usize, value: bool): bool;
    fn firstIndex(): usize?;
    fn lastIndex(): usize?;
    fn firstFalseIndex(): usize?;
    fn lastFalseIndex(): usize?;
    fn nextIndex(index: usize): usize?;
    fn prevIndex(index: usize): usize?;
    fn nextFalseIndex(index: usize): usize?;
    fn prevFalseIndex(index: usize): usize?;
    fn invert(_: auto);
    fn bitAnd(rhs: Bitmap256): Bitmap256;
    fn bitOr(rhs: Bitmap256): Bitmap256;
    fn bitXor(rhs: Bitmap256): Bitmap256;
    fn bitNot(): Bitmap256;
    fn eql(other: Bitmap256): bool;
    fn toHex(allocator: std.mem.Allocator): ![]u8;
}

export class Bitmap384 {
    data: [3]u128,
    fn new(): Bitmap384;
    fn mask(bits: usize): Bitmap384;
    fn fromValue(val: [3]u128): Bitmap384;
    fn intoValue(): [3]u128;
    fn len(): usize;
    fn isEmpty(): bool;
    fn isFull(): bool;
    fn get(index: usize): bool;
    fn set(_: auto, index: usize, value: bool): bool;
    fn firstIndex(): usize?;
    fn lastIndex(): usize?;
    fn firstFalseIndex(): usize?;
    fn lastFalseIndex(): usize?;
    fn nextIndex(index: usize): usize?;
    fn prevIndex(index: usize): usize?;
    fn nextFalseIndex(index: usize): usize?;
    fn prevFalseIndex(index: usize): usize?;
    fn invert(_: auto);
    fn eql(other: Bitmap384): bool;
    fn toHex(allocator: std.mem.Allocator): ![]u8;
}

export class Bitmap512 {
    data: [4]u128,
    fn new(): Bitmap512;
    fn mask(bits: usize): Bitmap512;
    fn fromValue(val: [4]u128): Bitmap512;
    fn intoValue(): [4]u128;
    fn loadM128i(): [4]M128i;
    fn loadM256i(): [2]M256i;
    fn len(): usize;
    fn isEmpty(): bool;
    fn isFull(): bool;
    fn get(index: usize): bool;
    fn set(_: auto, index: usize, value: bool): bool;
    fn firstIndex(): usize?;
    fn lastIndex(): usize?;
    fn firstFalseIndex(): usize?;
    fn lastFalseIndex(): usize?;
    fn nextIndex(index: usize): usize?;
    fn prevIndex(index: usize): usize?;
    fn nextFalseIndex(index: usize): usize?;
    fn prevFalseIndex(index: usize): usize?;
    fn invert(_: auto);
    fn eql(other: Bitmap512): bool;
    fn toHex(allocator: std.mem.Allocator): ![]u8;
}

export class Bitmap640 {
    data: [5]u128,
    fn new(): Bitmap640;
    fn mask(bits: usize): Bitmap640;
    fn fromValue(val: [5]u128): Bitmap640;
    fn intoValue(): [5]u128;
    fn len(): usize;
    fn isEmpty(): bool;
    fn isFull(): bool;
    fn get(index: usize): bool;
    fn set(_: auto, index: usize, value: bool): bool;
    fn firstIndex(): usize?;
    fn lastIndex(): usize?;
    fn firstFalseIndex(): usize?;
    fn lastFalseIndex(): usize?;
    fn nextIndex(index: usize): usize?;
    fn prevIndex(index: usize): usize?;
    fn nextFalseIndex(index: usize): usize?;
    fn prevFalseIndex(index: usize): usize?;
    fn invert(_: auto);
    fn toHex(allocator: std.mem.Allocator): ![]u8;
}

export class Bitmap768 {
    data: [6]u128,
    fn new(): Bitmap768;
    fn mask(bits: usize): Bitmap768;
    fn fromValue(val: [6]u128): Bitmap768;
    fn intoValue(): [6]u128;
    fn loadM128i(): [6]M128i;
    fn loadM256i(): [3]M256i;
    fn len(): usize;
    fn isEmpty(): bool;
    fn isFull(): bool;
    fn get(index: usize): bool;
    fn set(_: auto, index: usize, value: bool): bool;
    fn firstIndex(): usize?;
    fn lastIndex(): usize?;
    fn firstFalseIndex(): usize?;
    fn lastFalseIndex(): usize?;
    fn nextIndex(index: usize): usize?;
    fn prevIndex(index: usize): usize?;
    fn nextFalseIndex(index: usize): usize?;
    fn prevFalseIndex(index: usize): usize?;
    fn invert(_: auto);
    fn toHex(allocator: std.mem.Allocator): ![]u8;
}

export class Bitmap896 {
    data: [7]u128,
    fn new(): Bitmap896;
    fn mask(bits: usize): Bitmap896;
    fn fromValue(val: [7]u128): Bitmap896;
    fn intoValue(): [7]u128;
    fn len(): usize;
    fn isEmpty(): bool;
    fn isFull(): bool;
    fn get(index: usize): bool;
    fn set(_: auto, index: usize, value: bool): bool;
    fn firstIndex(): usize?;
    fn lastIndex(): usize?;
    fn firstFalseIndex(): usize?;
    fn lastFalseIndex(): usize?;
    fn nextIndex(index: usize): usize?;
    fn prevIndex(index: usize): usize?;
    fn nextFalseIndex(index: usize): usize?;
    fn prevFalseIndex(index: usize): usize?;
    fn invert(_: auto);
    fn toHex(allocator: std.mem.Allocator): ![]u8;
}

export class Bitmap1024 {
    data: [8]u128,
    fn new(): Bitmap1024;
    fn mask(bits: usize): Bitmap1024;
    fn fromValue(val: [8]u128): Bitmap1024;
    fn intoValue(): [8]u128;
    fn loadM128i(): [8]M128i;
    fn loadM256i(): [4]M256i;
    fn len(): usize;
    fn isEmpty(): bool;
    fn isFull(): bool;
    fn get(index: usize): bool;
    fn set(_: auto, index: usize, value: bool): bool;
    fn firstIndex(): usize?;
    fn lastIndex(): usize?;
    fn firstFalseIndex(): usize?;
    fn lastFalseIndex(): usize?;
    fn nextIndex(index: usize): usize?;
    fn prevIndex(index: usize): usize?;
    fn nextFalseIndex(index: usize): usize?;
    fn prevFalseIndex(index: usize): usize?;
    fn invert(_: auto);
    fn toHex(allocator: std.mem.Allocator): ![]u8;
}

