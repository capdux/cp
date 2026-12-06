// Type definitions for CP

export enum Ordering {
    Less,
    Equal,
    Greater
}

export enum Type {
    Icann,
    Private
}

export fn typeOptEq(a: Type?, b: Type?): bool;
export fn stripDot(bytes: &[]u8): &[]u8;
export fn endsWithDot(bytes: &[]u8): bool;
export fn bytesEq(a: &[]u8, b: &[]u8): bool;
export fn bytesCmp(a: &[]u8, b: &[]u8): Ordering;
export fn fnv1aHash(bytes: &[]u8): u64;
export class ReverseLabelIter {
    data: &[]u8,
    end: usize,
    done: bool,
    fn init(name: &[]u8): ReverseLabelIter;
    fn next(_: auto): (&[]u8)?;
}

export class Info {
    len: usize,
    typ: Type?,
    fn init(len: usize, typ: Type?): Info;
    fn eq(other: Info): bool;
}

export class Suffix {
    bytes: &[]u8,
    fqdn: bool,
    kind: Type?,
    fn new(bytes: &[]u8, typ_val: Type?): Suffix;
    fn asBytes(): &[]u8;
    fn isFqdn(): bool;
    fn typ(): Type?;
    fn trim(): Suffix;
    fn isKnown(): bool;
    fn eq(other: Suffix): bool;
    fn eqBytes(other: &[]u8): bool;
    fn eqStr(other: string): bool;
    fn cmp(other: Suffix): Ordering;
    fn hash(): u64;
}

export class Domain {
    bytes: &[]u8,
    pub_suffix: Suffix,
    fn new(bytes: &[]u8, suf: Suffix): Domain;
    fn asBytes(): &[]u8;
    fn suffix(): Suffix;
    fn trim(): Domain;
    fn eq(other: Domain): bool;
    fn eqBytes(other: &[]u8): bool;
    fn eqStr(other: string): bool;
    fn cmp(other: Domain): Ordering;
    fn hash(): u64;
}

export trait List {
    fn find(labels: &mut ReverseLabelIter): Info;
    fn suffix(name: &[]u8): Suffix?;
    fn domain(name: &[]u8): Domain?;
}

