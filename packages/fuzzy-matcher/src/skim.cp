// The fuzzy matching algorithms used by skim (SkimMatcher V1 and SkimMatcherV2).
// Ported 1:1 from Rust `fuzzy-matcher` 0.3.7 (`src/skim.rs`).

const std = @import("std");
import {
    IndexType,
    ScoreType,
    CaseMatching,
    MatchResult,
    decodeUtf8Chars,
    toAsciiLower,
    isAsciiUpper,
    containsAsciiUpper,
    charEqual,
    cheapMatches,
} from "./util.cp";

// --- Skim V1 constants ---
const BONUS_MATCHED: ScoreType = 4;
const BONUS_CASE_MATCH: ScoreType = 4;
const BONUS_UPPER_MATCH: ScoreType = 6;
const BONUS_ADJACENCY: ScoreType = 10;
const BONUS_SEPARATOR: ScoreType = 8;
const BONUS_CAMEL: ScoreType = 8;
const PENALTY_CASE_UNMATCHED: ScoreType = -1;
const PENALTY_LEADING: ScoreType = -6;
const PENALTY_MAX_LEADING: ScoreType = -18;
const PENALTY_UNMATCHED: ScoreType = -2;

// --- Character classification for Skim ---
enum SkimCharType {
    Empty,
    Upper,
    Lower,
    Number,
    HardSep,
    SoftSep,
}

fn skimCharTypeOf(ch: u21): SkimCharType {
    if (ch == 0) return SkimCharType.Empty;
    if (ch == ' ' || ch == '/' || ch == '\\' || ch == '|' ||
        ch == '(' || ch == ')' || ch == '[' || ch == ']' ||
        ch == '{' || ch == '}') {
        return SkimCharType.HardSep;
    }
    if ((ch >= '!' && ch <= '\'') || (ch >= '*' && ch <= '.') ||
        (ch >= ':' && ch <= '@') || (ch >= '^' && ch <= '`') || ch == '~') {
        return SkimCharType.SoftSep;
    }
    if (ch >= '0' && ch <= '9') return SkimCharType.Number;
    if (ch >= 'A' && ch <= 'Z') return SkimCharType.Upper;
    return SkimCharType.Lower;
}

enum SkimCharRole {
    Head,
    Tail,
    Camel,
    Break,
}

fn skimCharRoleOfType(prev: SkimCharType, cur: SkimCharType): SkimCharRole {
    if (prev == SkimCharType.Empty || prev == SkimCharType.HardSep) {
        return SkimCharRole.Head;
    }
    if (prev == SkimCharType.SoftSep) {
        return SkimCharRole.Break;
    }
    if ((prev == SkimCharType.Lower || prev == SkimCharType.Number) && cur == SkimCharType.Upper) {
        return SkimCharRole.Camel;
    }
    return SkimCharRole.Tail;
}

fn skimCharRoleOf(prev: u21, cur: u21): SkimCharRole {
    return skimCharRoleOfType(skimCharTypeOf(prev), skimCharTypeOf(cur));
}

// --- Skim V1 implementation ---
struct MatchingStatus {
    idx: IndexType,
    score: ScoreType,
    final_score: ScoreType,
    adj_num: IndexType,
    back_ref: IndexType,

    static fn defaultStatus(): MatchingStatus {
        return MatchingStatus {
            idx: 0,
            score: 0,
            final_score: 0,
            adj_num: 1,
            back_ref: 0,
        };
    }
}

fn fuzzyScoreV1(
    choice_ch: u21,
    choice_idx: IndexType,
    choice_prev_ch: u21,
    pat_ch: u21,
    pat_idx: IndexType,
): ScoreType {
    let score: ScoreType = BONUS_MATCHED;
    const choice_prev_ch_type = skimCharTypeOf(choice_prev_ch);
    const choice_role = skimCharRoleOf(choice_prev_ch, choice_ch);

    if (pat_ch == choice_ch) {
        if (isAsciiUpper(pat_ch)) {
            score += BONUS_UPPER_MATCH;
        } else {
            score += BONUS_CASE_MATCH;
        }
    } else {
        score += PENALTY_CASE_UNMATCHED;
    }

    if (choice_role == SkimCharRole.Head ||
        choice_role == SkimCharRole.Break ||
        choice_role == SkimCharRole.Camel) {
        score += BONUS_CAMEL;
    }

    if (choice_prev_ch_type == SkimCharType.HardSep || choice_prev_ch_type == SkimCharType.SoftSep) {
        score += BONUS_SEPARATOR;
    }

    if (pat_idx == 0) {
        const lead: ScoreType = @as(ScoreType, @intCast(choice_idx)) * PENALTY_LEADING;
        score += if (lead > PENALTY_MAX_LEADING) lead else PENALTY_MAX_LEADING;
    }
    return score;
}

struct V1Graph {
    allocator: std.mem.Allocator,
    rows: [][]MatchingStatus,

    fn deinit(*_) {
        for (i of 0.._.rows.len) {
            _.allocator.free(_.rows[i]);
        }
        _.allocator.free(_.rows);
    }
}

fn buildGraphV1(allocator: std.mem.Allocator, choice: []const u8, pattern: []const u8): !V1Graph? {
    const choice_chars = try decodeUtf8Chars(allocator, choice);
    defer allocator.free(choice_chars);
    const pattern_chars = try decodeUtf8Chars(allocator, pattern);
    defer allocator.free(pattern_chars);

    let rows_list: std.ArrayListUnmanaged([]MatchingStatus) = .empty;
    errdefer {
        for (i of 0..rows_list.items.len) {
            allocator.free(rows_list.items[i]);
        }
        rows_list.deinit(allocator);
    }

    let match_start_idx: usize = 0;
    for (pat_idx of 0..pattern_chars.len) {
        const pat_ch = pattern_chars[pat_idx];
        let row: std.ArrayListUnmanaged(MatchingStatus) = .empty;
        errdefer row.deinit(allocator);

        let choice_prev_ch: u21 = 0;
        for (idx of 0..choice_chars.len) {
            const ch = choice_chars[idx];
            if (toAsciiLower(ch) == toAsciiLower(pat_ch) && idx >= match_start_idx) {
                const sc = fuzzyScoreV1(ch, idx, choice_prev_ch, pat_ch, pat_idx);
                try row.append(allocator, MatchingStatus {
                    idx: idx,
                    score: sc,
                    final_score: sc,
                    adj_num: 1,
                    back_ref: 0,
                });
            }
            choice_prev_ch = ch;
        }

        if (row.items.len == 0) {
            row.deinit(allocator);
            for (i of 0..rows_list.items.len) {
                allocator.free(rows_list.items[i]);
            }
            rows_list.deinit(allocator);
            return null;
        }
        match_start_idx = row.items[0].idx + 1;
        try rows_list.append(allocator, try row.toOwnedSlice(allocator));
    }

    const rows = try rows_list.toOwnedSlice(allocator);

    for (pat_idx of 1..rows.len) {
        const prev_row = rows[pat_idx - 1];
        let cur_row = rows[pat_idx];

        for (idx of 0..cur_row.len) {
            const next = cur_row[idx];
            const prev = if (idx > 0) cur_row[idx - 1] else MatchingStatus.defaultStatus();

            let score_before_idx: ScoreType = prev.final_score - prev.score + next.score;
            score_before_idx += PENALTY_UNMATCHED * @as(ScoreType, @intCast(next.idx - prev.idx));
            if (prev.adj_num == 0) {
                score_before_idx -= BONUS_ADJACENCY;
            }

            let found_any: bool = false;
            let best_back_ref: IndexType = prev.back_ref;
            let best_score: ScoreType = score_before_idx;
            let best_adj_num: IndexType = prev.adj_num;

            for (bi of 0..prev_row.len) {
                const cur = prev_row[bi];
                if (cur.idx >= next.idx) break;
                if (cur.idx < prev.idx) continue;

                const adj_num: IndexType = next.idx - cur.idx - 1;
                let fs: ScoreType = cur.final_score + next.score;
                if (adj_num == 0) {
                    fs += BONUS_ADJACENCY;
                } else {
                    fs += PENALTY_UNMATCHED * @as(ScoreType, @intCast(adj_num));
                }

                if (!found_any || fs >= best_score) {
                    found_any = true;
                    best_back_ref = bi;
                    best_score = fs;
                    best_adj_num = adj_num;
                }
            }

            if (idx > 0 && best_score < score_before_idx) {
                cur_row[idx] = MatchingStatus {
                    idx: next.idx,
                    score: next.score,
                    final_score: score_before_idx,
                    adj_num: best_adj_num,
                    back_ref: prev.back_ref,
                };
            } else {
                cur_row[idx] = MatchingStatus {
                    idx: next.idx,
                    score: next.score,
                    final_score: best_score,
                    adj_num: best_adj_num,
                    back_ref: best_back_ref,
                };
            }
        }
    }

    return V1Graph { allocator: allocator, rows: rows };
}

/// Skim V1 fuzzy match returning only the score.
pub fn skimV1FuzzyMatch(allocator: std.mem.Allocator, choice: []const u8, pattern: []const u8): !ScoreType? {
    if (pattern.len == 0) return 0;
    const graph_opt = try buildGraphV1(allocator, choice, pattern);
    if (graph_opt == null) return null;
    let graph = graph_opt.?;
    defer graph.deinit();

    const last_row = graph.rows[graph.rows.len - 1];
    let best: ScoreType = last_row[0].final_score;
    for (i of 1..last_row.len) {
        if (last_row[i].final_score >= best) {
            best = last_row[i].final_score;
        }
    }
    return best;
}

/// Skim V1 fuzzy match returning score and matched indices.
pub fn skimV1FuzzyIndices(allocator: std.mem.Allocator, choice: []const u8, pattern: []const u8): !MatchResult? {
    if (pattern.len == 0) {
        return MatchResult {
            allocator: allocator,
            score: 0,
            indices: @as([]IndexType, &.{}),
        };
    }
    const graph_opt = try buildGraphV1(allocator, choice, pattern);
    if (graph_opt == null) return null;
    let graph = graph_opt.?;
    defer graph.deinit();

    const last_row = graph.rows[graph.rows.len - 1];
    let best_col: usize = 0;
    let best_score: ScoreType = last_row[0].final_score;
    for (i of 1..last_row.len) {
        if (last_row[i].final_score >= best_score) {
            best_score = last_row[i].final_score;
            best_col = i;
        }
    }

    let picked = try allocator.alloc(IndexType, graph.rows.len);
    let next_col: usize = best_col;
    let r: usize = graph.rows.len;
    while (r > 0) {
        r -= 1;
        const st = graph.rows[r][next_col];
        next_col = st.back_ref;
        picked[r] = st.idx;
    }

    return MatchResult {
        allocator: allocator,
        score: best_score,
        indices: picked,
    };
}

/// Legacy V1 Skim matcher wrapper (mirrors Rust `SkimMatcher`).
pub struct SkimMatcher {
    pub static fn default(): SkimMatcher {
        return SkimMatcher {};
    }

    pub fn fuzzyIndices(allocator: std.mem.Allocator, choice: []const u8, pattern: []const u8): !MatchResult? {
        return skimV1FuzzyIndices(allocator, choice, pattern);
    }

    pub fn fuzzyMatch(allocator: std.mem.Allocator, choice: []const u8, pattern: []const u8): !ScoreType? {
        return skimV1FuzzyMatch(allocator, choice, pattern);
    }
}

// --- SkimMatcherV2 configuration & DP matrix ---

/// Scoring parameters for `SkimMatcherV2` affine-gap alignment.
pub struct SkimScoreConfig {
    pub score_match: i32,
    pub gap_start: i32,
    pub gap_extension: i32,
    pub bonus_first_char_multiplier: i32,
    pub bonus_head: i32,
    pub bonus_break: i32,
    pub bonus_camel: i32,
    pub bonus_consecutive: i32,
    pub penalty_case_mismatch: i32,

    pub static fn default(): SkimScoreConfig {
        const score_match: i32 = 16;
        const gap_start: i32 = -3;
        const gap_extension: i32 = -1;
        const bonus_first_char_multiplier: i32 = 2;
        return SkimScoreConfig {
            score_match: score_match,
            gap_start: gap_start,
            gap_extension: gap_extension,
            bonus_first_char_multiplier: bonus_first_char_multiplier,
            bonus_head: @divTrunc(score_match, 2),
            bonus_break: @divTrunc(score_match, 2) + gap_extension,
            bonus_camel: @divTrunc(score_match, 2) + 2 * gap_extension,
            bonus_consecutive: -(gap_start + gap_extension),
            penalty_case_mismatch: gap_extension * 2,
        };
    }
}

enum Movement {
    Match,
    Skip,
}

const MATRIX_CELL_NEG_INFINITY: i32 = -32768;

struct MatrixCell {
    m_move: Movement,
    m_score: i32,
    p_move: Movement,
    p_score: i32,
    matched: bool,
    bonus: i32,

    static fn defaultCell(): MatrixCell {
        return MatrixCell {
            m_move: Movement.Skip,
            m_score: MATRIX_CELL_NEG_INFINITY,
            p_move: Movement.Skip,
            p_score: MATRIX_CELL_NEG_INFINITY,
            matched: false,
            bonus: 0,
        };
    }

    fn reset(*_) {
        _.m_move = Movement.Skip;
        _.m_score = MATRIX_CELL_NEG_INFINITY;
        _.p_move = Movement.Skip;
        _.p_score = MATRIX_CELL_NEG_INFINITY;
        _.bonus = 0;
        _.matched = false;
    }
}

struct ScoreMatrix {
    matrix: []MatrixCell,
    rows: usize,
    cols: usize,

    fn getIndex(row: usize, col: usize): usize {
        return row * _.cols + col;
    }

    fn getRow(row: usize): []const MatrixCell {
        const start: usize = row * _.cols;
        return _.matrix[start..(start + _.cols)];
    }
}

fn maxI32(a: i32, b: i32): i32 {
    return if (a > b) a else b;
}

/// Skim V2 fuzzy matcher using sequence alignment with affine gap penalty.
pub struct SkimMatcherV2 {
    pub debug_mode: bool,
    pub config: SkimScoreConfig,
    pub elem_limit: usize,
    pub case_mode: CaseMatching,
    pub cache_enabled: bool,

    pub static fn default(): SkimMatcherV2 {
        return SkimMatcherV2 {
            debug_mode: false,
            config: SkimScoreConfig.default(),
            elem_limit: 0,
            case_mode: CaseMatching.Smart,
            cache_enabled: true,
        };
    }

    pub fn scoreConfig(cfg: SkimScoreConfig): SkimMatcherV2 {
        return SkimMatcherV2 {
            debug_mode: _.debug_mode,
            config: cfg,
            elem_limit: _.elem_limit,
            case_mode: _.case_mode,
            cache_enabled: _.cache_enabled,
        };
    }

    pub fn elementLimit(elements: usize): SkimMatcherV2 {
        return SkimMatcherV2 {
            debug_mode: _.debug_mode,
            config: _.config,
            elem_limit: elements,
            case_mode: _.case_mode,
            cache_enabled: _.cache_enabled,
        };
    }

    pub fn ignoreCase(): SkimMatcherV2 {
        return SkimMatcherV2 {
            debug_mode: _.debug_mode,
            config: _.config,
            elem_limit: _.elem_limit,
            case_mode: CaseMatching.Ignore,
            cache_enabled: _.cache_enabled,
        };
    }

    pub fn smartCase(): SkimMatcherV2 {
        return SkimMatcherV2 {
            debug_mode: _.debug_mode,
            config: _.config,
            elem_limit: _.elem_limit,
            case_mode: CaseMatching.Smart,
            cache_enabled: _.cache_enabled,
        };
    }

    pub fn respectCase(): SkimMatcherV2 {
        return SkimMatcherV2 {
            debug_mode: _.debug_mode,
            config: _.config,
            elem_limit: _.elem_limit,
            case_mode: CaseMatching.Respect,
            cache_enabled: _.cache_enabled,
        };
    }

    pub fn useCache(enable: bool): SkimMatcherV2 {
        return SkimMatcherV2 {
            debug_mode: _.debug_mode,
            config: _.config,
            elem_limit: _.elem_limit,
            case_mode: _.case_mode,
            cache_enabled: enable,
        };
    }

    pub fn debug(enable: bool): SkimMatcherV2 {
        return SkimMatcherV2 {
            debug_mode: enable,
            config: _.config,
            elem_limit: _.elem_limit,
            case_mode: _.case_mode,
            cache_enabled: _.cache_enabled,
        };
    }

    fn inPlaceBonus(prev_char_type: SkimCharType, char_type: SkimCharType): i32 {
        return switch (skimCharRoleOfType(prev_char_type, char_type)) {
            .Head => _.config.bonus_head,
            .Camel => _.config.bonus_camel,
            .Break => _.config.bonus_break,
            .Tail => 0,
        };
    }

    fn buildInPlaceBonus(choice: []const u21, b: []i32) {
        let prev_ch: u21 = 0;
        for (j of 0..choice.len) {
            const c_ch = choice[j];
            b[j + 1] = _.inPlaceBonus(skimCharTypeOf(prev_ch), skimCharTypeOf(c_ch));
            prev_ch = c_ch;
        }
        if (b.len > 1) {
            b[1] *= _.config.bonus_first_char_multiplier;
        }
    }

    static fn adjustRowIdx(row_idx: usize, compressed: bool): usize {
        return if (compressed) (row_idx & 1) else row_idx;
    }

    fn calculateMatchScore(c: u21, p: u21, case_sensitive: bool): u16? {
        if (!charEqual(c, p, case_sensitive)) {
            return null;
        }
        const score: i32 = _.config.score_match;
        let bonus: i32 = 0;
        if (!case_sensitive && p != c) {
            bonus += _.config.penalty_case_mismatch;
        }
        const total: i32 = maxI32(0, score + bonus);
        return @intCast(total);
    }

    fn buildScoreMatrix(
        allocator: std.mem.Allocator,
        m: *ScoreMatrix,
        choice: []const u21,
        pattern: []const u21,
        first_match_indices: []const usize,
        compressed: bool,
        case_sensitive: bool,
    ): !void {
        let in_place_bonuses = try allocator.alloc(i32, m.cols);
        defer allocator.free(in_place_bonuses);
        for (k of 0..m.cols) {
            in_place_bonuses[k] = 0;
        }
        _.buildInPlaceBonus(choice, in_place_bonuses);

        m.matrix[m.getIndex(0, 0)].reset();
        for (i of 1..m.rows) {
            m.matrix[m.getIndex(i, first_match_indices[i - 1])].reset();
        }
        for (j of 0..m.cols) {
            const idx0 = m.getIndex(0, j);
            m.matrix[idx0].reset();
            m.matrix[idx0].p_score = _.config.gap_extension;
        }

        for (i of 0..pattern.len) {
            const p_ch = pattern[i];
            const row = SkimMatcherV2.adjustRowIdx(i + 1, compressed);
            const row_prev = SkimMatcherV2.adjustRowIdx(i, compressed);
            const to_skip = first_match_indices[i];

            if (compressed) {
                m.matrix[m.getIndex(row, to_skip)].reset();
            }

            for (j of 0..(choice.len - to_skip)) {
                const c_ch = choice[to_skip + j];
                const col = to_skip + j + 1;
                const col_prev = to_skip + j;
                const idx_cur = m.getIndex(row, col);
                const idx_last = m.getIndex(row, col_prev);
                const idx_prev = m.getIndex(row_prev, col_prev);

                if (cur_match_score := _.calculateMatchScore(c_ch, p_ch, case_sensitive)) {
                    const prev_match_score = m.matrix[idx_prev].m_score;
                    const prev_skip_score = m.matrix[idx_prev].p_score;
                    const prev_match_bonus = m.matrix[idx_last].bonus;
                    const in_place_bonus = in_place_bonuses[col];

                    const consecutive_bonus = maxI32(
                        prev_match_bonus,
                        maxI32(in_place_bonus, _.config.bonus_consecutive),
                    );
                    m.matrix[idx_last].bonus = consecutive_bonus;

                    const score_match = prev_match_score + consecutive_bonus;
                    const score_skip = prev_skip_score + in_place_bonus;

                    if (score_match >= score_skip) {
                        m.matrix[idx_cur].m_score = score_match + @as(i32, cur_match_score);
                        m.matrix[idx_cur].m_move = Movement.Match;
                    } else {
                        m.matrix[idx_cur].m_score = score_skip + @as(i32, cur_match_score);
                        m.matrix[idx_cur].m_move = Movement.Skip;
                    }
                } else {
                    m.matrix[idx_cur].m_score = MATRIX_CELL_NEG_INFINITY;
                    m.matrix[idx_cur].m_move = Movement.Skip;
                    m.matrix[idx_cur].bonus = 0;
                }

                // Update P matrix: P[i][j] = max(gap_start + gap_ext + M[i][j-1], gap_ext + P[i][j-1])
                const pm = _.config.gap_start + _.config.gap_extension + m.matrix[idx_last].m_score;
                const ps = _.config.gap_extension + m.matrix[idx_last].p_score;
                if (pm >= ps) {
                    m.matrix[idx_cur].p_score = pm;
                    m.matrix[idx_cur].p_move = Movement.Match;
                } else {
                    m.matrix[idx_cur].p_score = ps;
                    m.matrix[idx_cur].p_move = Movement.Skip;
                }
            }
        }
    }

    fn calculateScoreWithPos(
        allocator: std.mem.Allocator,
        choice: []const u21,
        pattern: []const u21,
        start_idx: usize,
        end_idx: usize,
        case_sensitive: bool,
        with_pos: bool,
    ): !MatchResult {
        let pos: std.ArrayListUnmanaged(IndexType) = .empty;
        errdefer pos.deinit(allocator);

        let p_idx: usize = 0;
        let prev_ch: u21 = 0;
        let score: i32 = 0;
        let in_gap: bool = false;
        let prev_match_bonus: i32 = 0;

        let c_off: usize = 0;
        while (start_idx + c_off <= end_idx) {
            if (p_idx >= pattern.len) break;
            const c = choice[start_idx + c_off];
            const in_place_bonus = _.inPlaceBonus(skimCharTypeOf(prev_ch), skimCharTypeOf(c));
            const p = pattern[p_idx];

            if (ms := _.calculateMatchScore(c, p, case_sensitive)) {
                if (with_pos) {
                    try pos.append(allocator, start_idx + c_off);
                }
                score += @as(i32, ms);
                const consecutive_bonus = maxI32(
                    prev_match_bonus,
                    maxI32(in_place_bonus, _.config.bonus_consecutive),
                );
                prev_match_bonus = consecutive_bonus;
                if (!in_gap) {
                    score += consecutive_bonus;
                }
                in_gap = false;
                p_idx += 1;
            } else {
                if (!in_gap) {
                    score += _.config.gap_start;
                }
                score += _.config.gap_extension;
                in_gap = true;
                prev_match_bonus = 0;
            }
            prev_ch = c;
            c_off += 1;
        }

        return MatchResult {
            allocator: allocator,
            score: @as(ScoreType, score),
            indices: try pos.toOwnedSlice(allocator),
        };
    }

    /// Fallback linear-space matcher invoked when `element_limit` is exceeded.
    pub fn simpleMatch(
        allocator: std.mem.Allocator,
        choice: []const u21,
        pattern: []const u21,
        first_match_indices: []const usize,
        case_sensitive: bool,
        with_pos: bool,
    ): !MatchResult? {
        if (pattern.len == 0) {
            return MatchResult {
                allocator: allocator,
                score: 0,
                indices: @as([]IndexType, &.{}),
            };
        }
        if (pattern.len == 1) {
            const match_idx = first_match_indices[0];
            const prev_ch: u21 = if (match_idx > 0) choice[match_idx - 1] else 0;
            const in_place_bonus = _.inPlaceBonus(skimCharTypeOf(prev_ch), skimCharTypeOf(choice[match_idx]));
            let inds = @as([]IndexType, &.{});
            if (with_pos) {
                inds = try allocator.alloc(IndexType, 1);
                inds[0] = match_idx;
            }
            return MatchResult {
                allocator: allocator,
                score: @as(ScoreType, in_place_bonus),
                indices: inds,
            };
        }

        let start_idx: usize = first_match_indices[0];
        const end_idx: usize = first_match_indices[first_match_indices.len - 1];
        const orig_start: usize = start_idx;

        let p_rev: usize = pattern.len;
        let rev_off: usize = end_idx - orig_start + 1;
        while (rev_off > 0 && p_rev > 0) {
            rev_off -= 1;
            const c = choice[orig_start + rev_off];
            if (charEqual(c, pattern[p_rev - 1], case_sensitive)) {
                p_rev -= 1;
                start_idx = orig_start + rev_off;
            }
        }

        return try _.calculateScoreWithPos(
            allocator,
            choice,
            pattern,
            start_idx,
            end_idx,
            case_sensitive,
            with_pos,
        );
    }

    /// Full Skim V2 fuzzy match with optional match position backtracking.
    pub fn fuzzy(
        allocator: std.mem.Allocator,
        choice: []const u8,
        pattern: []const u8,
        with_pos: bool,
    ): !MatchResult? {
        if (pattern.len == 0) {
            return MatchResult {
                allocator: allocator,
                score: 0,
                indices: @as([]IndexType, &.{}),
            };
        }

        const case_sensitive: bool = switch (_.case_mode) {
            .Respect => true,
            .Ignore => false,
            .Smart => containsAsciiUpper(pattern),
        };
        const compressed: bool = !with_pos;

        const choice_chars = try decodeUtf8Chars(allocator, choice);
        defer allocator.free(choice_chars);
        const pattern_chars = try decodeUtf8Chars(allocator, pattern);
        defer allocator.free(pattern_chars);

        const first_opt = try cheapMatches(allocator, choice_chars, pattern_chars, case_sensitive);
        if (first_opt == null) return null;
        const first_match_indices = first_opt.?;
        defer allocator.free(first_match_indices);

        const cols: usize = choice_chars.len + 1;
        const num_char_pattern: usize = pattern_chars.len;
        const rows: usize = if (compressed) 2 else (num_char_pattern + 1);

        if (_.elem_limit > 0 && _.elem_limit < rows * cols) {
            return _.simpleMatch(
                allocator,
                choice_chars,
                pattern_chars,
                first_match_indices,
                case_sensitive,
                with_pos,
            );
        }

        let buf = try allocator.alloc(MatrixCell, rows * cols);
        defer allocator.free(buf);
        for (i of 0..(rows * cols)) {
            buf[i] = MatrixCell.defaultCell();
        }
        let m = ScoreMatrix { matrix: buf, rows: rows, cols: cols };

        try _.buildScoreMatrix(
            allocator,
            &m,
            choice_chars,
            pattern_chars,
            first_match_indices,
            compressed,
            case_sensitive,
        );

        const first_col_of_last_row = first_match_indices[first_match_indices.len - 1];
        const last_row = m.getRow(SkimMatcherV2.adjustRowIdx(num_char_pattern, compressed));
        let best_idx: usize = first_col_of_last_row;
        let best_score: i32 = last_row[first_col_of_last_row].m_score;
        for (k of (first_col_of_last_row + 1)..last_row.len) {
            if (last_row[k].m_score >= best_score) {
                best_score = last_row[k].m_score;
                best_idx = k;
            }
        }

        let positions: []IndexType = @as([]IndexType, &.{});
        if (with_pos) {
            let pos_list: std.ArrayListUnmanaged(IndexType) = .empty;
            errdefer pos_list.deinit(allocator);
            try pos_list.ensureTotalCapacity(allocator, num_char_pattern);

            let i: usize = m.rows - 1;
            let j: usize = best_idx;
            let track_m: bool = true;
            let current_move: Movement = Movement.Match;
            const first_col_first_row = first_match_indices[0];

            while (i > 0 && j > first_col_first_row) {
                if (current_move == Movement.Match) {
                    pos_list.appendAssumeCapacity(j - 1);
                }
                const cell = m.matrix[m.getIndex(i, j)];
                current_move = if (track_m) cell.m_move else cell.p_move;
                if (track_m) {
                    i -= 1;
                }
                j -= 1;
                track_m = (current_move == Movement.Match);
            }

            positions = try pos_list.toOwnedSlice(allocator);
            // Reverse in-place.
            let left: usize = 0;
            let right: usize = positions.len;
            while (left + 1 < right) {
                right -= 1;
                const tmp = positions[left];
                positions[left] = positions[right];
                positions[right] = tmp;
                left += 1;
            }
        }

        return MatchResult {
            allocator: allocator,
            score: @as(ScoreType, best_score),
            indices: positions,
        };
    }

    /// Fuzzy match `choice` with `pattern`, returning score and matched char indices.
    pub fn fuzzyIndices(allocator: std.mem.Allocator, choice: []const u8, pattern: []const u8): !MatchResult? {
        return _.fuzzy(allocator, choice, pattern, true);
    }

    /// Fuzzy match `choice` with `pattern`, returning only the score.
    pub fn fuzzyMatch(allocator: std.mem.Allocator, choice: []const u8, pattern: []const u8): !ScoreType? {
        const res_opt = try _.fuzzy(allocator, choice, pattern, false);
        if (res_opt == null) return null;
        let res = res_opt.?;
        defer res.deinit();
        return res.score;
    }
}
