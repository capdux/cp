// Low-level Git object header and hex hash parsers (crates.io/gix-object@0.67.0)
const std = @import("std");
import { ObjectId } from "gix-hash";
import { SignatureRef } from "gix-actor";
import { ObjList } from "./list.cp";
import { ObjectError, ObjectErrorKind } from "./kind.cp";

/// Result of parsing a hex hash slice.
pub struct ParsedHexHash {
    pub ok: bool,
    pub hex: []const u8,
    pub rest: []const u8,
    pub err: ObjectError,

    pub static fn success(hex: []const u8, rest: []const u8): ParsedHexHash {
        return ParsedHexHash{ ok: true, hex: hex, rest: rest, err: ObjectError.ok() };
    }

    pub static fn failure(err: ObjectError): ParsedHexHash {
        return ParsedHexHash{ ok: false, hex: "", rest: "", err: err };
    }
}

/// Result of parsing a header field (`name` + `value` + remaining `rest`).
pub struct ParsedHeaderField {
    pub ok: bool,
    pub name: []const u8,
    pub value: []const u8,
    pub rest: []const u8,
    pub err: ObjectError,

    pub static fn success(name: []const u8, value: []const u8, rest: []const u8): ParsedHeaderField {
        return ParsedHeaderField{ ok: true, name: name, value: value, rest: rest, err: ObjectError.ok() };
    }

    pub static fn failure(err: ObjectError): ParsedHeaderField {
        return ParsedHeaderField{ ok: false, name: "", value: "", rest: "", err: err };
    }
}

/// Result of parsing an `ObjectId` from hex bytes.
pub struct ParsedOid {
    pub ok: bool,
    pub oid: ObjectId,
    pub err: ObjectError,

    pub static fn success(oid: ObjectId): ParsedOid {
        return ParsedOid{ ok: true, oid: oid, err: ObjectError.ok() };
    }

    pub static fn failure(err: ObjectError): ParsedOid {
        return ParsedOid{ ok: false, oid: ObjectId.nullSha1(), err: err };
    }
}

/// Check if a byte is an ASCII hexadecimal digit.
pub fn isHexDigit(b: u8): bool {
    return (b >= '0' && b <= '9') || (b >= 'a' && b <= 'f') || (b >= 'A' && b <= 'F');
}

/// Check if a slice is a valid 40-char (SHA-1) or 64-char (SHA-256) hex object id.
pub fn isValidHexHash(s: []const u8): bool {
    if (s.len != 40 && s.len != 64) return false;
    let i: usize = 0;
    while (i < s.len) {
        if (!isHexDigit(s[i])) return false;
        i += 1;
    }
    return true;
}

/// Parse a hex hash from `input` into a `gix-hash` `ObjectId`.
pub fn parseObjectIdHex(hex: []const u8): ParsedOid {
    if (!isValidHexHash(hex)) {
        return ParsedOid.failure(ObjectError.fail(ObjectErrorKind.InvalidHash, "invalid hex hash length or chars"));
    }
    const res = ObjectId.fromHex(hex);
    if (!res.ok) {
        return ParsedOid.failure(ObjectError.fail(ObjectErrorKind.InvalidHash, "failed to decode hex ObjectId"));
    }
    return ParsedOid.success(res.value);
}

/// Split `input` at the first newline (`\n`), returning `(line, rest)`.
pub struct LineSplit {
    pub line: []const u8,
    pub rest: []const u8,
    pub found_nl: bool,
}

pub fn splitLine(input: []const u8): LineSplit {
    if (nl := std.mem.indexOfScalar(u8, input, '\n')) {
        return LineSplit{
            line: input[0..nl],
            rest: input[nl + 1 .. input.len],
            found_nl: true,
        };
    }
    return LineSplit{ line: input, rest: "", found_nl: false };
}

/// Parse an expected single-line header field `<expected_name> <value>\n`.
pub fn parseHeaderField(input: []const u8, expected_name: []const u8): ParsedHeaderField {
    if (input.len <= expected_name.len) {
        return ParsedHeaderField.failure(ObjectError.fail(ObjectErrorKind.MissingField, "input shorter than header name"));
    }
    if (!std.mem.startsWith(u8, input, expected_name)) {
        return ParsedHeaderField.failure(ObjectError.fail(ObjectErrorKind.MissingField, "header name mismatch"));
    }
    if (input[expected_name.len] != ' ') {
        return ParsedHeaderField.failure(ObjectError.fail(ObjectErrorKind.InvalidHeader, "expected space after header name"));
    }
    const after_name = input[expected_name.len + 1 .. input.len];
    const sp = splitLine(after_name);
    if (!sp.found_nl) {
        return ParsedHeaderField.failure(ObjectError.fail(ObjectErrorKind.InvalidHeader, "missing newline after header value"));
    }
    return ParsedHeaderField.success(expected_name, sp.line, sp.rest);
}

/// Parse any single-line header field `<name> <value>\n` (stopping at blank line `\n`).
pub fn parseAnyHeaderField(input: []const u8): ParsedHeaderField {
    if (input.len == 0 || input[0] == '\n') {
        return ParsedHeaderField.failure(ObjectError.fail(ObjectErrorKind.MissingField, "end of headers"));
    }
    const sp_idx = std.mem.indexOfScalar(u8, input, ' ') ??
        return ParsedHeaderField.failure(ObjectError.fail(ObjectErrorKind.InvalidHeader, "missing space in header"));
    const nl_idx = std.mem.indexOfScalar(u8, input, '\n') ??
        return ParsedHeaderField.failure(ObjectError.fail(ObjectErrorKind.InvalidHeader, "missing newline in header"));
    if (sp_idx >= nl_idx || sp_idx == 0) {
        return ParsedHeaderField.failure(ObjectError.fail(ObjectErrorKind.InvalidHeader, "malformed header line"));
    }
    const name = input[0..sp_idx];
    const value = input[sp_idx + 1 .. nl_idx];
    const rest = input[nl_idx + 1 .. input.len];
    return ParsedHeaderField.success(name, value, rest);
}

/// Parse any possibly multi-line header field (`<name> <line1>\n <line2>\n...`).
/// Continuation lines begin with a single space `' '`.
pub fn parseAnyHeaderFieldMultiLine(input: []const u8): ParsedHeaderField {
    if (input.len == 0 || input[0] == '\n') {
        return ParsedHeaderField.failure(ObjectError.fail(ObjectErrorKind.MissingField, "end of headers"));
    }
    const sp_idx = std.mem.indexOfScalar(u8, input, ' ') ??
        return ParsedHeaderField.failure(ObjectError.fail(ObjectErrorKind.InvalidHeader, "missing space in multi-line header"));
    let pos = std.mem.indexOfScalar(u8, input, '\n') ??
        return ParsedHeaderField.failure(ObjectError.fail(ObjectErrorKind.InvalidHeader, "missing newline in multi-line header"));
    if (sp_idx >= pos || sp_idx == 0) {
        return ParsedHeaderField.failure(ObjectError.fail(ObjectErrorKind.InvalidHeader, "malformed multi-line header"));
    }
    const name = input[0..sp_idx];
    const val_start = sp_idx + 1;

    // Advance past continuation lines starting with ' '
    while (pos + 1 < input.len && input[pos + 1] == ' ') {
        if (next_nl := std.mem.indexOfScalarPos(u8, input, pos + 1, '\n')) {
            pos = next_nl;
        } else {
            pos = input.len;
            break;
        }
    }

    const raw_value = input[val_start..pos];
    const rest = if (pos < input.len) input[pos + 1 .. input.len] else "";
    return ParsedHeaderField.success(name, raw_value, rest);
}

/// Unfold a Git multi-line header value by stripping the single leading space after each `\n`.
pub fn unfoldHeaderValue(raw_value: []const u8, out: *ObjList<u8>) {
    out.clear();
    let i: usize = 0;
    while (i < raw_value.len) {
        const c = raw_value[i];
        out.push(c);
        if (c == '\n' && i + 1 < raw_value.len && raw_value[i + 1] == ' ') {
            i += 2;
        } else {
            i += 1;
        }
    }
}

/// Parse a `gix-actor` `SignatureRef` from a header value slice.
pub struct ParsedSignature {
    pub ok: bool,
    pub sig: SignatureRef,
    pub err: ObjectError,

    pub static fn success(sig: SignatureRef): ParsedSignature {
        return ParsedSignature{ ok: true, sig: sig, err: ObjectError.ok() };
    }

    pub static fn failure(err: ObjectError): ParsedSignature {
        return ParsedSignature{ ok: false, sig: SignatureRef.new("", "", ""), err: err };
    }
}

pub fn parseSignatureValue(value: []const u8): ParsedSignature {
    const res = SignatureRef.fromBytes(value);
    if (!res.ok) {
        return ParsedSignature.failure(ObjectError.fail(ObjectErrorKind.InvalidSignature, res.err.message));
    }
    return ParsedSignature.success(res.value);
}

/// Parse a hex hash header (`<name> <40-or-64-hex>\n`).
pub fn parseHexHashHeader(input: []const u8, expected_name: []const u8): ParsedHexHash {
    const hdr = parseHeaderField(input, expected_name);
    if (!hdr.ok) return ParsedHexHash.failure(hdr.err);
    if (!isValidHexHash(hdr.value)) {
        return ParsedHexHash.failure(ObjectError.fail(ObjectErrorKind.InvalidHash, "invalid hex hash in header"));
    }
    return ParsedHexHash.success(hdr.value, hdr.rest);
}
