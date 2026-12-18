// packages/hex-conservative/src/display.cp
// 1:1 port of hex-conservative 1.3.0 `src/display.rs`

const std = @import("std");
import { Case, Table } from "./table.cp";
import { BufEncoder } from "./buf_encoder.cp";

/// Horizontal alignment for padded hex formatting.
pub enum Alignment {
    Left,
    Right,
    Center,
}

/// Formatting options mirroring Rust's `core::fmt::Formatter` options for hex display:
/// - `case`: Lower or Upper
/// - `alternate`: `#` flag (`0x` prefix)
/// - `width`: minimum output width
/// - `precision`: maximum number of hex characters to emit
/// - `align_mode`: Left / Right / Center alignment when padding to `width`
/// - `fill`: padding character (ASCII byte, default `' '`)
/// - `backward`: display bytes in reverse order (as used by `rust-bitcoin` hashes)
pub struct HexFormatOptions {
    pub case: Case,
    pub alternate: bool,
    pub width: usize?,
    pub precision: usize?,
    pub align_mode: Alignment,
    pub fill: u8,
    pub backward: bool,

    pub static fn defaultOptions(): HexFormatOptions {
        return HexFormatOptions {
            case: Case.Lower,
            alternate: false,
            width: null,
            precision: null,
            align_mode: Alignment.Left,
            fill: ' ',
            backward: false,
        };
    }

    pub static fn lower(): HexFormatOptions {
        return HexFormatOptions.defaultOptions();
    }

    pub static fn upper(): HexFormatOptions {
        let o = HexFormatOptions.defaultOptions();
        o.case = Case.Upper;
        return o;
    }

    pub static fn withAlternate(c: Case): HexFormatOptions {
        let o = HexFormatOptions.defaultOptions();
        o.case = c;
        o.alternate = true;
        return o;
    }
}

/// Appends `count` copies of `fill_byte` into `out` using `encoder` as a chunk buffer.
fn appendPadding(
    alloc: std.mem.Allocator,
    out: *std.ArrayListUnmanaged(u8),
    fill_byte: u8,
    count: usize,
    encoder: *BufEncoder,
): !void_placeholder {
    if (count == 0) return 0;
    encoder.clear();
    const chunk_len = encoder.putFillerByte(fill_byte, count);
    if (chunk_len == 0) return 0;
    const padding = encoder.asStr();
    const full_chunks = count / chunk_len;
    let i: usize = 0;
    while (i < full_chunks) {
        try out.appendSlice(alloc, padding);
        i += 1;
    }
    const rem = count % chunk_len;
    if (rem > 0) {
        try out.appendSlice(alloc, padding[0..rem]);
    }
    encoder.clear();
    return 0;
}

type void_placeholder = u8;

/// Computes left and right padding counts for a hex string of `bytes_len` raw bytes.
fn computePadding(bytes_len: usize, opts: HexFormatOptions): [2]usize {
    const width = opts.width ?? return .{ 0, 0 };
    const full_len = if (opts.alternate) bytes_len * 2 + 2 else bytes_len * 2;
    let str_len = full_len;
    if (max_p := opts.precision) {
        if (max_p < str_len) {
            str_len = max_p;
        }
    }
    if (str_len >= width) {
        return .{ 0, 0 };
    }
    const pad_total = width - str_len;
    if (opts.align_mode == Alignment.Left) {
        return .{ 0, pad_total };
    } else if (opts.align_mode == Alignment.Right) {
        return .{ pad_total, 0 };
    } else {
        const left = pad_total / 2;
        const right = (pad_total + 1) / 2;
        return .{ left, right };
    }
}

/// Core buffered hex formatter supporting width, alignment, fill, `#` alternate prefix, precision, and backward order.
pub fn formatHexInto(
    alloc: std.mem.Allocator,
    out: *std.ArrayListUnmanaged(u8),
    bytes: []const u8,
    opts: HexFormatOptions,
): !usize {
    const start_len = out.items.len;
    let encoder = BufEncoder.init(opts.case);
    const pads = computePadding(bytes.len, opts);
    const pad_left = pads[0];
    const pad_right = pads[1];

    if (pad_left > 0) {
        * = try appendPadding(alloc, out, opts.fill, pad_left, &encoder);
    }

    if (opts.alternate) {
        try out.appendSlice(alloc, "0x");
    }

    const tbl = Table.forCase(opts.case);
    let max_hex_chars: usize = bytes.len * 2;
    if (prec := opts.precision) {
        if (prec < max_hex_chars) {
            max_hex_chars = prec;
        }
    }

    const full_bytes = max_hex_chars / 2;
    const has_half_byte = (max_hex_chars % 2) == 1;

    if (!opts.backward) {
        let offset: usize = 0;
        while (offset < full_bytes) {
            const rem = full_bytes - offset;
            const chunk_n = if (rem < 512) rem else 512;
            encoder.clear();
            * = encoder.putBytes(bytes[offset..offset + chunk_n]);
            try out.appendSlice(alloc, encoder.asStr());
            offset += chunk_n;
        }
        if (has_half_byte && full_bytes < bytes.len) {
            const pair = tbl.byteToBytes(bytes[full_bytes]);
            try out.append(alloc, pair[0]);
        }
    } else {
        // Backward byte order: emit from bytes[bytes.len - 1] down to bytes[0]
        let emitted: usize = 0;
        while (emitted < full_bytes) {
            const rem = full_bytes - emitted;
            const chunk_n = if (rem < 512) rem else 512;
            const end_idx = bytes.len - emitted;
            const start_idx = end_idx - chunk_n;
            encoder.clear();
            * = encoder.putBytesRev(bytes[start_idx..end_idx]);
            try out.appendSlice(alloc, encoder.asStr());
            emitted += chunk_n;
        }
        if (has_half_byte && full_bytes < bytes.len) {
            const b = bytes[bytes.len - 1 - full_bytes];
            const pair = tbl.byteToBytes(b);
            try out.append(alloc, pair[0]);
        }
    }

    if (pad_right > 0) {
        * = try appendPadding(alloc, out, opts.fill, pad_right, &encoder);
    }

    return out.items.len - start_len;
}

/// Displays a byte slice as hex.
///
/// Mirrors Rust `hex_conservative::display::DisplayByteSlice<'a>` and `DisplayHex`.
pub struct DisplayByteSlice {
    pub bytes: []const u8,

    /// Wraps a byte slice for hex display.
    pub static fn init(bytes: []const u8): DisplayByteSlice {
        return DisplayByteSlice { bytes: bytes };
    }

    /// Hints how many bytes to reserve when creating a hex string (`bytes.len * 2`).
    pub fn hexReserveSuggestion(): usize {
        return _.bytes.len * 2;
    }

    /// Creates a lower-hex-encoded string.
    pub fn toLowerHexString(alloc: std.mem.Allocator): ![]u8 {
        return _.toHexString(alloc, Case.Lower);
    }

    /// Creates an upper-hex-encoded string.
    pub fn toUpperHexString(alloc: std.mem.Allocator): ![]u8 {
        return _.toHexString(alloc, Case.Upper);
    }

    /// Creates a hex-encoded string in the given `Case`.
    pub fn toHexString(alloc: std.mem.Allocator, c: Case): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        try _.appendHexToString(alloc, c, &out);
        return out.toOwnedSlice(alloc);
    }

    /// Appends hex-encoded content to an existing byte list.
    pub fn appendHexToString(alloc: std.mem.Allocator, c: Case, out: *std.ArrayListUnmanaged(u8)): !usize {
        try out.ensureUnusedCapacity(alloc, _.hexReserveSuggestion());
        let opts = HexFormatOptions.defaultOptions();
        opts.case = c;
        return formatHexInto(alloc, out, _.bytes, opts);
    }

    /// Formats the byte slice with full `HexFormatOptions` (width, fill, alignment, precision, `#`, backward).
    pub fn formatWithOptions(alloc: std.mem.Allocator, opts: HexFormatOptions): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        * = try formatHexInto(alloc, &out, _.bytes, opts);
        return out.toOwnedSlice(alloc);
    }

    /// Formats in reverse byte order (like Bitcoin block/tx hashes).
    pub fn toBackwardHexString(alloc: std.mem.Allocator, c: Case): ![]u8 {
        let opts = HexFormatOptions.defaultOptions();
        opts.case = c;
        opts.backward = true;
        return _.formatWithOptions(alloc, opts);
    }

    /// Equality comparison of underlying byte slices.
    pub fn eq(other: DisplayByteSlice): bool {
        if (_.bytes.len != other.bytes.len) return false;
        let i: usize = 0;
        while (i < _.bytes.len) {
            if (_.bytes[i] != other.bytes[i]) return false;
            i += 1;
        }
        return true;
    }
}

/// Wraps `bytes` in a `DisplayByteSlice` (equivalent to `bytes.as_hex()`).
pub fn asHex(bytes: []const u8): DisplayByteSlice {
    return DisplayByteSlice.init(bytes);
}

/// Encodes `bytes` to a lowercase hex string.
pub fn toLowerHexString(alloc: std.mem.Allocator, bytes: []const u8): ![]u8 {
    return DisplayByteSlice.init(bytes).toLowerHexString(alloc);
}

/// Encodes `bytes` to an uppercase hex string.
pub fn toUpperHexString(alloc: std.mem.Allocator, bytes: []const u8): ![]u8 {
    return DisplayByteSlice.init(bytes).toUpperHexString(alloc);
}

/// Encodes `bytes` to a hex string in the given `Case`.
pub fn toHexString(alloc: std.mem.Allocator, bytes: []const u8, c: Case): ![]u8 {
    return DisplayByteSlice.init(bytes).toHexString(alloc, c);
}

/// Appends hex-encoded `bytes` to `out`.
pub fn appendHexToString(alloc: std.mem.Allocator, bytes: []const u8, c: Case, out: *std.ArrayListUnmanaged(u8)): !usize {
    return DisplayByteSlice.init(bytes).appendHexToString(alloc, c, out);
}

/// Formats bytes as hex enforcing `bytes.len <= max_len` (mirrors `fmt_hex_max!`).
pub fn fmtHexMax(
    alloc: std.mem.Allocator,
    out: *std.ArrayListUnmanaged(u8),
    max_len: usize,
    bytes: []const u8,
    c: Case,
): !usize {
    if (bytes.len > max_len) return error.LengthExceedsMax;
    let opts = HexFormatOptions.defaultOptions();
    opts.case = c;
    return formatHexInto(alloc, out, bytes, opts);
}

/// Formats bytes as hex enforcing `bytes.len == exact_len` (mirrors `fmt_hex_exact!`).
pub fn fmtHexExact(
    alloc: std.mem.Allocator,
    out: *std.ArrayListUnmanaged(u8),
    exact_len: usize,
    bytes: []const u8,
    c: Case,
): !usize {
    if (bytes.len != exact_len) return error.LengthMismatch;
    return fmtHexMax(alloc, out, exact_len, bytes, c);
}

/// Formats bytes as lowercase hex enforcing `bytes.len <= max_len` (mirrors `fmt_hex_lower!`).
pub fn fmtHexLower(
    alloc: std.mem.Allocator,
    out: *std.ArrayListUnmanaged(u8),
    max_len: usize,
    bytes: []const u8,
): !usize {
    return fmtHexMax(alloc, out, max_len, bytes, Case.Lower);
}

/// Formats bytes as uppercase hex enforcing `bytes.len <= max_len` (mirrors `fmt_hex_upper!`).
pub fn fmtHexUpper(
    alloc: std.mem.Allocator,
    out: *std.ArrayListUnmanaged(u8),
    max_len: usize,
    bytes: []const u8,
): !usize {
    return fmtHexMax(alloc, out, max_len, bytes, Case.Upper);
}

/// Streaming writer that encodes all written raw bytes as hex characters into an internal buffer.
///
/// Mirrors Rust `hex_conservative::display::HexWriter<T>`.
pub struct HexWriter {
    buf: std.ArrayListUnmanaged(u8),
    table: Table,
    alloc: std.mem.Allocator,

    /// Creates a `HexWriter` encoding bytes in the given `Case`.
    pub static fn init(alloc: std.mem.Allocator, c: Case): HexWriter {
        return HexWriter {
            buf: std.ArrayListUnmanaged(u8).empty,
            table: Table.forCase(c),
            alloc: alloc,
        };
    }

    /// Releases the internal buffer.
    pub fn deinit(*_) {
        _.buf.deinit(_.alloc);
    }

    /// Writes `data` bytes as hex characters, returning the number of input bytes written.
    pub fn write(*_, data: []const u8): !usize {
        try _.buf.ensureUnusedCapacity(_.alloc, data.len * 2);
        let i: usize = 0;
        while (i < data.len) {
            const pair = _.table.byteToBytes(data[i]);
            try _.buf.append(_.alloc, pair[0]);
            try _.buf.append(_.alloc, pair[1]);
            i += 1;
        }
        return data.len;
    }

    /// No-op flush (mirrors `std::io::Write::flush`).
    pub fn flush(*_) {
    }

    /// Returns the accumulated hex string slice.
    pub fn asStr(): []const u8 {
        return _.buf.items;
    }

    /// Consumes the writer buffer and returns an owned slice of the hex output.
    pub fn toOwnedSlice(*_): ![]u8 {
        return _.buf.toOwnedSlice(_.alloc);
    }
}
