// packages/lalrpop/src/lr1_table_compress.cp
// Ported from lalrpop@0.23.2 `src/lr1/codegen/parse_table.rs` table compression passes:
// - Row deduplication (`DeduplicatedTable`) for ACTION and GOTO rows
// - Default-reduce optimization (extracts most frequent Reduce action per state)
// - Comb / row-displacement sparse table compression (`CombTable`: `base`, `check`, `value`)
// - Expected-tokens query (`expectedTokensForState`) for diagnostic syntax error messages!

import { LalrpopError } from "./session.cp";
import { NormGrammar } from "./grammar_ast.cp";
import { ActionKindLR, LRAction, LRStateMachine } from "./lr1_first_follow.cp";
import { CompiledParseTables, encodeActionInt } from "./lr1_codegen_table.cp";

// ============================================================================
// Row-Deduplicated Table (Identical ACTION / GOTO rows share storage)
// ============================================================================

pub struct DeduplicatedTable {
    num_rows: usize;
    row_width: usize;
    unique_rows: usize;
    row_index: []usize;
    data: []i64;

    pub static fn compress(
        alloc: std.mem.Allocator,
        flat: []const i64,
        num_rows: usize,
        row_width: usize,
    ): LalrpopError!DeduplicatedTable {
        let row_index = unsafe { alloc.alloc(usize, num_rows) } catch return LalrpopError.OutOfMemory;
        let data_buf = unsafe { alloc.alloc(i64, num_rows * row_width) } catch {
            unsafe { alloc.free(row_index); }
            return LalrpopError.OutOfMemory;
        };
        let unique: usize = 0;

        let r: usize = 0;
        while (r < num_rows) {
            let src_off = r * row_width;
            let found: usize? = null;
            let u: usize = 0;
            while (u < unique) {
                let u_off = u * row_width;
                let eq = true;
                let c: usize = 0;
                while (c < row_width) {
                    if (data_buf[u_off + c] != flat[src_off + c]) {
                        eq = false;
                        break;
                    }
                    c += 1;
                }
                if (eq) {
                    found = u;
                    break;
                }
                u += 1;
            }

            if (found != null) {
                row_index[r] = found.?;
            } else {
                let dst_off = unique * row_width;
                let c: usize = 0;
                while (c < row_width) {
                    data_buf[dst_off + c] = flat[src_off + c];
                    c += 1;
                }
                row_index[r] = unique;
                unique += 1;
            }
            r += 1;
        }

        let shrunk = unsafe { alloc.alloc(i64, unique * row_width) } catch {
            unsafe { alloc.free(row_index); }
            unsafe { alloc.free(data_buf); }
            return LalrpopError.OutOfMemory;
        };
        let i: usize = 0;
        while (i < unique * row_width) {
            shrunk[i] = data_buf[i];
            i += 1;
        }
        unsafe { alloc.free(data_buf); }
        return DeduplicatedTable {
            num_rows: num_rows,
            row_width: row_width,
            unique_rows: unique,
            row_index: row_index,
            data: shrunk,
        };
    }

    pub fn deinit(alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.row_index); }
        unsafe { alloc.free(_.data); }
    }

    pub fn get(row: usize, col: usize): i64 {
        if (row >= _.num_rows || col >= _.row_width) return 0;
        let u = _.row_index[row];
        return _.data[u * _.row_width + col];
    }

    /// Compression ratio percentage: `unique_rows * 100 / num_rows`.
    pub fn retainedPercent(): usize {
        if (_.num_rows == 0) return 100;
        return (_.unique_rows * 100) / _.num_rows;
    }
}

// ============================================================================
// Default-Reduce Extraction (Shrinks ACTION tables by factoring out default reduces)
// ============================================================================

pub struct DefaultReduceTable {
    num_states: usize;
    num_terminals: usize;
    /// Default action per state (0 if none, or `-(prod + 1)` for most common reduce).
    default_action: []i64;
    /// Sparse override matrix (0 where entry equals default_action or is error).
    overrides: []i64;

    pub static fn build(alloc: std.mem.Allocator, tables: *const CompiledParseTables): LalrpopError!DefaultReduceTable {
        let ns = tables.num_states;
        let nt = tables.num_terminals;
        let defs = unsafe { alloc.alloc(i64, ns) } catch return LalrpopError.OutOfMemory;
        let ovr = unsafe { alloc.alloc(i64, ns * nt) } catch {
            unsafe { alloc.free(defs); }
            return LalrpopError.OutOfMemory;
        };

        let s: usize = 0;
        while (s < ns) {
            // Find the most frequent negative (Reduce) action in row `s`
            let best_act: i64 = 0;
            let best_cnt: usize = 0;
            let has_zero = false;
            let c: usize = 0;
            while (c < nt) {
                let v = tables.action_table[s * nt + c];
                if (v == 0) {
                    has_zero = true;
                } else if (v < 0) {
                    let cnt: usize = 0;
                    let k: usize = c;
                    while (k < nt) {
                        if (tables.action_table[s * nt + k] == v) cnt += 1;
                        k += 1;
                    }
                    if (cnt > best_cnt) {
                        best_cnt = cnt;
                        best_act = v;
                    }
                }
                c += 1;
            }
            // Only extract default reduce if it occurs at least twice and no error (0) entries would be masked
            if (!has_zero && best_cnt >= 2) {
                defs[s] = best_act;
            } else {
                defs[s] = 0;
            }

            c = 0;
            while (c < nt) {
                let v = tables.action_table[s * nt + c];
                if (v == defs[s]) {
                    ovr[s * nt + c] = 0;
                } else {
                    ovr[s * nt + c] = v;
                }
                c += 1;
            }
            s += 1;
        }

        return DefaultReduceTable {
            num_states: ns,
            num_terminals: nt,
            default_action: defs,
            overrides: ovr,
        };
    }

    pub fn deinit(alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.default_action); }
        unsafe { alloc.free(_.overrides); }
    }

    pub fn lookup(state: usize, terminal: usize): i64 {
        if (state >= _.num_states || terminal >= _.num_terminals) return 0;
        let v = _.overrides[state * _.num_terminals + terminal];
        if (v != 0) return v;
        return _.default_action[state];
    }
}

// ============================================================================
// Comb / Row-Displacement Sparse Table Compression (`base`, `check`, `value`)
// ============================================================================

/// Classic Dragon Book / LALRPOP row-displacement compressed parse table.
/// Lookup for `(row, col)`: `idx = base[row] + col`; if `check[idx] == row`, return `value[idx]`, else 0.
pub struct CombTable {
    num_rows: usize;
    row_width: usize;
    base: []i32;
    check: []i32;
    value: []i64;

    pub static fn build(
        alloc: std.mem.Allocator,
        flat: []const i64,
        num_rows: usize,
        row_width: usize,
    ): LalrpopError!CombTable {
        let base = unsafe { alloc.alloc(i32, num_rows) } catch return LalrpopError.OutOfMemory;
        let max_len = num_rows * row_width + row_width + 16;
        let check = unsafe { alloc.alloc(i32, max_len) } catch {
            unsafe { alloc.free(base); }
            return LalrpopError.OutOfMemory;
        };
        let val = unsafe { alloc.alloc(i64, max_len) } catch {
            unsafe { alloc.free(base); }
            unsafe { alloc.free(check); }
            return LalrpopError.OutOfMemory;
        };
        let i: usize = 0;
        while (i < max_len) {
            check[i] = -1;
            val[i] = 0;
            i += 1;
        }

        let used_len: usize = 0;
        let r: usize = 0;
        while (r < num_rows) {
            let row_off = r * row_width;
            // Find first non-zero column
            let has_nz = false;
            let c: usize = 0;
            while (c < row_width) {
                if (flat[row_off + c] != 0) {
                    has_nz = true;
                    break;
                }
                c += 1;
            }
            if (!has_nz) {
                base[r] = -1;
                r += 1;
                continue;
            }

            // First-fit search for displacement `disp` where all non-zero columns land on free slots
            let disp: usize = 0;
            while (disp + row_width < max_len) {
                let fits = true;
                c = 0;
                while (c < row_width) {
                    if (flat[row_off + c] != 0 && check[disp + c] != -1) {
                        fits = false;
                        break;
                    }
                    c += 1;
                }
                if (fits) break;
                disp += 1;
            }

            base[r] = @intCast(disp);
            c = 0;
            while (c < row_width) {
                let v = flat[row_off + c];
                if (v != 0) {
                    check[disp + c] = @intCast(r);
                    val[disp + c] = v;
                    if (disp + c + 1 > used_len) used_len = disp + c + 1;
                }
                c += 1;
            }
            r += 1;
        }

        if (used_len == 0) used_len = 1;
        let check_out = unsafe { alloc.alloc(i32, used_len) } catch {
            unsafe { alloc.free(base); }
            unsafe { alloc.free(check); }
            unsafe { alloc.free(val); }
            return LalrpopError.OutOfMemory;
        };
        let val_out = unsafe { alloc.alloc(i64, used_len) } catch {
            unsafe { alloc.free(base); }
            unsafe { alloc.free(check); }
            unsafe { alloc.free(val); }
            unsafe { alloc.free(check_out); }
            return LalrpopError.OutOfMemory;
        };
        i = 0;
        while (i < used_len) {
            check_out[i] = check[i];
            val_out[i] = val[i];
            i += 1;
        }
        unsafe { alloc.free(check); }
        unsafe { alloc.free(val); }

        return CombTable {
            num_rows: num_rows,
            row_width: row_width,
            base: base,
            check: check_out,
            value: val_out,
        };
    }

    pub fn deinit(alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.base); }
        unsafe { alloc.free(_.check); }
        unsafe { alloc.free(_.value); }
    }

    pub fn lookup(row: usize, col: usize): i64 {
        if (row >= _.num_rows || col >= _.row_width) return 0;
        let b = _.base[row];
        if (b < 0) return 0;
        let idx: usize = @as(usize, @intCast(b)) + col;
        if (idx >= _.check.len) return 0;
        if (_.check[idx] == @as(i32, @intCast(row))) {
            return _.value[idx];
        }
        return 0;
    }

    pub fn tableLen(): usize {
        return _.value.len;
    }
}

/// Query all valid expected terminal names for a given LR state (for rich syntax error reporting).
pub fn expectedTokensForState(
    alloc: std.mem.Allocator,
    grammar: *const NormGrammar,
    sm: *const LRStateMachine,
    state: usize,
): LalrpopError![][]const u8 {
    if (state >= sm.states.len) {
        return unsafe { alloc.alloc([]const u8, 0) } catch return LalrpopError.OutOfMemory;
    }
    let count: usize = 0;
    let tid: usize = 0;
    while (tid < sm.num_terminals) {
        if (!sm.states[state].actions[tid].isError()) count += 1;
        tid += 1;
    }
    let out = unsafe { alloc.alloc([]const u8, count) } catch return LalrpopError.OutOfMemory;
    let pos: usize = 0;
    tid = 0;
    while (tid < sm.num_terminals) {
        if (!sm.states[state].actions[tid].isError()) {
            out[pos] = grammar.terminalName(tid);
            pos += 1;
        }
        tid += 1;
    }
    return out;
}
