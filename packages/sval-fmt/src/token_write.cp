// Low-level token-aware value formatting (`TokenWrite`, `PlainWrite`, `writeEscapeDebug`).
// Ported 1:1 from crates.io/sval_fmt@2.22.0 src/token_write.rs & src/writer.rs.

import {
    Tag,
    formatI128,
    formatU128,
    formatF32,
    formatF64,
} from "../../sval/src/index.cp";
import { NUMBER, ATOM, PUNCT, IDENT, TEXT, WS } from "./tags.cp";

const std = @import("std");

// ============================================================================
// Formatting Error & Result
// ============================================================================

/// Error kind returned when formatting a value fails.
pub enum FmtErrorKind {
    None,
    WriteError,
    StreamError,
    BufferOverflow,
}

/// Formatting error mirroring `core::fmt::Error`.
pub struct FmtError {
    pub kind: FmtErrorKind,

    pub static fn none(): FmtError {
        return FmtError { kind: FmtErrorKind.None };
    }

    pub static fn writeError(): FmtError {
        return FmtError { kind: FmtErrorKind.WriteError };
    }

    pub static fn streamError(): FmtError {
        return FmtError { kind: FmtErrorKind.StreamError };
    }

    pub static fn bufferOverflow(): FmtError {
        return FmtError { kind: FmtErrorKind.BufferOverflow };
    }

    pub fn isError(): bool {
        return _.kind != FmtErrorKind.None;
    }

    pub fn message(): []const u8 {
        switch (_.kind) {
            FmtErrorKind.None => return "",
            FmtErrorKind.WriteError => return "fmt write error",
            FmtErrorKind.StreamError => return "sval stream error",
            FmtErrorKind.BufferOverflow => return "output buffer overflow",
        }
    }
}

/// Result of a formatting write operation.
pub struct FmtResult {
    pub ok: bool,
    pub err: FmtError,

    pub static fn success(): FmtResult {
        return FmtResult { ok: true, err: FmtError.none() };
    }

    pub static fn fail(err: FmtError): FmtResult {
        return FmtResult { ok: false, err: err };
    }
}

// ============================================================================
// Rust-compatible `char::escape_debug` UTF-8 Escaping
// ============================================================================

const HEX_LOWER: []const u8 = "0123456789abcdef";

/// Decode one UTF-8 scalar value starting at `input[pos]`.
/// Returns `{ codepoint, len }`. On invalid UTF-8, returns `{ 0xFFFD, 1 }`.
fn decodeUtf8Char(input: []const u8, pos: usize): struct { cp: u32, len: usize } {
    const b0 = input[pos];
    if (b0 < 0x80) {
        return .{ .cp = @as(u32, b0), .len = 1 };
    }
    if ((b0 & 0xE0) == 0xC0 && pos + 1 < input.len) {
        const b1 = input[pos + 1];
        if ((b1 & 0xC0) == 0x80) {
            const cp = (@as(u32, b0 & 0x1F) << 6) | @as(u32, b1 & 0x3F);
            if (cp >= 0x80) return .{ .cp = cp, .len = 2 };
        }
    } else if ((b0 & 0xF0) == 0xE0 && pos + 2 < input.len) {
        const b1 = input[pos + 1];
        const b2 = input[pos + 2];
        if ((b1 & 0xC0) == 0x80 && (b2 & 0xC0) == 0x80) {
            const cp = (@as(u32, b0 & 0x0F) << 12) | (@as(u32, b1 & 0x3F) << 6) | @as(u32, b2 & 0x3F);
            if (cp >= 0x800 && !(cp >= 0xD800 && cp <= 0xDFFF)) return .{ .cp = cp, .len = 3 };
        }
    } else if ((b0 & 0xF8) == 0xF0 && pos + 3 < input.len) {
        const b1 = input[pos + 1];
        const b2 = input[pos + 2];
        const b3 = input[pos + 3];
        if ((b1 & 0xC0) == 0x80 && (b2 & 0xC0) == 0x80 && (b3 & 0xC0) == 0x80) {
            const cp = (@as(u32, b0 & 0x07) << 18)
                | (@as(u32, b1 & 0x3F) << 12)
                | (@as(u32, b2 & 0x3F) << 6)
                | @as(u32, b3 & 0x3F);
            if (cp >= 0x10000 && cp <= 0x10FFFF) return .{ .cp = cp, .len = 4 };
        }
    }
    return .{ .cp = 0xFFFD, .len = 1 };
}

/// Check whether a Unicode scalar value requires `\u{...}` escaping in Rust's `char::escape_debug`.
fn needsUnicodeEscape(cp: u32): bool {
    if (cp < 0x20 || cp == 0x7F) return true;
    // C1 control characters
    if (cp >= 0x80 && cp <= 0x9F) return true;
    // Soft hyphen, variation selectors, zero-width / format controls
    if (cp == 0x00AD) return true;
    if (cp >= 0xFE00 && cp <= 0xFE0F) return true;
    if (cp >= 0xE0100 && cp <= 0xE01EF) return true;
    if (cp == 0x200B || cp == 0x200C || cp == 0x200D || cp == 0x200E || cp == 0x200F) return true;
    if (cp >= 0x202A && cp <= 0x202E) return true;
    if (cp >= 0x2060 && cp <= 0x206F) return true;
    if (cp == 0xFEFF) return true;
    // Combining diacritical marks
    if (cp >= 0x0300 && cp <= 0x036F) return true;
    return false;
}

/// Format a Unicode scalar value as `\u{hex}` into `buf` and return the slice.
fn formatUnicodeEscape(cp: u32, buf: *[12]u8): []const u8 {
    buf[0] = '\\';
    buf[1] = 'u';
    buf[2] = '{';
    let tmp: [8]u8 = [0, 0, 0, 0, 0, 0, 0, 0];
    let n: usize = 0;
    let v = cp;
    if (v == 0) {
        tmp[0] = '0';
        n = 1;
    } else {
        while (v > 0) {
            tmp[n] = HEX_LOWER[@as(usize, v & 0xF)];
            v >>= 4;
            n += 1;
        }
    }
    let out_pos: usize = 3;
    let k: usize = n;
    while (k > 0) {
        k -= 1;
        buf[out_pos] = tmp[k];
        out_pos += 1;
    }
    buf[out_pos] = '}';
    out_pos += 1;
    return buf[0..out_pos];
}

/// Callback type for `writeEscapeDebug`.
pub type EscapeEmitFn = fn(ctx: *anyopaque, chunk: []const u8): FmtResult;

/// Escape a UTF-8 string using Rust's `char::escape_debug` rules, emitting
/// contiguous unescaped runs and escape sequences through `emit_fn`.
pub fn writeEscapeDebug(input: []const u8, ctx: *anyopaque, emit_fn: EscapeEmitFn): FmtResult {
    let run_start: usize = 0;
    let i: usize = 0;
    while (i < input.len) {
        const decoded = decodeUtf8Char(input, i);
        const cp = decoded.cp;
        const clen = decoded.len;

        let simple_esc: ([]const u8)? = null;
        if (cp == '\\') {
            simple_esc = "\\\\";
        } else if (cp == '\r') {
            simple_esc = "\\r";
        } else if (cp == '\n') {
            simple_esc = "\\n";
        } else if (cp == '\t') {
            simple_esc = "\\t";
        } else if (cp == '"') {
            simple_esc = "\\\"";
        } else if (cp == '\'') {
            simple_esc = "\\'";
        } else if (cp == 0) {
            simple_esc = "\\0";
        }

        if (simple_esc != null) {
            if (i > run_start) {
                const r = emit_fn(ctx, input[run_start..i]);
                if (!r.ok) return r;
            }
            const r2 = emit_fn(ctx, simple_esc.?);
            if (!r2.ok) return r2;
            i += clen;
            run_start = i;
        } else if (needsUnicodeEscape(cp)) {
            if (i > run_start) {
                const r = emit_fn(ctx, input[run_start..i]);
                if (!r.ok) return r;
            }
            let esc_buf: [12]u8 = [0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0];
            const esc = formatUnicodeEscape(cp, &esc_buf);
            const r2 = emit_fn(ctx, esc);
            if (!r2.ok) return r2;
            i += clen;
            run_start = i;
        } else {
            i += clen;
        }
    }

    if (run_start < input.len) {
        return emit_fn(ctx, input[run_start..input.len]);
    }
    return FmtResult.success();
}

// ============================================================================
// TokenWrite VTable & DynTokenWrite
// ============================================================================

pub type WriteStrFn = fn(ctx: *anyopaque, s: []const u8): FmtResult;
pub type WriteTokenFn = fn(ctx: *anyopaque, tag: Tag, token: []const u8): FmtResult;
pub type WriteQuoteFn = fn(ctx: *anyopaque): FmtResult;

/// Optional hook callbacks for customizing `TokenWrite` formatting (e.g. colorization).
/// Any null hook falls back to the standard `TokenWrite` default implementation.
pub struct TokenWriteHooks {
    pub write_str: WriteStrFn,
    pub write_token: WriteTokenFn?,
    pub write_number: WriteStrFn?,
    pub write_atom: WriteStrFn?,
    pub write_ident: WriteStrFn?,
    pub write_punct: WriteStrFn?,
    pub write_ws: WriteStrFn?,
    pub write_text_quote: WriteQuoteFn?,
    pub write_text: WriteStrFn?,

    pub static fn basic(write_str: WriteStrFn): TokenWriteHooks {
        return TokenWriteHooks {
            write_str: write_str,
            write_token: null,
            write_number: null,
            write_atom: null,
            write_ident: null,
            write_punct: null,
            write_ws: null,
            write_text_quote: null,
            write_text: null,
        };
    }

    pub static fn withTokenHook(
        write_str: WriteStrFn,
        write_token: WriteTokenFn,
    ): TokenWriteHooks {
        return TokenWriteHooks {
            write_str: write_str,
            write_token: write_token,
            write_number: null,
            write_atom: null,
            write_ident: null,
            write_punct: null,
            write_ws: null,
            write_text_quote: null,
            write_text: null,
        };
    }
}

/// A token-aware writer mirroring Rust's `sval_fmt::TokenWrite` trait.
///
/// Provides default formatting for every token kind (numbers, atoms, identifiers,
/// punctuation, whitespace, text, maps, records, sequences, and tuples) while
/// allowing callers to intercept tokens via `TokenWriteHooks`.
pub struct DynTokenWrite {
    pub ctx: *anyopaque,
    pub hooks: TokenWriteHooks,

    pub static fn init(ctx: *anyopaque, hooks: TokenWriteHooks): DynTokenWrite {
        return DynTokenWrite { ctx: ctx, hooks: hooks };
    }

    /// Write raw UTF-8 text without tagging.
    pub fn writeStr(*_, s: []const u8): FmtResult {
        return _.hooks.write_str(_.ctx, s);
    }

    /// Write a tagged token fragment.
    pub fn writeToken(*_, tag: Tag, token: []const u8): FmtResult {
        if (_.hooks.write_token != null) {
            return _.hooks.write_token.?(_.ctx, tag, token);
        }
        return _.writeStr(token);
    }

    /// Write an unsigned 8-bit integer.
    pub fn writeU8(*_, value: u8): FmtResult {
        return _.writeU128(@as(u128, value));
    }

    /// Write an unsigned 16-bit integer.
    pub fn writeU16(*_, value: u16): FmtResult {
        return _.writeU128(@as(u128, value));
    }

    /// Write an unsigned 32-bit integer.
    pub fn writeU32(*_, value: u32): FmtResult {
        return _.writeU128(@as(u128, value));
    }

    /// Write an unsigned 64-bit integer.
    pub fn writeU64(*_, value: u64): FmtResult {
        return _.writeU128(@as(u128, value));
    }

    /// Write an unsigned 128-bit integer.
    pub fn writeU128(*_, value: u128): FmtResult {
        let buf: [40]u8 = undefined;
        const s = formatU128(value, &buf);
        return _.writeNumber(s);
    }

    /// Write a signed 8-bit integer.
    pub fn writeI8(*_, value: i8): FmtResult {
        return _.writeI128(@as(i128, value));
    }

    /// Write a signed 16-bit integer.
    pub fn writeI16(*_, value: i16): FmtResult {
        return _.writeI128(@as(i128, value));
    }

    /// Write a signed 32-bit integer.
    pub fn writeI32(*_, value: i32): FmtResult {
        return _.writeI128(@as(i128, value));
    }

    /// Write a signed 64-bit integer.
    pub fn writeI64(*_, value: i64): FmtResult {
        return _.writeI128(@as(i128, value));
    }

    /// Write a signed 128-bit integer.
    pub fn writeI128(*_, value: i128): FmtResult {
        let buf: [44]u8 = undefined;
        const s = formatI128(value, &buf);
        return _.writeNumber(s);
    }

    /// Write a 32-bit floating-point number.
    pub fn writeF32(*_, value: f32): FmtResult {
        let buf: [64]u8 = undefined;
        const s = formatF32(value, &buf);
        return _.writeNumber(s);
    }

    /// Write a 64-bit floating-point number.
    pub fn writeF64(*_, value: f64): FmtResult {
        let buf: [64]u8 = undefined;
        const s = formatF64(value, &buf);
        return _.writeNumber(s);
    }

    /// Write a formatted number fragment.
    pub fn writeNumber(*_, num: []const u8): FmtResult {
        if (_.hooks.write_number != null) {
            return _.hooks.write_number.?(_.ctx, num);
        }
        return _.writeToken(NUMBER, num);
    }

    /// Write null or unit (`()`).
    pub fn writeNull(*_): FmtResult {
        return _.writeAtom("()");
    }

    /// Write a boolean (`true` or `false`).
    pub fn writeBool(*_, value: bool): FmtResult {
        if (value) {
            return _.writeAtom("true");
        }
        return _.writeAtom("false");
    }

    /// Write an atom, like `true` or `()`.
    pub fn writeAtom(*_, atom: []const u8): FmtResult {
        if (_.hooks.write_atom != null) {
            return _.hooks.write_atom.?(_.ctx, atom);
        }
        return _.writeToken(ATOM, atom);
    }

    /// Write a type name.
    pub fn writeType(*_, ty: []const u8): FmtResult {
        return _.writeIdent(ty);
    }

    /// Write a field name.
    pub fn writeField(*_, field: []const u8): FmtResult {
        return _.writeIdent(field);
    }

    /// Write an identifier.
    pub fn writeIdent(*_, ident: []const u8): FmtResult {
        if (_.hooks.write_ident != null) {
            return _.hooks.write_ident.?(_.ctx, ident);
        }
        return _.writeToken(IDENT, ident);
    }

    /// Write a fragment of punctuation, like `:` or `,`.
    pub fn writePunct(*_, punct: []const u8): FmtResult {
        if (_.hooks.write_punct != null) {
            return _.hooks.write_punct.?(_.ctx, punct);
        }
        return _.writeToken(PUNCT, punct);
    }

    /// Write whitespace.
    pub fn writeWs(*_, ws: []const u8): FmtResult {
        if (_.hooks.write_ws != null) {
            return _.hooks.write_ws.?(_.ctx, ws);
        }
        return _.writeToken(WS, ws);
    }

    /// Write an opening or closing quote (`"`).
    pub fn writeTextQuote(*_): FmtResult {
        if (_.hooks.write_text_quote != null) {
            return _.hooks.write_text_quote.?(_.ctx);
        }
        return _.writeToken(TEXT, "\"");
    }

    /// Write a debug-escaped fragment of text.
    pub fn writeText(*_, text: []const u8): FmtResult {
        if (_.hooks.write_text != null) {
            return _.hooks.write_text.?(_.ctx, text);
        }
        return writeEscapeDebug(text, unsafe { @ptrCast(_) }, dynTokenWriteTextEmit);
    }

    /// Write the start of a map (`{`).
    pub fn writeMapBegin(*_): FmtResult {
        return _.writePunct("{");
    }

    /// Write a separator between a map value and the next key.
    pub fn writeMapKeyBegin(*_, is_first: bool): FmtResult {
        if (!is_first) {
            const r = _.writePunct(",");
            if (!r.ok) return r;
        }
        return _.writeWs(" ");
    }

    /// Write a separator between a map key and its value (`: `).
    pub fn writeMapValueBegin(*_, is_first: bool): FmtResult {
        * = is_first;
        const r = _.writePunct(":");
        if (!r.ok) return r;
        return _.writeWs(" ");
    }

    /// Write the end of a map (`}` or ` }`).
    pub fn writeMapEnd(*_, is_empty: bool): FmtResult {
        if (!is_empty) {
            const r = _.writeWs(" ");
            if (!r.ok) return r;
        }
        return _.writePunct("}");
    }

    /// Write the type of a record (`TypeName `).
    pub fn writeRecordType(*_, ty: []const u8): FmtResult {
        const r = _.writeType(ty);
        if (!r.ok) return r;
        return _.writeWs(" ");
    }

    /// Write the start of a record (`{`).
    pub fn writeRecordBegin(*_): FmtResult {
        return _.writePunct("{");
    }

    /// Write a record field (` field: ` or `, field: `).
    pub fn writeRecordValueBegin(*_, field: []const u8, is_first: bool): FmtResult {
        if (!is_first) {
            const r = _.writePunct(",");
            if (!r.ok) return r;
        }
        const r2 = _.writeWs(" ");
        if (!r2.ok) return r2;
        const r3 = _.writeField(field);
        if (!r3.ok) return r3;
        const r4 = _.writePunct(":");
        if (!r4.ok) return r4;
        return _.writeWs(" ");
    }

    /// Write the end of a record (`}` or ` }`).
    pub fn writeRecordEnd(*_, is_empty: bool): FmtResult {
        if (!is_empty) {
            const r = _.writeWs(" ");
            if (!r.ok) return r;
        }
        return _.writePunct("}");
    }

    /// Write the start of a sequence (`[`).
    pub fn writeSeqBegin(*_): FmtResult {
        return _.writePunct("[");
    }

    /// Write a separator between sequence elements (`, ` for non-first).
    pub fn writeSeqValueBegin(*_, is_first: bool): FmtResult {
        if (!is_first) {
            const r = _.writePunct(",");
            if (!r.ok) return r;
            const r2 = _.writeWs(" ");
            if (!r2.ok) return r2;
        }
        return FmtResult.success();
    }

    /// Write the end of a sequence (`]`).
    pub fn writeSeqEnd(*_, is_empty: bool): FmtResult {
        * = is_empty;
        return _.writePunct("]");
    }

    /// Write the type of a tuple (`TypeName`).
    pub fn writeTupleType(*_, ty: []const u8): FmtResult {
        return _.writeType(ty);
    }

    /// Write the start of a tuple (`(`).
    pub fn writeTupleBegin(*_): FmtResult {
        return _.writePunct("(");
    }

    /// Write a separator between tuple values (`, ` for non-first).
    pub fn writeTupleValueBegin(*_, is_first: bool): FmtResult {
        if (!is_first) {
            const r = _.writePunct(",");
            if (!r.ok) return r;
            const r2 = _.writeWs(" ");
            if (!r2.ok) return r2;
        }
        return FmtResult.success();
    }

    /// Write the end of a tuple (`)`).
    pub fn writeTupleEnd(*_, is_empty: bool): FmtResult {
        * = is_empty;
        return _.writePunct(")");
    }
}

fn dynTokenWriteTextEmit(ctx: *anyopaque, chunk: []const u8): FmtResult {
    let w: *DynTokenWrite = unsafe { @ptrCast(@alignCast(ctx)) };
    return w.writeToken(TEXT, chunk);
}

// ============================================================================
// PlainWrite (Buffer-Backed Standard Writer Adapter)
// ============================================================================

/// Adapt a growable byte buffer into a `DynTokenWrite`.
/// Mirrors `sval_fmt::writer::PlainWrite`.
pub struct PlainWrite {
    pub buf: std.ArrayList(u8),
    pub allocator: std.mem.Allocator,

    pub static fn init(allocator: std.mem.Allocator): PlainWrite {
        return PlainWrite {
            buf: std.ArrayList(u8).empty,
            allocator: allocator,
        };
    }

    pub fn deinit(*_) {
        _.buf.deinit(_.allocator);
    }

    pub fn asStr(): []const u8 {
        return _.buf.items;
    }

    pub fn toOwnedSlice(*_): ![]u8 {
        return _.buf.toOwnedSlice(_.allocator);
    }

    pub fn writeStr(*_, s: []const u8): FmtResult {
        _.buf.appendSlice(_.allocator, s) catch return FmtResult.fail(FmtError.writeError());
        return FmtResult.success();
    }

    pub fn asTokenWrite(*_): DynTokenWrite {
        return DynTokenWrite.init(unsafe { @ptrCast(_) }, TokenWriteHooks.basic(plainWriteStr));
    }
}

fn plainWriteStr(ctx: *anyopaque, s: []const u8): FmtResult {
    let pw: *PlainWrite = unsafe { @ptrCast(@alignCast(ctx)) };
    return pw.writeStr(s);
}

// ============================================================================
// TaggedSpan & RecordingTokenWrite (Token-Aware Sink for Colorizers / Tests)
// ============================================================================

/// A recorded `(tag, slice)` token span emitted by `TokenWrite`.
pub struct TaggedSpan {
    pub tag: Tag,
    pub start: usize,
    pub end: usize,
}

/// A `TokenWrite` implementation that records both the formatted output string
/// and every `(Tag, start, end)` token span for syntax highlighting or inspection.
pub struct RecordingTokenWrite {
    pub buf: std.ArrayList(u8),
    pub spans: std.ArrayList(TaggedSpan),
    pub allocator: std.mem.Allocator,

    pub static fn init(allocator: std.mem.Allocator): RecordingTokenWrite {
        return RecordingTokenWrite {
            buf: std.ArrayList(u8).empty,
            spans: std.ArrayList(TaggedSpan).empty,
            allocator: allocator,
        };
    }

    pub fn deinit(*_) {
        _.buf.deinit(_.allocator);
        _.spans.deinit(_.allocator);
    }

    pub fn asStr(): []const u8 {
        return _.buf.items;
    }

    pub fn spanSlice(idx: usize): []const u8 {
        const sp = _.spans.items[idx];
        return _.buf.items[sp.start..sp.end];
    }

    pub fn writeStr(*_, s: []const u8): FmtResult {
        _.buf.appendSlice(_.allocator, s) catch return FmtResult.fail(FmtError.writeError());
        return FmtResult.success();
    }

    pub fn writeToken(*_, tag: Tag, token: []const u8): FmtResult {
        const start = _.buf.items.len;
        _.buf.appendSlice(_.allocator, token) catch return FmtResult.fail(FmtError.writeError());
        const end = _.buf.items.len;
        _.spans.append(_.allocator, TaggedSpan { tag: tag, start: start, end: end }) catch {
            return FmtResult.fail(FmtError.writeError());
        };
        return FmtResult.success();
    }

    pub fn asTokenWrite(*_): DynTokenWrite {
        return DynTokenWrite.init(
            unsafe { @ptrCast(_) },
            TokenWriteHooks.withTokenHook(recordingWriteStr, recordingWriteToken),
        );
    }
}

fn recordingWriteStr(ctx: *anyopaque, s: []const u8): FmtResult {
    let rw: *RecordingTokenWrite = unsafe { @ptrCast(@alignCast(ctx)) };
    return rw.writeStr(s);
}

fn recordingWriteToken(ctx: *anyopaque, tag: Tag, token: []const u8): FmtResult {
    let rw: *RecordingTokenWrite = unsafe { @ptrCast(@alignCast(ctx)) };
    return rw.writeToken(tag, token);
}
