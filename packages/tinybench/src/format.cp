// Source: crates.io/criterion (https://github.com/bheisler/criterion.rs)
// Human-readable formatting utilities for times, percentages, counts, and throughput.
// Mirrors `criterion/src/format.rs`.

import { TextBuf } from "./error.cp";

const FEATURE_STD: bool = true;

/// Computes `10^exp` for non-negative integer exponents.
fn pow10U64(exp: u32): u64 {
    let result: u64 = 1;
    let i: u32 = 0;
    while (i < exp) {
        result = result * 10;
        i += 1;
    }
    return result;
}

/// Computes `10^exp` as `f64`.
fn pow10F64(exp: u32): f64 {
    let result: f64 = 1.0;
    let i: u32 = 0;
    while (i < exp) {
        result = result * 10.0;
        i += 1;
    }
    return result;
}

/// Formats a non-negative floating-point number with a fixed number of decimal places
/// into a `TextBuf`.
pub fn formatFixed(val: f64, decimals: u32): TextBuf {
    let out = TextBuf.empty();
    let v = val;
    if (v < 0.0) {
        out.pushByte(45);
        v = 0.0 - v;
    }
    const scale = pow10F64(decimals);
    const scaled_f = v * scale + 0.5;
    const scaled = scaled_f as u64;
    const divisor = pow10U64(decimals);
    const int_part = scaled / divisor;
    const frac_part = scaled % divisor;

    out.pushU64(int_part);
    if (decimals > 0) {
        out.pushByte(46);
        // Zero-pad fractional part to `decimals` digits
        let d: u32 = decimals;
        while (d > 0) {
            d -= 1;
            const p = pow10U64(d);
            const digit = ((frac_part / p) % 10) as u8;
            out.pushByte(48 + digit);
        }
    }
    return out;
}

/// Right-aligns a `TextBuf` to at least `width` characters by prepending spaces.
pub fn rightAlign(buf: TextBuf, width: usize): TextBuf {
    if (buf.len >= width) {
        return buf;
    }
    let out = TextBuf.empty();
    let pad = width - buf.len;
    let i: usize = 0;
    while (i < pad) {
        out.pushByte(32);
        i += 1;
    }
    out.pushBuf(buf);
    return out;
}

/// Formats a floating-point number using adaptive precision so that it fits in
/// at most 6 characters, matching `criterion::format::short`.
pub fn short(n: f64): TextBuf {
    if (n < 10.0) {
        return formatFixed(n, 4);
    } else if (n < 100.0) {
        return formatFixed(n, 3);
    } else if (n < 1000.0) {
        return formatFixed(n, 2);
    } else if (n < 10000.0) {
        return formatFixed(n, 1);
    } else {
        return formatFixed(n, 0);
    }
}

/// Formats a signed floating-point number using adaptive precision and an explicit
/// `+` or Unicode minus (`−`) prefix, matching `criterion::format::signed_short`.
pub fn signedShort(n: f64): TextBuf {
    let n_abs = n;
    let is_neg = false;
    if (n < 0.0) {
        is_neg = true;
        n_abs = 0.0 - n;
    }
    let out = TextBuf.empty();
    if (is_neg) {
        // Unicode minus sign U+2212 (UTF-8: 0xE2 0x88 0x92)
        out.pushByte(0xE2);
        out.pushByte(0x88);
        out.pushByte(0x92);
    } else {
        out.pushByte(43); // '+'
    }
    const mag = short(n_abs);
    out.pushBuf(mag);
    return out;
}

/// Formats a fractional change `pct` (e.g. `0.05` -> `5.0000%`) as a percentage
/// string, optionally signed, matching `criterion::format::change`.
pub fn change(pct: f64, signed: bool): TextBuf {
    let out = TextBuf.empty();
    if (signed) {
        const s = signedShort(pct * 100.0);
        const aligned = rightAlign(s, 6);
        out.pushBuf(aligned);
    } else {
        const s = short(pct * 100.0);
        const aligned = rightAlign(s, 6);
        out.pushBuf(aligned);
    }
    out.pushByte(37); // '%'
    return out;
}

/// Formats a duration given in nanoseconds with an appropriate SI unit
/// (`ps`, `ns`, `µs`, `ms`, `s`), matching `criterion::format::time`.
pub fn time(ns: f64): TextBuf {
    let out = TextBuf.empty();
    if (ns < 1.0) {
        const s = rightAlign(short(ns * 1000.0), 6);
        out.pushBuf(s);
        out.pushSlice(" ps");
    } else if (ns < 1000.0) {
        const s = rightAlign(short(ns), 6);
        out.pushBuf(s);
        out.pushSlice(" ns");
    } else if (ns < 1000000.0) {
        const s = rightAlign(short(ns / 1000.0), 6);
        out.pushBuf(s);
        out.pushSlice(" us");
    } else if (ns < 1000000000.0) {
        const s = rightAlign(short(ns / 1000000.0), 6);
        out.pushBuf(s);
        out.pushSlice(" ms");
    } else {
        const s = rightAlign(short(ns / 1000000000.0), 6);
        out.pushBuf(s);
        out.pushSlice(" s");
    }
    return out;
}

/// Formats a benchmark iteration count with SI suffixes (`k`, `M`, `B`),
/// matching `criterion::format::iter_count`.
pub fn iterCount(iterations: u64): TextBuf {
    let out = TextBuf.empty();
    if (iterations < 10000) {
        out.pushU64(iterations);
        out.pushSlice(" iterations");
    } else if (iterations < 1000000) {
        const s = formatFixed((iterations as f64) / 1000.0, 0);
        out.pushBuf(s);
        out.pushSlice("k iterations");
    } else if (iterations < 10000000) {
        const s = formatFixed((iterations as f64) / 1000000.0, 1);
        out.pushBuf(s);
        out.pushSlice("M iterations");
    } else if (iterations < 1000000000) {
        const s = formatFixed((iterations as f64) / 1000000.0, 0);
        out.pushBuf(s);
        out.pushSlice("M iterations");
    } else if (iterations < 10000000000) {
        const s = formatFixed((iterations as f64) / 1000000000.0, 1);
        out.pushBuf(s);
        out.pushSlice("B iterations");
    } else {
        const s = formatFixed((iterations as f64) / 1000000000.0, 0);
        out.pushBuf(s);
        out.pushSlice("B iterations");
    }
    return out;
}

/// Formats an unsigned 64-bit integer with thousands separators,
/// matching `criterion::format::thousands_sep`.
pub fn thousandsSep(n: u64, sep: u8): TextBuf {
    let out = TextBuf.empty();
    let rem = n;
    let trailing = false;
    const powers: [4]u32 = [9, 6, 3, 0];
    let idx: usize = 0;
    while (idx < 4) {
        const pow = powers[idx];
        const base = pow10U64(pow);
        const group = rem / base;
        if (pow == 0 || trailing || group != 0) {
            if (!trailing) {
                out.pushU64(group);
            } else {
                // Zero-pad to 3 digits
                const d2 = ((group / 100) % 10) as u8;
                const d1 = ((group / 10) % 10) as u8;
                const d0 = (group % 10) as u8;
                out.pushByte(48 + d2);
                out.pushByte(48 + d1);
                out.pushByte(48 + d0);
            }
            if (pow != 0) {
                out.pushByte(sep);
            }
            trailing = true;
        }
        rem = rem % base;
        idx += 1;
    }
    return out;
}

/// Formats a floating-point value as an integer with comma thousands-separators,
/// matching `criterion::format::integer`.
pub fn integer(n: f64): TextBuf {
    if (n <= 0.0) {
        return TextBuf.fromSlice("0");
    }
    return thousandsSep(n as u64, 44);
}

/// Formats a byte throughput rate (bytes per second) in binary or decimal units.
pub fn formatBytesPerSec(bytes_per_sec: f64, decimal: bool): TextBuf {
    const k: f64 = if (decimal) { 1000.0 } else { 1024.0 };
    let out = TextBuf.empty();
    if (bytes_per_sec < k) {
        out.pushBuf(short(bytes_per_sec));
        out.pushSlice(" B/s");
    } else if (bytes_per_sec < k * k) {
        out.pushBuf(short(bytes_per_sec / k));
        if (decimal) { out.pushSlice(" KB/s"); } else { out.pushSlice(" KiB/s"); }
    } else if (bytes_per_sec < k * k * k) {
        out.pushBuf(short(bytes_per_sec / (k * k)));
        if (decimal) { out.pushSlice(" MB/s"); } else { out.pushSlice(" MiB/s"); }
    } else if (bytes_per_sec < k * k * k * k) {
        out.pushBuf(short(bytes_per_sec / (k * k * k)));
        if (decimal) { out.pushSlice(" GB/s"); } else { out.pushSlice(" GiB/s"); }
    } else {
        out.pushBuf(short(bytes_per_sec / (k * k * k * k)));
        if (decimal) { out.pushSlice(" TB/s"); } else { out.pushSlice(" TiB/s"); }
    }
    return out;
}

/// Formats an element throughput rate (elements per second) with SI prefixes.
pub fn formatElementsPerSec(elems_per_sec: f64): TextBuf {
    let out = TextBuf.empty();
    if (elems_per_sec < 1000.0) {
        out.pushBuf(short(elems_per_sec));
        out.pushSlice(" elem/s");
    } else if (elems_per_sec < 1000000.0) {
        out.pushBuf(short(elems_per_sec / 1000.0));
        out.pushSlice(" Kelem/s");
    } else if (elems_per_sec < 1000000000.0) {
        out.pushBuf(short(elems_per_sec / 1000000.0));
        out.pushSlice(" Melem/s");
    } else {
        out.pushBuf(short(elems_per_sec / 1000000000.0));
        out.pushSlice(" Gelem/s");
    }
    return out;
}

/// Formats a bit throughput rate (bits per second) with SI prefixes.
pub fn formatBitsPerSec(bits_per_sec: f64): TextBuf {
    let out = TextBuf.empty();
    if (bits_per_sec < 1000.0) {
        out.pushBuf(short(bits_per_sec));
        out.pushSlice(" b/s");
    } else if (bits_per_sec < 1000000.0) {
        out.pushBuf(short(bits_per_sec / 1000.0));
        out.pushSlice(" Kb/s");
    } else if (bits_per_sec < 1000000000.0) {
        out.pushBuf(short(bits_per_sec / 1000000.0));
        out.pushSlice(" Mb/s");
    } else {
        out.pushBuf(short(bits_per_sec / 1000000000.0));
        out.pushSlice(" Gb/s");
    }
    return out;
}

/// Formats a p-value in Criterion CLI style (e.g. `p = 0.00 < 0.05`).
@cfg(FEATURE_STD)
pub fn formatPValue(p_value: f64, significance_level: f64): TextBuf {
    let out = TextBuf.fromSlice("p = ");
    out.pushBuf(formatFixed(p_value, 2));
    if (p_value < significance_level) {
        out.pushSlice(" < ");
    } else {
        out.pushSlice(" > ");
    }
    out.pushBuf(formatFixed(significance_level, 2));
    return out;
}
