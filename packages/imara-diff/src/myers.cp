// Linear-space Myers O((N+M)D) diff algorithm with preprocessing, middle-snake
// bidirectional search, and gnu-diff/git early-abort heuristics.
// Ported from imara-diff (src/myers.rs, src/myers/preprocess.rs,
// src/myers/slice.rs, src/myers/middle_snake.rs).

const std = @import("std");
import { Token } from "./intern.cp";
import { commonEdges, commonPostfix, commonPrefix, isqrt } from "./util.cp";

const HEUR_MIN_COST: u32 = 256;
const MAX_COST_MIN: u32 = 256;
const SNAKE_CNT: u32 = 20;
const K_HEUR: u32 = 4;
const MAX_EQLIMIT: u32 = 1024;
const PRUNE_WINDOW_SIZE: usize = 100;

/// Frequency classification of a token in the opposite file.
enum Occurrences {
    /// Token does not occur in the opposite file at all.
    none,
    /// Token occurs a moderate number of times.
    some,
    /// Token occurs very frequently (e.g. blank lines or braces).
    common,
}

fn classifyOccurrences(count: u32, eqlimit: u32): Occurrences {
    if (count == 0) {
        return .none;
    } else if (count >= eqlimit) {
        return .common;
    } else {
        return .some;
    }
}

/// Compacted sequence of tokens after pruning unmatched / noisy tokens,
/// retaining original indices into the unpruned `removed`/`added` arrays.
struct PreprocessedFile {
    alloc: std.mem.Allocator,
    indices: std.ArrayList(u32),
    tokens: std.ArrayList(Token),

    pub static fn init(alloc: std.mem.Allocator): PreprocessedFile {
        return PreprocessedFile {
            alloc: alloc,
            indices: .empty,
            tokens: .empty,
        };
    }

    pub fn deinit(*_) {
        _.indices.deinit(_.alloc);
        _.tokens.deinit(_.alloc);
    }
}

struct PreprocessedPair {
    file1: PreprocessedFile,
    file2: PreprocessedFile,

    pub fn deinit(*_) {
        _.file1.deinit();
        _.file2.deinit();
    }
}

/// Decide whether a `common` token at `pos` is surrounded predominantly by
/// unmatched lines and should be pruned during preprocessing.
fn shouldPruneCommonLine(token_status: []const Occurrences, pos: usize): bool {
    let unmatched_before: usize = 0;
    let common_before: usize = 0;

    const start = if (pos > PRUNE_WINDOW_SIZE) pos - PRUNE_WINDOW_SIZE else 0;
    let i = pos;
    while (i > start) {
        i -= 1;
        switch (token_status[i]) {
            .none => {
                unmatched_before += 1;
            },
            .common => {
                common_before += 1;
            },
            .some => break,
        }
    }

    if (unmatched_before == 0) {
        return false;
    }

    const end = @min(token_status.len, pos + PRUNE_WINDOW_SIZE);
    let unmatched_after: usize = 0;
    let common_after: usize = 0;
    for (j of pos..end) {
        switch (token_status[j]) {
            .none => {
                unmatched_after += 1;
            },
            .common => {
                common_after += 1;
            },
            .some => break,
        }
    }

    if (unmatched_after == 0) {
        return false;
    }

    const common = common_before + common_after;
    const unmatched = unmatched_before + unmatched_after;
    return unmatched > 3 * common;
}

/// Prune tokens that do not exist in the other file (marking them changed
/// immediately) and noisy common tokens surrounded by unmatched regions.
fn pruneUnmatchedTokens(
    alloc: std.mem.Allocator,
    file: []const Token,
    token_status: []const Occurrences,
    changed: []bool,
): !PreprocessedFile {
    let out = PreprocessedFile.init(alloc);
    errdefer out.deinit();
    try out.tokens.ensureTotalCapacity(alloc, file.len);
    try out.indices.ensureTotalCapacity(alloc, file.len);

    for (i of 0..file.len) {
        const prune = switch (token_status[i]) {
            .none => true,
            .some => false,
            .common => shouldPruneCommonLine(token_status, i),
        };
        if (prune) {
            changed[i] = true;
        } else {
            try out.tokens.append(alloc, file[i]);
            try out.indices.append(alloc, @intCast(i));
        }
    }
    return out;
}

/// Preprocess both token sequences by computing cross-file occurrence counts
/// and pruning unmatched tokens.
fn preprocess(
    alloc: std.mem.Allocator,
    before: []const Token,
    after: []const Token,
    removed: []bool,
    added: []bool,
): !PreprocessedPair {
    const eqlimit1 = @min(isqrt(before.len), MAX_EQLIMIT);
    const eqlimit2 = @min(isqrt(after.len), MAX_EQLIMIT);

    let max_tok: usize = 0;
    for (i of 0..before.len) {
        const b: usize = @as(usize, before[i].id);
        if (b + 1 > max_tok) {
            max_tok = b + 1;
        }
    }
    for (i of 0..after.len) {
        const b: usize = @as(usize, after[i].id);
        if (b + 1 > max_tok) {
            max_tok = b + 1;
        }
    }

    let occ1 = try unsafe { alloc.alloc(u32, max_tok) };
    defer { unsafe { alloc.free(occ1); } }
    @memset(occ1, 0);
    for (i of 0..before.len) {
        occ1[@as(usize, before[i].id)] += 1;
    }

    let occ2 = try unsafe { alloc.alloc(u32, max_tok) };
    defer { unsafe { alloc.free(occ2); } }
    @memset(occ2, 0);

    let status2 = try unsafe { alloc.alloc(Occurrences, after.len) };
    defer { unsafe { alloc.free(status2); } }
    for (i of 0..after.len) {
        const b: usize = @as(usize, after[i].id);
        occ2[b] += 1;
        status2[i] = classifyOccurrences(occ1[b], eqlimit2);
    }

    let status1 = try unsafe { alloc.alloc(Occurrences, before.len) };
    defer { unsafe { alloc.free(status1); } }
    for (i of 0..before.len) {
        const b: usize = @as(usize, before[i].id);
        status1[i] = classifyOccurrences(occ2[b], eqlimit1);
    }

    let file1 = try pruneUnmatchedTokens(alloc, before, status1, removed);
    errdefer file1.deinit();
    let file2 = try pruneUnmatchedTokens(alloc, after, status2, added);
    return PreprocessedPair { file1: file1, file2: file2 };
}

/// Borrowed window into a `PreprocessedFile` plus mutable change-flag slice.
struct FileSlice {
    tokens: []const Token,
    indices: []const u32,
    changed: []bool,

    pub static fn init(file: *const PreprocessedFile, changed: []bool): FileSlice {
        return FileSlice {
            tokens: file.tokens.items,
            indices: file.indices.items,
            changed: changed,
        };
    }

    pub fn markChanged(*_) {
        for (i of 0.._.indices.len) {
            _.changed[@as(usize, _.indices[i])] = true;
        }
    }

    pub fn subslice(start: u32, end: u32): FileSlice {
        const s: usize = @as(usize, start);
        const e: usize = @as(usize, end);
        return FileSlice {
            tokens: _.tokens[s..e],
            indices: _.indices[s..e],
            changed: _.changed,
        };
    }

    pub fn stripCommon(*_, other: *FileSlice) {
        const edges = commonEdges(_.tokens, other.tokens);
        const s: usize = @as(usize, edges.prefix);
        const e1: usize = @as(usize, _.len() - edges.postfix);
        const e2: usize = @as(usize, other.len() - edges.postfix);
        _.tokens = _.tokens[s..e1];
        _.indices = _.indices[s..e1];
        other.tokens = other.tokens[s..e2];
        other.indices = other.indices[s..e2];
    }

    pub fn len(): u32 {
        return @intCast(_.tokens.len);
    }

    pub fn isEmpty(): bool {
        return _.tokens.len == 0;
    }
}

/// Result of a single D-step in `MiddleSnakeSearch`.
const SearchResult = union(enum) {
    snake,
    found: struct {
        token_idx1: i32,
        token_idx2: i32,
    },
};

struct PositionPair {
    token_idx1: i32,
    token_idx2: i32,
}

struct BestPos {
    distance: isize,
    token_idx1: i32,
}

/// Bidirectional diagonal frontier search for Myers' linear-space middle snake.
/// Uses safe slice indexing with an explicit zero-diagonal `origin` offset
/// instead of raw pointer arithmetic.
struct MiddleSnakeSearch {
    back: bool,
    kvec: []i32,
    origin: usize,
    kmin: i32,
    kmax: i32,
    dmin: i32,
    dmax: i32,

    pub static fn init(
        back: bool,
        kvec: []i32,
        origin: usize,
        file1: *const FileSlice,
        file2: *const FileSlice,
    ): MiddleSnakeSearch {
        const dmin: i32 = -@as(i32, @intCast(file2.len()));
        const dmax: i32 = @intCast(file1.len());
        const kmid: i32 = if (back) dmin + dmax else 0;
        let res = MiddleSnakeSearch {
            back: back,
            kvec: kvec,
            origin: origin,
            kmin: kmid,
            kmax: kmid,
            dmin: dmin,
            dmax: dmax,
        };
        const init_x: i32 = if (back) @intCast(file1.len()) else 0;
        res.writeXPos(kmid, init_x);
        return res;
    }

    pub fn contains(k: i32): bool {
        return k >= _.kmin and k <= _.kmax;
    }

    fn slotIndex(k: i32): usize {
        const signed_idx: isize = @as(isize, @intCast(_.origin)) + @as(isize, k);
        return @intCast(signed_idx);
    }

    fn writeXPos(*_, k: i32, token_idx1: i32) {
        _.kvec[_.slotIndex(k)] = token_idx1;
    }

    pub fn xPosAtDiagonal(diagonal: i32): i32 {
        return _.kvec[_.slotIndex(diagonal)];
    }

    pub fn posAtDiagonal(diagonal: i32): PositionPair {
        const idx1 = _.xPosAtDiagonal(diagonal);
        return PositionPair {
            token_idx1: idx1,
            token_idx2: idx1 - diagonal,
        };
    }

    /// Extend the active diagonal domain by one edit step.
    pub fn nextD(*_) {
        const init_val: i32 = if (_.back) std.math.maxInt(i32) else std.math.minInt(i32);

        if (_.kmin > _.dmin) {
            _.kmin -= 1;
            _.writeXPos(_.kmin - 1, init_val);
        } else {
            _.kmin += 1;
        }

        if (_.kmax < _.dmax) {
            _.kmax += 1;
            _.writeXPos(_.kmax + 1, init_val);
        } else {
            _.kmax -= 1;
        }
    }

    /// Advance all active diagonals by one edit step and optionally test for
    /// overlap against `other` (when `check_overlap` is `true`).
    pub fn runStep(
        *_,
        file1: *const FileSlice,
        file2: *const FileSlice,
        check_overlap: bool,
        other: *const MiddleSnakeSearch,
    ): SearchResult? {
        let res: SearchResult? = null;
        let k = _.kmax;
        while (k >= _.kmin) {
            let token_idx1: i32 = 0;
            if (_.back) {
                if (_.xPosAtDiagonal(k - 1) < _.xPosAtDiagonal(k + 1)) {
                    token_idx1 = _.xPosAtDiagonal(k - 1);
                } else {
                    token_idx1 = _.xPosAtDiagonal(k + 1) - 1;
                }
            } else {
                if (_.xPosAtDiagonal(k - 1) >= _.xPosAtDiagonal(k + 1)) {
                    token_idx1 = _.xPosAtDiagonal(k - 1) + 1;
                } else {
                    token_idx1 = _.xPosAtDiagonal(k + 1);
                }
            }

            let token_idx2 = token_idx1 - k;
            let off: u32 = 0;
            if (_.back) {
                if (token_idx1 > 0 and token_idx2 > 0) {
                    const t1 = file1.tokens[0..@as(usize, @intCast(token_idx1))];
                    const t2 = file2.tokens[0..@as(usize, @intCast(token_idx2))];
                    off = commonPostfix(t1, t2);
                }
            } else {
                const len1_i32: i32 = @intCast(file1.len());
                const len2_i32: i32 = @intCast(file2.len());
                if (token_idx1 < len1_i32 and token_idx2 < len2_i32) {
                    const t1 = file1.tokens[@as(usize, @intCast(token_idx1))..];
                    const t2 = file2.tokens[@as(usize, @intCast(token_idx2))..];
                    off = commonPrefix(t1, t2);
                }
            }

            if (off > SNAKE_CNT) {
                res = .snake;
            }

            if (_.back) {
                token_idx1 -= @as(i32, @intCast(off));
                token_idx2 -= @as(i32, @intCast(off));
            } else {
                token_idx1 += @as(i32, @intCast(off));
                token_idx2 += @as(i32, @intCast(off));
            }
            _.writeXPos(k, token_idx1);

            if (check_overlap and other.contains(k)) {
                const overlapped = if (_.back)
                    token_idx1 <= other.xPosAtDiagonal(k)
                else
                    other.xPosAtDiagonal(k) <= token_idx1;
                if (overlapped) {
                    return SearchResult {
                        .found = .{
                            .token_idx1 = token_idx1,
                            .token_idx2 = token_idx2,
                        },
                    };
                }
            }

            k -= 2;
        }
        return res;
    }

    /// Find the furthest-reaching diagonal point when `max_cost` is exceeded.
    pub fn bestPosition(file1: *const FileSlice, file2: *const FileSlice): BestPos {
        let best_distance: isize = if (_.back) std.math.maxInt(isize) else -1;
        let best_token_idx1: i32 = if (_.back) std.math.maxInt(i32) else -1;
        let k = _.kmax;
        const len1_i32: i32 = @intCast(file1.len());
        const len2_i32: i32 = @intCast(file2.len());

        while (k >= _.kmin) {
            let token_idx1 = _.xPosAtDiagonal(k);
            if (_.back) {
                token_idx1 = @max(token_idx1, 0);
            } else {
                token_idx1 = @min(token_idx1, len1_i32);
            }
            let token_idx2 = token_idx1 - k;
            if (_.back) {
                if (token_idx2 < 0) {
                    token_idx1 = k;
                    token_idx2 = 0;
                }
            } else {
                if (token_idx2 > len2_i32) {
                    token_idx1 = len2_i32 + k;
                    token_idx2 = len2_i32;
                }
            }

            const distance: isize = @as(isize, token_idx1) + @as(isize, token_idx2);
            if ((_.back and distance < best_distance) or (!_.back and distance > best_distance)) {
                best_distance = distance;
                best_token_idx1 = token_idx1;
            }
            k -= 2;
        }
        return BestPos { distance: best_distance, token_idx1: best_token_idx1 };
    }

    /// Sample active diagonals for a long matching snake to allow early
    /// divide-and-conquer splitting on expensive pathological inputs.
    pub fn foundSnake(ec: u32, file1: *const FileSlice, file2: *const FileSlice): PositionPair? {
        let best_score: usize = 0;
        let best_idx1: i32 = 0;
        let best_idx2: i32 = 0;
        const len1_i32: i32 = @intCast(file1.len());
        const len2_i32: i32 = @intCast(file2.len());
        const snake_i32: i32 = @intCast(SNAKE_CNT);

        let k = _.kmax;
        while (k >= _.kmin) {
            const pair = _.posAtDiagonal(k);
            const idx1 = pair.token_idx1;
            const idx2 = pair.token_idx2;

            if (_.back) {
                if (idx1 < 0 or idx1 >= len1_i32 - snake_i32) {
                    k -= 2;
                    continue;
                }
                if (idx2 < 0 or idx2 >= len2_i32 - snake_i32) {
                    k -= 2;
                    continue;
                }
            } else {
                if (idx1 < snake_i32 or idx1 >= len1_i32) {
                    k -= 2;
                    continue;
                }
                if (idx2 < snake_i32 or idx2 >= len2_i32) {
                    k -= 2;
                    continue;
                }
            }

            const main_diag_dist: usize = @as(usize, @abs(k));
            const dist: u32 = if (_.back)
                (file1.len() - @as(u32, @intCast(idx1))) + (file2.len() - @as(u32, @intCast(idx2)))
            else
                @as(u32, @intCast(idx1)) + @as(u32, @intCast(idx2));
            const score = @as(usize, dist) + main_diag_dist;

            if (score > @as(usize, K_HEUR * ec) and score > best_score) {
                let is_snake = true;
                if (_.back) {
                    const pos1: usize = @intCast(idx1);
                    const pos2: usize = @intCast(idx2);
                    for (s of 0..@as(usize, SNAKE_CNT)) {
                        if (pos1 + s >= file1.tokens.len or pos2 + s >= file2.tokens.len or
                            file1.tokens[pos1 + s].id != file2.tokens[pos2 + s].id)
                        {
                            is_snake = false;
                            break;
                        }
                    }
                } else {
                    const pos1: usize = @intCast(idx1);
                    const pos2: usize = @intCast(idx2);
                    for (s of 0..@as(usize, SNAKE_CNT)) {
                        if (file1.tokens[pos1 - 1 - s].id != file2.tokens[pos2 - 1 - s].id) {
                            is_snake = false;
                            break;
                        }
                    }
                }
                if (is_snake) {
                    best_idx1 = idx1;
                    best_idx2 = idx2;
                    best_score = score;
                }
            }
            k -= 2;
        }

        if (best_score > 0) {
            return PositionPair { token_idx1: best_idx1, token_idx2: best_idx2 };
        }
        return null;
    }
}

struct Split {
    token_idx1: i32,
    token_idx2: i32,
    minimized_lo: bool,
    minimized_hi: bool,
}

/// Linear-space Myers diff engine state.
struct Myers {
    alloc: std.mem.Allocator,
    kvec: []i32,
    fwd_origin: usize,
    bwd_origin: usize,
    max_cost: u32,

    pub static fn init(alloc: std.mem.Allocator, len1: usize, len2: usize): !Myers {
        const ndiags = len1 + len2 + 3;
        const kvec = try unsafe { alloc.alloc(i32, 2 * ndiags + 2) };
        @memset(kvec, 0);
        return Myers {
            alloc: alloc,
            kvec: kvec,
            fwd_origin: len2 + 1,
            bwd_origin: ndiags + len2 + 1,
            max_cost: @max(isqrt(ndiags), MAX_COST_MIN),
        };
    }

    pub fn deinit(*_) {
        unsafe { _.alloc.free(_.kvec); }
    }

    pub fn run(*_, initial_file1: FileSlice, initial_file2: FileSlice, initial_need_min: bool) {
        let file1 = FileSlice {
            tokens: initial_file1.tokens,
            indices: initial_file1.indices,
            changed: initial_file1.changed,
        };
        let file2 = FileSlice {
            tokens: initial_file2.tokens,
            indices: initial_file2.indices,
            changed: initial_file2.changed,
        };
        let need_min = initial_need_min;

        while (true) {
            file1.stripCommon(&file2);

            if (file1.isEmpty()) {
                file2.markChanged();
                return;
            } else if (file2.isEmpty()) {
                file1.markChanged();
                return;
            }

            const sp = _.split(&file1, &file2, need_min);
            const mid1: u32 = @intCast(sp.token_idx1);
            const mid2: u32 = @intCast(sp.token_idx2);

            _.run(file1.subslice(0, mid1), file2.subslice(0, mid2), sp.minimized_lo);

            file1 = file1.subslice(mid1, file1.len());
            file2 = file2.subslice(mid2, file2.len());
            need_min = sp.minimized_hi;
        }
    }

    fn split(*_, file1: *const FileSlice, file2: *const FileSlice, need_min: bool): Split {
        let forward = MiddleSnakeSearch.init(false, _.kvec, _.fwd_origin, file1, file2);
        let backward = MiddleSnakeSearch.init(true, _.kvec, _.bwd_origin, file1, file2);
        const is_odd = ((file1.len() ^ file2.len()) & 1) != 0;

        let ec: u32 = 0;
        while (ec <= _.max_cost) {
            let found_snake = false;
            forward.nextD();
            if (fwd_res := forward.runStep(file1, file2, is_odd, &backward)) {
                switch (fwd_res) {
                    .snake => {
                        found_snake = true;
                    },
                    .found => |pt| {
                        return Split {
                            token_idx1: pt.token_idx1,
                            token_idx2: pt.token_idx2,
                            minimized_lo: true,
                            minimized_hi: true,
                        };
                    },
                }
            }

            backward.nextD();
            if (bwd_res := backward.runStep(file1, file2, !is_odd, &forward)) {
                switch (bwd_res) {
                    .snake => {
                        found_snake = true;
                    },
                    .found => |pt| {
                        return Split {
                            token_idx1: pt.token_idx1,
                            token_idx2: pt.token_idx2,
                            minimized_lo: true,
                            minimized_hi: true,
                        };
                    },
                }
            }

            if (need_min) {
                ec += 1;
                continue;
            }

            if (found_snake and ec > HEUR_MIN_COST) {
                if (pt := forward.foundSnake(ec, file1, file2)) {
                    return Split {
                        token_idx1: pt.token_idx1,
                        token_idx2: pt.token_idx2,
                        minimized_lo: true,
                        minimized_hi: false,
                    };
                }
                if (pt := backward.foundSnake(ec, file1, file2)) {
                    return Split {
                        token_idx1: pt.token_idx1,
                        token_idx2: pt.token_idx2,
                        minimized_lo: false,
                        minimized_hi: true,
                    };
                }
            }

            ec += 1;
        }

        const best_fwd = forward.bestPosition(file1, file2);
        const best_bwd = backward.bestPosition(file1, file2);
        const total_len: isize = @as(isize, @intCast(file1.len())) + @as(isize, @intCast(file2.len()));
        if (best_fwd.distance > total_len - best_bwd.distance) {
            return Split {
                token_idx1: best_fwd.token_idx1,
                token_idx2: @intCast(best_fwd.distance - @as(isize, best_fwd.token_idx1)),
                minimized_lo: true,
                minimized_hi: false,
            };
        } else {
            return Split {
                token_idx1: best_bwd.token_idx1,
                token_idx2: @intCast(best_bwd.distance - @as(isize, best_bwd.token_idx1)),
                minimized_lo: false,
                minimized_hi: true,
            };
        }
    }
}

/// Run Myers diff on `before` and `after`, marking changed positions in
/// `removed` and `added`. When `minimal` is `true`, early-abort heuristics
/// are disabled to guarantee a shortest edit script.
pub fn diff(
    alloc: std.mem.Allocator,
    before: []const Token,
    after: []const Token,
    removed: []bool,
    added: []bool,
    minimal: bool,
): !void {
    let pair = try preprocess(alloc, before, after, removed, added);
    defer pair.deinit();

    let engine = try Myers.init(alloc, pair.file1.tokens.items.len, pair.file2.tokens.items.len);
    defer engine.deinit();

    engine.run(
        FileSlice.init(&pair.file1, removed),
        FileSlice.init(&pair.file2, added),
        minimal,
    );
}
