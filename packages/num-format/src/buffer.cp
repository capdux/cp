// Stack-allocated formatting `Buffer`, integer formatting routines for `u8..u128` and
// `i8..i128`, `writeFormattedInt`, and `toFormattedString`, ported 1:1 from
// `num-format/src/buffer.rs`, `impls/integers.rs`, `to_formatted_string.rs`, and `write_formatted.rs`.

import { MAX_BUF_LEN, DIGIT_TABLE } from "./constants.cp";
import { Grouping } from "./grouping.cp";
import { FormatSpec } from "./format.cp";
import { Locale } from "./locale_enum.cp";
import { localeToFormatSpec } from "./locale_signs.cp";

/// Stack-allocated formatted string result returned by `toFormattedString*`.
pub struct FormattedString {
    pub buf: [191]u8;
    pub len: usize;

    pub static fn empty(): FormattedString {
        return FormattedString { buf: [0; 191], len: 0 };
    }

    pub fn asBytes(): []const u8 {
        return _.buf[0.._.len];
    }

    pub fn asStr(): []const u8 {
        return _.buf[0.._.len];
    }

    pub fn isEmpty(): bool {
        return _.len == 0;
    }

    pub fn eqBytes(other: []const u8): bool {
        if (_.len != other.len) {
            return false;
        }
        let i: usize = 0;
        while (i < _.len) {
            if (_.buf[i] != other[i]) {
                return false;
            }
            i += 1;
        }
        return true;
    }
}

/// A stack-allocated buffer for formatting integers without heap allocation
/// (mirrors `num_format::Buffer`).
pub struct Buffer {
    pub inner: [191]u8;
    pub pos: usize;
    pub end: usize;

    /// Constructs a new, empty stack-allocated `Buffer`.
    pub static fn init(): Buffer {
        return Buffer {
            inner: [0; 191],
            pos: MAX_BUF_LEN,
            end: MAX_BUF_LEN,
        };
    }

    /// Returns a `&[u8]` view into the formatted buffer contents.
    pub fn asBytes(): []const u8 {
        return _.inner[_.pos.._.end];
    }

    /// Returns a string slice view into the formatted buffer contents.
    pub fn asStr(): []const u8 {
        return _.inner[_.pos.._.end];
    }

    /// Returns the length in bytes of the formatted output.
    pub fn len(): usize {
        return _.end - _.pos;
    }

    /// Returns true if the buffer is empty.
    pub fn isEmpty(): bool {
        return _.pos >= _.end;
    }

    /// Copies the buffer contents into a `FormattedString`.
    pub fn toFormattedStringVal(): FormattedString {
        let out = FormattedString.empty();
        let n = _.len();
        let i: usize = 0;
        while (i < n) {
            out.buf[i] = _.inner[_.pos + i];
            i += 1;
        }
        out.len = n;
        return out;
    }

    /// Prepends `bytes` at the current write cursor `_.pos` (writing right-to-left).
    fn prependBytes(*_, bytes: []const u8) {
        let n = bytes.len;
        if (n == 0 || n > _.pos) {
            return;
        }
        _.pos = _.pos - n;
        let i: usize = 0;
        while (i < n) {
            _.inner[_.pos + i] = bytes[i];
            i += 1;
        }
    }

    /// Core right-to-left formatter for an unsigned 128-bit magnitude with optional negative sign.
    fn writeU128Core(*_, mag_in: u128, is_neg: bool, spec: FormatSpec): usize {
        _.pos = MAX_BUF_LEN;
        _.end = MAX_BUF_LEN;

        if (mag_in == 0) {
            _.pos -= 1;
            _.inner[_.pos] = '0';
            return 1;
        }

        let sep = spec.separator();
        let grp = spec.grouping();
        let use_sep = sep.len > 0 && grp != Grouping.Posix;

        let val = mag_in;
        let digits_in_group: usize = 0;
        let group_size: usize = 3;

        while (val > 0) {
            if (use_sep && digits_in_group == group_size) {
                _.prependBytes(sep);
                digits_in_group = 0;
                if (grp == Grouping.Indian) {
                    group_size = 2;
                }
            }
            let rem = (val % 10) as u8;
            val = val / 10;
            _.pos -= 1;
            _.inner[_.pos] = ('0' as u8) + rem;
            digits_in_group += 1;
        }

        if (is_neg) {
            _.prependBytes(spec.minusSign());
        }

        return _.end - _.pos;
    }

    /// Core right-to-left formatter for an unsigned 64-bit magnitude with optional negative sign
    /// (fast path using `u64` division and `DIGIT_TABLE`).
    fn writeU64Core(*_, mag_in: u64, is_neg: bool, spec: FormatSpec): usize {
        _.pos = MAX_BUF_LEN;
        _.end = MAX_BUF_LEN;

        if (mag_in == 0) {
            _.pos -= 1;
            _.inner[_.pos] = '0';
            return 1;
        }

        let sep = spec.separator();
        let grp = spec.grouping();
        let use_sep = sep.len > 0 && grp != Grouping.Posix;

        // Fast Posix (no separator) path using 2-digit lookup table
        if (!use_sep) {
            let val = mag_in;
            while (val >= 100) {
                let d2 = ((val % 100) * 2) as usize;
                val = val / 100;
                _.pos -= 2;
                _.inner[_.pos] = DIGIT_TABLE[d2];
                _.inner[_.pos + 1] = DIGIT_TABLE[d2 + 1];
            }
            if (val >= 10) {
                let d2 = (val * 2) as usize;
                _.pos -= 2;
                _.inner[_.pos] = DIGIT_TABLE[d2];
                _.inner[_.pos + 1] = DIGIT_TABLE[d2 + 1];
            } else if (val > 0) {
                _.pos -= 1;
                _.inner[_.pos] = ('0' as u8) + (val as u8);
            }
            if (is_neg) {
                _.prependBytes(spec.minusSign());
            }
            return _.end - _.pos;
        }

        let val = mag_in;
        let digits_in_group: usize = 0;
        let group_size: usize = 3;

        while (val > 0) {
            if (digits_in_group == group_size) {
                _.prependBytes(sep);
                digits_in_group = 0;
                if (grp == Grouping.Indian) {
                    group_size = 2;
                }
            }
            let rem = (val % 10) as u8;
            val = val / 10;
            _.pos -= 1;
            _.inner[_.pos] = ('0' as u8) + rem;
            digits_in_group += 1;
        }

        if (is_neg) {
            _.prependBytes(spec.minusSign());
        }

        return _.end - _.pos;
    }

    // ---- Unsigned integer formatting methods (u8..u128, usize) ----

    /// Formats a `u8` into this buffer using `spec`, returning bytes written.
    pub fn writeFormattedU8(*_, n: u8, spec: FormatSpec): usize {
        return _.writeU64Core(n as u64, false, spec);
    }

    /// Formats a `u16` into this buffer using `spec`, returning bytes written.
    pub fn writeFormattedU16(*_, n: u16, spec: FormatSpec): usize {
        return _.writeU64Core(n as u64, false, spec);
    }

    /// Formats a `u32` into this buffer using `spec`, returning bytes written.
    pub fn writeFormattedU32(*_, n: u32, spec: FormatSpec): usize {
        return _.writeU64Core(n as u64, false, spec);
    }

    /// Formats a `u64` into this buffer using `spec`, returning bytes written.
    pub fn writeFormattedU64(*_, n: u64, spec: FormatSpec): usize {
        return _.writeU64Core(n, false, spec);
    }

    /// Formats a `usize` into this buffer using `spec`, returning bytes written.
    pub fn writeFormattedUsize(*_, n: usize, spec: FormatSpec): usize {
        return _.writeU64Core(n as u64, false, spec);
    }

    /// Formats a `u128` into this buffer using `spec`, returning bytes written.
    pub fn writeFormattedU128(*_, n: u128, spec: FormatSpec): usize {
        return _.writeU128Core(n, false, spec);
    }

    // ---- Signed integer formatting methods (i8..i128, isize) ----

    /// Formats an `i8` into this buffer using `spec`, returning bytes written.
    pub fn writeFormattedI8(*_, n: i8, spec: FormatSpec): usize {
        return _.writeFormattedI64(n as i64, spec);
    }

    /// Formats an `i16` into this buffer using `spec`, returning bytes written.
    pub fn writeFormattedI16(*_, n: i16, spec: FormatSpec): usize {
        return _.writeFormattedI64(n as i64, spec);
    }

    /// Formats an `i32` into this buffer using `spec`, returning bytes written.
    pub fn writeFormattedI32(*_, n: i32, spec: FormatSpec): usize {
        return _.writeFormattedI64(n as i64, spec);
    }

    /// Formats an `i64` into this buffer using `spec`, returning bytes written.
    pub fn writeFormattedI64(*_, n: i64, spec: FormatSpec): usize {
        if (n < 0) {
            // Safe magnitude calculation even for i64::MIN (-9223372036854775808)
            let mag: u64 = (-(n + 1)) as u64 + 1;
            return _.writeU64Core(mag, true, spec);
        }
        return _.writeU64Core(n as u64, false, spec);
    }

    /// Formats an `isize` into this buffer using `spec`, returning bytes written.
    pub fn writeFormattedIsize(*_, n: isize, spec: FormatSpec): usize {
        return _.writeFormattedI64(n as i64, spec);
    }

    /// Formats an `i128` into this buffer using `spec`, returning bytes written.
    pub fn writeFormattedI128(*_, n: i128, spec: FormatSpec): usize {
        if (n < 0) {
            let mag: u128 = (-(n + 1)) as u128 + 1;
            return _.writeU128Core(mag, true, spec);
        }
        return _.writeU128Core(n as u128, false, spec);
    }

    /// Convenience alias for formatting an `i64` with a `FormatSpec`.
    pub fn writeFormattedInt(*_, n: i64, spec: FormatSpec): usize {
        return _.writeFormattedI64(n, spec);
    }

    /// Convenience alias for formatting an `i64` directly with a `Locale`.
    pub fn writeFormattedLocale(*_, n: i64, loc: Locale): usize {
        return _.writeFormattedI64(n, localeToFormatSpec(loc));
    }
}

// ============================================================================
// Top-level free functions (`writeFormattedInt`, `toFormattedString`, etc.)
// ============================================================================

/// Writes a formatted `i64` into output byte slice `dst` using `spec`,
/// returning the number of bytes written (or `0` if `dst` is too small).
pub fn writeFormattedInt(dst: []u8, n: i64, spec: FormatSpec): usize {
    let buf = Buffer.init();
    let len = buf.writeFormattedI64(n, spec);
    if (len > dst.len) {
        return 0;
    }
    let src = buf.asBytes();
    let i: usize = 0;
    while (i < len) {
        dst[i] = src[i];
        i += 1;
    }
    return len;
}

/// Writes a formatted `i64` into output byte slice `dst` using `loc`,
/// returning the number of bytes written (or `0` if `dst` is too small).
pub fn writeFormattedIntLocale(dst: []u8, n: i64, loc: Locale): usize {
    return writeFormattedInt(dst, n, localeToFormatSpec(loc));
}

/// Formats an `i64` into a `FormattedString` using `spec`
/// (mirrors `ToFormattedString::to_formatted_string`).
pub fn toFormattedString(n: i64, spec: FormatSpec): FormattedString {
    let buf = Buffer.init();
    * = buf.writeFormattedI64(n, spec);
    return buf.toFormattedStringVal();
}

/// Formats an `i64` into a `FormattedString` using `loc`.
pub fn toFormattedStringLocale(n: i64, loc: Locale): FormattedString {
    return toFormattedString(n, localeToFormatSpec(loc));
}

/// Formats a `u64` into a `FormattedString` using `spec`.
pub fn toFormattedStringU64(n: u64, spec: FormatSpec): FormattedString {
    let buf = Buffer.init();
    * = buf.writeFormattedU64(n, spec);
    return buf.toFormattedStringVal();
}

/// Formats a `u128` into a `FormattedString` using `spec`.
pub fn toFormattedStringU128(n: u128, spec: FormatSpec): FormattedString {
    let buf = Buffer.init();
    * = buf.writeFormattedU128(n, spec);
    return buf.toFormattedStringVal();
}

/// Formats an `i128` into a `FormattedString` using `spec`.
pub fn toFormattedStringI128(n: i128, spec: FormatSpec): FormattedString {
    let buf = Buffer.init();
    * = buf.writeFormattedI128(n, spec);
    return buf.toFormattedStringVal();
}
