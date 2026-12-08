// RFC 8878 FSE NCount header encoder, mode selector, table validator, and bit-cost estimator.
// Mirrors crates.io/ruzstd/src/fse/fse_encoder.rs header encoding and validation.

const std = @import("std");
import { BitWriter, highBit32 } from "./bit_io.cp";
import { SymbolCompressionMode } from "./blocks.cp";
import {
    FSE_MAX_ACCURACY_LOG,
    FSE_LL_MAX_ACCURACY_LOG,
    FSE_ML_MAX_ACCURACY_LOG,
    FSE_OF_MAX_ACCURACY_LOG,
    PREDEFINED_LL_DIST,
    PREDEFINED_LL_ACCURACY_LOG,
    PREDEFINED_ML_DIST,
    PREDEFINED_ML_ACCURACY_LOG,
    PREDEFINED_OF_DIST,
    PREDEFINED_OF_ACCURACY_LOG,
    FseTable,
    normalizeCounts,
} from "./fse.cp";

// ============================================================================
// RFC 8878 FSE NCount Header Writer
// ============================================================================

/// Encode an FSE normalized probability table (`probs`, `accuracy_log`) into RFC 8878 NCount header bytes.
/// The output can be parsed directly by `FseTable.buildFromHeader`.
pub fn writeNCount(
    alloc: std.mem.Allocator,
    probs: []const i16,
    accuracy_log: u8,
    out: *std.ArrayListUnmanaged(u8),
): !void {
    if (accuracy_log < 5 or accuracy_log > FSE_MAX_ACCURACY_LOG) {
        return error.AccuracyLogTooLarge;
    }
    const table_size: i32 = @as(i32, 1) << @as(u5, @intCast(accuracy_log));
    let bw = BitWriter.init();
    defer bw.deinit(alloc);

    // First 4 bits: accuracy_log - 5
    try bw.writeBits(alloc, @as(u64, accuracy_log - 5), 4);

    let remaining: i32 = table_size + 1;
    let threshold: i32 = table_size;
    let nb_bits: u8 = accuracy_log + 1;

    let sym: usize = 0;
    let prev_is_zero = false;

    while (remaining > 1 and sym < probs.len) {
        if (prev_is_zero) {
            let zero_run: usize = 0;
            while (sym + zero_run < probs.len and probs[sym + zero_run] == 0) {
                zero_run += 1;
            }
            let r = zero_run;
            while (r >= 3) {
                try bw.writeBits(alloc, 3, 2);
                r -= 3;
            }
            try bw.writeBits(alloc, @as(u64, r), 2);
            sym += zero_run;
            if (sym >= probs.len) {
                break;
            }
        }

        const p = probs[sym];
        const count_val: i32 = @as(i32, p) + 1; // -1 -> 0, 0 -> 1, k -> k+1
        const max_val: i32 = (2 * threshold - 1) - remaining;
        const small_bits: u8 = if (nb_bits > 0) nb_bits - 1 else 0;

        if (count_val < max_val) {
            try bw.writeBits(alloc, @as(u64, @intCast(count_val)), small_bits);
        } else {
            let encoded = count_val;
            if (encoded >= threshold) {
                encoded += max_val;
            }
            try bw.writeBits(alloc, @as(u64, @intCast(encoded)), nb_bits);
        }

        if (p == -1) {
            remaining -= 1;
        } else if (p > 0) {
            remaining -= @as(i32, p);
        }
        prev_is_zero = (p == 0);
        sym += 1;

        while (remaining < threshold and nb_bits > 1) {
            nb_bits -= 1;
            threshold >>= 1;
        }
    }

    if (remaining != 1) {
        return error.ProbabilitySumMismatch;
    }

    try bw.finishAligned(alloc);
    try out.appendSlice(alloc, bw.asSlice());
}

// ============================================================================
// FSE Table Validation & Diagnostics
// ============================================================================

/// Summary report produced by validating an `FseTable`.
pub struct FseValidationReport {
    valid: bool,
    table_size: usize,
    accuracy_log: u8,
    distinct_symbols: usize,
    max_symbol: u8,
    min_bits: u8,
    max_bits: u8,
}

/// Inspect and validate an initialized `FseTable`.
pub fn validateFseTable(table: *const FseTable): FseValidationReport {
    if (!table.initialized or table.entries.items.len == 0) {
        return FseValidationReport {
            valid: false,
            table_size: 0,
            accuracy_log: 0,
            distinct_symbols: 0,
            max_symbol: 0,
            min_bits: 0,
            max_bits: 0,
        };
    }

    const expected_size: usize = @as(usize, 1) << @as(u5, @intCast(table.accuracy_log));
    let seen: [256]bool = undefined;
    let i: usize = 0;
    while (i < 256) { seen[i] = false; i += 1; }

    let max_sym: u8 = 0;
    let min_b: u8 = 255;
    let max_b: u8 = 0;
    let valid = (table.entries.items.len == expected_size);

    for (e of table.entries.items) {
        seen[e.symbol] = true;
        if (e.symbol > max_sym) { max_sym = e.symbol; }
        if (e.num_bits < min_b) { min_b = e.num_bits; }
        if (e.num_bits > max_b) { max_b = e.num_bits; }
        const max_next = @as(usize, e.baseline) + ((@as(usize, 1) << @as(u5, @intCast(e.num_bits))) - 1);
        if (max_next >= expected_size) {
            valid = false;
        }
    }

    let distinct: usize = 0;
    i = 0;
    while (i < 256) {
        if (seen[i]) { distinct += 1; }
        i += 1;
    }

    return FseValidationReport {
        valid: valid,
        table_size: table.entries.items.len,
        accuracy_log: table.accuracy_log,
        distinct_symbols: distinct,
        max_symbol: max_sym,
        min_bits: if (min_b == 255) 0 else min_b,
        max_bits: max_b,
    };
}

// ============================================================================
// Sequence Symbol Distribution Analyzer & Mode Selector
// ============================================================================

/// Histogram and statistics for a sequence symbol stream (LL, OF, or ML).
pub struct SymbolHistogram {
    counts: [64]u32,
    max_symbol: u8,
    total_count: u32,
    distinct_count: u8,
    single_symbol: u8,

    pub static fn build(symbols: []const u8): SymbolHistogram {
        let counts: [64]u32 = undefined;
        let i: usize = 0;
        while (i < 64) { counts[i] = 0; i += 1; }

        let max_s: u8 = 0;
        let distinct: u8 = 0;
        let single_s: u8 = 0;
        for (s of symbols) {
            if (s < 64) {
                if (counts[s] == 0) {
                    distinct += 1;
                    single_s = s;
                }
                counts[s] += 1;
                if (s > max_s) { max_s = s; }
            }
        }
        return SymbolHistogram {
            counts: counts,
            max_symbol: max_s,
            total_count: @intCast(symbols.len),
            distinct_count: distinct,
            single_symbol: single_s,
        };
    }

    /// Estimate the optimal FSE accuracy log (5..max_log) for this symbol histogram.
    pub fn optimalAccuracyLog(max_log: u8): u8 {
        if (_.total_count == 0 or _.distinct_count <= 1) {
            return 5;
        }
        let log: u8 = highBit32(_.total_count) -| 2;
        const min_log: u8 = highBit32(@as(u32, _.distinct_count)) + 1;
        if (log < min_log) { log = min_log; }
        if (log < 5) { log = 5; }
        if (log > max_log) { log = max_log; }
        return log;
    }

    /// Estimate bit cost of encoding this stream under a given normalized probability distribution.
    pub fn estimateBitCost(probs: []const i16, accuracy_log: u8): u64 {
        if (_.total_count == 0) { return 0; }
        let bits: u64 = 0;
        let s: usize = 0;
        while (s <= @as(usize, _.max_symbol) and s < 64) {
            const c = _.counts[s];
            if (c > 0) {
                if (s >= probs.len or probs[s] == 0) {
                    return 0xffff_ffff_ffff; // symbol unsupported by distribution
                }
                const p: u32 = if (probs[s] == -1) 1 else @intCast(probs[s]);
                const sym_bits: u64 = @as(u64, accuracy_log) - @as(u64, highBit32(p));
                bits += @as(u64, c) * (if (sym_bits == 0) 1 else sym_bits);
            }
            s += 1;
        }
        return bits;
    }

    /// Choose the best `SymbolCompressionMode` (RLE, Predefined, or FSE Compressed)
    /// for a given stream kind (`0=LL`, `1=OF`, `2=ML`).
    pub fn selectMode(kind: u8): SymbolCompressionMode {
        if (_.distinct_count <= 1) {
            return SymbolCompressionMode.rle;
        }

        const predef_cost = switch (kind) {
            0 => _.estimateBitCost(&PREDEFINED_LL_DIST, PREDEFINED_LL_ACCURACY_LOG),
            1 => _.estimateBitCost(&PREDEFINED_OF_DIST, PREDEFINED_OF_ACCURACY_LOG),
            else => _.estimateBitCost(&PREDEFINED_ML_DIST, PREDEFINED_ML_ACCURACY_LOG),
        };

        if (_.total_count < 32 and predef_cost < 0xffff_ffff_ffff) {
            return SymbolCompressionMode.predefined;
        }

        const max_log: u8 = if (kind == 0) FSE_LL_MAX_ACCURACY_LOG else if (kind == 1) FSE_OF_MAX_ACCURACY_LOG else FSE_ML_MAX_ACCURACY_LOG;
        const acc_log = _.optimalAccuracyLog(max_log);
        let norm: [64]i16 = undefined;
        let i: usize = 0;
        while (i < 64) { norm[i] = 0; i += 1; }

        normalizeCounts(_.counts[0..@as(usize, _.max_symbol) + 1], _.total_count, acc_log, norm[0..@as(usize, _.max_symbol) + 1]) catch {
            return SymbolCompressionMode.predefined;
        };

        const custom_bits = _.estimateBitCost(norm[0..@as(usize, _.max_symbol) + 1], acc_log);
        const header_overhead_bits: u64 = (@as(u64, _.max_symbol) + 2) * 5;
        if (custom_bits + header_overhead_bits < predef_cost) {
            return SymbolCompressionMode.fse_compressed;
        }
        return SymbolCompressionMode.predefined;
    }
}
