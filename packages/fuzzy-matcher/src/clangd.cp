// The fuzzy matching algorithm used in LLVM clangd.
// Ported 1:1 from Rust `fuzzy-matcher` 0.3.7 (`src/clangd.rs`).

const std = @import("std");
import {
    IndexType,
    ScoreType,
    CaseMatching,
    MatchResult,
    CharType,
    CharRole,
    decodeUtf8Chars,
    containsAsciiUpper,
    charEqual,
    charTypeOf,
    charRole,
    cheapMatches,
} from "./util.cp";

const AWFUL_SCORE: ScoreType = -(@as(ScoreType, 1) << 30);

enum Action {
    Miss,
    Match,
}

struct ScoreCell {
    last_action_miss: Action,
    last_action_match: Action,
    miss_score: ScoreType,
    match_score: ScoreType,

    static fn defaultCell(): ScoreCell {
        return ScoreCell {
            last_action_miss: Action.Miss,
            last_action_match: Action.Miss,
            miss_score: AWFUL_SCORE,
            match_score: AWFUL_SCORE,
        };
    }
}

fn skipPenalty(_ch_idx: usize, ch: u21, last_action: Action): ScoreType {
    let score: ScoreType = 1;
    if (last_action == Action.Match) {
        // Non-consecutive match penalty.
        score += 3;
    }
    if (charTypeOf(ch) == CharType.NonWord) {
        // Skipping a separator carries an extra penalty.
        score += 6;
    }
    return score;
}

fn allowMatch(pat_ch: u21, line_ch: u21, case_sensitive: bool): bool {
    return charEqual(pat_ch, line_ch, case_sensitive);
}

fn matchBonus(
    pat_idx: usize,
    pat_ch: u21,
    pat_prev_ch: u21,
    line_idx: usize,
    line_ch: u21,
    line_prev_ch: u21,
    last_action: Action,
): ScoreType {
    let score: ScoreType = 10;
    const pat_role = charRole(pat_prev_ch, pat_ch);
    const line_role = charRole(line_prev_ch, line_ch);

    // Bonus: pattern so far is a (case-insensitive) prefix of the word.
    if (pat_idx == line_idx) {
        score += 10;
    }

    // Bonus: exact case match.
    if (pat_ch == line_ch) {
        score += 8;
    }

    // Bonus: match word header.
    if (line_role == CharRole.Head) {
        score += 9;
    }

    // Bonus: a Head in the pattern aligns with one in the word.
    if (pat_role == CharRole.Head && line_role == CharRole.Head) {
        score += 10;
    }

    // Penalty: matching inside a segment (and previous char was not matched).
    if (line_role == CharRole.Tail && pat_idx > 0 && last_action == Action.Miss) {
        score -= 30;
    }

    // Penalty: a Head in the pattern matches in the middle of a word segment.
    if (pat_role == CharRole.Head && line_role == CharRole.Tail) {
        score -= 10;
    }

    // Penalty: matching the first pattern character in the middle of a segment.
    if (pat_idx == 0 && line_role == CharRole.Tail) {
        score -= 40;
    }

    return score;
}

fn adjustScore(score: ScoreType, num_line_chars: usize): ScoreType {
    const f_len: f64 = @floatFromInt(num_line_chars + 1);
    const pen: ScoreType = @intFromFloat(@floor(@log(f_len)));
    return score - pen;
}

struct ClangdGraph {
    cells: []ScoreCell,
    rows: usize,
    cols: usize,

    fn get(row: usize, col: usize): ScoreCell {
        return _.cells[row * _.cols + col];
    }

    fn set(*_, row: usize, col: usize, val: ScoreCell) {
        _.cells[row * _.cols + col] = val;
    }
}

fn buildGraph(
    allocator: std.mem.Allocator,
    line: []const u21,
    pattern: []const u21,
    compressed: bool,
    case_sensitive: bool,
): !ClangdGraph {
    const num_line_chars: usize = line.len;
    const num_pattern_chars: usize = pattern.len;
    const max_rows: usize = if (compressed) 2 else (num_pattern_chars + 1);
    const cols: usize = num_line_chars + 1;

    let cells = try allocator.alloc(ScoreCell, max_rows * cols);
    for (i of 0..(max_rows * cols)) {
        cells[i] = ScoreCell.defaultCell();
    }

    let dp = ClangdGraph { cells: cells, rows: max_rows, cols: cols };
    dp.cells[0].miss_score = 0;

    // First row: skipping every prefix of `line`.
    for (idx of 0..num_line_chars) {
        const ch = line[idx];
        const prev_miss = dp.get(0, idx).miss_score;
        dp.set(0, idx + 1, ScoreCell {
            miss_score: prev_miss - skipPenalty(idx, ch, Action.Miss),
            last_action_miss: Action.Miss,
            match_score: AWFUL_SCORE,
            last_action_match: Action.Miss,
        });
    }

    let pat_prev_ch: u21 = 0;
    for (pat_idx of 0..num_pattern_chars) {
        const pat_ch = pattern[pat_idx];
        const current_row_idx: usize = if (compressed) ((pat_idx + 1) & 1) else (pat_idx + 1);
        const prev_row_idx: usize = if (compressed) (pat_idx & 1) else pat_idx;

        if (compressed) {
            for (c of 0..cols) {
                dp.set(current_row_idx, c, ScoreCell.defaultCell());
            }
        }

        let line_prev_ch: u21 = 0;
        for (line_idx of 0..num_line_chars) {
            const line_ch = line[line_idx];
            if (line_idx < pat_idx) {
                line_prev_ch = line_ch;
                continue;
            }

            // Skip current line character.
            const pre_miss = dp.get(current_row_idx, line_idx);
            let match_miss_score: ScoreType = pre_miss.match_score;
            let miss_miss_score: ScoreType = pre_miss.miss_score;
            if (pat_idx + 1 < num_pattern_chars) {
                match_miss_score -= skipPenalty(line_idx, line_ch, Action.Match);
                miss_miss_score -= skipPenalty(line_idx, line_ch, Action.Miss);
            }

            let miss_score: ScoreType = miss_miss_score;
            let last_action_miss: Action = Action.Miss;
            if (match_miss_score > miss_miss_score) {
                miss_score = match_miss_score;
                last_action_miss = Action.Match;
            }

            // Match current line character.
            const pre_match = dp.get(prev_row_idx, line_idx);
            let match_match_score: ScoreType = AWFUL_SCORE;
            let miss_match_score: ScoreType = AWFUL_SCORE;
            if (allowMatch(pat_ch, line_ch, case_sensitive)) {
                const match_bonus = matchBonus(
                    pat_idx,
                    pat_ch,
                    pat_prev_ch,
                    line_idx,
                    line_ch,
                    line_prev_ch,
                    Action.Match,
                );
                const miss_bonus = matchBonus(
                    pat_idx,
                    pat_ch,
                    pat_prev_ch,
                    line_idx,
                    line_ch,
                    line_prev_ch,
                    Action.Miss,
                );
                match_match_score = pre_match.match_score + match_bonus;
                miss_match_score = pre_match.miss_score + miss_bonus;
            }

            let match_score: ScoreType = miss_match_score;
            let last_action_match: Action = Action.Miss;
            if (match_match_score > miss_match_score) {
                match_score = match_match_score;
                last_action_match = Action.Match;
            }

            dp.set(current_row_idx, line_idx + 1, ScoreCell {
                miss_score: miss_score,
                last_action_miss: last_action_miss,
                match_score: match_score,
                last_action_match: last_action_match,
            });

            line_prev_ch = line_ch;
        }

        pat_prev_ch = pat_ch;
    }

    return dp;
}

/// Fuzzy matcher implementing the LLVM clangd FuzzyMatch DP algorithm.
pub struct ClangdMatcher {
    case_mode: CaseMatching,
    use_cache: bool,

    pub static fn default(): ClangdMatcher {
        return ClangdMatcher {
            case_mode: CaseMatching.Ignore,
            use_cache: true,
        };
    }

    pub fn ignoreCase(): ClangdMatcher {
        return ClangdMatcher { case_mode: CaseMatching.Ignore, use_cache: _.use_cache };
    }

    pub fn smartCase(): ClangdMatcher {
        return ClangdMatcher { case_mode: CaseMatching.Smart, use_cache: _.use_cache };
    }

    pub fn respectCase(): ClangdMatcher {
        return ClangdMatcher { case_mode: CaseMatching.Respect, use_cache: _.use_cache };
    }

    pub fn setUseCache(enable: bool): ClangdMatcher {
        return ClangdMatcher { case_mode: _.case_mode, use_cache: enable };
    }

    fn isCaseSensitive(pattern: []const u8): bool {
        return switch (_.case_mode) {
            .Respect => true,
            .Ignore => false,
            .Smart => containsAsciiUpper(pattern),
        };
    }

    /// Fuzzy match `choice` against `pattern`, returning score and matched char indices.
    pub fn fuzzyIndices(allocator: std.mem.Allocator, choice: []const u8, pattern: []const u8): !MatchResult? {
        const case_sensitive: bool = _.isCaseSensitive(pattern);
        const choice_chars = try decodeUtf8Chars(allocator, choice);
        defer allocator.free(choice_chars);
        const pattern_chars = try decodeUtf8Chars(allocator, pattern);
        defer allocator.free(pattern_chars);

        const cheap_opt = try cheapMatches(allocator, choice_chars, pattern_chars, case_sensitive);
        if (cheap_opt == null) return null;
        allocator.free(cheap_opt.?);

        const num_pattern_chars: usize = pattern_chars.len;
        const num_choice_chars: usize = choice_chars.len;

        const dp = try buildGraph(allocator, choice_chars, pattern_chars, false, case_sensitive);
        defer allocator.free(dp.cells);

        let indices_rev: std.ArrayListUnmanaged(IndexType) = .empty;
        errdefer indices_rev.deinit(allocator);
        try indices_rev.ensureTotalCapacity(allocator, num_pattern_chars);

        const end_cell = dp.get(num_pattern_chars, num_choice_chars);
        let last_action: Action = Action.Miss;
        let score: ScoreType = end_cell.miss_score;
        if (end_cell.match_score > end_cell.miss_score) {
            last_action = Action.Match;
            score = end_cell.match_score;
        }

        let row: usize = num_pattern_chars;
        let col: usize = num_choice_chars;
        while (row > 0 || col > 0) {
            if (last_action == Action.Match) {
                indices_rev.appendAssumeCapacity(col - 1);
            }
            const cell = dp.get(row, col);
            if (last_action == Action.Match) {
                last_action = cell.last_action_match;
                row -= 1;
                col -= 1;
            } else {
                last_action = cell.last_action_miss;
                col -= 1;
            }
        }

        // Reverse indices in-place.
        let indices = try indices_rev.toOwnedSlice(allocator);
        let left: usize = 0;
        let right: usize = indices.len;
        while (left + 1 < right) {
            right -= 1;
            const tmp = indices[left];
            indices[left] = indices[right];
            indices[right] = tmp;
            left += 1;
        }

        return MatchResult {
            allocator: allocator,
            score: adjustScore(score, num_choice_chars),
            indices: indices,
        };
    }

    /// Fuzzy match `choice` against `pattern`, returning only the match score.
    pub fn fuzzyMatch(allocator: std.mem.Allocator, choice: []const u8, pattern: []const u8): !ScoreType? {
        const case_sensitive: bool = _.isCaseSensitive(pattern);
        const choice_chars = try decodeUtf8Chars(allocator, choice);
        defer allocator.free(choice_chars);
        const pattern_chars = try decodeUtf8Chars(allocator, pattern);
        defer allocator.free(pattern_chars);

        const cheap_opt = try cheapMatches(allocator, choice_chars, pattern_chars, case_sensitive);
        if (cheap_opt == null) return null;
        allocator.free(cheap_opt.?);

        const num_pattern_chars: usize = pattern_chars.len;
        const num_choice_chars: usize = choice_chars.len;

        const dp = try buildGraph(allocator, choice_chars, pattern_chars, true, case_sensitive);
        defer allocator.free(dp.cells);

        const cell = dp.get(num_pattern_chars & 1, num_choice_chars);
        const raw_score: ScoreType = if (cell.match_score > cell.miss_score) cell.match_score else cell.miss_score;
        return adjustScore(raw_score, num_choice_chars);
    }
}

/// Convenience helper: case-insensitive Clangd fuzzy match with indices.
pub fn clangdFuzzyIndices(allocator: std.mem.Allocator, line: []const u8, pattern: []const u8): !MatchResult? {
    const matcher = ClangdMatcher.default().ignoreCase();
    return matcher.fuzzyIndices(allocator, line, pattern);
}

/// Convenience helper: case-insensitive Clangd fuzzy match score.
pub fn clangdFuzzyMatch(allocator: std.mem.Allocator, line: []const u8, pattern: []const u8): !ScoreType? {
    const matcher = ClangdMatcher.default().ignoreCase();
    return matcher.fuzzyMatch(allocator, line, pattern);
}
