// Type definitions for CP

export enum MeaningKind {
    Whole,
    LeadSurrogate,
    TrailSurrogate,
    Prefix,
    Suffix
}

export class Meaning {
    kind: MeaningKind,
    scalar: u32,
    surrogate: u16,
    needed: usize,
    fn whole(ch: u32): Meaning;
    fn leadSurrogate(index: u16): Meaning;
    fn trailSurrogate(index: u16): Meaning;
    fn prefix(needed_bytes: usize): Meaning;
    fn suffix(): Meaning;
    fn isWhole(): bool;
    fn isLeadSurrogate(): bool;
    fn isTrailSurrogate(): bool;
    fn isPrefix(): bool;
    fn isSuffix(): bool;
    fn asChar(): u32?;
    fn surrogateCodeUnit(): u16?;
    fn eq(other: Meaning): bool;
}

export class Codepoint {
    bytes: &[]u8,
    rewind: usize,
    meaning: Meaning,
    fn eq(other: Codepoint): bool;
}

export enum ByteKind {
    Ascii,
    Start,
    Cont
}

export class ByteClass {
    kind: ByteKind,
    start_len: usize,
    fn classify(x: u8): ByteClass?;
}

export fn allCont(buf: &[]u8): bool;
export fn isValidUnicodeScalar(n: u32): bool;
export fn decode(buf: &[]u8): Meaning?;
export fn classify(buf: &[]u8, idx: usize): Codepoint?;
