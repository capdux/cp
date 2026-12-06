// Type definitions for CP

export enum Prefix {
    Kilo = 0,
    Mega = 1,
    Giga = 2,
    Tera = 3,
    Peta = 4,
    Exa = 5,
    Zetta = 6,
    Yotta = 7,
    Kibi = 8,
    Mebi = 9,
    Gibi = 10,
    Tebi = 11,
    Pebi = 12,
    Exbi = 13,
    Zebi = 14,
    Yobi = 15
}

export fn prefixUpper(p: Prefix): string;
export fn prefixCaps(p: Prefix): string;
export fn prefixLower(p: Prefix): string;
export fn prefixSymbol(p: Prefix): string;
export fn prefixIsBinary(p: Prefix): bool;
export fn prefixIsDecimal(p: Prefix): bool;
export fn prefixMultiplier(p: Prefix): f64;
export trait Amounts {
    fn num1000(): f64;
    fn num1024(): f64;
    fn isNegative(): bool;
}

export class AmountF64 {
    value: f64,
    fn num1000(): f64;
    fn num1024(): f64;
    fn isNegative(): bool;
}

export class AmountF32 {
    value: f32,
    fn num1000(): f64;
    fn num1024(): f64;
    fn isNegative(): bool;
}

export fn isSignNegativeF64(x: f64): bool;
export fn isSignNegativeF32(x: f32): bool;
export enum NumberPrefixKind {
    Standalone = 0,
    Prefixed = 1
}

export class NumberPrefix {
    kind: NumberPrefixKind,
    prefix: Prefix?,
    value: f64,
    fn standalone(amount: f64): NumberPrefix;
    fn prefixed(p: Prefix, amount: f64): NumberPrefix;
    fn decimal(amount: f64): NumberPrefix;
    fn binary(amount: f64): NumberPrefix;
    fn fromStr(s: string): NumberPrefixParseResult;
    fn isStandalone(): bool;
    fn isPrefixed(): bool;
    fn symbol(): string;
    fn lower(): string;
    fn caps(): string;
    fn upper(): string;
    fn rawValue(): f64;
    fn eq(other: NumberPrefix): bool;
}

export class NumberPrefixF32 {
    kind: NumberPrefixKind,
    prefix: Prefix?,
    value: f32,
    fn standalone(amount: f32): NumberPrefixF32;
    fn prefixed(p: Prefix, amount: f32): NumberPrefixF32;
    fn decimal(amount: f32): NumberPrefixF32;
    fn binary(amount: f32): NumberPrefixF32;
    fn isStandalone(): bool;
    fn isPrefixed(): bool;
}

export fn formatNumberF64(raw_amount: f64, kilo: f64, prefixes: [8]Prefix): NumberPrefix;
export fn formatNumberF32(raw_amount: f32, kilo: f32, prefixes: [8]Prefix): NumberPrefixF32;
export class NumberPrefixParseError {
    code: u8,
    fn message(): string;
    fn toString(): string;
}

export class NumberPrefixParseResult {
    ok: bool,
    value: NumberPrefix,
    err: NumberPrefixParseError?,
    fn isOk(): bool;
    fn isErr(): bool;
}

export fn isAsciiSpace(b: u8): bool;
export fn isPrefixStartChar(b: u8): bool;
export fn isUnitChar(b: u8): bool;
export fn trimAscii(s: &[]u8): &[]u8;
export fn trimUnits(s: &[]u8): &[]u8;
export fn sliceEq(a: &[]u8, b: string): bool;
export fn parseFloatF64(raw: &[]u8): f64?;
export fn parseNumberPrefix(s: string): NumberPrefixParseResult;
