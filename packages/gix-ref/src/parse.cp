// Low-level reference parsing utilities and loose reference file decoder.
// 1:1 port of `gix-ref/src/parse.rs` and `gix-ref/src/store/file/loose/reference/decode.rs`.

const std = @import("std");
import {
    Kind as HashKind,
    ObjectId,
    SIZE_OF_SHA1_HEX_DIGEST,
    SIZE_OF_SHA256_HEX_DIGEST,
} from "gix-hash";
import { validateReferenceName } from "./name.cp";

/// Returns `true` if `b` is an ASCII hexadecimal digit (`0-9`, `a-f`, `A-F`).
pub fn isHexDigit(b: u8): bool {
    return (b >= '0' && b <= '9') || (b >= 'a' && b <= 'f') || (b >= 'A' && b <= 'F');
}

/// Parse a hex hash of exact length matching `object_hash`, advancing `input`.
pub fn hexHash(input: *([]const u8), object_hash: HashKind): ([]const u8)? {
    const slice = input.*;
    const len = object_hash.lenInHex();
    if (slice.len < len) return null;
    const hex = slice[0..len];
    for (b of hex) {
        if (!isHexDigit(b)) return null;
    }
    input.* = slice[len..slice.len];
    return hex;
}

/// Parse a hex hash of any supported hash length (SHA-1 = 40 or SHA-256 = 64), advancing `input`.
pub fn hexHashAny(input: *([]const u8)): ([]const u8)? {
    const slice = input.*;
    const max_len: usize = SIZE_OF_SHA256_HEX_DIGEST;
    let len: usize = 0;
    const limit = if (slice.len < max_len) slice.len else max_len;
    while (len < limit && isHexDigit(slice[len])) {
        len += 1;
    }
    if (len != SIZE_OF_SHA1_HEX_DIGEST && len != SIZE_OF_SHA256_HEX_DIGEST) {
        return null;
    }
    const hex = slice[0..len];
    input.* = slice[len..slice.len];
    return hex;
}

/// Parse CRLF (`\r\n`) or LF (`\n`), advancing `input`.
pub fn newline(input: *([]const u8)): ([]const u8)? {
    const slice = input.*;
    if (std.mem.startsWith(u8, slice, "\r\n")) {
        input.* = slice[2..slice.len];
        return slice[0..2];
    }
    if (std.mem.startsWith(u8, slice, "\n")) {
        input.* = slice[1..slice.len];
        return slice[0..1];
    }
    return null;
}

/// Parse bytes up to (but not including) the next `\r\n` or `\n`, advancing `input` past the newline.
pub fn untilLineEndWithoutSeparator(input: *([]const u8)): ([]const u8)? {
    const slice = input.*;
    let line_end: usize = 0;
    let found = false;
    let i: usize = 0;
    while (i < slice.len) {
        if (slice[i] == '\r' || slice[i] == '\n') {
            line_end = i;
            found = true;
            break;
        }
        i += 1;
    }
    if (!found) return null;
    const out = slice[0..line_end];
    let rest = slice[line_end..slice.len];
    if (newline(&rest) == null) return null;
    input.* = rest;
    return out;
}

/// Error kind when decoding a loose reference file's contents.
pub enum LooseDecodeErrorKind {
    None,
    CorruptContent,
    UnsupportedBackend,
    InvalidSymbolicTarget,
}

/// Detailed error from decoding loose reference file bytes.
pub struct LooseDecodeError {
    pub kind: LooseDecodeErrorKind = LooseDecodeErrorKind.None;
    pub message: []const u8 = "";
    pub target: []const u8 = "";

    pub static fn ok(): LooseDecodeError { return LooseDecodeError {}; }
    pub static fn corrupt(msg: []const u8): LooseDecodeError {
        return LooseDecodeError { kind: LooseDecodeErrorKind.CorruptContent, message: msg };
    }
    pub static fn unsupported(msg: []const u8): LooseDecodeError {
        return LooseDecodeError { kind: LooseDecodeErrorKind.UnsupportedBackend, message: msg };
    }
    pub static fn invalidTarget(target: []const u8): LooseDecodeError {
        return LooseDecodeError {
            kind: LooseDecodeErrorKind.InvalidSymbolicTarget,
            message: "Invalid symbolic reference target",
            target: target,
        };
    }

    pub fn isOk(): bool { return _.kind == LooseDecodeErrorKind.None; }
    pub fn isErr(): bool { return _.kind != LooseDecodeErrorKind.None; }
}

/// Raw parsed form of a loose reference file before validating symbolic target names.
pub enum ParsedLooseTargetKind {
    Id,
    Symbolic,
}

/// Intermediate parsed target from a loose reference file.
pub struct ParsedLooseTarget {
    pub kind: ParsedLooseTargetKind = ParsedLooseTargetKind.Id;
    pub oid: ObjectId = ObjectId.nullSha1(),
    pub symbolic: []const u8 = "";
}

/// Parse the raw contents of a loose reference file.
pub fn parseLooseRefContents(contents: []const u8, object_hash: HashKind): ParsedLooseTarget? {
    let i = contents;
    if (std.mem.startsWith(u8, i, "ref: ")) {
        i = i[5..i.len];
        while (i.len > 0 && i[0] == ' ') {
            i = i[1..i.len];
        }
        let path_end: usize = i.len;
        let idx: usize = 0;
        while (idx < i.len) {
            if (i[idx] == 0 || i[idx] == '\r' || i[idx] == '\n') {
                path_end = idx;
                break;
            }
            idx += 1;
        }
        return ParsedLooseTarget {
            kind: ParsedLooseTargetKind.Symbolic,
            oid: ObjectId.nullId(object_hash),
            symbolic: i[0..path_end],
        };
    }
    const hex = hexHash(&i, object_hash) ?? return null;
    if (i.len > 0 && isHexDigit(i[0])) {
        return null;
    }
    const decoded = ObjectId.fromHex(hex);
    if (!decoded.ok) return null;
    return ParsedLooseTarget {
        kind: ParsedLooseTargetKind.Id,
        oid: decoded.value,
        symbolic: "",
    };
}

/// Validate a symbolic reference target name, detecting reftable sentinel `refs/heads/.invalid`.
pub fn validateSymbolicTarget(name: []const u8): LooseDecodeError {
    const res = validateReferenceName(name);
    if (res.ok) {
        return LooseDecodeError.ok();
    }
    if (std.mem.eql(u8, name, "refs/heads/.invalid")) {
        return LooseDecodeError.unsupported(
            "This reference uses an unsupported storage backend, such as reftable",
        );
    }
    return LooseDecodeError.invalidTarget(name);
}
