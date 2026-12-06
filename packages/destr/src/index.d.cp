// Type definitions for CP

export error DestrError { InvalidJson, PossiblePrototypePollution, OutOfMemory }

export class DestrOptions {
    strict: bool,
}

export enum DestrKind {
    Null,
    Undefined,
    Bool,
    Number,
    String,
    Json
}

export class DestrValue {
    kind: DestrKind,
    bool_val: bool,
    number_val: f64,
    string_val: &[]u8,
    json_parsed: std.json.Parsed(std.json.Value)?,
    dropped_keys: usize,
    fn deinit(_: auto);
    fn isNull(): bool;
    fn isUndefined(): bool;
    fn isBool(): bool;
    fn isNumber(): bool;
    fn isString(): bool;
    fn isJson(): bool;
    fn asBool(): bool?;
    fn asNumber(): f64?;
    fn asString(): (&[]u8)?;
    fn asJson(): std.json.Value?;
}

export fn isAsciiSpace(c: u8): bool;
export fn isAsciiDigit(c: u8): bool;
export fn toLowerAscii(c: u8): u8;
export fn eqlIgnoreCaseAscii(a: &[]u8, b: &[]u8): bool;
export fn matchKeyChar(s: &[]u8, pos: usize, expected: u8): usize?;
export fn hexVal(c: u8): u8?;
export fn containsSuspectKey(value: &[]u8, target: &[]u8): bool;
export fn isSuspectProto(value: &[]u8): bool;
export fn isSuspectConstructor(value: &[]u8): bool;
export fn hasJsonSignature(value: &[]u8): bool;
export fn shouldDropKey(key: &[]u8, value: std.json.Value): bool;
export fn sanitizeJsonValue(val: &mut std.json.Value): usize;
export fn destr(allocator: std.mem.Allocator, value: &[]u8, options: DestrOptions): DestrValue ! DestrError;
export fn safeDestr(allocator: std.mem.Allocator, value: &[]u8, options: DestrOptions): DestrValue ! DestrError;
