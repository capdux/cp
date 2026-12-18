// askama/src/error.cp — Askama error types, Result wrapper, and low-level string/number formatting helpers.
// Ported 1:1 from crates.io/askama@0.16.1 (`src/error.rs`).

import { CpVec } from "cap:collections";

pub enum AskamaErrorKind {
    Fmt,
    Custom,
    KeyMissing,
    ValueTypeMismatch,
    ParseError,
    UnknownFilter,
    InvalidFilterArgs,
    DivisionByZero,
    IndexOutOfBounds,
    UnclosedTag,
    UnexpectedTag,
}

pub struct AskamaError {
    kind: AskamaErrorKind = AskamaErrorKind.Custom;
    message: []const u8 = "";
    key: []const u8 = "";
    position: usize = 0;

    pub static fn fmt(): AskamaError {
        return AskamaError{ kind: AskamaErrorKind.Fmt, message: "formatting error" };
    }

    pub static fn custom(msg: []const u8): AskamaError {
        return AskamaError{ kind: AskamaErrorKind.Custom, message: msg };
    }

    pub static fn keyMissing(key: []const u8): AskamaError {
        return AskamaError{
            kind: AskamaErrorKind.KeyMissing,
            message: "missing template context key",
            key: key,
        };
    }

    pub static fn valueTypeMismatch(key: []const u8): AskamaError {
        return AskamaError{
            kind: AskamaErrorKind.ValueTypeMismatch,
            message: "value type mismatch",
            key: key,
        };
    }

    pub static fn parseError(msg: []const u8, pos: usize): AskamaError {
        return AskamaError{
            kind: AskamaErrorKind.ParseError,
            message: msg,
            position: pos,
        };
    }

    pub static fn unknownFilter(name: []const u8): AskamaError {
        return AskamaError{
            kind: AskamaErrorKind.UnknownFilter,
            message: "unknown filter",
            key: name,
        };
    }

    pub static fn invalidFilterArgs(name: []const u8): AskamaError {
        return AskamaError{
            kind: AskamaErrorKind.InvalidFilterArgs,
            message: "invalid filter arguments",
            key: name,
        };
    }

    pub static fn unclosedTag(pos: usize): AskamaError {
        return AskamaError{
            kind: AskamaErrorKind.UnclosedTag,
            message: "unclosed template tag",
            position: pos,
        };
    }

    pub static fn unexpectedTag(tag: []const u8, pos: usize): AskamaError {
        return AskamaError{
            kind: AskamaErrorKind.UnexpectedTag,
            message: "unexpected template tag",
            key: tag,
            position: pos,
        };
    }

    pub fn isFmt(): bool {
        return _.kind == AskamaErrorKind.Fmt;
    }

    pub fn isKeyMissing(): bool {
        return _.kind == AskamaErrorKind.KeyMissing;
    }

    pub fn isParseError(): bool {
        return _.kind == AskamaErrorKind.ParseError;
    }

    pub fn formatInto(out: *CpVec<u8>) {
        appendStr(out, _.message);
        if (_.key.len > 0) {
            appendStr(out, ": `");
            appendStr(out, _.key);
            appendStr(out, "`");
        }
    }
}

pub struct AskamaResult<T> {
    ok: bool = false;
    value: T = undefined;
    err: AskamaError = AskamaError{};

    pub static fn success(v: T): AskamaResult<T> {
        return AskamaResult<T>{ ok: true, value: v, err: AskamaError{} };
    }

    pub static fn fail(e: AskamaError): AskamaResult<T> {
        return AskamaResult<T>{ ok: false, value: undefined, err: e };
    }

    pub fn isOk(): bool {
        return _.ok;
    }

    pub fn isErr(): bool {
        return !_.ok;
    }
}

pub type ByteBuf = CpVec<u8>;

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

pub fn strEndsWith(s: []const u8, suffix: []const u8): bool {
    if (suffix.len > s.len) {
        return false;
    }
    return strEq(s[s.len - suffix.len .. s.len], suffix);
}

pub fn appendStr(out: *CpVec<u8>, s: []const u8) {
    let i: usize = 0;
    while (i < s.len) {
        out.push(s[i]);
        i += 1;
    }
}

pub fn appendU64(out: *CpVec<u8>, val: u64) {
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
        appendU64(out, u64(-val));
        return;
    }
    appendU64(out, u64(val));
}

pub fn appendF64(out: *CpVec<u8>, val: f64) {
    if (val != val) {
        appendStr(out, "NaN");
        return;
    }
    if (val < 0.0) {
        out.push('-');
        appendPositiveF64(out, -val, 6);
        return;
    }
    appendPositiveF64(out, val, 6);
}

pub fn appendPositiveF64(out: *CpVec<u8>, val: f64, max_frac: usize) {
    const int_part = u64(val);
    appendU64(out, int_part);
    let frac = val - f64(int_part);
    if (frac <= 0.0000001 || max_frac == 0) {
        return;
    }
    let digits: [16]u8 = [0; 16];
    let lim = max_frac;
    if (lim > 12) {
        lim = 12;
    }
    let last_nz: usize = 0;
    let has_nz = false;
    let i: usize = 0;
    while (i < lim) {
        frac = frac * 10.0;
        let d = u8(frac);
        if (d > 9) {
            d = 9;
        }
        digits[i] = d + 48;
        if (d != 0) {
            last_nz = i;
            has_nz = true;
        }
        frac = frac - f64(d);
        i += 1;
    }
    if (!has_nz) {
        return;
    }
    out.push('.');
    let j: usize = 0;
    while (j <= last_nz) {
        out.push(digits[j]);
        j += 1;
    }
}

pub fn isAsciiWhitespace(c: u8): bool {
    return c == ' ' || c == '\t' || c == '\n' || c == '\r' || c == 0x0C;
}

pub fn trimAsciiSlice(s: []const u8): []const u8 {
    let start: usize = 0;
    let end: usize = s.len;
    while (start < end && isAsciiWhitespace(s[start])) {
        start += 1;
    }
    while (end > start && isAsciiWhitespace(s[end - 1])) {
        end -= 1;
    }
    return s[start .. end];
}

pub fn parseI64Slice(s: []const u8): i64? {
    const t = trimAsciiSlice(s);
    if (t.len == 0) {
        return null;
    }
    let i: usize = 0;
    let neg = false;
    if (t[0] == '-') {
        neg = true;
        i = 1;
    } else if (t[0] == '+') {
        i = 1;
    }
    if (i >= t.len) {
        return null;
    }
    let acc: i64 = 0;
    while (i < t.len) {
        const c = t[i];
        if (c < '0' || c > '9') {
            return null;
        }
        acc = acc * 10 + i64(c - '0');
        i += 1;
    }
    if (neg) {
        return -acc;
    }
    return acc;
}
