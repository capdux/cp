// Indentation-based slider heuristic for human-readable hunk alignment,
// ported from imara-diff (src/slider_heuristic.rs).

const std = @import("std");
import { Token, RangeU32, Interner } from "./intern.cp";

const MAX_SLIDING: u32 = 100;
const MAX_BLANKS: usize = 20;

const START_OF_FILE_PENALTY: i32 = 1;
const END_OF_FILE_PENALTY: i32 = 21;
const TOTAL_BLANK_LINE_WEIGHT: i32 = -30;
const TRAILING_BLANK_LINES_WEIGHT: i32 = 6;

const RELATIVE_INDENT_PENALTY: i32 = -4;
const RELATIVE_INDENT_WITH_BLANK_PENALTY: i32 = 10;

const RELATIVE_OUTDENT_PENALTY: i32 = 24;
const RELATIVE_OUTDENT_WITH_BLANK_PENALTY: i32 = 17;

const RELATIVE_DEDENT_PENALTY: i32 = 23;
const RELATIVE_DEDENT_WITH_BLANK_PENALTY: i32 = 17;

const INDENT_WEIGHT: i32 = 60;

/// Indentation depth of a source line, or `BLANK` for empty/whitespace-only lines.
pub struct IndentLevel {
    pub value: u8,

    /// Sentinel indicating a blank or whitespace-only line (or EOF).
    pub const BLANK: IndentLevel = IndentLevel { value: std.math.maxInt(u8) };
    /// Cap on tracked indentation depth.
    pub const MAX: IndentLevel = IndentLevel { value: 200 };

    pub static fn init(val: u8): IndentLevel {
        return IndentLevel { value: val };
    }

    pub fn eql(other: IndentLevel): bool {
        return _.value == other.value;
    }

    pub fn isBlank(): bool {
        return _.value == IndentLevel.BLANK.value;
    }

    /// Compute the indentation level of an ASCII/UTF-8 byte line using `tab_width`.
    pub static fn forAsciiLine(src: []const u8, tab_width: u8): IndentLevel {
        let level: u16 = 0;
        const tw: u16 = if (tab_width == 0) 8 else @as(u16, tab_width);
        for (i of 0..src.len) {
            const c = src[i];
            if (c == ' ') {
                level += 1;
            } else if (c == '\t') {
                level += tw - (level % tw);
            } else if (c == '\r' or c == '\n' or c == 0x0C) {
                continue;
            } else {
                const clamped: u8 = if (level >= 200) 200 else @intCast(level);
                return IndentLevel.init(clamped);
            }
            if (level >= 200) {
                return IndentLevel.MAX;
            }
        }
        return IndentLevel.BLANK;
    }

    pub fn orElse(default_level: IndentLevel): IndentLevel {
        if (_.isBlank()) {
            return default_level;
        }
        return _.*;
    }

    pub fn toScoreIndent(): i32 {
        if (_.isBlank()) {
            return -1;
        }
        return @as(i32, _.value);
    }
}

/// Surrounding indentation and blank-line context at a candidate split boundary.
pub struct Indents {
    pub indent: IndentLevel,
    pub prev_indent: IndentLevel,
    pub next_indent: IndentLevel,
    pub leading_blanks: u8,
    pub trailing_blanks: u8,

    pub static fn atToken(
        tokens: []const Token,
        token_idx: usize,
        interner: *const Interner,
        tab_width: u8,
    ): Indents {
        let leading_blank_lines: usize = token_idx;
        let indent_previous_line = IndentLevel.BLANK;

        let rev_count: usize = 0;
        let idx = token_idx;
        while (idx > 0) {
            idx -= 1;
            if (rev_count == MAX_BLANKS) {
                leading_blank_lines = rev_count;
                indent_previous_line = IndentLevel.init(0);
                break;
            }
            const level = IndentLevel.forAsciiLine(interner.resolve(tokens[idx]), tab_width);
            if (!level.isBlank()) {
                leading_blank_lines = rev_count;
                indent_previous_line = level;
                break;
            }
            rev_count += 1;
        }

        let trailing_blank_lines: usize = 0;
        let indent_next_line = IndentLevel.BLANK;
        if (token_idx < tokens.len) {
            trailing_blank_lines = token_idx;
            let fwd_count: usize = 0;
            let j = token_idx + 1;
            while (j < tokens.len) {
                if (fwd_count == MAX_BLANKS) {
                    trailing_blank_lines = fwd_count;
                    indent_next_line = IndentLevel.init(0);
                    break;
                }
                const level = IndentLevel.forAsciiLine(interner.resolve(tokens[j]), tab_width);
                if (!level.isBlank()) {
                    trailing_blank_lines = fwd_count;
                    indent_next_line = level;
                    break;
                }
                fwd_count += 1;
                j += 1;
            }
            if (j == tokens.len and indent_next_line.isBlank()) {
                trailing_blank_lines = fwd_count;
            }
        }

        const indent = if (token_idx < tokens.len)
            IndentLevel.forAsciiLine(interner.resolve(tokens[token_idx]), tab_width)
        else
            IndentLevel.BLANK;

        return Indents {
            indent: indent,
            prev_indent: indent_previous_line,
            next_indent: indent_next_line,
            leading_blanks: @intCast(@min(leading_blank_lines, 255)),
            trailing_blanks: @intCast(@min(trailing_blank_lines, 255)),
        };
    }

    pub fn score(): Score {
        let penalty: i32 = 0;
        if (_.prev_indent.isBlank() and _.leading_blanks == 0) {
            penalty += START_OF_FILE_PENALTY;
        }
        if (_.next_indent.isBlank() and _.trailing_blanks == 0) {
            penalty += END_OF_FILE_PENALTY;
        }

        const trailing_blank_lines: i32 = if (_.indent.isBlank())
            @as(i32, _.trailing_blanks) + 1
        else
            0;
        const total_blank_lines: i32 = trailing_blank_lines + @as(i32, _.leading_blanks);
        penalty += TOTAL_BLANK_LINE_WEIGHT * total_blank_lines +
            trailing_blank_lines * TRAILING_BLANK_LINES_WEIGHT;

        const effective = _.indent.orElse(_.next_indent);
        if (!effective.isBlank() and !_.prev_indent.isBlank()) {
            if (effective.value < _.prev_indent.value) {
                if (_.next_indent.value <= effective.value) {
                    penalty += if (total_blank_lines != 0)
                        RELATIVE_DEDENT_WITH_BLANK_PENALTY
                    else
                        RELATIVE_DEDENT_PENALTY;
                } else {
                    penalty += if (total_blank_lines != 0)
                        RELATIVE_OUTDENT_WITH_BLANK_PENALTY
                    else
                        RELATIVE_OUTDENT_PENALTY;
                }
            } else if (effective.value > _.prev_indent.value) {
                penalty += if (total_blank_lines != 0)
                    RELATIVE_INDENT_WITH_BLANK_PENALTY
                else
                    RELATIVE_INDENT_PENALTY;
            }
        }

        return Score {
            indent: effective.toScoreIndent(),
            penalty: penalty,
        };
    }
}

/// Composite split quality score (lower indent and lower penalty are preferred).
pub struct Score {
    pub indent: i32,
    pub penalty: i32,

    pub static fn forRange(
        range: RangeU32,
        tokens: []const Token,
        interner: *const Interner,
        tab_width: u8,
    ): Score {
        const s1 = Indents.atToken(tokens, @as(usize, range.start), interner, tab_width).score();
        const s2 = Indents.atToken(tokens, @as(usize, range.end), interner, tab_width).score();
        return s1.add(s2);
    }

    pub fn add(rhs: Score): Score {
        return Score {
            indent: _.indent + rhs.indent,
            penalty: _.penalty + rhs.penalty,
        };
    }

    pub fn isImprovementOver(prev_score: Score): bool {
        let indent_score: i32 = 0;
        if (prev_score.indent < _.indent) {
            indent_score = INDENT_WEIGHT;
        } else if (prev_score.indent > _.indent) {
            indent_score = -INDENT_WEIGHT;
        }
        return (indent_score + _.penalty - prev_score.penalty) <= 0;
    }
}

/// Heuristic that always leaves sliders at their bottom-most position (`hunk.end`).
pub struct NoSliderHeuristic {
    pub static fn init(): NoSliderHeuristic {
        return NoSliderHeuristic {};
    }

    pub fn bestSliderEnd(tokens: []const Token, hunk: RangeU32, earliest_end: u32): u32 {
        * = tokens;
        * = earliest_end;
        return hunk.end;
    }
}

/// Indentation-aware slider heuristic matching git's `diff.indentHeuristic`.
pub struct IndentHeuristic {
    interner: *const Interner,
    tab_width: u8,

    pub static fn init(interner: *const Interner, tab_width: u8): IndentHeuristic {
        return IndentHeuristic {
            interner: interner,
            tab_width: tab_width,
        };
    }

    pub fn bestSliderEnd(tokens: []const Token, hunk: RangeU32, earliest_end: u32): u32 {
        let top_slider_end = earliest_end;
        if (hunk.start > 0 and top_slider_end < hunk.start - 1) {
            top_slider_end = hunk.start - 1;
        }
        if (hunk.end > top_slider_end + MAX_SLIDING) {
            top_slider_end = hunk.end - MAX_SLIDING;
        }
        const group_size = hunk.end - hunk.start;
        if (top_slider_end < group_size) {
            top_slider_end = group_size;
        }
        let best_score = Score.forRange(
            RangeU32.init(top_slider_end - group_size, top_slider_end),
            tokens,
            _.interner,
            _.tab_width,
        );
        let best_slider_end = top_slider_end;
        let slider_end = top_slider_end + 1;
        while (slider_end <= hunk.end) {
            const score = Score.forRange(
                RangeU32.init(slider_end - group_size, slider_end),
                tokens,
                _.interner,
                _.tab_width,
            );
            if (score.isImprovementOver(best_score)) {
                best_score = score;
                best_slider_end = slider_end;
            }
            slider_end += 1;
        }
        return best_slider_end;
    }
}
