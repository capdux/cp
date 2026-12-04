// Source: crates.io/bytes (https://github.com/tokio-rs/bytes)
// @cap/bytes::size — Zero-heap human-readable byte size parser & formatter
// Preserves 100% backward-compatible npm `bytes` / SI / IEC size helpers.

import { writeU64, writeStr } from "cap:fmt";
import { toLowerByte, isSpace, isDigit, trim } from "cap:ascii";

// ============================================================================
// IEC Binary & SI Decimal Byte Unit Constants
// ============================================================================

/// 1 kibibyte (`1,024` bytes, `2^10`).
pub const KIB: u64 = 1024;
/// 1 mebibyte (`1,048,576` bytes, `2^20`).
pub const MIB: u64 = 1048576;
/// 1 gibibyte (`1,073,741,824` bytes, `2^30`).
pub const GIB: u64 = 1073741824;
/// 1 tebibyte (`1,099,511,627,776` bytes, `2^40`).
pub const TIB: u64 = 1099511627776;
/// 1 pebibyte (`1,125,899,906,842,624` bytes, `2^50`).
pub const PIB: u64 = 1125899906842624;

/// 1 kilobyte (`1,000` bytes, `10^3`).
pub const KB: u64 = 1000;
/// 1 megabyte (`1,000,000` bytes, `10^6`).
pub const MB: u64 = 1000000;
/// 1 gigabyte (`1,000,000,000` bytes, `10^9`).
pub const GB: u64 = 1000000000;
/// 1 terabyte (`1,000,000,000,000` bytes, `10^12`).
pub const TB: u64 = 1000000000000;
/// 1 petabyte (`1,000,000,000,000,000` bytes, `10^15`).
pub const PB: u64 = 1000000000000000;

/// Resolve a byte-size unit suffix (`"b"`, `"kb"`, `"kib"`, `"mb"`, `"mib"`, etc.)
/// to its integer multiplier, or `0` if unrecognized.
fn bytUnitMultiplier(unit: string, binary_default: bool): u64 {
    if (unit.len == 0) {
        return 1;
    }
    let c0: u8 = toLowerByte(unit[0]);
    if (unit.len == 1) {
        if (c0 == 'b') { return 1; }
        if (c0 == 'k') { if (binary_default) { return KIB; } return KB; }
        if (c0 == 'm') { if (binary_default) { return MIB; } return MB; }
        if (c0 == 'g') { if (binary_default) { return GIB; } return GB; }
        if (c0 == 't') { if (binary_default) { return TIB; } return TB; }
        if (c0 == 'p') { if (binary_default) { return PIB; } return PB; }
        return 0;
    }
    let c1: u8 = toLowerByte(unit[1]);
    if (unit.len == 2 && c1 == 'b') {
        if (c0 == 'k') { if (binary_default) { return KIB; } return KB; }
        if (c0 == 'm') { if (binary_default) { return MIB; } return MB; }
        if (c0 == 'g') { if (binary_default) { return GIB; } return GB; }
        if (c0 == 't') { if (binary_default) { return TIB; } return TB; }
        if (c0 == 'p') { if (binary_default) { return PIB; } return PB; }
        return 0;
    }
    if (unit.len == 3 && c1 == 'i' && toLowerByte(unit[2]) == 'b') {
        if (c0 == 'k') { return KIB; }
        if (c0 == 'm') { return MIB; }
        if (c0 == 'g') { return GIB; }
        if (c0 == 't') { return TIB; }
        if (c0 == 'p') { return PIB; }
        return 0;
    }
    return 0;
}

/// Count decimal digits in an unsigned 64-bit integer.
fn bytU64Len(val: u64): usize {
    if (val == 0) { return 1; }
    let n: usize = 0;
    let v = val;
    while (v > 0) {
        v = v / 10;
        n += 1;
    }
    return n;
}

/// Parse a human-readable byte string such as `"100KB"`, `"1.5 GiB"`, `"512mb"`, `"2048"`.
///
/// When `binary_default` is `true` (npm `bytes` compatible), `KB`/`MB`/`GB` use base 1024;
/// when `false` (SI / Rust `bytesize` compatible), `KB`/`MB`/`GB` use base 1000 while
/// `KiB`/`MiB` always use 1024.
///
/// Returns byte count `>= 0` on success, or `-1` on invalid or overflow input.
pub fn parseBytes(input: string, binary_default: bool): i64 {
    const trimmed = trim(input);
    if (trimmed.len == 0) {
        return -1;
    }

    let i: usize = 0;
    const end: usize = trimmed.len;
    let int_part: u64 = 0;
    let has_digit: bool = false;
    while (i < end && isDigit(trimmed[i])) {
        has_digit = true;
        let d: u64 = (trimmed[i] - '0') as u64;
        if (int_part > 900000000000000000) {
            return -1;
        }
        int_part = int_part * 10 + d;
        i += 1;
    }

    let frac_part: u64 = 0;
    let frac_scale: u64 = 1;
    if (i < end && trimmed[i] == '.') {
        i += 1;
        while (i < end && isDigit(trimmed[i])) {
            has_digit = true;
            if (frac_scale < 1000000) {
                frac_part = frac_part * 10 + ((trimmed[i] - '0') as u64);
                frac_scale = frac_scale * 10;
            }
            i += 1;
        }
    }

    if (!has_digit) {
        return -1;
    }

    while (i < end && isSpace(trimmed[i])) {
        i += 1;
    }
    let unit: string = trimmed[i..end];
    let mult: u64 = bytUnitMultiplier(unit, binary_default);
    if (mult == 0) {
        return -1;
    }

    let val_f: f64 = ((int_part as f64) + ((frac_part as f64) / (frac_scale as f64))) * (mult as f64);
    if (val_f > 9000000000000000000.0) {
        return -1;
    }
    return (val_f + 0.5) as i64;
}

/// Convenience wrapper matching npm `bytes.parse()` (base-1024 default for `KB`/`MB`/`GB`).
pub fn parse(input: string): i64 {
    return parseBytes(input, true);
}

/// Format a byte count into a human-readable string (e.g. `"1.50 MiB"` or `"1.50 MB"`).
///
/// - `binary = true` uses base 1024 (`B`, `KiB`, `MiB`, `GiB`, `TiB`, `PiB`).
/// - `binary = false` uses base 1000 (`B`, `KB`, `MB`, `GB`, `TB`, `PB`).
/// - `decimals` specifies `0..=3` fractional digits (ignored for byte counts `< base`).
///
/// Returns the number of bytes written to `out`, or `0` if `out` is too small.
pub fn formatBytes(bytes: u64, binary: bool, decimals: u32, out: []u8): usize {
    let base: u64 = if (binary) KIB else KB;
    if (bytes < base) {
        let need = bytU64Len(bytes) + 2;
        if (need > out.len) { return 0; }
        let pos = writeU64(bytes, out, 0);
        out[pos] = ' ';
        out[pos + 1] = 'B';
        return pos + 2;
    }

    let unit_idx: usize = 0;
    let divisor: u64 = 1;
    while (unit_idx < 5 && (bytes / divisor) >= base) {
        divisor = divisor * base;
        unit_idx += 1;
    }

    let dec_places: u32 = if (decimals > 3) 3 else decimals;
    let pow10: u64 = 1;
    let d: u32 = 0;
    while (d < dec_places) : (d += 1) {
        pow10 = pow10 * 10;
    }

    let scaled_f: f64 = ((bytes as f64) / (divisor as f64)) * (pow10 as f64) + 0.5;
    let scaled: u64 = scaled_f as u64;
    let whole: u64 = scaled / pow10;
    let frac: u64 = scaled % pow10;

    let whole_len = bytU64Len(whole);
    if (whole_len > out.len) { return 0; }
    let pos: usize = writeU64(whole, out, 0);

    if (dec_places > 0) {
        if (pos + 1 + (dec_places as usize) > out.len) { return 0; }
        out[pos] = '.';
        pos += 1;
        let rem: u64 = frac;
        let div10: u64 = pow10 / 10;
        let k: u32 = 0;
        while (k < dec_places) : (k += 1) {
            let dig: u64 = rem / div10;
            out[pos] = ('0' as u8) + (dig as u8);
            pos += 1;
            rem = rem % div10;
            if (div10 >= 10) {
                div10 = div10 / 10;
            }
        }
    }

    let suffix: string = "B";
    if (binary) {
        if (unit_idx == 1) { suffix = "KiB"; }
        if (unit_idx == 2) { suffix = "MiB"; }
        if (unit_idx == 3) { suffix = "GiB"; }
        if (unit_idx == 4) { suffix = "TiB"; }
        if (unit_idx == 5) { suffix = "PiB"; }
    } else {
        if (unit_idx == 1) { suffix = "KB"; }
        if (unit_idx == 2) { suffix = "MB"; }
        if (unit_idx == 3) { suffix = "GB"; }
        if (unit_idx == 4) { suffix = "TB"; }
        if (unit_idx == 5) { suffix = "PB"; }
    }

    if (pos + 1 + suffix.len > out.len) { return 0; }
    out[pos] = ' ';
    pos += 1;
    return writeStr(suffix, out, pos);
}

/// Format using IEC binary units (`KiB`, `MiB`, `GiB`) with 2 decimal places.
pub fn formatIec(bytes: u64, out: []u8): usize {
    return formatBytes(bytes, true, 2, out);
}

/// Format using SI decimal units (`KB`, `MB`, `GB`) with 2 decimal places.
pub fn formatSi(bytes: u64, out: []u8): usize {
    return formatBytes(bytes, false, 2, out);
}
