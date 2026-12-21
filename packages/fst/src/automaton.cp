// Automaton framework and Levenshtein fuzzy-matching DFA for FST search.
// Mirrors fst/src/automaton/mod.rs and fst/src/automaton/levenshtein.rs.
const std = @import("std");
import { FstError } from "./error.cp";

pub const MAX_LEVENSHTEIN_DISTANCE: u32 = 2;
pub const MAX_LEVENSHTEIN_STATES: usize = 10000;

/// Matches every byte sequence.
pub struct AlwaysMatch {
    pub static fn init(): AlwaysMatch {
        return AlwaysMatch {};
    }

    pub fn start(): usize { return 0; }
    pub fn isMatch(state: usize): bool { * = state; return true; }
    pub fn canMatch(state: usize): bool { * = state; return true; }
    pub fn willAlwaysMatch(state: usize): bool { * = state; return true; }
    pub fn accept(state: usize, byte: u8): usize { * = state; * = byte; return 0; }
}

/// Matches a single exact byte sequence.
pub struct StrAutomaton {
    pub needle: []const u8,

    pub static fn init(s: []const u8): StrAutomaton {
        return StrAutomaton { needle: s };
    }

    pub fn start(): usize {
        return 0;
    }

    pub fn isMatch(state: usize): bool {
        return state == _.needle.len;
    }

    pub fn canMatch(state: usize): bool {
        return state <= _.needle.len;
    }

    pub fn willAlwaysMatch(state: usize): bool {
        * = state;
        return false;
    }

    pub fn accept(state: usize, byte: u8): usize {
        if (state < _.needle.len && _.needle[state] == byte) {
            return state + 1;
        }
        return _.needle.len + 1;
    }
}

/// Matches any byte sequence starting with `prefix`.
pub struct StartsWithAutomaton {
    pub prefix: []const u8,

    pub static fn init(prefix: []const u8): StartsWithAutomaton {
        return StartsWithAutomaton { prefix: prefix };
    }

    pub fn start(): usize {
        return 0;
    }

    pub fn isMatch(state: usize): bool {
        return state == _.prefix.len;
    }

    pub fn canMatch(state: usize): bool {
        return state <= _.prefix.len;
    }

    pub fn willAlwaysMatch(state: usize): bool {
        return state == _.prefix.len;
    }

    pub fn accept(state: usize, byte: u8): usize {
        if (state == _.prefix.len) return _.prefix.len;
        if (state < _.prefix.len && _.prefix[state] == byte) {
            return state + 1;
        }
        return _.prefix.len + 1;
    }
}

/// Matches any byte sequence containing `subseq` as an ordered (not necessarily contiguous) subsequence.
pub struct SubsequenceAutomaton {
    pub subseq: []const u8,

    pub static fn init(subseq: []const u8): SubsequenceAutomaton {
        return SubsequenceAutomaton { subseq: subseq };
    }

    pub fn start(): usize {
        return 0;
    }

    pub fn isMatch(state: usize): bool {
        return state == _.subseq.len;
    }

    pub fn canMatch(state: usize): bool {
        * = state;
        return true;
    }

    pub fn willAlwaysMatch(state: usize): bool {
        return state == _.subseq.len;
    }

    pub fn accept(state: usize, byte: u8): usize {
        if (state < _.subseq.len && _.subseq[state] == byte) {
            return state + 1;
        }
        return state;
    }
}

/// Matches any byte sequence whose length is within `[min_len, max_len]`.
pub struct LengthAutomaton {
    pub min_len: usize,
    pub max_len: usize,

    pub static fn init(min_len: usize, max_len: usize): LengthAutomaton {
        return LengthAutomaton { min_len: min_len, max_len: max_len };
    }

    pub fn start(): usize { return 0; }
    pub fn isMatch(state: usize): bool { return state >= _.min_len && state <= _.max_len; }
    pub fn canMatch(state: usize): bool { return state <= _.max_len; }
    pub fn willAlwaysMatch(state: usize): bool { * = state; return false; }
    pub fn accept(state: usize, byte: u8): usize {
        * = byte;
        if (state <= _.max_len) return state + 1;
        return _.max_len + 1;
    }
}

/// A single compiled DFA state for `LevenshteinAutomaton`.
/// Stores the transition table over all 256 byte values (`0` = dead/non-matching sink state).
pub struct DfaState {
    pub is_match: bool,
    pub next: [256]u32,

    pub static fn dead(): DfaState {
        let arr: [256]u32 = undefined;
        for (i of 0..256) {
            arr[i] = 0;
        }
        return DfaState { is_match: false, next: arr };
    }
}

/// Compiled DFA for Levenshtein edit distance `<= distance` (insertion, deletion, substitution)
/// over byte strings (supporting ASCII and UTF-8 query bytes, `distance` in `0..=2`).
pub struct LevenshteinAutomaton {
    pub alloc: std.mem.Allocator,
    pub query: []u8,
    pub distance: u32,
    pub states: std.ArrayListUnmanaged(DfaState),
    pub start_state: u32,

    /// Builds a Levenshtein DFA for `query` and maximum edit distance `dist` (`0 <= dist <= 2`).
    pub static fn init(alloc: std.mem.Allocator, query: []const u8, dist: u32): FstError!LevenshteinAutomaton {
        if (dist > MAX_LEVENSHTEIN_DISTANCE) {
            return FstError.DistanceTooLarge;
        }
        let q_copy = unsafe { alloc.dupe(u8, query) } catch return FstError.OutOfMemory;
        errdefer { unsafe { alloc.free(q_copy); } }

        const qlen = query.len;
        const row_len = qlen + 1;
        const max_d: u8 = @intCast(dist);
        const inf: u8 = max_d + 1;

        // Track unique DP rows (each row is `row_len` bytes of clamped distances `0..=dist+1`)
        let states: std.ArrayListUnmanaged(DfaState) = .empty;
        errdefer states.deinit(alloc);
        // State 0 is always the dead sink state
        states.append(alloc, DfaState.dead()) catch return FstError.OutOfMemory;

        let row_pool: std.ArrayListUnmanaged(u8) = .empty;
        defer row_pool.deinit(alloc);

        // Build initial row [0, 1, 2, ..., min(i, inf)]
        let init_row = unsafe { alloc.alloc(u8, row_len) } catch return FstError.OutOfMemory;
        defer { unsafe { alloc.free(init_row); } }
        for (i of 0..row_len) {
            init_row[i] = if (i <= @as(usize, max_d)) @intCast(i) else inf;
        }
        // State 1 = start state
        row_pool.appendSlice(alloc, init_row) catch return FstError.OutOfMemory;
        let start_dfa = DfaState.dead();
        start_dfa.is_match = init_row[qlen] <= max_d;
        states.append(alloc, start_dfa) catch return FstError.OutOfMemory;

        // Collect unique alphabet bytes present in `query` + one representative "other" byte
        let alpha_present: [256]bool = undefined;
        for (i of 0..256) {
            alpha_present[i] = false;
        }
        let alpha_bytes: [256]u8 = undefined;
        let alpha_count: usize = 0;
        for (i of 0..qlen) {
            const b = query[i];
            if (!alpha_present[@as(usize, b)]) {
                alpha_present[@as(usize, b)] = true;
                alpha_bytes[alpha_count] = b;
                alpha_count += 1;
            }
        }
        let other_byte: u8 = 0;
        let has_other = false;
        for (b_idx of 0..256) {
            if (!alpha_present[b_idx]) {
                other_byte = @intCast(b_idx);
                has_other = true;
                break;
            }
        }

        let next_row = unsafe { alloc.alloc(u8, row_len) } catch return FstError.OutOfMemory;
        defer { unsafe { alloc.free(next_row); } }

        // BFS over reachable DP rows
        let work_idx: usize = 1;
        while (work_idx < states.items.len) {
            const cur_off = (work_idx - 1) * row_len;
            const cur_row = row_pool.items[cur_off .. cur_off + row_len];

            // Compute transition for the representative "other" byte first
            let other_target: u32 = 0;
            if (has_other) {
                const alive = computeLevenshteinStep(query, cur_row, other_byte, max_d, next_row);
                if (alive) {
                    other_target = try internDfaRow(alloc, &row_pool, &states, next_row, row_len, max_d);
                }
            }
            for (b_idx of 0..256) {
                states.items[work_idx].next[b_idx] = other_target;
            }

            // Compute transitions for each byte actually appearing in `query`
            for (ai of 0..alpha_count) {
                const ch = alpha_bytes[ai];
                const cur_row2 = row_pool.items[cur_off .. cur_off + row_len];
                const alive = computeLevenshteinStep(query, cur_row2, ch, max_d, next_row);
                let target: u32 = 0;
                if (alive) {
                    target = try internDfaRow(alloc, &row_pool, &states, next_row, row_len, max_d);
                }
                states.items[work_idx].next[@as(usize, ch)] = target;
            }

            work_idx += 1;
        }

        return LevenshteinAutomaton {
            alloc: alloc,
            query: q_copy,
            distance: dist,
            states: states,
            start_state: 1,
        };
    }

    pub fn deinit(*_) {
        unsafe { _.alloc.free(_.query); }
        _.states.deinit(_.alloc);
    }

    pub fn start(): usize {
        return @as(usize, _.start_state);
    }

    pub fn isMatch(state: usize): bool {
        if (state >= _.states.items.len) return false;
        return _.states.items[state].is_match;
    }

    pub fn canMatch(state: usize): bool {
        return state != 0 && state < _.states.items.len;
    }

    pub fn willAlwaysMatch(state: usize): bool {
        * = state;
        return false;
    }

    pub fn accept(state: usize, byte: u8): usize {
        if (state == 0 || state >= _.states.items.len) return 0;
        return @as(usize, _.states.items[state].next[@as(usize, byte)]);
    }

    pub fn stateCount(): usize {
        return _.states.items.len;
    }
}

/// Computes one NFA->DFA Levenshtein DP row transition for input byte `ch`.
/// Returns `true` if at least one entry in `out_row` is `<= max_d`.
fn computeLevenshteinStep(
    query: []const u8,
    cur_row: []const u8,
    ch: u8,
    max_d: u8,
    out_row: []u8,
): bool {
    const inf: u8 = max_d + 1;
    out_row[0] = if (cur_row[0] < inf) cur_row[0] + 1 else inf;
    let min_val = out_row[0];

    for (i of 0..query.len) {
        const cost: u8 = if (query[i] == ch) 0 else 1;
        const sub_cost: u8 = if (cur_row[i] + cost < inf) cur_row[i] + cost else inf;
        const ins_cost: u8 = if (cur_row[i + 1] < inf) cur_row[i + 1] + 1 else inf;
        const del_cost: u8 = if (out_row[i] < inf) out_row[i] + 1 else inf;
        const best = @min(sub_cost, @min(ins_cost, del_cost));
        out_row[i + 1] = best;
        if (best < min_val) min_val = best;
    }
    return min_val <= max_d;
}

/// Looks up `row` in `row_pool` or appends a new `DfaState`, returning its 1-based state ID.
fn internDfaRow(
    alloc: std.mem.Allocator,
    row_pool: *std.ArrayListUnmanaged(u8),
    states: *std.ArrayListUnmanaged(DfaState),
    row: []const u8,
    row_len: usize,
    max_d: u8,
): FstError!u32 {
    const existing_count = states.items.len - 1;
    for (s of 0..existing_count) {
        const off = s * row_len;
        if (std.mem.eql(u8, row_pool.items[off .. off + row_len], row)) {
            return @intCast(s + 1);
        }
    }
    if (states.items.len >= MAX_LEVENSHTEIN_STATES) {
        return FstError.TooManyStates;
    }
    row_pool.appendSlice(alloc, row) catch return FstError.OutOfMemory;
    let st = DfaState.dead();
    st.is_match = row[row_len - 1] <= max_d;
    states.append(alloc, st) catch return FstError.OutOfMemory;
    return @intCast(states.items.len - 1);
}

/// Kind of automaton supported by the unified `Automaton` dispatcher.
pub enum AutomatonKind {
    Always,
    Str,
    StartsWith,
    Subsequence,
    Length,
    Levenshtein,
    ComplementStr,
    ComplementStartsWith,
}

/// Unified value-type automaton dispatcher for `RawFst.search`, `Set.search`, and `Map.search`.
pub struct Automaton {
    pub kind: AutomatonKind,
    pub slice: []const u8,
    pub min_len: usize,
    pub max_len: usize,
    pub lev: (*const LevenshteinAutomaton)?,

    pub static fn always(): Automaton {
        return Automaton {
            kind: .Always,
            slice: "",
            min_len: 0,
            max_len: 0,
            lev: null,
        };
    }

    pub static fn str(s: []const u8): Automaton {
        return Automaton {
            kind: .Str,
            slice: s,
            min_len: 0,
            max_len: 0,
            lev: null,
        };
    }

    pub static fn startsWith(prefix: []const u8): Automaton {
        return Automaton {
            kind: .StartsWith,
            slice: prefix,
            min_len: 0,
            max_len: 0,
            lev: null,
        };
    }

    pub static fn withPrefix(prefix: []const u8): Automaton {
        return Automaton {
            kind: .StartsWith,
            slice: prefix,
            min_len: 0,
            max_len: 0,
            lev: null,
        };
    }

    pub static fn subsequence(subseq: []const u8): Automaton {
        return Automaton {
            kind: .Subsequence,
            slice: subseq,
            min_len: 0,
            max_len: 0,
            lev: null,
        };
    }

    pub static fn lengthRange(min_len: usize, max_len: usize): Automaton {
        return Automaton {
            kind: .Length,
            slice: "",
            min_len: min_len,
            max_len: max_len,
            lev: null,
        };
    }

    pub static fn levenshtein(l: *const LevenshteinAutomaton): Automaton {
        return Automaton {
            kind: .Levenshtein,
            slice: "",
            min_len: 0,
            max_len: 0,
            lev: l,
        };
    }

    pub static fn complementStartsWith(prefix: []const u8): Automaton {
        return Automaton {
            kind: .ComplementStartsWith,
            slice: prefix,
            min_len: 0,
            max_len: 0,
            lev: null,
        };
    }

    pub fn start(): usize {
        return switch (_.kind) {
            .Always => 0,
            .Str => 0,
            .StartsWith => 0,
            .Subsequence => 0,
            .Length => 0,
            .Levenshtein => _.lev.?.start(),
            .ComplementStr => 0,
            .ComplementStartsWith => 0,
        };
    }

    pub fn isMatch(state: usize): bool {
        return switch (_.kind) {
            .Always => true,
            .Str => state == _.slice.len,
            .StartsWith => state == _.slice.len,
            .Subsequence => state == _.slice.len,
            .Length => state >= _.min_len && state <= _.max_len,
            .Levenshtein => _.lev.?.isMatch(state),
            .ComplementStr => state != _.slice.len,
            .ComplementStartsWith => state != _.slice.len,
        };
    }

    pub fn canMatch(state: usize): bool {
        return switch (_.kind) {
            .Always => true,
            .Str => state <= _.slice.len,
            .StartsWith => state <= _.slice.len,
            .Subsequence => true,
            .Length => state <= _.max_len,
            .Levenshtein => _.lev.?.canMatch(state),
            .ComplementStr => true,
            .ComplementStartsWith => state != _.slice.len,
        };
    }

    pub fn willAlwaysMatch(state: usize): bool {
        return switch (_.kind) {
            .Always => true,
            .Str => false,
            .StartsWith => state == _.slice.len,
            .Subsequence => state == _.slice.len,
            .Length => false,
            .Levenshtein => false,
            .ComplementStr => state > _.slice.len,
            .ComplementStartsWith => state > _.slice.len,
        };
    }

    pub fn accept(state: usize, byte: u8): usize {
        return switch (_.kind) {
            .Always => 0,
            .Str, .ComplementStr => blk: {
                if (state < _.slice.len && _.slice[state] == byte) {
                    break :blk state + 1;
                }
                break :blk _.slice.len + 1;
            },
            .StartsWith, .ComplementStartsWith => blk: {
                if (state == _.slice.len) break :blk _.slice.len;
                if (state < _.slice.len && _.slice[state] == byte) {
                    break :blk state + 1;
                }
                break :blk _.slice.len + 1;
            },
            .Subsequence => blk: {
                if (state < _.slice.len && _.slice[state] == byte) {
                    break :blk state + 1;
                }
                break :blk state;
            },
            .Length => if (state <= _.max_len) state + 1 else _.max_len + 1,
            .Levenshtein => _.lev.?.accept(state, byte),
        };
    }

    /// Evaluates whether `input` is accepted by this automaton.
    pub fn eval(input: []const u8): bool {
        let state = _.start();
        for (i of 0..input.len) {
            if (!_.canMatch(state)) return false;
            state = _.accept(state, input[i]);
        }
        return _.isMatch(state);
    }
}
