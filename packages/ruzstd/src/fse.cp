// RFC 8878 Finite State Entropy (tANS) table builder, decoder, and encoder.
// Mirrors crates.io/ruzstd/src/fse/{mod.rs,fse_decoder.rs,fse_encoder.rs}.

const std = @import("std");
import { BitReader, BitReaderReversed, BitWriter, highBit32 } from "./bit_io.cp";

pub const FSE_MAX_ACCURACY_LOG: u8 = 15;
pub const FSE_LL_MAX_ACCURACY_LOG: u8 = 9;
pub const FSE_ML_MAX_ACCURACY_LOG: u8 = 9;
pub const FSE_OF_MAX_ACCURACY_LOG: u8 = 8;
pub const FSE_HUF_MAX_ACCURACY_LOG: u8 = 6;

/// Predefined RFC 8878 Literal Length normalized distribution (accuracy_log = 6, 36 symbols).
pub const PREDEFINED_LL_DIST: [36]i16 = [
    4, 3, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 1, 1, 1,
    2, 2, 2, 2, 2, 2, 2, 2, 2, 3, 2, 1, 1, 1, 1, 1,
    -1, -1, -1, -1,
];
pub const PREDEFINED_LL_ACCURACY_LOG: u8 = 6;

/// Predefined RFC 8878 Match Length normalized distribution (accuracy_log = 6, 53 symbols).
pub const PREDEFINED_ML_DIST: [53]i16 = [
    1, 4, 3, 2, 2, 2, 2, 2, 2, 1, 1, 1, 1, 1, 1, 1,
    1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1,
    1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, -1, -1,
    -1, -1, -1, -1, -1,
];
pub const PREDEFINED_ML_ACCURACY_LOG: u8 = 6;

/// Predefined RFC 8878 Offset Code normalized distribution (accuracy_log = 5, 29 symbols).
pub const PREDEFINED_OF_DIST: [29]i16 = [
    1, 1, 1, 1, 1, 1, 2, 2, 2, 1, 1, 1, 1, 1, 1, 1,
    1, 1, 1, 1, 1, 1, 1, 1, -1, -1, -1, -1, -1,
];
pub const PREDEFINED_OF_ACCURACY_LOG: u8 = 5;

/// Single entry in an FSE decoding table.
pub struct FseDecodeEntry {
    symbol: u8,
    num_bits: u8,
    baseline: u16,
}

/// FSE decoding table (tANS state machine).
pub struct FseTable {
    accuracy_log: u8,
    entries: std.ArrayListUnmanaged(FseDecodeEntry),
    initialized: bool,

    pub static fn empty(): FseTable {
        return FseTable {
            accuracy_log: 0,
            entries: std.ArrayListUnmanaged(FseDecodeEntry).empty,
            initialized: false,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.entries.deinit(alloc);
        _.initialized = false;
    }

    pub fn clone(alloc: std.mem.Allocator): !FseTable {
        let out = FseTable.empty();
        errdefer out.deinit(alloc);
        out.accuracy_log = _.accuracy_log;
        out.initialized = _.initialized;
        try out.entries.appendSlice(alloc, _.entries.items);
        return out;
    }

    pub fn isInitialized(): bool {
        return _.initialized;
    }

    /// Build a 1-entry RLE FSE table that always outputs `symbol` with 0 bits consumed.
    pub fn buildRle(*_, alloc: std.mem.Allocator, symbol: u8): !void {
        _.entries.clearRetainingCapacity();
        _.accuracy_log = 0;
        try _.entries.append(alloc, FseDecodeEntry {
            symbol: symbol,
            num_bits: 0,
            baseline: 0,
        });
        _.initialized = true;
    }

    /// Build decoding table from normalized symbol probabilities (`-1` = less-than-1 probability).
    pub fn buildFromDistribution(*_, alloc: std.mem.Allocator, probs: []const i16, accuracy_log: u8): !void {
        if (accuracy_log > FSE_MAX_ACCURACY_LOG) {
            return error.AccuracyLogTooLarge;
        }
        const table_size: usize = @as(usize, 1) << @as(u5, @intCast(accuracy_log));
        const table_mask: usize = table_size - 1;
        const step: usize = (table_size >> 1) + (table_size >> 3) + 3;

        _.entries.clearRetainingCapacity();
        try _.entries.resize(alloc, table_size);

        let sym_next: [256]u16 = undefined;
        let high_threshold: usize = table_size - 1;
        let prob_sum: i32 = 0;

        // First pass: place "less than 1" (-1) symbols at the top of the table
        let s: usize = 0;
        while (s < probs.len and s < 256) {
            const p = probs[s];
            if (p == -1) {
                _.entries.items[high_threshold] = FseDecodeEntry {
                    symbol: @intCast(s),
                    num_bits: 0,
                    baseline: 0,
                };
                if (high_threshold > 0) {
                    high_threshold -= 1;
                }
                sym_next[s] = 1;
                prob_sum += 1;
            } else if (p > 0) {
                sym_next[s] = @intCast(p);
                prob_sum += @as(i32, p);
            } else {
                sym_next[s] = 0;
            }
            s += 1;
        }

        if (prob_sum != @as(i32, @intCast(table_size))) {
            return error.ProbabilitySumMismatch;
        }

        // Second pass: spread remaining symbols across the table using RFC 8878 step
        let pos: usize = 0;
        s = 0;
        while (s < probs.len and s < 256) {
            const p = probs[s];
            if (p > 0) {
                let count: i16 = 0;
                while (count < p) {
                    _.entries.items[pos] = FseDecodeEntry {
                        symbol: @intCast(s),
                        num_bits: 0,
                        baseline: 0,
                    };
                    pos = (pos + step) & table_mask;
                    while (pos > high_threshold) {
                        pos = (pos + step) & table_mask;
                    }
                    count += 1;
                }
            }
            s += 1;
        }

        if (pos != 0) {
            return error.ProbabilitySumMismatch;
        }

        // Third pass: compute num_bits and baseline for each state
        let i: usize = 0;
        while (i < table_size) {
            const sym = _.entries.items[i].symbol;
            const next_state = sym_next[sym];
            sym_next[sym] = next_state + 1;
            const hb = highBit32(@as(u32, next_state));
            const nb: u8 = accuracy_log - hb;
            const base: u16 = @intCast((@as(u32, next_state) << @as(u5, @intCast(nb))) - @as(u32, @intCast(table_size)));
            _.entries.items[i].num_bits = nb;
            _.entries.items[i].baseline = base;
            i += 1;
        }

        _.accuracy_log = accuracy_log;
        _.initialized = true;
    }

    /// Build predefined RFC 8878 LL table.
    pub fn buildPredefinedLL(*_, alloc: std.mem.Allocator): !void {
        try _.buildFromDistribution(alloc, &PREDEFINED_LL_DIST, PREDEFINED_LL_ACCURACY_LOG);
    }

    /// Build predefined RFC 8878 ML table.
    pub fn buildPredefinedML(*_, alloc: std.mem.Allocator): !void {
        try _.buildFromDistribution(alloc, &PREDEFINED_ML_DIST, PREDEFINED_ML_ACCURACY_LOG);
    }

    /// Build predefined RFC 8878 OF table.
    pub fn buildPredefinedOF(*_, alloc: std.mem.Allocator): !void {
        try _.buildFromDistribution(alloc, &PREDEFINED_OF_DIST, PREDEFINED_OF_ACCURACY_LOG);
    }

    /// Parse an RFC 8878 FSE NCount table description header from `src` and build the table.
    /// Returns the number of bytes consumed from `src`.
    pub fn buildFromHeader(*_, alloc: std.mem.Allocator, src: []const u8, max_symbol: usize, max_log: u8): !usize {
        if (src.len == 0) {
            return error.NotEnoughBytes;
        }
        let br = BitReader.init(src);
        const acc_log: u8 = @intCast((try br.getBits(4)) + 5);
        if (acc_log > max_log or acc_log > FSE_MAX_ACCURACY_LOG) {
            return error.AccuracyLogTooLarge;
        }

        let probs: [256]i16 = undefined;
        let idx: usize = 0;
        while (idx < 256) {
            probs[idx] = 0;
            idx += 1;
        }

        let remaining: i32 = (@as(i32, 1) << @as(u5, @intCast(acc_log))) + 1;
        let threshold: i32 = @as(i32, 1) << @as(u5, @intCast(acc_log));
        let nb_bits: u8 = acc_log + 1;
        let sym: usize = 0;
        let prev_is_zero = false;

        while (remaining > 1 and sym <= max_symbol) {
            if (prev_is_zero) {
                let repeat: usize = 0;
                while (true) {
                    const r = try br.getBits(2);
                    repeat += @as(usize, @intCast(r));
                    if (r != 3) { break; }
                }
                sym += repeat;
                if (sym > max_symbol + 1) {
                    return error.SymbolCountExceeded;
                }
            }
            if (sym > max_symbol) {
                break;
            }

            const max_val: i32 = (2 * threshold - 1) - remaining;
            const small_bits: u8 = if (nb_bits > 0) nb_bits - 1 else 0;
            const low_val: i32 = @intCast(try br.peekBits(small_bits));
            let val: i32 = 0;
            if (low_val < max_val) {
                br.consume(small_bits);
                val = low_val;
            } else {
                const full_val: i32 = @intCast(try br.getBits(nb_bits));
                if (full_val >= threshold) {
                    val = full_val - max_val;
                } else {
                    val = full_val;
                }
            }

            const prob: i16 = @intCast(val - 1);
            probs[sym] = prob;
            if (prob == -1) {
                remaining -= 1;
            } else {
                remaining -= @as(i32, prob);
            }
            prev_is_zero = (prob == 0);
            sym += 1;

            while (remaining < threshold and nb_bits > 1) {
                nb_bits -= 1;
                threshold >>= 1;
            }
        }

        if (remaining != 1) {
            return error.ProbabilitySumMismatch;
        }

        try _.buildFromDistribution(alloc, probs[0..sym], acc_log);
        const consumed = br.bytesConsumed();
        return if (consumed == 0) 1 else consumed;
    }
}

/// Active FSE decoder state bound to an `FseTable`.
pub struct FseDecoder {
    state: usize,

    pub static fn init(table: *const FseTable, br: *BitReaderReversed): !FseDecoder {
        if (!table.initialized) {
            return error.EmptyTable;
        }
        const st: usize = if (table.accuracy_log == 0) 0 else @intCast(try br.getBits(table.accuracy_log));
        if (st >= table.entries.items.len) {
            return error.InvalidState;
        }
        return FseDecoder { state: st };
    }

    pub fn peekSymbol(table: *const FseTable): u8 {
        return table.entries.items[_.state].symbol;
    }

    pub fn updateState(*_, table: *const FseTable, br: *BitReaderReversed): !void {
        const entry = table.entries.items[_.state];
        const bits: usize = if (entry.num_bits == 0) 0 else @intCast(try br.getBits(entry.num_bits));
        const next_st = @as(usize, entry.baseline) + bits;
        if (next_st >= table.entries.items.len) {
            return error.InvalidState;
        }
        _.state = next_st;
    }

    pub fn decodeSymbol(*_, table: *const FseTable, br: *BitReaderReversed): !u8 {
        const sym = _.peekSymbol(table);
        try _.updateState(table, br);
        return sym;
    }
}

// ============================================================================
// FSE Encoder (tANS encoding table & state transitions)
// ============================================================================

/// Per-symbol compression transform parameters for FSE encoding.
pub struct FseSymbolTransform {
    delta_find_state: i32,
    delta_nb_bits: u32,
}

/// FSE encoding table built from a normalized probability distribution.
pub struct FseEncodeTable {
    accuracy_log: u8,
    state_table: std.ArrayListUnmanaged(u16),
    symbol_tt: [256]FseSymbolTransform,
    max_symbol: u8,

    pub static fn empty(): FseEncodeTable {
        let tt: [256]FseSymbolTransform = undefined;
        let i: usize = 0;
        while (i < 256) {
            tt[i] = FseSymbolTransform { delta_find_state: 0, delta_nb_bits: 0 };
            i += 1;
        }
        return FseEncodeTable {
            accuracy_log: 0,
            state_table: std.ArrayListUnmanaged(u16).empty,
            symbol_tt: tt,
            max_symbol: 0,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.state_table.deinit(alloc);
    }

    /// Build an FSE encoding table from normalized probabilities (same format as decoder).
    pub fn buildFromDistribution(*_, alloc: std.mem.Allocator, probs: []const i16, accuracy_log: u8): !void {
        if (accuracy_log > FSE_MAX_ACCURACY_LOG) {
            return error.AccuracyLogTooLarge;
        }
        const table_size: usize = @as(usize, 1) << @as(u5, @intCast(accuracy_log));
        const table_mask: usize = table_size - 1;
        const step: usize = (table_size >> 1) + (table_size >> 3) + 3;

        let table_symbols = try unsafe { alloc.alloc(u8, table_size) };
        defer { unsafe { alloc.free(table_symbols); } }

        let cumul: [257]u32 = undefined;
        let high_threshold: usize = table_size - 1;
        cumul[0] = 0;

        let s: usize = 0;
        while (s < probs.len and s < 256) {
            const p = probs[s];
            if (p == -1) {
                cumul[s + 1] = cumul[s] + 1;
                table_symbols[high_threshold] = @intCast(s);
                if (high_threshold > 0) { high_threshold -= 1; }
            } else if (p > 0) {
                cumul[s + 1] = cumul[s] + @as(u32, @intCast(p));
            } else {
                cumul[s + 1] = cumul[s];
            }
            s += 1;
        }
        const num_syms = s;

        let pos: usize = 0;
        s = 0;
        while (s < num_syms) {
            const p = probs[s];
            if (p > 0) {
                let c: i16 = 0;
                while (c < p) {
                    table_symbols[pos] = @intCast(s);
                    pos = (pos + step) & table_mask;
                    while (pos > high_threshold) {
                        pos = (pos + step) & table_mask;
                    }
                    c += 1;
                }
            }
            s += 1;
        }

        _.state_table.clearRetainingCapacity();
        try _.state_table.resize(alloc, table_size);

        let cur_cumul: [257]u32 = cumul;
        let i: usize = 0;
        while (i < table_size) {
            const sym = table_symbols[i];
            const idx = cur_cumul[sym];
            cur_cumul[sym] = idx + 1;
            _.state_table.items[idx] = @intCast(table_size + i);
            i += 1;
        }

        let total: i32 = 0;
        s = 0;
        while (s < num_syms) {
            const p = probs[s];
            if (p == 0) {
                _.symbol_tt[s] = FseSymbolTransform {
                    delta_find_state: 0,
                    delta_nb_bits: ((@as(u32, accuracy_log) + 1) << 16) - (@as(u32, 1) << @as(u5, @intCast(accuracy_log))),
                };
            } else if (p == -1 or p == 1) {
                _.symbol_tt[s] = FseSymbolTransform {
                    delta_find_state: total - 1,
                    delta_nb_bits: (@as(u32, accuracy_log) << 16) - (@as(u32, 1) << @as(u5, @intCast(accuracy_log))),
                };
                total += 1;
            } else {
                const max_bits_out: u32 = @as(u32, accuracy_log) - @as(u32, highBit32(@as(u32, @intCast(p - 1))));
                const min_state_plus: u32 = @as(u32, @intCast(p)) << @as(u5, @intCast(max_bits_out));
                _.symbol_tt[s] = FseSymbolTransform {
                    delta_find_state: total - @as(i32, p),
                    delta_nb_bits: (max_bits_out << 16) - min_state_plus,
                };
                total += @as(i32, p);
            }
            s += 1;
        }

        _.accuracy_log = accuracy_log;
        _.max_symbol = if (num_syms > 0) @intCast(num_syms - 1) else 0;
    }

    /// Initialize encoder state for the first (last-in-stream) symbol.
    pub fn initState(symbol: u8): usize {
        const tt = _.symbol_tt[symbol];
        const nb_bits_out: u32 = (tt.delta_nb_bits + (1 << 15)) >> 16;
        const start_val: u32 = (nb_bits_out << 16) -% tt.delta_nb_bits;
        const shifted: i32 = @intCast(start_val >> @as(u5, @intCast(nb_bits_out)));
        const idx_i: i32 = shifted + tt.delta_find_state;
        const idx: usize = if (idx_i >= 0) @intCast(idx_i) else 0;
        return @as(usize, _.state_table.items[idx]);
    }

    /// Encode one symbol from `state`, writing bits to `bw`, and return the new state.
    pub fn encodeSymbol(alloc: std.mem.Allocator, state: usize, symbol: u8, bw: *BitWriter): !usize {
        const tt = _.symbol_tt[symbol];
        const nb_bits_out: u8 = @intCast((@as(u32, @intCast(state)) + tt.delta_nb_bits) >> 16);
        try bw.writeBits(alloc, @as(u64, state), nb_bits_out);
        const sub_state: i32 = @intCast(state >> @as(u5, @intCast(nb_bits_out)));
        const idx: usize = @intCast(sub_state + tt.delta_find_state);
        return @as(usize, _.state_table.items[idx]);
    }

    /// Flush the final FSE state (`accuracy_log` bits) to `bw`.
    pub fn flushState(alloc: std.mem.Allocator, state: usize, bw: *BitWriter): !void {
        try bw.writeBits(alloc, @as(u64, state), _.accuracy_log);
    }
}

/// Normalize raw symbol frequencies into an RFC 8878 distribution summing to `1 << accuracy_log`.
pub fn normalizeCounts(counts: []const u32, total: u32, accuracy_log: u8, out_norm: []i16): !void {
    if (total == 0) {
        return error.EmptyTable;
    }
    const table_size: i32 = @as(i32, 1) << @as(u5, @intCast(accuracy_log));
    let still_to_distribute: i32 = table_size;
    let largest_idx: usize = 0;
    let largest_cnt: u32 = 0;

    let i: usize = 0;
    while (i < counts.len and i < out_norm.len) {
        const c = counts[i];
        if (c == 0) {
            out_norm[i] = 0;
        } else {
            if (c > largest_cnt) {
                largest_cnt = c;
                largest_idx = i;
            }
            const scaled: u64 = (@as(u64, c) * @as(u64, @intCast(table_size))) / @as(u64, total);
            if (scaled == 0) {
                out_norm[i] = -1;
                still_to_distribute -= 1;
            } else {
                out_norm[i] = @intCast(scaled);
                still_to_distribute -= @as(i32, @intCast(scaled));
            }
        }
        i += 1;
    }

    if (out_norm[largest_idx] == -1) {
        out_norm[largest_idx] = @as(i16, @intCast(1 + still_to_distribute));
    } else {
        out_norm[largest_idx] += @as(i16, @intCast(still_to_distribute));
    }
}
