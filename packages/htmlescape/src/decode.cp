// Pure CP port of htmlescape::decode (crates.io/htmlescape@0.3.1)
//
// Full state-machine HTML entity decoder supporting all 252 named entities,
// decimal (`&#DDD;`), and hexadecimal (`&#xHH;`) character references with
// exact error kind and character position reporting.

const std = @import("std");
import { writeChar, Chars } from "./io_support.cp";
import { lookupNamedEntity } from "./entities.cp";

/// Error category returned by HTML entity decoding.
pub enum DecodeErrKind {
    UnknownEntity,
    MalformedNumEscape,
    InvalidCharacter,
    PrematureEnd,
    IoError,
    EncodingError,
}

/// Detailed decode error containing the character offset and error kind.
pub struct DecodeErr {
    position: usize;
    kind: DecodeErrKind;
}

/// Outcome of `decodeHtml` — either `ok` with an owned decoded UTF-8 slice,
/// or `err` with a `DecodeErr`.
pub struct DecodeOutcome {
    ok: bool;
    value: []const u8;
    err_info: DecodeErr;

    /// Constructs a successful outcome.
    pub static fn success(v: []const u8): DecodeOutcome {
        return DecodeOutcome {
            ok: true,
            value: v,
            err_info: DecodeErr { position: 0, kind: DecodeErrKind.UnknownEntity },
        };
    }

    /// Constructs a failure outcome.
    pub static fn failure(position: usize, kind: DecodeErrKind): DecodeOutcome {
        return DecodeOutcome {
            ok: false,
            value: "",
            err_info: DecodeErr { position: position, kind: kind },
        };
    }
}

enum DecodeState {
    Normal,
    Entity,
    Named,
    Numeric,
    Hex,
    Dec,
}

fn isDigit(c: u21): bool {
    return c >= '0' and c <= '9';
}

fn isHexDigit(c: u21): bool {
    if (isDigit(c)) return true;
    if (c >= 'a' and c <= 'f') return true;
    if (c >= 'A' and c <= 'F') return true;
    return false;
}

fn hexVal(b: u8): u32? {
    if (b >= '0' and b <= '9') return (b - '0') as u32;
    if (b >= 'a' and b <= 'f') return (b - 'a' + 10) as u32;
    if (b >= 'A' and b <= 'F') return (b - 'A' + 10) as u32;
    return null;
}

/// Parses a decimal or hexadecimal numeric entity body into a Unicode scalar,
/// returning `DecodeErrKind.MalformedNumEscape` or `DecodeErrKind.InvalidCharacter` on failure.
fn decodeNumeric(esc: []const u8, radix: u32, out_cp: *u21): DecodeErrKind? {
    if (esc.len == 0) {
        return DecodeErrKind.MalformedNumEscape;
    }
    let acc: u64 = 0;
    let i: usize = 0;
    while (i < esc.len) {
        const d = hexVal(esc[i]) orelse {
            return DecodeErrKind.MalformedNumEscape;
        };
        if (d >= radix) {
            return DecodeErrKind.MalformedNumEscape;
        }
        acc = acc * (radix as u64) + (d as u64);
        if (acc > 0xFFFFFFFF) {
            return DecodeErrKind.MalformedNumEscape;
        }
        i += 1;
    }
    if (acc > 0x10FFFF or (acc >= 0xD800 and acc <= 0xDFFF)) {
        return DecodeErrKind.InvalidCharacter;
    }
    out_cp.* = acc as u21;
    return null;
}

/// Decodes an HTML entity-encoded byte slice `s` into `writer`.
/// Returns `null` on success or a `DecodeErr` describing the first syntax/UTF-8 error.
pub fn decodeHtmlRw(s: []const u8, writer: *std.ArrayListUnmanaged(u8), allocator: std.mem.Allocator): DecodeErr? {
    let state = DecodeState.Normal;
    let pos: usize = 0;
    let good_pos: usize = 0;
    let buf = std.ArrayListUnmanaged(u8).empty;
    defer buf.deinit(allocator);

    let it = Chars.init(s);
    while (true) {
        const next_opt = it.next() catch {
            return DecodeErr { position: pos, kind: DecodeErrKind.EncodingError };
        };
        const c = next_opt orelse {
            break;
        };

        if (state == DecodeState.Normal) {
            if (c == '&') {
                state = DecodeState.Entity;
            } else {
                writeChar(writer, allocator, c) catch {
                    return DecodeErr { position: good_pos, kind: DecodeErrKind.IoError };
                };
            }
        } else if (state == DecodeState.Entity) {
            if (c == '#') {
                state = DecodeState.Numeric;
            } else if (c == ';') {
                return DecodeErr { position: good_pos, kind: DecodeErrKind.UnknownEntity };
            } else {
                state = DecodeState.Named;
                writeChar(&buf, allocator, c) catch {
                    return DecodeErr { position: good_pos, kind: DecodeErrKind.IoError };
                };
            }
        } else if (state == DecodeState.Named) {
            if (c == ';') {
                state = DecodeState.Normal;
                const ch = lookupNamedEntity(buf.items) orelse {
                    return DecodeErr { position: good_pos, kind: DecodeErrKind.UnknownEntity };
                };
                writeChar(writer, allocator, ch) catch {
                    return DecodeErr { position: good_pos, kind: DecodeErrKind.IoError };
                };
                buf.clearRetainingCapacity();
            } else {
                writeChar(&buf, allocator, c) catch {
                    return DecodeErr { position: good_pos, kind: DecodeErrKind.IoError };
                };
            }
        } else if (state == DecodeState.Numeric) {
            if (isDigit(c)) {
                state = DecodeState.Dec;
                buf.append(allocator, c as u8) catch {
                    return DecodeErr { position: good_pos, kind: DecodeErrKind.IoError };
                };
            } else if (c == 'x') {
                state = DecodeState.Hex;
            } else {
                return DecodeErr { position: good_pos, kind: DecodeErrKind.MalformedNumEscape };
            }
        } else if (state == DecodeState.Dec) {
            if (c == ';') {
                state = DecodeState.Normal;
                let cp: u21 = 0;
                if (err_kind := decodeNumeric(buf.items, 10, &cp)) {
                    return DecodeErr { position: good_pos, kind: err_kind };
                }
                writeChar(writer, allocator, cp) catch {
                    return DecodeErr { position: good_pos, kind: DecodeErrKind.IoError };
                };
                buf.clearRetainingCapacity();
            } else if (isDigit(c)) {
                buf.append(allocator, c as u8) catch {
                    return DecodeErr { position: good_pos, kind: DecodeErrKind.IoError };
                };
            } else {
                return DecodeErr { position: good_pos, kind: DecodeErrKind.MalformedNumEscape };
            }
        } else if (state == DecodeState.Hex) {
            if (c == ';') {
                state = DecodeState.Normal;
                let cp: u21 = 0;
                if (err_kind := decodeNumeric(buf.items, 16, &cp)) {
                    return DecodeErr { position: good_pos, kind: err_kind };
                }
                writeChar(writer, allocator, cp) catch {
                    return DecodeErr { position: good_pos, kind: DecodeErrKind.IoError };
                };
                buf.clearRetainingCapacity();
            } else if (isHexDigit(c)) {
                buf.append(allocator, c as u8) catch {
                    return DecodeErr { position: good_pos, kind: DecodeErrKind.IoError };
                };
            } else {
                return DecodeErr { position: good_pos, kind: DecodeErrKind.MalformedNumEscape };
            }
        }

        pos += 1;
        if (state == DecodeState.Normal) {
            good_pos = pos;
        }
    }

    if (state != DecodeState.Normal) {
        return DecodeErr { position: good_pos, kind: DecodeErrKind.PrematureEnd };
    }
    return null;
}

/// Decodes an HTML entity-encoded string into an owned UTF-8 slice,
/// returning a `DecodeOutcome` containing either the decoded bytes or a `DecodeErr`.
pub fn decodeHtml(allocator: std.mem.Allocator, s: []const u8): DecodeOutcome {
    let writer = std.ArrayListUnmanaged(u8).empty;
    writer.ensureTotalCapacity(allocator, s.len) catch {
        return DecodeOutcome.failure(0, DecodeErrKind.IoError);
    };
    if (err_info := decodeHtmlRw(s, &writer, allocator)) {
        writer.deinit(allocator);
        return DecodeOutcome.failure(err_info.position, err_info.kind);
    }
    const owned = writer.toOwnedSlice(allocator) catch {
        writer.deinit(allocator);
        return DecodeOutcome.failure(0, DecodeErrKind.IoError);
    };
    return DecodeOutcome.success(owned);
}
