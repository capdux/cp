// Type definitions for CP

import { Vec } from "cap:collections";
export enum Ordering {
    Less,
    Equal,
    Greater
}

export trait Hasher {
    fn finish(): u64;
    fn write(_: auto, bytes: &[]u8);
    fn writeU8(_: auto, byte: u8);
}

export class Fnv1aHasher {
    state: u64,
    fn init(): Fnv1aHasher;
    fn finish(): u64;
    fn writeU8(_: auto, byte: u8);
    fn write(_: auto, bytes: &[]u8);
}

export fn toAsciiLowercaseByte(b: u8): u8;
export fn toAsciiUppercaseByte(b: u8): u8;
export fn eqBytesIgnoreAsciiCase(a: &[]u8, b: &[]u8): bool;
export fn cmpBytesIgnoreAsciiCase(a: &[]u8, b: &[]u8): Ordering;
export fn hashBytesIgnoreAsciiCase(bytes: &[]u8): u64;
export fn eq(s1: string, s2: string): bool;
export trait AsUncased {
    fn asUncased(): UncasedStr;
}

export class UncasedStr {
    raw: string,
    fn init(s: string): UncasedStr;
    fn fromStr(s: string): UncasedStr;
    fn asStr(): string;
    fn asBytes(): &[]u8;
    fn len(): usize;
    fn isEmpty(): bool;
    fn startsWith(prefix: string): bool;
    fn endsWith(suffix: string): bool;
    fn slice(start: usize, end: usize): UncasedStr;
    fn sliceFrom(start: usize): UncasedStr;
    fn sliceTo(end: usize): UncasedStr;
    fn equals(other: UncasedStr): bool;
    fn eqStr(other: string): bool;
    fn cmp(other: UncasedStr): Ordering;
    fn cmpStr(other: string): Ordering;
    fn lt(other: UncasedStr): bool;
    fn le(other: UncasedStr): bool;
    fn gt(other: UncasedStr): bool;
    fn ge(other: UncasedStr): bool;
    fn hashWith(hasher: &mut Fnv1aHasher);
    fn hashValue(): u64;
    fn intoUncased(): Uncased;
    fn toOwned(): Uncased;
    fn asUncased(): UncasedStr;
}

export enum UncasedStorage {
    Borrowed,
    Owned
}

export class Uncased {
    storage: UncasedStorage,
    borrowed_data: string,
    owned_buf: []u8,
    fn init(s: string): Uncased;
    fn fromBorrowed(s: string): Uncased;
    fn fromOwned(s: string): Uncased;
    fn fromOwnedVec(buf: []u8): Uncased;
    fn empty(): Uncased;
    fn deinit(_: auto);
    fn isBorrowed(): bool;
    fn isOwned(): bool;
    fn asStr(): string;
    fn asBytes(): &[]u8;
    fn asUncasedStr(): UncasedStr;
    fn len(): usize;
    fn isEmpty(): bool;
    fn startsWith(prefix: string): bool;
    fn endsWith(suffix: string): bool;
    fn slice(start: usize, end: usize): UncasedStr;
    fn intoOwned(): Uncased;
    fn intoString(): []u8;
    fn clone(): Uncased;
    fn equals(other: Uncased): bool;
    fn eqUncasedStr(other: UncasedStr): bool;
    fn eqStr(other: string): bool;
    fn cmp(other: Uncased): Ordering;
    fn cmpUncasedStr(other: UncasedStr): Ordering;
    fn cmpStr(other: string): Ordering;
    fn lt(other: Uncased): bool;
    fn le(other: Uncased): bool;
    fn gt(other: Uncased): bool;
    fn ge(other: Uncased): bool;
    fn hashWith(hasher: &mut Fnv1aHasher);
    fn hashValue(): u64;
    fn asUncased(): UncasedStr;
}

export fn serializeUncasedStr(s: UncasedStr): string;
export fn deserializeUncasedStr(s: string): UncasedStr;
export fn serializeUncased(s: Uncased): string;
export fn deserializeUncased(s: string): Uncased;
