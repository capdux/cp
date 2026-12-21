// Fuzzy string matching engine (SkimMatcherV2-compatible scoring & match index extraction)
// Used by `FuzzySelect` and `Theme.formatFuzzySelectPromptItem`.

const std = @import("std");
import { isAlnum, isAlpha, isDigit, isSpace, toLowerByte } from "cap:ascii";
import { decodeCodepoint } from "cap:utf8";

/// Scoring configuration mirroring `fuzzy_matcher::skim::SkimScoreConfig`.
pub struct SkimScoreConfig {
    score_match: i64 = 16,
    gap_start: i64 = -3,
    gap_extension: i64 = -1,
    bonus_first_char_multiplier: i64 = 2,
    bonus_head: i64 = 8,
    bonus_boundary: i64 = 8,
    bonus_boundary_white: i64 = 10,
    bonus_boundary_delimiter: i64 = 9,
    bonus_camel: i64 = 7,
    bonus_consecutive: i64 = 4,
    penalty_case_mismatch: i64 = 0,

    pub static fn default(): SkimScoreConfig {
        return SkimScoreConfig{};
    }
}

/// Case-sensitivity mode for fuzzy matching.
pub enum CaseMatching {
    smart,
    ignore,
    respect,
}

/// Result of a fuzzy match with both score and matched character indices.
pub struct FuzzyMatchResult {
    score: i64,
    indices: std.ArrayList(usize),

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.indices.deinit(alloc);
    }

    pub fn containsIndex(idx: usize): bool {
        for (i of 0.._.indices.items.len) {
            if (_.indices.items[i] == idx) return true;
        }
        return false;
    }
}

/// Character classification for boundary bonus calculation.
enum CharClass {
    white,
    delimiter,
    lower,
    upper,
    digit,
    other,
}

fn classifyCodepoint(cp: u32): CharClass {
    if (cp <= 0x7F) {
        const b = u8(cp);
        if (isSpace(b)) return .white;
        if (b >= 'a' && b <= 'z') return .lower;
        if (b >= 'A' && b <= 'Z') return .upper;
        if (isDigit(b)) return .digit;
        if (b == '/' || b == '\\' || b == ':' || b == ';' || b == '|' || b == '-' || b == '_' || b == '.') {
            return .delimiter;
        }
        return .other;
    }
    return .other;
}

fn toLowerCodepoint(cp: u32): u32 {
    if (cp <= 0x7F) {
        return u32(toLowerByte(u8(cp)));
    }
    return cp;
}

fn isUpperAscii(cp: u32): bool {
    return cp >= 'A' && cp <= 'Z';
}

fn charsMatch(choice_cp: u32, pat_cp: u32, ignore_case: bool): bool {
    if (choice_cp == pat_cp) return true;
    if (ignore_case) {
        return toLowerCodepoint(choice_cp) == toLowerCodepoint(pat_cp);
    }
    return false;
}

/// Computes the positional bonus for matching a character at `idx` given the previous character class.
fn positionBonus(cfg: SkimScoreConfig, prev_class: CharClass, cur_class: CharClass, is_first: bool): i64 {
    if (is_first) {
        return cfg.bonus_head;
    }
    if (prev_class == .white && cur_class != .white) {
        return cfg.bonus_boundary_white;
    }
    if (prev_class == .delimiter && cur_class != .delimiter) {
        return cfg.bonus_boundary_delimiter;
    }
    if (prev_class == .lower && cur_class == .upper) {
        return cfg.bonus_camel;
    }
    if (prev_class != .digit && cur_class == .digit) {
        return cfg.bonus_camel;
    }
    if (prev_class == .other && (cur_class == .lower || cur_class == .upper || cur_class == .digit)) {
        return cfg.bonus_boundary;
    }
    return 0;
}

/// Decodes a UTF-8 string into an array of Unicode scalar values.
fn decodeAllCodepoints(alloc: std.mem.Allocator, text: []const u8): !std.ArrayList(u32) {
    let cps = std.ArrayList(u32).empty;
    errdefer cps.deinit(alloc);
    let i: usize = 0;
    while (i < text.len) {
        if ((text[i] & 0x80) == 0) {
            try cps.append(alloc, u32(text[i]));
            i += 1;
            continue;
        }
        const d = decodeCodepoint(text, i);
        if (d.valid && d.len > 0) {
            try cps.append(alloc, d.codepoint);
            i += d.len;
        } else {
            try cps.append(alloc, 0xFFFD);
            i += 1;
        }
    }
    return cps;
}

/// Fuzzy matcher modeled after `fuzzy_matcher::skim::SkimMatcherV2`.
pub struct SkimMatcher {
    case_mode: CaseMatching = .smart,
    score_config: SkimScoreConfig = SkimScoreConfig.default(),
    use_cache: bool = true,

    pub static fn default(): SkimMatcher {
        return SkimMatcher{
            case_mode: .smart,
            score_config: SkimScoreConfig.default(),
            use_cache: true,
        };
    }

    pub fn ignoreCase(): SkimMatcher {
        let copy = _.*;
        copy.case_mode = .ignore;
        return copy;
    }

    pub fn respectCase(): SkimMatcher {
        let copy = _.*;
        copy.case_mode = .respect;
        return copy;
    }

    pub fn smartCase(): SkimMatcher {
        let copy = _.*;
        copy.case_mode = .smart;
        return copy;
    }

    pub fn withScoreConfig(cfg: SkimScoreConfig): SkimMatcher {
        let copy = _.*;
        copy.score_config = cfg;
        return copy;
    }

    fn effectiveIgnoreCase(pattern_cps: []const u32): bool {
        return switch (_.case_mode) {
            .ignore => true,
            .respect => false,
            .smart => {
                for (i of 0..pattern_cps.len) {
                    if (isUpperAscii(pattern_cps[i])) return false;
                }
                return true;
            },
        };
    }

    /// Returns the fuzzy match score for `choice` against `pattern`, or `null` if not a subsequence.
    /// An empty `pattern` always matches with score `0`.
    pub fn fuzzyMatch(alloc: std.mem.Allocator, choice: []const u8, pattern: []const u8): !i64? {
        if (pattern.len == 0) return 0;
        if (choice.len == 0) return null;

        let res_opt = try _.fuzzyIndices(alloc, choice, pattern);
        if (res := res_opt) {
            let owned = res;
            const score = owned.score;
            owned.deinit(alloc);
            return score;
        }
        return null;
    }

    /// Computes both the optimal fuzzy match score and the matched character indices in `choice`.
    /// Uses a forward subsequence check followed by a backward tightening pass and dynamic-programming
    /// scoring over the matched window to find the highest-scoring alignment.
    pub fn fuzzyIndices(
        alloc: std.mem.Allocator,
        choice: []const u8,
        pattern: []const u8,
    ): !FuzzyMatchResult? {
        if (pattern.len == 0) {
            return FuzzyMatchResult{
                score: 0,
                indices: std.ArrayList(usize).empty,
            };
        }
        if (choice.len == 0) return null;

        let choice_cps = try decodeAllCodepoints(alloc, choice);
        defer choice_cps.deinit(alloc);
        let pat_cps = try decodeAllCodepoints(alloc, pattern);
        defer pat_cps.deinit(alloc);

        const n = choice_cps.items.len;
        const m = pat_cps.items.len;
        if (m > n) return null;

        const ignore_case = _.effectiveIgnoreCase(pat_cps.items);

        // Quick subsequence feasibility check (forward pass)
        let p_idx: usize = 0;
        let first_match: usize = 0;
        let c_idx: usize = 0;
        while (c_idx < n) : (c_idx += 1) {
            if (charsMatch(choice_cps.items[c_idx], pat_cps.items[p_idx], ignore_case)) {
                if (p_idx == 0) first_match = c_idx;
                p_idx += 1;
                if (p_idx == m) break;
            }
        }
        if (p_idx < m) return null;

        // Precompute positional bonuses for each character in choice
        let bonuses = try unsafe { alloc.alloc(i64, n) };
        defer { unsafe { alloc.free(bonuses); } }
        let prev_cls: CharClass = .white;
        let bi: usize = 0;
        while (bi < n) : (bi += 1) {
            const cur_cls = classifyCodepoint(choice_cps.items[bi]);
            bonuses[bi] = positionBonus(_.score_config, prev_cls, cur_cls, bi == 0);
            prev_cls = cur_cls;
        }

        // Dynamic programming for optimal alignment when m * n is reasonable (<= 65536 cells),
        // otherwise fall back to greedy forward+backward tightened alignment.
        if (m * n <= 65536) {
            return try _.dpMatch(alloc, choice_cps.items, pat_cps.items, bonuses, ignore_case);
        }
        return try _.greedyMatch(alloc, choice_cps.items, pat_cps.items, bonuses, ignore_case, first_match);
    }

    fn dpMatch(
        alloc: std.mem.Allocator,
        choice_cps: []const u32,
        pat_cps: []const u32,
        bonuses: []const i64,
        ignore_case: bool,
    ): !FuzzyMatchResult? {
        const n = choice_cps.len;
        const m = pat_cps.len;
        const neg_inf: i64 = -1_000_000_000;

        // match_score[i * n + j]: best score when pat[i] matches choice[j]
        // best_score[i * n + j]: best score for pat[0..=i] within choice[0..=j]
        let match_score = try unsafe { alloc.alloc(i64, m * n) };
        defer { unsafe { alloc.free(match_score); } }
        let best_score = try unsafe { alloc.alloc(i64, m * n) };
        defer { unsafe { alloc.free(best_score); } }
        let prev_col = try unsafe { alloc.alloc(usize, m * n) };
        defer { unsafe { alloc.free(prev_col); } }

        let k: usize = 0;
        while (k < m * n) : (k += 1) {
            match_score[k] = neg_inf;
            best_score[k] = neg_inf;
            prev_col[k] = 0;
        }

        const cfg = _.score_config;

        // Row 0: matching pat[0]
        let j0: usize = 0;
        while (j0 < n) : (j0 += 1) {
            if (charsMatch(choice_cps[j0], pat_cps[0], ignore_case)) {
                let s = cfg.score_match + bonuses[j0] * cfg.bonus_first_char_multiplier;
                if (choice_cps[j0] != pat_cps[0]) {
                    s -= cfg.penalty_case_mismatch;
                }
                match_score[j0] = s;
            }
            if (j0 == 0) {
                best_score[j0] = match_score[j0];
            } else {
                const carry = if (best_score[j0 - 1] > neg_inf) best_score[j0 - 1] + cfg.gap_extension else neg_inf;
                best_score[j0] = if (match_score[j0] >= carry) match_score[j0] else carry;
            }
        }

        // Rows 1..m
        let i: usize = 1;
        while (i < m) : (i += 1) {
            let best_prev_val: i64 = neg_inf;
            let best_prev_idx: usize = 0;
            let j: usize = i;
            while (j < n) : (j += 1) {
                // Consider previous pattern char ending at j - 1
                const prev_at_jm1 = match_score[(i - 1) * n + (j - 1)];
                if (prev_at_jm1 > neg_inf) {
                    const candidate_gap = prev_at_jm1 + cfg.gap_start;
                    if (best_prev_val > neg_inf) {
                        const extended = best_prev_val + cfg.gap_extension;
                        if (candidate_gap >= extended) {
                            best_prev_val = candidate_gap;
                            best_prev_idx = j - 1;
                        } else {
                            best_prev_val = extended;
                        }
                    } else {
                        best_prev_val = candidate_gap;
                        best_prev_idx = j - 1;
                    }
                } else if (best_prev_val > neg_inf) {
                    best_prev_val += cfg.gap_extension;
                }

                if (charsMatch(choice_cps[j], pat_cps[i], ignore_case)) {
                    let cur_best: i64 = neg_inf;
                    let cur_from: usize = 0;

                    // Consecutive match from j - 1
                    if (prev_at_jm1 > neg_inf) {
                        const consec_bonus = if (bonuses[j] > cfg.bonus_consecutive) bonuses[j] else cfg.bonus_consecutive;
                        const s = prev_at_jm1 + cfg.score_match + consec_bonus;
                        cur_best = s;
                        cur_from = j - 1;
                    }

                    // Non-consecutive match via best_prev_val
                    if (best_prev_val > neg_inf) {
                        const s = best_prev_val + cfg.score_match + bonuses[j];
                        if (s > cur_best) {
                            cur_best = s;
                            cur_from = best_prev_idx;
                        }
                    }

                    if (cur_best > neg_inf) {
                        if (choice_cps[j] != pat_cps[i]) {
                            cur_best -= cfg.penalty_case_mismatch;
                        }
                        match_score[i * n + j] = cur_best;
                        prev_col[i * n + j] = cur_from;
                    }
                }
            }
        }

        // Find best ending column in last row
        let final_score: i64 = neg_inf;
        let end_col: usize = 0;
        let ej: usize = m - 1;
        while (ej < n) : (ej += 1) {
            const s = match_score[(m - 1) * n + ej];
            if (s > final_score) {
                final_score = s;
                end_col = ej;
            }
        }
        if (final_score <= neg_inf) return null;

        // Reconstruct indices backwards
        let indices = try std.ArrayList(usize).initCapacity(alloc, m);
        errdefer indices.deinit(alloc);
        let col = end_col;
        let row: usize = m;
        while (row > 0) {
            row -= 1;
            try indices.append(alloc, col);
            if (row > 0) {
                col = prev_col[row * n + col];
            }
        }

        // Reverse indices into ascending order
        let lo: usize = 0;
        let hi: usize = indices.items.len - 1;
        while (lo < hi) {
            const tmp = indices.items[lo];
            indices.items[lo] = indices.items[hi];
            indices.items[hi] = tmp;
            lo += 1;
            hi -= 1;
        }

        return FuzzyMatchResult{ score: final_score, indices: indices };
    }

    fn greedyMatch(
        alloc: std.mem.Allocator,
        choice_cps: []const u32,
        pat_cps: []const u32,
        bonuses: []const i64,
        ignore_case: bool,
        start_idx: usize,
    ): !FuzzyMatchResult? {
        const n = choice_cps.len;
        const m = pat_cps.len;
        const cfg = _.score_config;

        let indices = try std.ArrayList(usize).initCapacity(alloc, m);
        errdefer indices.deinit(alloc);

        let p_idx: usize = 0;
        let score: i64 = 0;
        let last_match: usize = 0;

        let c_idx: usize = start_idx;
        while (c_idx < n) : (c_idx += 1) {
            if (charsMatch(choice_cps[c_idx], pat_cps[p_idx], ignore_case)) {
                try indices.append(alloc, c_idx);
                if (p_idx == 0) {
                    score += cfg.score_match + bonuses[c_idx] * cfg.bonus_first_char_multiplier;
                } else if (c_idx == last_match + 1) {
                    const b = if (bonuses[c_idx] > cfg.bonus_consecutive) bonuses[c_idx] else cfg.bonus_consecutive;
                    score += cfg.score_match + b;
                } else {
                    const gap = i64(c_idx - last_match - 1);
                    score += cfg.score_match + bonuses[c_idx] + cfg.gap_start + cfg.gap_extension * (gap - 1);
                }
                last_match = c_idx;
                p_idx += 1;
                if (p_idx == m) break;
            }
        }
        if (p_idx < m) {
            indices.deinit(alloc);
            return null;
        }
        return FuzzyMatchResult{ score: score, indices: indices };
    }
}
