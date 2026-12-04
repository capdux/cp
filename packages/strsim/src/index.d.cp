// Type definitions for CP

export fn strsimHasStd(): bool;
export fn strsimHasStd(): bool;
export fn ssmMin2(a: usize, b: usize): usize;
export fn ssmMax2(a: usize, b: usize): usize;
export fn ssmMin3(a: usize, b: usize, c: usize): usize;
export fn ssmMin4(a: usize, b: usize, c: usize, d: usize): usize;
export fn ssmMin2Isize(a: isize, b: isize): isize;
export fn ssmMin3Isize(a: isize, b: isize, c: isize): isize;
export fn ssmAbsF64(x: f64): f64;
export fn hamming(a: string, b: string): usize?;
export fn levenshtein(a: string, b: string): usize;
export fn osaDistance(a: string, b: string): usize;
export fn normalizedLevenshteinBps(a: string, b: string): u32;
export fn jaroBps(a: string, b: string): u32;
export fn jaroWinklerBps(a: string, b: string): u32;
export fn sorensenDiceBps(a: string, b: string): u32;
export trait Default {
    fn default(): Self;
}

export trait Display {
    fn fmt(): string;
}

export trait StdError {
    fn description(): string;
}

export enum StrSimError {
    DifferentLengthArgs = 0
}

export class HammingResult {
    is_ok: bool,
    value: usize,
    err: StrSimError,
    fn ok(dist: usize): HammingResult;
    fn fail(e: StrSimError): HammingResult;
    fn isOk(): bool;
    fn isErr(): bool;
    fn unwrapOr(fallback: usize): usize;
}

export class Utf8Chars {
    data: string,
    pos: usize,
    fn init(s: string): Utf8Chars;
    fn next(_: auto): u32?;
    fn count(): usize;
    fn skip(_: auto, n: usize);
}

export fn decodeUtf8Chars(s: string, out: []u32): usize;
export fn utf8CharCount(s: string): usize;
export fn isUnicodeWhitespace(cp: u32): bool;
export class Bigram {
    first: u32,
    second: u32,
}

export class BigramsIter {
    first_iter: Utf8Chars,
    second_iter: Utf8Chars,
    fn init(s: string): BigramsIter;
    fn next(_: auto): Bigram?;
}

export fn bigrams(s: string): BigramsIter;
export fn generic_hamming(a: &[]T, b: &[]T): HammingResult;
export fn genericHamming(a: &[]T, b: &[]T): HammingResult;
export fn hammingUtf8(a: string, b: string): HammingResult;
export fn generic_jaro(a: &[]T, b: &[]T): f64;
export fn genericJaro(a: &[]T, b: &[]T): f64;
export fn jaro(a: string, b: string): f64;
export fn generic_jaro_winkler(a: &[]T, b: &[]T): f64;
export fn genericJaroWinkler(a: &[]T, b: &[]T): f64;
export fn jaro_winkler(a: string, b: string): f64;
export fn jaroWinkler(a: string, b: string): f64;
export fn generic_levenshtein(a: &[]T, b: &[]T): usize;
export fn genericLevenshtein(a: &[]T, b: &[]T): usize;
export fn levenshteinUtf8(a: string, b: string): usize;
export fn normalized_levenshtein(a: string, b: string): f64;
export fn normalizedLevenshtein(a: string, b: string): f64;
export fn generic_osa_distance(a: &[]T, b: &[]T): usize;
export fn osa_distance(a: string, b: string): usize;
export class RowId {
    val: isize,
    fn empty(): RowId;
    fn isEmpty(): bool;
}

export class GrowingHashmapMapElemChar {
    key: u32,
    value: RowId,
    fn empty(): GrowingHashmapMapElemChar;
}

export class GrowingHashmapChar {
    used: i32,
    fill: i32,
    mask: i32,
    allocated: bool,
    slots: [256]GrowingHashmapMapElemChar,
    fn init(): GrowingHashmapChar;
    fn allocate(_: auto);
    fn lookup(key: u32): usize;
    fn get(key: u32): RowId;
    fn grow(_: auto, min_used: i32);
    fn set(_: auto, key: u32, val: RowId);
}

export class HybridGrowingHashmapChar {
    map: GrowingHashmapChar,
    extended_ascii: [256]RowId,
    fn init(): HybridGrowingHashmapChar;
    fn get(key: u32): RowId;
    fn set(_: auto, key: u32, val: RowId);
}

export fn flatIndex(i: usize, j: usize, width: usize): usize;
export fn damerauLevenshteinImpl(s1: &[]u32, s2: &[]u32): usize;
export fn generic_damerau_levenshtein(a_elems: &[]T, b_elems: &[]T): usize;
export fn genericDamerauLevenshtein(a_elems: &[]T, b_elems: &[]T): usize;
export fn damerau_levenshtein(a: string, b: string): usize;
export fn damerauLevenshtein(a: string, b: string): usize;
export fn normalized_damerau_levenshtein(a: string, b: string): f64;
export fn normalizedDamerauLevenshtein(a: string, b: string): f64;
export fn filterNonWhitespaceChars(s: string, out: []u32): usize;
export fn sorensen_dice(a: string, b: string): f64;
export fn sorensenDice(a: string, b: string): f64;
export fn withinDelta(actual: f64, expected: f64, delta: f64): bool;
export fn withinDefaultDelta(actual: f64, expected: f64): bool;
export fn assertDelta(actual: f64, expected: f64, delta: f64): bool;
export fn assertDeltaDefault(actual: f64, expected: f64): bool;
