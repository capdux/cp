// PIZ histogram analysis, symbol compaction diagnostics, and 16-bit channel packing utilities.
// Supporting module for OpenEXR PIZ compression (`src/compression/piz/`).

const std = @import("std");
import { ExrError } from "../../error.cp";
import { U16_RANGE, BITMAP_SIZE } from "./mod.cp";

/// Summary statistics of a 16-bit symbol stream for PIZ compression analysis.
pub struct PizHistogramStats {
    pub total_symbols: usize,
    pub unique_symbols: usize,
    pub min_symbol: u16,
    pub max_symbol: u16,
    pub bitmap_span_bytes: usize,
    pub uses_14bit_wavelet: bool,
}

/// Analyze a 16-bit sample slice and compute PIZ bitmap & wavelet eligibility statistics.
pub fn analyzePizSymbols(allocator: std.mem.Allocator, data: []const u16): PizHistogramStats ! ExrError {
    if (data.len == 0) {
        return PizHistogramStats {
            total_symbols: 0,
            unique_symbols: 0,
            min_symbol: 0,
            max_symbol: 0,
            bitmap_span_bytes: 0,
            uses_14bit_wavelet: true,
        };
    }

    let bitmap = unsafe { allocator.alloc(u8, BITMAP_SIZE) } catch return ExrError.OutOfMemory;
    defer { unsafe { allocator.free(bitmap); } }
    @memset(bitmap, 0);

    let min_sym: u16 = 0xFFFF;
    let max_sym: u16 = 0;

    for (v of data) {
        if (v < min_sym) min_sym = v;
        if (v > max_sym) max_sym = v;
        bitmap[(v >> 3) as usize] |= (@as(u8, 1) << (@as(u3, @truncate(v & 7))));
    }

    let unique: usize = 0;
    let min_nz: usize = BITMAP_SIZE;
    let max_nz: usize = 0;
    let i: usize = 0;
    while (i < BITMAP_SIZE) : (i += 1) {
        if (bitmap[i] != 0) {
            unique += @popCount(bitmap[i]) as usize;
            if (i < min_nz) min_nz = i;
            if (i > max_nz) max_nz = i;
        }
    }

    const span: usize = if (min_nz <= max_nz) (max_nz - min_nz + 1) else 0;
    return PizHistogramStats {
        total_symbols: data.len,
        unique_symbols: unique,
        min_symbol: min_sym,
        max_symbol: max_sym,
        bitmap_span_bytes: span,
        uses_14bit_wavelet: unique < (1 << 14),
    };
}

/// Estimate Shannon entropy (in bits per 16-bit symbol) of `data`.
pub fn estimateEntropyBitsPerSymbol(allocator: std.mem.Allocator, data: []const u16): f64 ! ExrError {
    if (data.len == 0) return 0.0;
    let counts = unsafe { allocator.alloc(u32, U16_RANGE) } catch return ExrError.OutOfMemory;
    defer { unsafe { allocator.free(counts); } }
    @memset(counts, 0);

    for (v of data) {
        counts[v as usize] += 1;
    }

    const inv_n: f64 = 1.0 / (data.len as f64);
    let entropy: f64 = 0.0;
    for (c of counts) {
        if (c > 0) {
            const p = (c as f64) * inv_n;
            entropy -= p * std.math.log2(p);
        }
    }
    return entropy;
}

/// Split a slice of 32-bit values into two interleaved 16-bit planes (low16, high16) as used by PIZ.
pub fn splitU32ToU16Lanes(src: []const u32, dst: []u16): void ! ExrError {
    if (dst.len < src.len * 2) return ExrError.Invalid;
    let i: usize = 0;
    while (i < src.len) : (i += 1) {
        dst[i * 2] = (src[i] & 0xFFFF) as u16;
        dst[i * 2 + 1] = ((src[i] >> 16) & 0xFFFF) as u16;
    }
}

/// Merge two interleaved 16-bit planes back into 32-bit values.
pub fn mergeU16LanesToU32(src: []const u16, dst: []u32): void ! ExrError {
    if (src.len < dst.len * 2) return ExrError.Invalid;
    let i: usize = 0;
    while (i < dst.len) : (i += 1) {
        const lo: u32 = src[i * 2] as u32;
        const hi: u32 = src[i * 2 + 1] as u32;
        dst[i] = lo | (hi << 16);
    }
}
