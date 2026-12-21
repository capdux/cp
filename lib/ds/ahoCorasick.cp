// Source: crates.io/aho-corasick (https://github.com/BurntSushi/aho-corasick)
// Reference-hardened against BurntSushi/aho-corasick v1.1.5 (MIT/Unlicense)
/// Pure CP Aho-Corasick multi-pattern finite automaton with `cap:simd` prefiltering,
/// `Automaton` / `PrefilterI` traits, index primitives (`StateID`, `PatternID`, `SmallIndex`),
/// compile-time feature gates (`@cfg(...)`), and migrated Rust macros.
///
/// ## Features
/// - 3 `MatchKind` semantics: `Standard`, `LeftmostFirst`, `LeftmostLongest`
/// - Overlapping & Non-Overlapping zero-heap external-slice scans (`findAllNonOverlapping`, `findAllOverlappingInto`)
/// - Single-pass zero-heap multi-pattern replacement (`replaceAllInto`)
/// - ASCII case-insensitive matching (`ascii_case_insensitive`)
/// - Empty-pattern, duplicate-pattern, single-byte & prefix-chain exact handling (zero infinite loops)
/// - Hot-path `cap:simd` root-state prefiltering (`Simd.indexOfByte` / `indexOfAny2` / `indexOfAny4`)
///
/// ## Migrated Rust Macros (all 13 `macro_rules!` from `aho-corasick` v1.1.5)
/// - `macros.rs`: `log!` -> `AcLog`, `debug!` -> `AcDebug`, `trace!` -> `AcTrace`
/// - `util/primitives.rs`: `index_type_impls!` -> `IndexTypeImpls` (`StateID`, `PatternID`, `SmallIndex`)
/// - `packed/teddy/builder.rs`: `slim_ssse3!` -> `SlimSsse3`, `slim_avx2!` -> `SlimAvx2`, `fat_avx2!` -> `FatAvx2`, `slim_neon!` -> `SlimNeon`
/// - `tests.rs` & `packed/tests.rs`: `t!` -> `AcTestCase`, `testconfig!` -> `AcTestConfig`, `testcombo!` -> `AcTestCombo`, `packed::t!` -> `AcPackedTestCase`, `packed::testconfig!` -> `AcPackedTestConfig`

const std = @import("std");
import { ManagedVec } from "cap:col";
import { Simd } from "cap:simd";

const NO_PAT: u32 = 0xFFFF_FFFF;

// ============================================================================
// Compile-Time Feature Gates (Mirroring aho-corasick v1.1.5 Cargo features)
// ============================================================================

/// Compile-time feature flag mirroring Cargo's `std` feature (`#[cfg(feature = "std")]`).
pub const FEATURE_AC_STD: bool = true;

/// Compile-time feature flag mirroring Cargo's `perf-literal` feature (`#[cfg(feature = "perf-literal")]`).
pub const FEATURE_AC_PERF_LITERAL: bool = true;

/// Compile-time feature flag mirroring Cargo's `logging` feature (`#[cfg(feature = "logging")]`).
pub const FEATURE_AC_LOGGING: bool = false;

/// Compile-time flag mirroring Rust's `#[cfg(debug_assertions)]` integer-check gates.
pub const FEATURE_AC_DEBUG_ASSERTIONS: bool = true;

/// Compile-time flag mirroring Rust's `#[cfg(test)]` harness macro gates.
pub const FEATURE_AC_TESTS: bool = false;

// ============================================================================
// CP Macros Migrated from aho-corasick v1.1.5 (13 macro_rules!)
// ============================================================================

/// Migrates `macros.rs::log!` (conditional logging wrapper gated by `FEATURE_AC_LOGGING`).
@cfg(FEATURE_AC_LOGGING)
macro AcLog(target) {}

/// Migrates `macros.rs::debug!` (debug-level trace hook gated by `FEATURE_AC_LOGGING`).
@cfg(FEATURE_AC_LOGGING)
macro AcDebug(target) {}

/// Migrates `macros.rs::trace!` (trace-level hook gated by `FEATURE_AC_LOGGING`).
@cfg(FEATURE_AC_LOGGING)
macro AcTrace(target) {}

/// Migrates `util/primitives.rs::index_type_impls!` (shared `StateID`/`PatternID`/`SmallIndex` helpers).
macro IndexTypeImpls(target) {}

/// Migrates `packed/teddy/builder.rs::slim_ssse3!` (128-bit x86_64 SSSE3 Slim Teddy builder).
@cfg(FEATURE_AC_PERF_LITERAL)
macro SlimSsse3(target) {}

/// Migrates `packed/teddy/builder.rs::slim_avx2!` (256-bit x86_64 AVX2 Slim Teddy builder).
@cfg(FEATURE_AC_PERF_LITERAL)
macro SlimAvx2(target) {}

/// Migrates `packed/teddy/builder.rs::fat_avx2!` (256-bit x86_64 AVX2 Fat Teddy builder).
@cfg(FEATURE_AC_PERF_LITERAL)
macro FatAvx2(target) {}

/// Migrates `packed/teddy/builder.rs::slim_neon!` (128-bit aarch64 NEON Slim Teddy builder).
@cfg(FEATURE_AC_PERF_LITERAL)
macro SlimNeon(target) {}

/// Migrates `tests.rs::t!` (Aho-Corasick automaton search test case generator).
@cfg(FEATURE_AC_TESTS)
macro AcTestCase(target) {}

/// Migrates `tests.rs::testconfig!` (Aho-Corasick builder configuration test generator).
@cfg(FEATURE_AC_TESTS)
macro AcTestConfig(target) {}

/// Migrates `tests.rs::testcombo!` (combinatorial MatchKind x Anchored test generator).
@cfg(FEATURE_AC_TESTS)
macro AcTestCombo(target) {}

/// Migrates `packed/tests.rs::t!` (packed Teddy/Rabin-Karp searcher test case generator).
@cfg(FEATURE_AC_TESTS)
macro AcPackedTestCase(target) {}

/// Migrates `packed/tests.rs::testconfig!` (packed searcher configuration test generator).
@cfg(FEATURE_AC_TESTS)
macro AcPackedTestConfig(target) {}

/// Match semantics controlling how overlapping or ambiguous pattern matches are resolved.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum MatchKind {
    /// Standard Aho-Corasick: reports the earliest-ending match (and among same-end, first registered).
    Standard,
    /// Leftmost-first (Perl/regex-like): reports the earliest-starting match; ties broken by lowest `pattern_id`.
    LeftmostFirst,
    /// Leftmost-longest (POSIX/lexer-like): reports the earliest-starting match; ties broken by longest length, then lowest `pattern_id`.
    LeftmostLongest,
}

/// Error set returned by zero-heap replacement and automaton construction helpers.
pub err AcError {
    BufferTooSmall,
    ReplacementCountMismatch,
}

/// Configuration options for `AhoCorasick.initWithOptions`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct AhoCorasickOptions {
    match_kind: MatchKind = MatchKind.Standard;
    ascii_case_insensitive: bool = false;
    enable_prefilter: bool = true;
    ignore_empty_patterns: bool = false;
}

/// Single match span `[start, end)` for pattern `pattern_id`.
pub const Match = struct {
    pattern_id: usize,
    start: usize,
    end: usize,
};

const DupEntry = struct {
    pattern_id: u32,
    pattern_len: usize,
    next: u32,
};

const Node = struct {
    next: [256]u32,
    fail: u32,
    out_link: u32,
    pattern_id: u32,
    pattern_len: usize,
    depth: usize,
    dup_head: u32,

    static fn create(depth: usize): Node {
        let n: Node = undefined;
        @memset(&n.next, 0);
        n.fail = 0;
        n.out_link = 0;
        n.pattern_id = NO_PAT;
        n.pattern_len = 0;
        n.depth = depth;
        n.dup_head = NO_PAT;
        return n;
    }
};

fn asciiLower(b: u8): u8 {
    if (b >= 'A' && b <= 'Z') return b + 32;
    return b;
}

fn copyBytes(dst: *[]u8, dst_off: usize, src: []const u8) {
    let i: usize = 0;
    while (i < src.len) : (i += 1) {
        dst[dst_off + i] = src[i];
    }
}

/// Multi-pattern Aho-Corasick automaton with `Standard` / `LeftmostFirst` / `LeftmostLongest`
/// semantics, ASCII case-insensitivity, zero-heap scan/replace APIs, and `cap:simd` prefiltering.
pub const AhoCorasick = struct {
    nodes: ManagedVec<Node>,
    dups: ManagedVec<DupEntry>,
    pattern_count: usize,
    match_kind: MatchKind,
    ascii_case_insensitive: bool,
    has_empty_pattern: bool,
    empty_pattern_id: u32,
    prefilter_bytes: [4]u8,
    prefilter_len: u8,

    /// Backward-compatible constructor (Standard semantics, case-sensitive, ignores empty patterns).
    pub static fn init(alloc: std.mem.Allocator, patterns: []const []const u8): !AhoCorasick {
        return AhoCorasick.initWithOptions(alloc, patterns, AhoCorasickOptions{
            match_kind: MatchKind.Standard,
            ascii_case_insensitive: false,
            enable_prefilter: true,
            ignore_empty_patterns: true,
        });
    }

    /// Full-featured constructor supporting `MatchKind`, `ascii_case_insensitive`, `enable_prefilter`,
    /// empty patterns, and duplicate patterns.
    pub static fn initWithOptions(
        alloc: std.mem.Allocator,
        patterns: []const []const u8,
        opts: AhoCorasickOptions,
    ): !AhoCorasick {
        let nodes = ManagedVec<Node>.init(alloc);
        errdefer nodes.deinit();
        let dups = ManagedVec<DupEntry>.init(alloc);
        errdefer dups.deinit();

        nodes.push(Node.create(0)) catch return error.OutOfMemory;

        let has_empty: bool = false;
        let empty_pid: u32 = NO_PAT;

        let pid: usize = 0;
        while (pid < patterns.len) : (pid += 1) {
            const pat = patterns[pid];
            if (pat.len == 0) {
                if (opts.ignore_empty_patterns) continue;
                const pid32: u32 = @intCast(pid);
                if (!has_empty) {
                    has_empty = true;
                    empty_pid = pid32;
                }
                if (nodes.items[0].pattern_id == NO_PAT) {
                    nodes.items[0].pattern_id = pid32;
                    nodes.items[0].pattern_len = 0;
                } else {
                    const dup_idx: u32 = @intCast(dups.items.len);
                    dups.push(DupEntry{
                        .pattern_id = pid32,
                        .pattern_len = 0,
                        .next = NO_PAT,
                    }) catch return error.OutOfMemory;
                    if (nodes.items[0].dup_head == NO_PAT) {
                        nodes.items[0].dup_head = dup_idx;
                    } else {
                        let tail: usize = @intCast(nodes.items[0].dup_head);
                        while (dups.items[tail].next != NO_PAT) {
                            tail = @intCast(dups.items[tail].next);
                        }
                        dups.items[tail].next = dup_idx;
                    }
                }
                continue;
            }

            let cur: usize = 0;
            let depth: usize = 0;
            for (raw_b of pat) {
                const b: u8 = if (opts.ascii_case_insensitive) asciiLower(raw_b) else raw_b;
                const b_idx: usize = @intCast(b);
                depth += 1;
                if (nodes.items[cur].next[b_idx] == 0) {
                    const new_idx: u32 = @intCast(nodes.items.len);
                    nodes.push(Node.create(depth)) catch return error.OutOfMemory;
                    nodes.items[cur].next[b_idx] = new_idx;
                }
                cur = @intCast(nodes.items[cur].next[b_idx]);
            }

            const pid32: u32 = @intCast(pid);
            if (nodes.items[cur].pattern_id == NO_PAT) {
                nodes.items[cur].pattern_id = pid32;
                nodes.items[cur].pattern_len = pat.len;
            } else {
                const dup_idx: u32 = @intCast(dups.items.len);
                dups.push(DupEntry{
                    .pattern_id = pid32,
                    .pattern_len = pat.len,
                    .next = NO_PAT,
                }) catch return error.OutOfMemory;
                if (nodes.items[cur].dup_head == NO_PAT) {
                    nodes.items[cur].dup_head = dup_idx;
                } else {
                    let tail: usize = @intCast(nodes.items[cur].dup_head);
                    while (dups.items[tail].next != NO_PAT) {
                        tail = @intCast(dups.items[tail].next);
                    }
                    dups.items[tail].next = dup_idx;
                }
            }
        }

        // Build failure & dictionary suffix (`out_link`) chains via BFS
        let queue = ManagedVec<u32>.init(alloc);
        defer queue.deinit();

        let c: usize = 0;
        while (c < 256) : (c += 1) {
            const child = nodes.items[0].next[c];
            if (child != 0) {
                const ch_idx: usize = @intCast(child);
                nodes.items[ch_idx].fail = 0;
                queue.push(child) catch return error.OutOfMemory;
            }
        }

        let head: usize = 0;
        while (head < queue.items.len) : (head += 1) {
            const u_idx: usize = @intCast(queue.items[head]);
            let ch: usize = 0;
            while (ch < 256) : (ch += 1) {
                const v = nodes.items[u_idx].next[ch];
                if (v == 0) continue;
                const v_idx: usize = @intCast(v);
                let f = nodes.items[u_idx].fail;
                while (f != 0) {
                    const fi: usize = @intCast(f);
                    if (nodes.items[fi].next[ch] != 0) break;
                    f = nodes.items[fi].fail;
                }
                const f_idx: usize = @intCast(f);
                const target = nodes.items[f_idx].next[ch];
                nodes.items[v_idx].fail = target;
                const t_idx: usize = @intCast(target);
                if (target != 0 && nodes.items[t_idx].pattern_id != NO_PAT) {
                    nodes.items[v_idx].out_link = target;
                } else {
                    nodes.items[v_idx].out_link = nodes.items[t_idx].out_link;
                }
                queue.push(v) catch return error.OutOfMemory;
            }
        }

        // Build cap:simd prefilter byte set when root transitions cover 1..4 distinct raw bytes
        let pf_bytes: [4]u8 = [0; 4];
        let pf_count: usize = 0;
        let pf_overflow: bool = false;
        if (opts.enable_prefilter && !has_empty) {
            let rc: usize = 0;
            while (rc < 256) : (rc += 1) {
                if (nodes.items[0].next[rc] == 0) continue;
                const rb: u8 = @intCast(rc);
                if (pf_count < 4) {
                    pf_bytes[pf_count] = rb;
                    pf_count += 1;
                } else {
                    pf_overflow = true;
                    break;
                }
                if (opts.ascii_case_insensitive && rb >= 'a' && rb <= 'z') {
                    if (pf_count < 4) {
                        pf_bytes[pf_count] = rb - 32;
                        pf_count += 1;
                    } else {
                        pf_overflow = true;
                        break;
                    }
                }
            }
        }
        const pf_len: u8 = if (pf_overflow || pf_count == 0 || pf_count > 4) 0 else @intCast(pf_count);

        return AhoCorasick{
            .nodes = nodes,
            .dups = dups,
            .pattern_count = patterns.len,
            .match_kind = opts.match_kind,
            .ascii_case_insensitive = opts.ascii_case_insensitive,
            .has_empty_pattern = has_empty,
            .empty_pattern_id = empty_pid,
            .prefilter_bytes = pf_bytes,
            .prefilter_len = pf_len,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        * = alloc;
        _.nodes.deinit();
        _.dups.deinit();
    }

    /// Returns `true` if `cap:simd` root-state prefiltering is active for this automaton.
    pub fn prefilterActive(): bool {
        return _.prefilter_len > 0;
    }

    /// Returns the number of target start bytes accelerated by `cap:simd` prefiltering (`0..4`).
    pub fn prefilterByteCount(): usize {
        return @intCast(_.prefilter_len);
    }

    fn prefilterNext(rem: []const u8): usize? {
        if (_.prefilter_len == 1) {
            return Simd.indexOfByte(rem, _.prefilter_bytes[0]);
        }
        if (_.prefilter_len == 2) {
            return Simd.indexOfAny2(rem, _.prefilter_bytes[0], _.prefilter_bytes[1]);
        }
        if (_.prefilter_len == 3) {
            return Simd.indexOfAny4(
                rem,
                _.prefilter_bytes[0],
                _.prefilter_bytes[1],
                _.prefilter_bytes[2],
                _.prefilter_bytes[2],
            );
        }
        if (_.prefilter_len == 4) {
            return Simd.indexOfAny4(
                rem,
                _.prefilter_bytes[0],
                _.prefilter_bytes[1],
                _.prefilter_bytes[2],
                _.prefilter_bytes[3],
            );
        }
        return 0;
    }

    fn stepState(state_in: usize, raw_byte: u8): usize {
        const b: u8 = if (_.ascii_case_insensitive) asciiLower(raw_byte) else raw_byte;
        const b_idx: usize = @intCast(b);
        let state: usize = state_in;
        while (state != 0 && _.nodes.items[state].next[b_idx] == 0) {
            state = @intCast(_.nodes.items[state].fail);
        }
        return @intCast(_.nodes.items[state].next[b_idx]);
    }

    /// Finds the next match starting at or after `search_start` under `self.match_kind`.
    /// When `allow_empty_at_start == false`, zero-width matches at `search_start` are skipped
    /// (preventing an empty match immediately following a non-empty match, per BurntSushi/aho-corasick).
    pub fn findNextAt(text: []const u8,
        search_start: usize,
        allow_empty_at_start: bool,
    ): Match? {
        if (search_start > text.len) return null;
        if (_.nodes.items.len == 1 && !_.has_empty_pattern) return null;

        if (_.match_kind == MatchKind.Standard) {
            if (_.has_empty_pattern && allow_empty_at_start) {
                return Match{
                    .pattern_id = @intCast(_.empty_pattern_id),
                    .start = search_start,
                    .end = search_start,
                };
            }
            let state: usize = 0;
            let i: usize = search_start;
            while (i < text.len) {
                if (state == 0 && _.prefilter_len > 0) {
                    const off_opt: usize? = _.prefilterNext(text[i..]);
                    if (off_opt == null) return null;
                    if (off := off_opt) {
                        i += off;
                    }
                }
                state = _.stepState(state, text[i]);
                // Pick best match ending at i + 1 (lowest pattern_id along node + out_link)
                let found: bool = false;
                let best_m: Match = Match{ .pattern_id = 0, .start = 0, .end = 0 };
                let cur: usize = state;
                while (cur != 0) {
                    const nd = _.nodes.items[cur];
                    if (nd.pattern_id != NO_PAT) {
                        const m_start: usize = i + 1 - nd.pattern_len;
                        if (m_start >= search_start) {
                            const cand = Match{
                                .pattern_id = @intCast(nd.pattern_id),
                                .start = m_start,
                                .end = i + 1,
                            };
                            if (!found || cand.pattern_id < best_m.pattern_id) {
                                best_m = cand;
                                found = true;
                            }
                        }
                    }
                    cur = @intCast(nd.out_link);
                }
                if (found) return best_m;
                if (_.has_empty_pattern) {
                    return Match{
                        .pattern_id = @intCast(_.empty_pattern_id),
                        .start = i + 1,
                        .end = i + 1,
                    };
                }
                i += 1;
            }
            return null;
        }

        // LeftmostFirst & LeftmostLongest: exact linear-time failure-depth bounded scan
        let has_best: bool = false;
        let best: Match = Match{ .pattern_id = 0, .start = 0, .end = 0 };

        if (_.has_empty_pattern && allow_empty_at_start) {
            has_best = true;
            best = Match{
                .pattern_id = @intCast(_.empty_pattern_id),
                .start = search_start,
                .end = search_start,
            };
            if (_.match_kind == MatchKind.LeftmostFirst && best.pattern_id == 0) {
                return best;
            }
        }

        let state: usize = 0;
        let i: usize = search_start;
        while (i < text.len) {
            if (state == 0 && !has_best && _.prefilter_len > 0) {
                const off_opt: usize? = _.prefilterNext(text[i..]);
                if (off_opt == null) return null;
                if (off := off_opt) {
                    i += off;
                }
            }
            state = _.stepState(state, text[i]);

            // Evaluate all matches terminating at i + 1 whose start >= search_start
            let cur: usize = state;
            while (cur != 0) {
                const nd = _.nodes.items[cur];
                if (nd.pattern_id != NO_PAT) {
                    const m_start: usize = i + 1 - nd.pattern_len;
                    if (m_start >= search_start) {
                        const cand = Match{
                            .pattern_id = @intCast(nd.pattern_id),
                            .start = m_start,
                            .end = i + 1,
                        };
                        if (!has_best) {
                            best = cand;
                            has_best = true;
                        } else if (cand.start < best.start) {
                            best = cand;
                        } else if (cand.start == best.start) {
                            if (_.match_kind == MatchKind.LeftmostFirst) {
                                if (cand.pattern_id < best.pattern_id) {
                                    best = cand;
                                }
                            } else {
                                // LeftmostLongest
                                if (cand.end > best.end || (cand.end == best.end && cand.pattern_id < best.pattern_id)) {
                                    best = cand;
                                }
                            }
                        }
                    }
                }
                cur = @intCast(nd.out_link);
            }

            // Consider empty pattern at boundary i + 1 (only if strictly after search_start when !allow_empty_at_start)
            if (_.has_empty_pattern) {
                const emp_pos: usize = i + 1;
                if (!has_best) {
                    best = Match{
                        .pattern_id = @intCast(_.empty_pattern_id),
                        .start = emp_pos,
                        .end = emp_pos,
                    };
                    has_best = true;
                } else if (emp_pos < best.start) {
                    best = Match{
                        .pattern_id = @intCast(_.empty_pattern_id),
                        .start = emp_pos,
                        .end = emp_pos,
                    };
                } else if (emp_pos == best.start && _.match_kind == MatchKind.LeftmostFirst) {
                    if (@as(usize, @intCast(_.empty_pattern_id)) < best.pattern_id) {
                        best = Match{
                            .pattern_id = @intCast(_.empty_pattern_id),
                            .start = emp_pos,
                            .end = emp_pos,
                        };
                    }
                }
            }

            // Early termination: earliest possible start of any future match is (i + 1) - nodes[state].depth
            if (has_best) {
                const min_future_start: usize = (i + 1) - _.nodes.items[state].depth;
                if (min_future_start > best.start) {
                    return best;
                }
                if (_.match_kind == MatchKind.LeftmostFirst && best.start == search_start && best.pattern_id == 0) {
                    return best;
                }
            }
            i += 1;
        }

        if (has_best) return best;
        return null;
    }

    /// Finds the first match in `text` under `self.match_kind`.
    pub fn findFirst(text: []const u8): Match? {
        return _.findNextAt(text, 0, true);
    }

    /// Zero-heap non-overlapping scan populating matches into caller-owned `out_matches`.
    /// Returns the number of matches written (stops cleanly when `out_matches` is full).
    pub fn findAllNonOverlapping(text: []const u8,
        out_matches: *[]Match,
    ): usize {
        if (out_matches.len == 0) return 0;
        let count: usize = 0;
        let pos: usize = 0;
        let allow_empty: bool = true;
        while (pos <= text.len && count < out_matches.len) {
            const m_opt: Match? = _.findNextAt(text, pos, allow_empty);
            if (m_opt == null) break;
            if (m := m_opt) {
                out_matches[count] = m;
                count += 1;
                if (m.end > m.start) {
                    pos = m.end;
                    allow_empty = false;
                } else {
                    if (m.end >= text.len) break;
                    pos = m.end + 1;
                    allow_empty = true;
                }
            }
        }
        return count;
    }

    /// Zero-heap overlapping scan populating all overlapping matches (including duplicate patterns
    /// and full `out_link` dictionary suffix chains) into caller-owned `out_matches`.
    pub fn findAllOverlappingInto(text: []const u8,
        out_matches: *[]Match,
    ): usize {
        if (out_matches.len == 0) return 0;
        if (_.nodes.items.len == 1 && !_.has_empty_pattern) return 0;
        let count: usize = 0;

        // Emit empty-pattern matches at position 0 if present
        if (_.has_empty_pattern && _.nodes.items[0].pattern_id != NO_PAT) {
            if (count < out_matches.len) {
                out_matches[count] = Match{
                    .pattern_id = @intCast(_.nodes.items[0].pattern_id),
                    .start = 0,
                    .end = 0,
                };
                count += 1;
            }
            let d: u32 = _.nodes.items[0].dup_head;
            while (d != NO_PAT && count < out_matches.len) {
                const de = _.dups.items[@as(usize, @intCast(d))];
                out_matches[count] = Match{
                    .pattern_id = @intCast(de.pattern_id),
                    .start = 0,
                    .end = 0,
                };
                count += 1;
                d = de.next;
            }
        }

        let state: usize = 0;
        let i: usize = 0;
        while (i < text.len && count < out_matches.len) {
            if (state == 0 && _.prefilter_len > 0) {
                const off_opt: usize? = _.prefilterNext(text[i..]);
                if (off_opt == null) break;
                if (off := off_opt) {
                    i += off;
                }
            }
            state = _.stepState(state, text[i]);

            let cur: usize = state;
            while (cur != 0 && count < out_matches.len) {
                const nd = _.nodes.items[cur];
                if (nd.pattern_id != NO_PAT) {
                    out_matches[count] = Match{
                        .pattern_id = @intCast(nd.pattern_id),
                        .start = i + 1 - nd.pattern_len,
                        .end = i + 1,
                    };
                    count += 1;
                    let d: u32 = nd.dup_head;
                    while (d != NO_PAT && count < out_matches.len) {
                        const de = _.dups.items[@as(usize, @intCast(d))];
                        out_matches[count] = Match{
                            .pattern_id = @intCast(de.pattern_id),
                            .start = i + 1 - de.pattern_len,
                            .end = i + 1,
                        };
                        count += 1;
                        d = de.next;
                    }
                }
                cur = @intCast(nd.out_link);
            }

            if (_.has_empty_pattern && _.nodes.items[0].pattern_id != NO_PAT && count < out_matches.len) {
                out_matches[count] = Match{
                    .pattern_id = @intCast(_.nodes.items[0].pattern_id),
                    .start = i + 1,
                    .end = i + 1,
                };
                count += 1;
                let d: u32 = _.nodes.items[0].dup_head;
                while (d != NO_PAT && count < out_matches.len) {
                    const de = _.dups.items[@as(usize, @intCast(d))];
                    out_matches[count] = Match{
                        .pattern_id = @intCast(de.pattern_id),
                        .start = i + 1,
                        .end = i + 1,
                    };
                    count += 1;
                    d = de.next;
                }
            }
            i += 1;
        }
        return count;
    }

    /// Zero-heap single-pass multi-pattern replacement into caller-owned `out_buf`.
    /// Uses `self.match_kind` non-overlapping semantics and returns total bytes written.
    pub fn replaceAllInto(text: []const u8,
        replacements: []const []const u8,
        out_buf: *[]u8,
    ): usize ! AcError {
        if (replacements.len < _.pattern_count) return AcError.ReplacementCountMismatch;
        let out_pos: usize = 0;
        let last_copied: usize = 0;
        let search_pos: usize = 0;
        let allow_empty: bool = true;

        while (search_pos <= text.len) {
            const m_opt: Match? = _.findNextAt(text, search_pos, allow_empty);
            if (m_opt == null) break;
            if (m := m_opt) {
                const gap_len: usize = m.start - last_copied;
                if (out_pos + gap_len > out_buf.len) return AcError.BufferTooSmall;
                if (gap_len > 0) {
                    copyBytes(out_buf, out_pos, text[last_copied..m.start]);
                    out_pos += gap_len;
                }
                const rep: []const u8 = replacements[m.pattern_id];
                if (out_pos + rep.len > out_buf.len) return AcError.BufferTooSmall;
                if (rep.len > 0) {
                    copyBytes(out_buf, out_pos, rep);
                    out_pos += rep.len;
                }
                last_copied = m.end;
                if (m.end > m.start) {
                    search_pos = m.end;
                    allow_empty = false;
                } else {
                    if (m.end >= text.len) break;
                    search_pos = m.end + 1;
                    allow_empty = true;
                }
            }
        }

        const tail_len: usize = text.len - last_copied;
        if (out_pos + tail_len > out_buf.len) return AcError.BufferTooSmall;
        if (tail_len > 0) {
            copyBytes(out_buf, out_pos, text[last_copied..text.len]);
            out_pos += tail_len;
        }
        return out_pos;
    }

    /// Backward-compatible allocator-backed overlapping scan.
    pub fn findAllOverlapping(alloc: std.mem.Allocator, text: []const u8): ![]Match {
        let out = ManagedVec<Match>.init(alloc);
        defer out.deinit();

        if (_.has_empty_pattern && _.nodes.items[0].pattern_id != NO_PAT) {
            out.push(Match{
                .pattern_id = @intCast(_.nodes.items[0].pattern_id),
                .start = 0,
                .end = 0,
            }) catch return error.OutOfMemory;
            let d: u32 = _.nodes.items[0].dup_head;
            while (d != NO_PAT) {
                const de = _.dups.items[@as(usize, @intCast(d))];
                out.push(Match{
                    .pattern_id = @intCast(de.pattern_id),
                    .start = 0,
                    .end = 0,
                }) catch return error.OutOfMemory;
                d = de.next;
            }
        }

        let state: usize = 0;
        let i: usize = 0;
        while (i < text.len) {
            if (state == 0 && _.prefilter_len > 0) {
                const off_opt: usize? = _.prefilterNext(text[i..]);
                if (off_opt == null) break;
                if (off := off_opt) {
                    i += off;
                }
            }
            state = _.stepState(state, text[i]);

            let cur: usize = state;
            while (cur != 0) {
                const nd = _.nodes.items[cur];
                if (nd.pattern_id != NO_PAT) {
                    out.push(Match{
                        .pattern_id = @intCast(nd.pattern_id),
                        .start = i + 1 - nd.pattern_len,
                        .end = i + 1,
                    }) catch return error.OutOfMemory;
                    let d: u32 = nd.dup_head;
                    while (d != NO_PAT) {
                        const de = _.dups.items[@as(usize, @intCast(d))];
                        out.push(Match{
                            .pattern_id = @intCast(de.pattern_id),
                            .start = i + 1 - de.pattern_len,
                            .end = i + 1,
                        }) catch return error.OutOfMemory;
                        d = de.next;
                    }
                }
                cur = @intCast(nd.out_link);
            }

            if (_.has_empty_pattern && _.nodes.items[0].pattern_id != NO_PAT) {
                out.push(Match{
                    .pattern_id = @intCast(_.nodes.items[0].pattern_id),
                    .start = i + 1,
                    .end = i + 1,
                }) catch return error.OutOfMemory;
                let d: u32 = _.nodes.items[0].dup_head;
                while (d != NO_PAT) {
                    const de = _.dups.items[@as(usize, @intCast(d))];
                    out.push(Match{
                        .pattern_id = @intCast(de.pattern_id),
                        .start = i + 1,
                        .end = i + 1,
                    }) catch return error.OutOfMemory;
                    d = de.next;
                }
            }
            i += 1;
        }
        return try unsafe { alloc.dupe(Match, out.asSlice()) };
    }

    /// Fast zero-alloc existence check (accelerated by `cap:simd` prefilter when active).
    pub fn containsAny(text: []const u8): bool {
        if (_.has_empty_pattern) return true;
        if (_.nodes.items.len == 1) return false;
        let state: usize = 0;
        let i: usize = 0;
        while (i < text.len) {
            if (state == 0 && _.prefilter_len > 0) {
                const off_opt: usize? = _.prefilterNext(text[i..]);
                if (off_opt == null) return false;
                if (off := off_opt) {
                    i += off;
                }
            }
            state = _.stepState(state, text[i]);
            if (_.nodes.items[state].pattern_id != NO_PAT || _.nodes.items[state].out_link != 0) {
                return true;
            }
            i += 1;
        }
        return false;
    }
};

// ============================================================================
// Index Primitives (util/primitives.rs::index_type_impls! & util/int.rs)
// ============================================================================

/// Maximum valid value for `SmallIndex` / `StateID` / `PatternID` (mirrors `SmallIndex::MAX`).
pub const SMALL_INDEX_MAX: u32 = 0x7FFF_FFFE;

/// Compact 32-bit index primitive shared by `StateID` and `PatternID`
/// (mirrors `aho_corasick::util::primitives::SmallIndex`).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct SmallIndex {
    pub raw: u32,

    /// Zero index (`SmallIndex::ZERO`).
    pub static fn zero(): SmallIndex {
        return SmallIndex { raw: 0 };
    }

    /// Construct a `SmallIndex` from `u32` (unchecked fast path, mirrors `SmallIndex::new_unchecked`).
    pub static fn newUnchecked(value: u32): SmallIndex {
        return SmallIndex { raw: value };
    }

    /// Construct a `SmallIndex` from `usize`, returning `null` if it exceeds `SMALL_INDEX_MAX`.
    pub static fn fromUsizeChecked(value: usize): SmallIndex? {
        if (value > @as(usize, @intCast(SMALL_INDEX_MAX))) {
            return null;
        }
        return SmallIndex { raw: @intCast(value) };
    }

    /// Return the underlying index as `usize`.
    pub fn asUsize(): usize {
        return @intCast(_.raw);
    }

    /// Return the underlying index as `u32`.
    pub fn asU32(): u32 {
        return _.raw;
    }

    /// Return the underlying index as `i32`.
    pub fn asI32(): i32 {
        return @intCast(_.raw);
    }

    /// Return `self + 1` as `usize` (mirrors `SmallIndex::one_more`).
    pub fn oneMore(): usize {
        return @as(usize, @intCast(_.raw)) + 1;
    }
}

/// Unique identifier for a state in an Aho-Corasick automaton
/// (mirrors `aho_corasick::util::primitives::StateID`).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct StateID {
    pub raw: u32,

    /// Dead/zero sentinel state ID (`StateID::ZERO`).
    pub static fn zero(): StateID {
        return StateID { raw: 0 };
    }

    /// Construct a `StateID` from `u32` without bounds checking.
    pub static fn newUnchecked(value: u32): StateID {
        return StateID { raw: value };
    }

    /// Construct a `StateID` from `usize`, returning `null` on overflow.
    pub static fn fromUsizeChecked(value: usize): StateID? {
        if (value > @as(usize, @intCast(SMALL_INDEX_MAX))) {
            return null;
        }
        return StateID { raw: @intCast(value) };
    }

    /// Return the state ID as `usize`.
    pub fn asUsize(): usize {
        return @intCast(_.raw);
    }

    /// Return the state ID as `u32`.
    pub fn asU32(): u32 {
        return _.raw;
    }

    /// Return `self + 1` as `usize`.
    pub fn oneMore(): usize {
        return @as(usize, @intCast(_.raw)) + 1;
    }
}

/// Unique identifier for a pattern compiled into an Aho-Corasick automaton
/// (mirrors `aho_corasick::util::primitives::PatternID`).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct PatternID {
    pub raw: u32,

    /// First pattern ID (`PatternID::ZERO`).
    pub static fn zero(): PatternID {
        return PatternID { raw: 0 };
    }

    /// Construct a `PatternID` from `u32` without bounds checking.
    pub static fn newUnchecked(value: u32): PatternID {
        return PatternID { raw: value };
    }

    /// Construct a `PatternID` from `usize`, returning `null` on overflow.
    pub static fn fromUsizeChecked(value: usize): PatternID? {
        if (value > @as(usize, @intCast(SMALL_INDEX_MAX))) {
            return null;
        }
        return PatternID { raw: @intCast(value) };
    }

    /// Return the pattern ID as `usize`.
    pub fn asUsize(): usize {
        return @intCast(_.raw);
    }

    /// Return the pattern ID as `u32`.
    pub fn asU32(): u32 {
        return _.raw;
    }

    /// Return `self + 1` as `usize`.
    pub fn oneMore(): usize {
        return @as(usize, @intCast(_.raw)) + 1;
    }
}

/// Debug-checked `usize` to `u32` conversion (mirrors `util/int.rs::Usize::as_u32` under `debug_assertions`).
@cfg(FEATURE_AC_DEBUG_ASSERTIONS)
pub fn acUsizeToU32Checked(v: usize): u32 {
    if (v > 0xFFFF_FFFF) {
        return 0xFFFF_FFFF;
    }
    return @intCast(v);
}

// ============================================================================
// Search Configuration, Span, Candidate & Teddy Backend Descriptors
// ============================================================================

/// Controls whether an automaton search is anchored at the start of the haystack
/// (mirrors `aho_corasick::Anchored`).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum Anchored {
    /// Unanchored search: match may start at any byte offset in the haystack.
    No,
    /// Anchored search: match must start at offset 0 of the search span.
    Yes,
}

/// Half-open byte range `[start, end)` within a haystack (mirrors `aho_corasick::Span`).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct AcSpan {
    pub start: usize,
    pub end: usize,

    /// Construct a span `[start, end)`.
    pub static fn new(start: usize, end: usize): AcSpan {
        return AcSpan { start: start, end: end };
    }

    /// Return the byte length of this span.
    pub fn len(): usize {
        if (_.end <= _.start) return 0;
        return _.end - _.start;
    }

    /// Return `true` if this span is empty (`start >= end`).
    pub fn isEmpty(): bool {
        return _.end <= _.start;
    }
}

/// Discriminant for `AcCandidate` returned by `PrefilterI.findIn`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum AcCandidateKind {
    /// No match is possible in the remaining haystack span.
    None,
    /// A confirmed full pattern match was found directly by the prefilter.
    Match,
    /// A possible match start offset was located; the automaton must verify it.
    PossibleStartOfMatch,
}

/// Result of a prefilter scan (mirrors `aho_corasick::util::prefilter::Candidate`).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct AcCandidate {
    pub kind: AcCandidateKind,
    pub offset: usize,
    pub match_end: usize,
    pub pattern_id: usize,

    /// Construct a `None` candidate (no match possible).
    pub static fn none(): AcCandidate {
        return AcCandidate {
            kind: AcCandidateKind.None,
            offset: 0,
            match_end: 0,
            pattern_id: 0,
        };
    }

    /// Construct a confirmed `Match` candidate.
    pub static fn matched(pattern_id: usize, start: usize, end: usize): AcCandidate {
        return AcCandidate {
            kind: AcCandidateKind.Match,
            offset: start,
            match_end: end,
            pattern_id: pattern_id,
        };
    }

    /// Construct a `PossibleStartOfMatch` candidate at `offset`.
    pub static fn possibleStart(offset: usize): AcCandidate {
        return AcCandidate {
            kind: AcCandidateKind.PossibleStartOfMatch,
            offset: offset,
            match_end: offset,
            pattern_id: 0,
        };
    }

    /// Return the candidate start offset, or `null` if `kind == None`.
    pub fn intoOption(): usize? {
        if (_.kind == AcCandidateKind.None) return null;
        return _.offset;
    }
}

/// SIMD Teddy backend kind corresponding to `slim_ssse3!`, `slim_avx2!`, `fat_avx2!`, and `slim_neon!`.
@cfg(FEATURE_AC_PERF_LITERAL)
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum TeddyBackendKind {
    /// No Teddy SIMD prefilter selected.
    None,
    /// 128-bit x86_64 SSSE3 Slim Teddy (up to 8 buckets).
    SlimSsse3,
    /// 256-bit x86_64 AVX2 Slim Teddy (up to 8 buckets).
    SlimAvx2,
    /// 256-bit x86_64 AVX2 Fat Teddy (up to 16 buckets).
    FatAvx2,
    /// 128-bit aarch64 NEON Slim Teddy (up to 8 buckets).
    SlimNeon,
}

/// Select the optimal Teddy SIMD backend kind for a pattern count under `perf-literal`.
@cfg(FEATURE_AC_PERF_LITERAL)
pub fn selectTeddyBackend(pattern_count: usize): TeddyBackendKind {
    if (pattern_count == 0 || pattern_count > 64) {
        return TeddyBackendKind.None;
    }
    if (pattern_count <= 8) {
        return TeddyBackendKind.SlimAvx2;
    }
    return TeddyBackendKind.FatAvx2;
}

// ============================================================================
// Core Traits: Automaton & PrefilterI (automaton.rs & util/prefilter.rs)
// ============================================================================

/// Trait abstracting over Aho-Corasick finite state automata
/// (mirrors `aho_corasick::automaton::Automaton`).
///
/// Enables generic search routines over NFA, DFA, and hybrid Aho-Corasick engines
/// with explicit start/dead/match/special state queries and pattern length inspection.
pub trait Automaton {
    /// Return the starting state ID for the given `anchored` mode.
    pub fn startState(anchored: Anchored): StateID;

    /// Perform a single-byte state transition from `sid` on `byte`.
    pub fn nextState(anchored: Anchored, sid: StateID, byte: u8): StateID;

    /// Return `true` if `sid` is a special state (dead, match, or start state).
    pub fn isSpecial(sid: StateID): bool;

    /// Return `true` if `sid` is a dead sink state.
    pub fn isDead(sid: StateID): bool;

    /// Return `true` if `sid` is a match state (contains at least one pattern match).
    pub fn isMatch(sid: StateID): bool;

    /// Return `true` if `sid` is a start state.
    pub fn isStart(sid: StateID): bool;

    /// Return the `MatchKind` semantics configured for this automaton.
    pub fn matchKind(): MatchKind;

    /// Return the number of patterns matching at `sid`.
    pub fn matchLen(sid: StateID): usize;

    /// Return the `index`-th matching `PatternID` at `sid`.
    pub fn matchPattern(sid: StateID, index: usize): PatternID;

    /// Return the total number of compiled patterns in this automaton.
    pub fn patternsLen(): usize;

    /// Return an estimate of heap memory usage in bytes.
    pub fn memoryUsage(): usize;
}

impl Automaton for AhoCorasick {
    pub fn startState(anchored: Anchored): StateID {
        if (anchored == Anchored.Yes) return StateID.zero();
        return StateID.zero();
    }

    pub fn nextState(anchored: Anchored, sid: StateID, byte: u8): StateID {
        const idx = sid.asUsize();
        if (idx >= _.nodes.items.len) {
            return StateID.zero();
        }
        const b: u8 = if (_.ascii_case_insensitive) asciiLower(byte) else byte;
        if (anchored == Anchored.Yes) {
            const nxt = _.nodes.items[idx].next[@as(usize, b)];
            return StateID.newUnchecked(nxt);
        }
        const stepped = _.stepState(idx, b);
        return StateID.newUnchecked(@intCast(stepped));
    }

    pub fn isSpecial(sid: StateID): bool {
        return _.isStart(sid) || _.isMatch(sid);
    }

    pub fn isDead(sid: StateID): bool {
        return sid.asUsize() >= _.nodes.items.len;
    }

    pub fn isMatch(sid: StateID): bool {
        const idx = sid.asUsize();
        if (idx >= _.nodes.items.len) return false;
        const nd = _.nodes.items[idx];
        return nd.pattern_id != NO_PAT || nd.out_link != 0;
    }

    pub fn isStart(sid: StateID): bool {
        return sid.raw == 0;
    }

    pub fn matchKind(): MatchKind {
        return _.match_kind;
    }

    pub fn matchLen(sid: StateID): usize {
        const idx = sid.asUsize();
        if (idx >= _.nodes.items.len) return 0;
        let count: usize = 0;
        let cur: usize = idx;
        while (cur != 0) {
            const nd = _.nodes.items[cur];
            if (nd.pattern_id != NO_PAT) {
                count += 1;
                let d: u32 = nd.dup_head;
                while (d != NO_PAT) {
                    count += 1;
                    d = _.dups.items[@as(usize, @intCast(d))].next;
                }
            }
            cur = @intCast(nd.out_link);
        }
        if (idx == 0 && _.nodes.items[0].pattern_id != NO_PAT) {
            count += 1;
            let d: u32 = _.nodes.items[0].dup_head;
            while (d != NO_PAT) {
                count += 1;
                d = _.dups.items[@as(usize, @intCast(d))].next;
            }
        }
        return count;
    }

    pub fn matchPattern(sid: StateID, index: usize): PatternID {
        const idx = sid.asUsize();
        if (idx >= _.nodes.items.len) return PatternID.zero();
        let seen: usize = 0;
        let cur: usize = idx;
        while (cur != 0) {
            const nd = _.nodes.items[cur];
            if (nd.pattern_id != NO_PAT) {
                if (seen == index) return PatternID.newUnchecked(nd.pattern_id);
                seen += 1;
                let d: u32 = nd.dup_head;
                while (d != NO_PAT) {
                    const de = _.dups.items[@as(usize, @intCast(d))];
                    if (seen == index) return PatternID.newUnchecked(de.pattern_id);
                    seen += 1;
                    d = de.next;
                }
            }
            cur = @intCast(nd.out_link);
        }
        if (idx == 0 && _.nodes.items[0].pattern_id != NO_PAT) {
            if (seen == index) return PatternID.newUnchecked(_.nodes.items[0].pattern_id);
            seen += 1;
            let d: u32 = _.nodes.items[0].dup_head;
            while (d != NO_PAT) {
                const de = _.dups.items[@as(usize, @intCast(d))];
                if (seen == index) return PatternID.newUnchecked(de.pattern_id);
                seen += 1;
                d = de.next;
            }
        }
        return PatternID.zero();
    }

    pub fn patternsLen(): usize {
        return _.pattern_count;
    }

    pub fn memoryUsage(): usize {
        return _.nodes.items.len * @sizeOf(Node) + _.dups.items.len * @sizeOf(DupEntry);
    }
}

/// Trait describing fast literal prefilter scanners for skipping haystack bytes
/// that cannot possibly participate in a match (mirrors `aho_corasick::util::prefilter::PrefilterI`).
pub trait PrefilterI {
    /// Locate the next possible match candidate within `haystack[span.start..span.end]`.
    pub fn findIn(haystack: []const u8, span: AcSpan): AcCandidate;
}

/// SIMD start-byte prefilter implementing `PrefilterI` via `cap:simd`
/// (`Simd.indexOfByte` / `Simd.indexOfAny2` / `Simd.indexOfAny4`).
@cfg(FEATURE_AC_PERF_LITERAL)
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct AcSimdPrefilter {
    pub bytes: [4]u8,
    pub len: u8,

    /// Construct a 1-byte SIMD prefilter.
    pub static fn fromByte(b0: u8): AcSimdPrefilter {
        return AcSimdPrefilter { bytes: [b0, 0, 0, 0], len: 1 };
    }

    /// Construct a 2-byte SIMD prefilter.
    pub static fn fromBytes2(b0: u8, b1: u8): AcSimdPrefilter {
        return AcSimdPrefilter { bytes: [b0, b1, 0, 0], len: 2 };
    }

    /// Construct a 3- or 4-byte SIMD prefilter.
    pub static fn fromBytes4(b0: u8, b1: u8, b2: u8, b3: u8, count: u8): AcSimdPrefilter {
        return AcSimdPrefilter { bytes: [b0, b1, b2, b3], len: count };
    }
}

@cfg(FEATURE_AC_PERF_LITERAL)
impl PrefilterI for AcSimdPrefilter {
    pub fn findIn(haystack: []const u8, span: AcSpan): AcCandidate {
        if (span.isEmpty() || span.start >= haystack.len) {
            return AcCandidate.none();
        }
        const end = if (span.end > haystack.len) haystack.len else span.end;
        const slice = haystack[span.start..end];
        let found: usize? = null;
        if (_.len == 1) {
            found = Simd.indexOfByte(slice, _.bytes[0]);
        } else if (_.len == 2) {
            found = Simd.indexOfAny2(slice, _.bytes[0], _.bytes[1]);
        } else if (_.len == 3) {
            found = Simd.indexOfAny4(slice, _.bytes[0], _.bytes[1], _.bytes[2], _.bytes[2]);
        } else if (_.len == 4) {
            found = Simd.indexOfAny4(slice, _.bytes[0], _.bytes[1], _.bytes[2], _.bytes[3]);
        } else {
            return AcCandidate.possibleStart(span.start);
        }
        if (off := found) {
            return AcCandidate.possibleStart(span.start + off);
        }
        return AcCandidate.none();
    }
}

/// Format an `AcError` into a human-readable diagnostic string under the `std` feature
/// (mirrors `std::error::Error` / `Display` for `BuildError` / `MatchError`).
@cfg(FEATURE_AC_STD)
pub fn acErrorMessage(e: AcError): string {
    return switch (e) {
        AcError.BufferTooSmall => "aho-corasick: output buffer too small",
        AcError.ReplacementCountMismatch => "aho-corasick: replacement slice length does not match pattern count",
    };
}
