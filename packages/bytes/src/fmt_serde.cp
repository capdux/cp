// Source: crates.io/bytes (https://github.com/tokio-rs/bytes)
// @cap/bytes::fmt_serde — `Debug`, `LowerHex`, `UpperHex` formatting (`fmt_impl!` macro)
// and `@cfg(FEATURE_SERDE)` serialization/deserialization visitors (`serde_impl!` macro).
// 1:1 parity port of crates.io `bytes` v1.11.1 `src/fmt/{mod,debug,hex}.rs` and `src/serde.rs`.

import { writeStr } from "cap:fmt";
import { FEATURE_SERDE, bytesCopySlice, minUsize } from "./error.cp";
import { Bytes } from "./bytes.cp";
import { BytesMut, BYTES_MUT_CAP } from "./bytes_mut.cp";

// ============================================================================
// Formatting Traits (mirrors `core::fmt::{Debug, LowerHex, UpperHex}`)
// ============================================================================

/// Byte-string debug formatter trait (`b"..."` with ASCII & hex escapes).
pub trait DebugFmt {
    /// Format `self` as a Rust byte string literal into `out`, returning bytes written.
    pub fn fmtDebug(out: []u8): usize;
}

/// Lowercase hexadecimal formatter trait (`{:x}`).
pub trait LowerHexFmt {
    /// Format `self` as lowercase hexadecimal bytes into `out`, returning bytes written.
    pub fn fmtLowerHex(out: []u8): usize;
}

/// Uppercase hexadecimal formatter trait (`{:X}`).
pub trait UpperHexFmt {
    /// Format `self` as uppercase hexadecimal bytes into `out`, returning bytes written.
    pub fn fmtUpperHex(out: []u8): usize;
}

const HEX_LOWER: string = "0123456789abcdef";
const HEX_UPPER: string = "0123456789ABCDEF";

/// Write a byte slice in Rust `BytesRef` debug format (`b"..."`), mirroring `src/fmt/debug.rs`.
///
/// Printable ASCII characters (`0x20..0x7f`) are emitted verbatim; `\n`, `\r`, `\t`,
/// `\\`, `\"`, `\0` use short escapes; all other bytes use `\xHH`.
pub fn fmtDebugSlice(data: []const u8, out: []u8): usize {
    if (out.len < 3) { return 0; }
    let pos: usize = 0;
    out[pos] = 'b';
    out[pos + 1] = '"';
    pos += 2;

    let i: usize = 0;
    while (i < data.len) : (i += 1) {
        const b = data[i];
        if (b == '\n') {
            if (pos + 2 > out.len) { return 0; }
            out[pos] = '\\';
            out[pos + 1] = 'n';
            pos += 2;
        } else if (b == '\r') {
            if (pos + 2 > out.len) { return 0; }
            out[pos] = '\\';
            out[pos + 1] = 'r';
            pos += 2;
        } else if (b == '\t') {
            if (pos + 2 > out.len) { return 0; }
            out[pos] = '\\';
            out[pos + 1] = 't';
            pos += 2;
        } else if (b == '\\' || b == '"') {
            if (pos + 2 > out.len) { return 0; }
            out[pos] = '\\';
            out[pos + 1] = b;
            pos += 2;
        } else if (b == 0) {
            if (pos + 2 > out.len) { return 0; }
            out[pos] = '\\';
            out[pos + 1] = '0';
            pos += 2;
        } else if (b >= 0x20 && b < 0x7f) {
            if (pos + 1 > out.len) { return 0; }
            out[pos] = b;
            pos += 1;
        } else {
            if (pos + 4 > out.len) { return 0; }
            out[pos] = '\\';
            out[pos + 1] = 'x';
            out[pos + 2] = HEX_LOWER[((b >> 4) & 0x0F) as usize];
            out[pos + 3] = HEX_LOWER[(b & 0x0F) as usize];
            pos += 4;
        }
    }

    if (pos + 1 > out.len) { return 0; }
    out[pos] = '"';
    return pos + 1;
}

/// Write a byte slice as lowercase hexadecimal (`{:02x}`), mirroring `src/fmt/hex.rs`.
pub fn fmtLowerHexSlice(data: []const u8, out: []u8): usize {
    const need = data.len * 2;
    if (need > out.len) { return 0; }
    let i: usize = 0;
    let pos: usize = 0;
    while (i < data.len) : (i += 1) {
        const b = data[i];
        out[pos] = HEX_LOWER[((b >> 4) & 0x0F) as usize];
        out[pos + 1] = HEX_LOWER[(b & 0x0F) as usize];
        pos += 2;
    }
    return pos;
}

/// Write a byte slice as uppercase hexadecimal (`{:02X}`), mirroring `src/fmt/hex.rs`.
pub fn fmtUpperHexSlice(data: []const u8, out: []u8): usize {
    const need = data.len * 2;
    if (need > out.len) { return 0; }
    let i: usize = 0;
    let pos: usize = 0;
    while (i < data.len) : (i += 1) {
        const b = data[i];
        out[pos] = HEX_UPPER[((b >> 4) & 0x0F) as usize];
        out[pos + 1] = HEX_UPPER[(b & 0x0F) as usize];
        pos += 2;
    }
    return pos;
}

/// Internal formatting wrapper mirroring `bytes::fmt::BytesRef<'a>`.
@[Copy, Clone, Debug]
pub struct BytesRef {
    pub data: []const u8,

    /// Wrap a byte slice for `Debug`/`LowerHex`/`UpperHex` formatting.
    pub static fn new(data: []const u8): BytesRef {
        return BytesRef { data: data };
    }
}

impl DebugFmt for BytesRef {
    pub fn fmtDebug(out: []u8): usize {
        return fmtDebugSlice(_.data, out);
    }
}

impl LowerHexFmt for BytesRef {
    pub fn fmtLowerHex(out: []u8): usize {
        return fmtLowerHexSlice(_.data, out);
    }
}

impl UpperHexFmt for BytesRef {
    pub fn fmtUpperHex(out: []u8): usize {
        return fmtUpperHexSlice(_.data, out);
    }
}

// ============================================================================
// Migrated `fmt_impl!` Macro (`src/fmt/mod.rs`, `debug.rs`, `hex.rs`)
// `fmt_impl!(Debug, Bytes)`, `fmt_impl!(Debug, BytesMut)`,
// `fmt_impl!(LowerHex, Bytes)`, `fmt_impl!(LowerHex, BytesMut)`,
// `fmt_impl!(UpperHex, Bytes)`, `fmt_impl!(UpperHex, BytesMut)`
// ============================================================================

impl DebugFmt for Bytes {
    pub fn fmtDebug(out: []u8): usize {
        return fmtDebugSlice(_.asSlice(), out);
    }
}

impl LowerHexFmt for Bytes {
    pub fn fmtLowerHex(out: []u8): usize {
        return fmtLowerHexSlice(_.asSlice(), out);
    }
}

impl UpperHexFmt for Bytes {
    pub fn fmtUpperHex(out: []u8): usize {
        return fmtUpperHexSlice(_.asSlice(), out);
    }
}

impl DebugFmt for BytesMut {
    pub fn fmtDebug(out: []u8): usize {
        return fmtDebugSlice(_.asSlice(), out);
    }
}

impl LowerHexFmt for BytesMut {
    pub fn fmtLowerHex(out: []u8): usize {
        return fmtLowerHexSlice(_.asSlice(), out);
    }
}

impl UpperHexFmt for BytesMut {
    pub fn fmtUpperHex(out: []u8): usize {
        return fmtUpperHexSlice(_.asSlice(), out);
    }
}

// ============================================================================
// Migrated `serde_impl!` Macro (`src/serde.rs`, `@cfg(FEATURE_SERDE)`)
// `serde_impl!(Bytes, BytesVisitor, copy_from_slice, from)`
// `serde_impl!(BytesMut, BytesMutVisitor, from, from_vec)`
// ============================================================================

/// Serde byte-sequence serializer trait mirroring `serde::Serialize` for `Bytes`/`BytesMut`.
@cfg(FEATURE_SERDE)
pub trait SerdeSerializeBytes {
    /// Serialize the contained bytes into `out`, returning bytes written.
    pub fn serializeBytes(out: []u8): usize;
}

/// Serde visitor for `Bytes`, migrated from `serde_impl!(Bytes, BytesVisitor, ...)`.
@cfg(FEATURE_SERDE)
@[Copy, Clone, Debug]
pub struct BytesVisitor {
    /// Maximum preallocation hint cap matching upstream `cmp::min(size_hint, 4096)`.
    pub max_hint: usize,

    /// Construct a new `BytesVisitor` with the default 4096-byte hint cap.
    pub static fn new(): BytesVisitor {
        return BytesVisitor { max_hint: 4096 };
    }

    /// Write the expected type description (`"byte array"`) into `out`.
    pub fn expecting(out: []u8): usize {
        const msg: string = "byte array";
        if (msg.len > out.len) { return 0; }
        return writeStr(msg, out, 0);
    }

    /// Visit a borrowed byte slice (`Visitor::visit_bytes`).
    pub fn visitBytes(v: []const u8): Bytes {
        return Bytes.copyFromSlice(v);
    }

    /// Visit an owned byte buffer (`Visitor::visit_byte_buf`).
    pub fn visitByteBuf(v: []const u8): Bytes {
        return Bytes.copyFromSlice(v);
    }

    /// Visit a UTF-8 string slice (`Visitor::visit_str`).
    pub fn visitStr(v: string): Bytes {
        return Bytes.copyFromSlice(v);
    }

    /// Visit an owned UTF-8 string (`Visitor::visit_string`).
    pub fn visitString(v: string): Bytes {
        return Bytes.copyFromSlice(v);
    }

    /// Visit a sequence of `u8` elements (`Visitor::visit_seq`).
    pub fn visitSeq(seq: []const u8): Bytes {
        return Bytes.copyFromSlice(seq);
    }
}

/// Serde visitor for `BytesMut`, migrated from `serde_impl!(BytesMut, BytesMutVisitor, ...)`.
@cfg(FEATURE_SERDE)
@[Copy, Clone, Debug]
pub struct BytesMutVisitor {
    /// Maximum preallocation hint cap matching upstream `cmp::min(size_hint, 4096)`.
    pub max_hint: usize,

    /// Construct a new `BytesMutVisitor` with the default 4096-byte hint cap.
    pub static fn new(): BytesMutVisitor {
        return BytesMutVisitor { max_hint: 4096 };
    }

    /// Write the expected type description (`"byte array"`) into `out`.
    pub fn expecting(out: []u8): usize {
        const msg: string = "byte array";
        if (msg.len > out.len) { return 0; }
        return writeStr(msg, out, 0);
    }

    /// Visit a borrowed byte slice (`Visitor::visit_bytes`).
    pub fn visitBytes(v: []const u8): BytesMut {
        return BytesMut.fromSlice(v);
    }

    /// Visit an owned byte buffer (`Visitor::visit_byte_buf`).
    pub fn visitByteBuf(v: []const u8): BytesMut {
        return BytesMut.fromSlice(v);
    }

    /// Visit a UTF-8 string slice (`Visitor::visit_str`).
    pub fn visitStr(v: string): BytesMut {
        return BytesMut.fromStr(v);
    }

    /// Visit an owned UTF-8 string (`Visitor::visit_string`).
    pub fn visitString(v: string): BytesMut {
        return BytesMut.fromStr(v);
    }

    /// Visit a sequence of `u8` elements (`Visitor::visit_seq`).
    pub fn visitSeq(seq: []const u8): BytesMut {
        const n = minUsize(seq.len, BYTES_MUT_CAP);
        return BytesMut.fromSlice(seq[0..n]);
    }
}

@cfg(FEATURE_SERDE)
impl SerdeSerializeBytes for Bytes {
    pub fn serializeBytes(out: []u8): usize {
        const s = _.asSlice();
        if (s.len > out.len) { return 0; }
        bytesCopySlice(out, s, s.len);
        return s.len;
    }
}

@cfg(FEATURE_SERDE)
impl SerdeSerializeBytes for BytesMut {
    pub fn serializeBytes(out: []u8): usize {
        const s = _.asSlice();
        if (s.len > out.len) { return 0; }
        bytesCopySlice(out, s, s.len);
        return s.len;
    }
}
