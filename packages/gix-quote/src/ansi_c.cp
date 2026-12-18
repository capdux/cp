const std = @import("std");
import { CpVec } from "cap:col";

pub struct QuoteCow {
    pub is_owned: bool;
    pub borrowed: []const u8;
    pub owned: CpVec<u8>;

    pub static fn fromBorrowed(slice: []const u8): QuoteCow { return QuoteCow{ is_owned: false, borrowed: slice, owned: .{} }; }
    pub static fn fromOwned(buf: CpVec<u8>): QuoteCow { return QuoteCow{ is_owned: true, borrowed: "", owned: buf }; }
    pub fn asSlice(): []const u8 { return if (_.is_owned) _.owned.asSlice() else _.borrowed; }
    pub fn isBorrowed(): bool { return !_.is_owned; }
    pub fn isOwned(): bool { return _.is_owned; }
    pub fn deinit(*_) { _.owned.deinit(); }
}

pub enum UndoErrorKind {
    None,
    InputTooShort,
    UnexpectedEndOfInput,
    InvalidOctalEscape,
    InvalidEscapedValue,
    MissingClosingQuote,
}

pub struct UndoError {
    pub kind: UndoErrorKind;
    pub message: string;
    pub input: []const u8;
    pub invalid_byte: u8;

    pub static fn none(): UndoError { return UndoError{ kind: UndoErrorKind.None, message: "", input: "", invalid_byte: 0 }; }
    pub static fn create(kind: UndoErrorKind, message: string, input: []const u8, invalid_byte: u8): UndoError {
        return UndoError{ kind: kind, message: message, input: input, invalid_byte: invalid_byte };
    }
}

pub struct UndoResult {
    pub ok: bool;
    pub value: QuoteCow;
    pub consumed: usize;
    pub err: UndoError;

    pub static fn fromOk(value: QuoteCow, consumed: usize): UndoResult {
        return UndoResult{ ok: true, value: value, consumed: consumed, err: UndoError.none() };
    }
    pub static fn fromErr(err: UndoError): UndoResult {
        return UndoResult{ ok: false, value: QuoteCow.fromBorrowed(""), consumed: 0, err: err };
    }
    pub fn isOk(): bool { return _.ok; }
    pub fn isErr(): bool { return !_.ok; }
    pub fn deinit(*_) { _.value.deinit(); }
}

fn appendBytes(out: *CpVec<u8>, bytes: []const u8) {
    for (b of bytes) out.push(b);
}

fn parseOctalByte(d0: u8, d1: u8, d2: u8): u8? {
    if (d0 < '0' || d0 > '7' || d1 < '0' || d1 > '7' || d2 < '0' || d2 > '7') return null;
    const total: u16 = (@as(u16, d0 - '0') * 64) + (@as(u16, d1 - '0') * 8) + @as(u16, d2 - '0');
    if (total > 255) return null;
    return @as(u8, @intCast(total));
}

pub fn quote(input: []const u8): QuoteCow {
    let allSafe = true;
    for (b of input) {
        if (!(b >= ' ' && b <= '~' && b != '"' && b != '\\')) { allSafe = false; break; }
    }
    if (allSafe) return QuoteCow.fromBorrowed(input);

    let out: CpVec<u8> = CpVec<u8>.new();
    out.push('"');
    for (b of input) {
        switch (b) {
            7 => appendBytes(&out, "\\a"),
            8 => appendBytes(&out, "\\b"),
            '\t' => appendBytes(&out, "\\t"),
            '\n' => appendBytes(&out, "\\n"),
            11 => appendBytes(&out, "\\v"),
            12 => appendBytes(&out, "\\f"),
            '\r' => appendBytes(&out, "\\r"),
            '"' => appendBytes(&out, "\\\""),
            '\\' => appendBytes(&out, "\\\\"),
            0x20...0x21, 0x23...0x5b, 0x5d...0x7e => out.push(b),
            else => {
                out.push('\\');
                out.push('0' + ((b >> 6) & 0x03));
                out.push('0' + ((b >> 3) & 0x07));
                out.push('0' + (b & 0x07));
            },
        }
    }
    out.push('"');
    return QuoteCow.fromOwned(out);
}

fn undoFail(out: *CpVec<u8>, kind: UndoErrorKind, msg: string, input: []const u8, bad: u8): UndoResult {
    out.deinit();
    return UndoResult.fromErr(UndoError.create(kind, msg, input, bad));
}

pub fn undo(input: []const u8): UndoResult {
    if (input.len == 0 || input[0] != '"') return UndoResult.fromOk(QuoteCow.fromBorrowed(input), input.len);
    if (input.len < 2) return UndoResult.fromErr(UndoError.create(UndoErrorKind.InputTooShort, "Input must be surrounded by double quotes", input, 0));

    let remaining = input[1..];
    let consumed: usize = 1;
    let out: CpVec<u8> = CpVec<u8>.new();

    while (true) {
        const position = std.mem.indexOfAny(u8, remaining, "\"\\") ?? return undoFail(&out, UndoErrorKind.MissingClosingQuote, "Missing closing quote in quoted string", input, 0);
        appendBytes(&out, remaining[0..position]);
        consumed += position + 1;
        if (remaining[position] == '"') break;
        if (position + 1 >= remaining.len) return undoFail(&out, UndoErrorKind.UnexpectedEndOfInput, "Unexpected end of input", remaining, 0);
        remaining = remaining[(position + 1)..];
        const next = remaining[0];
        remaining = remaining[1..];
        consumed += 1;
        switch (next) {
            'n' => out.push('\n'),
            'r' => out.push('\r'),
            't' => out.push('\t'),
            'a' => out.push(7),
            'b' => out.push(8),
            'v' => out.push(0x0b),
            'f' => out.push(0x0c),
            '"' => out.push('"'),
            '\\' => out.push('\\'),
            '0'...'3' => {
                if (remaining.len < 2) return undoFail(&out, UndoErrorKind.UnexpectedEndOfInput, "Unexpected end of input when fetching two more octal bytes", remaining, 0);
                const byteVal = parseOctalByte(next, remaining[0], remaining[1]) ?? return undoFail(&out, UndoErrorKind.InvalidOctalEscape, "Invalid octal escape value", input, next);
                out.push(byteVal);
                remaining = remaining[2..];
                consumed += 2;
            },
            else => return undoFail(&out, UndoErrorKind.InvalidEscapedValue, "Invalid escaped value", input, next),
        }
    }
    return UndoResult.fromOk(QuoteCow.fromOwned(out), consumed);
}
