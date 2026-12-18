// virtue/src/error.cp — Error types and Result wrapper for virtue parser & generator.
// Ported 1:1 from crates.io/virtue@0.0.19 (`src/error.rs`, `src/lib.rs`).

import { CpVec } from "cap:col";

pub enum VirtueErrorKind {
    InvalidRustSyntax,
    ExpectedIdent,
    ExpectedPunct,
    ExpectedGroup,
    ExpectedLiteral,
    UnexpectedEndOfStream,
    UnexpectedToken,
    Custom,
    PushParseError,
    UnsupportedConstruct,
}

pub struct VirtueError {
    kind: VirtueErrorKind = VirtueErrorKind.Custom;
    expected: []const u8 = "";
    found: []const u8 = "";
    message: []const u8 = "";
    line: usize = 0;
    col: usize = 0;

    pub static fn invalidSyntax(expected: []const u8, found: []const u8): VirtueError {
        return VirtueError{
            kind: VirtueErrorKind.InvalidRustSyntax,
            expected: expected,
            found: found,
            message: "invalid syntax",
        };
    }

    pub static fn expectedIdent(found: []const u8): VirtueError {
        return VirtueError{
            kind: VirtueErrorKind.ExpectedIdent,
            expected: "identifier",
            found: found,
            message: "expected identifier",
        };
    }

    pub static fn expectedPunct(expected_ch: []const u8, found: []const u8): VirtueError {
        return VirtueError{
            kind: VirtueErrorKind.ExpectedPunct,
            expected: expected_ch,
            found: found,
            message: "expected punctuation",
        };
    }

    pub static fn expectedGroup(expected_delim: []const u8, found: []const u8): VirtueError {
        return VirtueError{
            kind: VirtueErrorKind.ExpectedGroup,
            expected: expected_delim,
            found: found,
            message: "expected delimited group",
        };
    }

    pub static fn expectedLiteral(found: []const u8): VirtueError {
        return VirtueError{
            kind: VirtueErrorKind.ExpectedLiteral,
            expected: "literal",
            found: found,
            message: "expected literal",
        };
    }

    pub static fn unexpectedEof(expected: []const u8): VirtueError {
        return VirtueError{
            kind: VirtueErrorKind.UnexpectedEndOfStream,
            expected: expected,
            found: "<eof>",
            message: "unexpected end of token stream",
        };
    }

    pub static fn unexpectedToken(found: []const u8, expected: []const u8): VirtueError {
        return VirtueError{
            kind: VirtueErrorKind.UnexpectedToken,
            expected: expected,
            found: found,
            message: "unexpected token",
        };
    }

    pub static fn custom(msg: []const u8): VirtueError {
        return VirtueError{
            kind: VirtueErrorKind.Custom,
            message: msg,
        };
    }

    pub static fn customAt(msg: []const u8, line: usize, col: usize): VirtueError {
        return VirtueError{
            kind: VirtueErrorKind.Custom,
            message: msg,
            line: line,
            col: col,
        };
    }

    pub static fn pushParse(msg: []const u8): VirtueError {
        return VirtueError{
            kind: VirtueErrorKind.PushParseError,
            message: msg,
        };
    }

    pub static fn unsupported(msg: []const u8): VirtueError {
        return VirtueError{
            kind: VirtueErrorKind.UnsupportedConstruct,
            message: msg,
        };
    }

    pub fn isEof(): bool {
        return _.kind == VirtueErrorKind.UnexpectedEndOfStream;
    }

    pub fn isSyntax(): bool {
        return _.kind == VirtueErrorKind.InvalidRustSyntax;
    }

    pub fn formatInto(out: *CpVec<u8>) {
        appendStr(out, _.message);
        if (_.expected.len > 0) {
            appendStr(out, ": expected ");
            appendStr(out, _.expected);
        }
        if (_.found.len > 0) {
            appendStr(out, ", found ");
            appendStr(out, _.found);
        }
    }
}

pub struct VirtueResult<T> {
    ok: bool = false;
    value: T = undefined;
    err: VirtueError = VirtueError{};

    pub static fn success(v: T): VirtueResult<T> {
        return VirtueResult<T>{ ok: true, value: v, err: VirtueError{} };
    }

    pub static fn fail(e: VirtueError): VirtueResult<T> {
        return VirtueResult<T>{ ok: false, value: undefined, err: e };
    }

    pub fn isOk(): bool {
        return _.ok;
    }

    pub fn isErr(): bool {
        return !_.ok;
    }
}

pub fn strEq(a: []const u8, b: []const u8): bool {
    if (a.len != b.len) {
        return false;
    }
    let i: usize = 0;
    while (i < a.len) {
        if (a[i] != b[i]) {
            return false;
        }
        i += 1;
    }
    return true;
}

pub fn strStartsWith(s: []const u8, prefix: []const u8): bool {
    if (prefix.len > s.len) {
        return false;
    }
    return strEq(s[0 .. prefix.len], prefix);
}

pub fn appendStr(out: *CpVec<u8>, s: []const u8) {
    let i: usize = 0;
    while (i < s.len) {
        out.push(s[i]);
        i += 1;
    }
}

pub fn appendUsize(out: *CpVec<u8>, val: usize) {
    if (val == 0) {
        out.push('0');
        return;
    }
    let tmp: [24]u8 = [0; 24];
    let n: usize = 0;
    let v = val;
    while (v > 0) {
        tmp[n] = u8((v % 10) + 48);
        v = v / 10;
        n += 1;
    }
    let i = n;
    while (i > 0) {
        i -= 1;
        out.push(tmp[i]);
    }
}

pub fn appendI64(out: *CpVec<u8>, val: i64) {
    if (val < 0) {
        out.push('-');
        if (val == -9223372036854775808) {
            appendStr(out, "9223372036854775808");
            return;
        }
        appendUsize(out, usize(-val));
        return;
    }
    appendUsize(out, usize(val));
}

pub fn parseUsizeDecimal(s: []const u8): usize? {
    if (s.len == 0) {
        return null;
    }
    let acc: usize = 0;
    let i: usize = 0;
    while (i < s.len) {
        const c = s[i];
        if (c == '_') {
            i += 1;
            continue;
        }
        if (c < '0' || c > '9') {
            return null;
        }
        acc = acc * 10 + usize(c - '0');
        i += 1;
    }
    return acc;
}
