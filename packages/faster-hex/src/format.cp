// faster-hex/src/format.cp — Borrowed Hex and LeadingDigits formatting views.
// Ported 1:1 from crates.io/faster-hex@2.1.0 `src/format.rs` and `src/format/leading.rs`.

import {
    EncodeSliceResult,
    OwnedHexString,
    hexEncodeCustom,
    encodePrefix,
    encodePrefixOdd,
    encodePrefixUninit,
} from "./encode.cp";

/// Horizontal text alignment for padded `Hex` / `LeadingDigits` formatting.
pub enum Alignment {
    Left,
    Right,
    Center,
}

/// Formatting flags mirroring Rust's `core::fmt::Formatter` options for `Hex` and `LeadingDigits`.
///
/// - `alternate`: `#` flag — prepends `"0x"` (even for uppercase output and empty slices)
/// - `sign_plus`: `+` flag — prepends `"+"`
/// - `upper`: `true` for `UpperHex` (`{:X}`), `false` for `Display`/`LowerHex` (`{}` / `{:x}`)
/// - `width`: optional minimum field width
/// - `fill`: padding fill byte (defaults to `' '`)
/// - `align`: optional alignment (defaults to `Alignment.Right`)
/// - `zero_pad`: `0` flag — pads with `'0'` after sign/prefix, overriding `fill` and `align`
pub struct FormatOptions {
    pub upper: bool,
    pub alternate: bool,
    pub sign_plus: bool,
    pub width: usize?,
    pub fill: u8,
    pub alignment: Alignment?,
    pub zero_pad: bool,

    /// Default lowercase formatting (`{}` / `{:x}`).
    pub static fn lower(): FormatOptions {
        return FormatOptions {
            upper: false,
            alternate: false,
            sign_plus: false,
            width: null,
            fill: ' ',
            alignment: null,
            zero_pad: false,
        };
    }

    /// Default uppercase formatting (`{:X}`).
    pub static fn upperHex(): FormatOptions {
        return FormatOptions {
            upper: true,
            alternate: false,
            sign_plus: false,
            width: null,
            fill: ' ',
            alignment: null,
            zero_pad: false,
        };
    }

    /// Lowercase with `0x` prefix (`{:#x}`).
    pub static fn lowerAlt(): FormatOptions {
        return FormatOptions {
            upper: false,
            alternate: true,
            sign_plus: false,
            width: null,
            fill: ' ',
            alignment: null,
            zero_pad: false,
        };
    }

    /// Uppercase with `0x` prefix (`{:#X}`).
    pub static fn upperAlt(): FormatOptions {
        return FormatOptions {
            upper: true,
            alternate: true,
            sign_plus: false,
            width: null,
            fill: ' ',
            alignment: null,
            zero_pad: false,
        };
    }
}

fn appendFill(allocator: std.mem.Allocator, out: *std.ArrayList(u8), fill_ch: u8, count: usize) {
    if (count == 0) return;
    let rem = count;
    if (fill_ch == ' ') {
        const spaces = "                                ";
        while (rem >= spaces.len) {
            out.appendSlice(allocator, spaces) catch @panic("faster-hex out of memory");
            rem -= spaces.len;
        }
        if (rem > 0) {
            out.appendSlice(allocator, spaces[0..rem]) catch @panic("faster-hex out of memory");
        }
        return;
    }
    if (fill_ch == '0') {
        const zeros = "00000000000000000000000000000000";
        while (rem >= zeros.len) {
            out.appendSlice(allocator, zeros) catch @panic("faster-hex out of memory");
            rem -= zeros.len;
        }
        if (rem > 0) {
            out.appendSlice(allocator, zeros[0..rem]) catch @panic("faster-hex out of memory");
        }
        return;
    }
    out.appendNTimes(allocator, fill_ch, count) catch @panic("faster-hex out of memory");
}

fn saturatingMul2(n: usize): usize {
    const res = @mulWithOverflow(n, 2);
    if (res[1] != 0) return std.math.maxInt(usize);
    return res[0];
}

fn saturatingAdd(a: usize, b: usize): usize {
    const res = @addWithOverflow(a, b);
    if (res[1] != 0) return std.math.maxInt(usize);
    return res[0];
}

fn divCeilUsize(n: usize, d: usize): usize {
    if (n == 0) return 0;
    return ((n - 1) / d) + 1;
}

/// A borrowed hexadecimal view of a byte slice, available without allocation (`faster_hex::Hex`).
///
/// Every byte produces two digits in source order, including leading zeroes.
pub struct Hex {
    /// Borrowed input byte slice.
    pub bytes: []const u8,

    /// Borrows `input_bytes` for hexadecimal formatting without copying or allocating.
    pub static fn new(input_bytes: []const u8): Hex {
        return Hex { bytes: input_bytes };
    }

    /// Selects at most `count` leading hexadecimal digits for formatting or encoding
    /// (`Hex::leading_digits`).
    ///
    /// An odd `count` ends with the high nibble of the last selected byte.
    pub fn leadingDigits(count: usize): LeadingDigits {
        const needed_bytes = divCeilUsize(count, 2);
        if (needed_bytes <= _.bytes.len) {
            return LeadingDigits {
                hex: Hex.new(_.bytes[0..needed_bytes]),
                omit_low_nibble: (count & 1) != 0,
            };
        }
        return LeadingDigits {
            hex: Hex.new(_.bytes),
            omit_low_nibble: false,
        };
    }

    /// Appends the formatted hex representation into `out` according to `opts`.
    pub fn formatInto(allocator: std.mem.Allocator, out: *std.ArrayList(u8), opts: FormatOptions) {
        if (w := opts.width) {
            _.formatPadded(allocator, out, opts, w);
            return;
        }
        if (opts.sign_plus) {
            out.append(allocator, '+') catch @panic("faster-hex out of memory");
        }
        if (opts.alternate) {
            out.appendSlice(allocator, "0x") catch @panic("faster-hex out of memory");
        }
        _.writeHex(allocator, out, opts.upper);
    }

    /// Formats with field width, alignment, and fill/zero padding.
    pub fn formatPadded(
        allocator: std.mem.Allocator,
        out: *std.ArrayList(u8),
        opts: FormatOptions,
        target_width: usize,
    ) {
        const pfx_len: usize = if (opts.alternate) 2 else 0;
        const sgn_len: usize = if (opts.sign_plus) 1 else 0;
        const content_len = saturatingAdd(saturatingAdd(saturatingMul2(_.bytes.len), pfx_len), sgn_len);
        const padding: usize = if (target_width > content_len) target_width - content_len else 0;

        let left_pad: usize = 0;
        let right_pad: usize = 0;
        if (!opts.zero_pad) {
            const eff_align = opts.alignment orelse Alignment.Right;
            switch (eff_align) {
                .Left => {
                    left_pad = 0;
                    right_pad = padding;
                },
                .Right => {
                    left_pad = padding;
                    right_pad = 0;
                },
                .Center => {
                    left_pad = padding / 2;
                    right_pad = padding - left_pad;
                },
            }
        }

        appendFill(allocator, out, opts.fill, left_pad);
        if (opts.sign_plus) {
            out.append(allocator, '+') catch @panic("faster-hex out of memory");
        }
        if (opts.alternate) {
            out.appendSlice(allocator, "0x") catch @panic("faster-hex out of memory");
        }
        if (opts.zero_pad) {
            appendFill(allocator, out, '0', padding);
        }
        _.writeHex(allocator, out, opts.upper);
        appendFill(allocator, out, opts.fill, right_pad);
    }

    /// Streams raw hex digits in bounded stack chunks (256 B for short, 1024 B for long).
    pub fn writeHex(allocator: std.mem.Allocator, out: *std.ArrayList(u8), upper_case: bool) {
        if (_.bytes.len == 0) return;
        if (_.bytes.len <= 128) {
            let stack_buf: [256]u8 = std.mem.zeroes([256]u8);
            const res = hexEncodeCustom(_.bytes, &stack_buf, upper_case);
            out.appendSlice(allocator, res.unwrap()) catch @panic("faster-hex out of memory");
            return;
        }
        let chunk_buf: [1024]u8 = std.mem.zeroes([1024]u8);
        let pos: usize = 0;
        while (pos < _.bytes.len) {
            const rem = _.bytes.len - pos;
            const take = if (rem < 512) rem else 512;
            const res = hexEncodeCustom(_.bytes[pos..(pos + take)], &chunk_buf, upper_case);
            out.appendSlice(allocator, res.unwrap()) catch @panic("faster-hex out of memory");
            pos += take;
        }
    }

    /// Formats this `Hex` view into a new `OwnedHexString` using `opts`.
    pub fn toFormattedString(allocator: std.mem.Allocator, opts: FormatOptions): OwnedHexString {
        let list: std.ArrayList(u8) = .empty;
        _.formatInto(allocator, &list, opts);
        return OwnedHexString {
            buf: list,
            allocator: allocator,
        };
    }

    /// Formats as lowercase hex string (`Display` / `LowerHex`).
    pub fn toString(allocator: std.mem.Allocator): OwnedHexString {
        return _.toFormattedString(allocator, FormatOptions.lower());
    }

    /// Formats as uppercase hex string (`UpperHex`).
    pub fn toUpperString(allocator: std.mem.Allocator): OwnedHexString {
        return _.toFormattedString(allocator, FormatOptions.upperHex());
    }
}

/// A borrowed view of the leading hexadecimal digits selected by `Hex.leadingDigits(count)`
/// (`faster_hex::LeadingDigits`).
pub struct LeadingDigits {
    /// Underlying borrowed `Hex` slice covering the selected bytes.
    pub hex: Hex,
    /// When `true`, omits the low nibble of the last byte (odd digit count).
    pub omit_low_nibble: bool,

    /// Returns the exact number of visible hex digits represented by this view.
    pub fn digitCount(): usize {
        const pairs = _.hex.bytes.len * 2;
        if (_.omit_low_nibble && pairs > 0) {
            return pairs - 1;
        }
        return pairs;
    }

    /// Encodes the selected lowercase digits into caller-provided `dst` without allocating
    /// (`LeadingDigits::encode_to`).
    ///
    /// No space is needed for the omitted low nibble of an odd-length prefix.
    pub fn encodeTo(dst: []u8): EncodeSliceResult {
        if (_.omit_low_nibble) {
            return encodePrefixOdd(_.hex.bytes, dst);
        }
        return encodePrefix(_.hex.bytes, dst);
    }

    /// Appends the formatted leading digits into `out` according to `opts`.
    pub fn formatInto(allocator: std.mem.Allocator, out: *std.ArrayList(u8), opts: FormatOptions) {
        if (w := opts.width) {
            _.formatPadded(allocator, out, opts, w);
            return;
        }
        if (opts.sign_plus) {
            out.append(allocator, '+') catch @panic("faster-hex out of memory");
        }
        if (opts.alternate) {
            out.appendSlice(allocator, "0x") catch @panic("faster-hex out of memory");
        }
        _.writeDigits(allocator, out, opts.upper);
    }

    /// Formats leading digits with width, alignment, and fill/zero padding.
    pub fn formatPadded(
        allocator: std.mem.Allocator,
        out: *std.ArrayList(u8),
        opts: FormatOptions,
        target_width: usize,
    ) {
        const pfx_len: usize = if (opts.alternate) 2 else 0;
        const sgn_len: usize = if (opts.sign_plus) 1 else 0;
        const digits = _.digitCount();
        const content_len = saturatingAdd(saturatingAdd(digits, pfx_len), sgn_len);
        const padding: usize = if (target_width > content_len) target_width - content_len else 0;

        let left_pad: usize = 0;
        let right_pad: usize = 0;
        if (!opts.zero_pad) {
            const eff_align = opts.alignment orelse Alignment.Right;
            switch (eff_align) {
                .Left => {
                    left_pad = 0;
                    right_pad = padding;
                },
                .Right => {
                    left_pad = padding;
                    right_pad = 0;
                },
                .Center => {
                    left_pad = padding / 2;
                    right_pad = padding - left_pad;
                },
            }
        }

        appendFill(allocator, out, opts.fill, left_pad);
        if (opts.sign_plus) {
            out.append(allocator, '+') catch @panic("faster-hex out of memory");
        }
        if (opts.alternate) {
            out.appendSlice(allocator, "0x") catch @panic("faster-hex out of memory");
        }
        if (opts.zero_pad) {
            appendFill(allocator, out, '0', padding);
        }
        _.writeDigits(allocator, out, opts.upper);
        appendFill(allocator, out, opts.fill, right_pad);
    }

    /// Streams the visible leading hex digits into `out`.
    pub fn writeDigits(allocator: std.mem.Allocator, out: *std.ArrayList(u8), upper_case: bool) {
        const src = _.hex.bytes;
        if (src.len == 0) return;
        if (src.len <= 128) {
            let stack_buf: [256]u8 = std.mem.zeroes([256]u8);
            const pair_digits = src.len * 2;
            encodePrefixUninit(src, stack_buf[0..pair_digits], upper_case);
            const visible = if (_.omit_low_nibble) pair_digits - 1 else pair_digits;
            out.appendSlice(allocator, stack_buf[0..visible]) catch @panic("faster-hex out of memory");
            return;
        }
        let chunk_buf: [1024]u8 = std.mem.zeroes([1024]u8);
        let pos: usize = 0;
        while (pos < src.len) {
            const rem = src.len - pos;
            const take = if (rem < 512) rem else 512;
            const pair_digits = take * 2;
            encodePrefixUninit(src[pos..(pos + take)], chunk_buf[0..pair_digits], upper_case);
            pos += take;
            const trim = _.omit_low_nibble && pos >= src.len;
            const visible = if (trim) pair_digits - 1 else pair_digits;
            out.appendSlice(allocator, chunk_buf[0..visible]) catch @panic("faster-hex out of memory");
        }
    }

    /// Formats this `LeadingDigits` view into an owned string using `opts`.
    pub fn toFormattedString(allocator: std.mem.Allocator, opts: FormatOptions): OwnedHexString {
        let list: std.ArrayList(u8) = .empty;
        _.formatInto(allocator, &list, opts);
        return OwnedHexString {
            buf: list,
            allocator: allocator,
        };
    }

    /// Formats as a lowercase string (`Display` / `LowerHex`).
    pub fn toString(allocator: std.mem.Allocator): OwnedHexString {
        return _.toFormattedString(allocator, FormatOptions.lower());
    }
}
