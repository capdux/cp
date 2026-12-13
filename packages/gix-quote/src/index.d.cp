// Type definitions for CP

export fn single(value: &[]u8): []u8;
export fn forDisplay(input: &[]u8, scratch: &mut []u8): &[]u8;
export fn for_display(input: &[]u8, scratch: &mut []u8): &[]u8;
export class QuoteCow {
    is_owned: bool,
    borrowed: &[]u8,
    owned: []u8,
    fn fromBorrowed(slice: &[]u8): QuoteCow;
    fn fromOwned(buf: []u8): QuoteCow;
    fn asSlice(): &[]u8;
    fn isBorrowed(): bool;
    fn isOwned(): bool;
    fn deinit(_: auto);
}

export enum UndoErrorKind {
    None,
    InputTooShort,
    UnexpectedEndOfInput,
    InvalidOctalEscape,
    InvalidEscapedValue,
    MissingClosingQuote
}

export class UndoError {
    kind: UndoErrorKind,
    message: string,
    input: &[]u8,
    invalid_byte: u8,
    fn none(): UndoError;
    fn create(kind: UndoErrorKind, message: string, input: &[]u8, invalid_byte: u8): UndoError;
}

export class UndoResult {
    ok: bool,
    value: QuoteCow,
    consumed: usize,
    err: UndoError,
    fn fromOk(value: QuoteCow, consumed: usize): UndoResult;
    fn fromErr(err: UndoError): UndoResult;
    fn isOk(): bool;
    fn isErr(): bool;
    fn deinit(_: auto);
}

export fn quote(input: &[]u8): QuoteCow;
export fn undo(input: &[]u8): UndoResult;
