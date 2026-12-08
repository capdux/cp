// packages/wezterm-bidi/src/types.cp
// ParagraphDirectionHint, BidiRun, ReorderedRun, BracketStack, and UAX #9 helper functions

import { BidiClass } from "./bidi_class.cp";
import { BracketType, lookupBracket } from "./bidi_brackets.cp";
import { Direction } from "./direction.cp";
import { Level, NO_LEVEL } from "./level.cp";
const std = @import("std");

/// Controls how paragraph base direction is determined in UAX #9 Rules P2-P3.
pub enum ParagraphDirectionHint {
    /// Automatically detect from first strong character, defaulting to LTR.
    AutoLeftToRight,
    /// Automatically detect from first strong character, defaulting to RTL.
    AutoRightToLeft,
    /// Force Left-to-Right paragraph direction.
    LeftToRight,
    /// Force Right-to-Left paragraph direction.
    RightToLeft,

    static fn defaultHint(): ParagraphDirectionHint {
        return ParagraphDirectionHint.AutoLeftToRight;
    }

    fn eql(other: ParagraphDirectionHint): bool {
        return @intFromEnum(_) == @intFromEnum(other);
    }

    /// Computes the paragraph embedding level (0 for LTR, 1 for RTL) per Rules P2-P3.
    fn computeLevel(types: []const BidiClass): Level {
        return switch (_) {
            ParagraphDirectionHint.LeftToRight => Level.init(0),
            ParagraphDirectionHint.RightToLeft => Level.init(1),
            ParagraphDirectionHint.AutoLeftToRight => paragraphLevel(types, false, Direction.LeftToRight),
            ParagraphDirectionHint.AutoRightToLeft => paragraphLevel(types, false, Direction.RightToLeft),
        };
    }
}

/// A contiguous run of indices sharing the same resolved direction and embedding level.
pub struct BidiRun {
    start: usize,
    end: usize,
    direction: Direction,
    level: Level,

    fn len(): usize {
        return _.end - _.start;
    }

    fn isEmpty(): bool {
        return _.start >= _.end;
    }
}

/// A visually reordered run produced by `BidiContext.reorderedRuns`.
pub struct ReorderedRun {
    /// Logical character index range `[start, end)` in the original paragraph.
    start: usize,
    end: usize,
    /// Visual direction of this run (`RightToLeft` means characters within `[start, end)` display reversed).
    direction: Direction,
    /// Resolved embedding level of this run.
    level: Level,

    fn len(): usize {
        return _.end - _.start;
    }

    fn isRtl(): bool {
        return _.direction.isRtl();
    }
}

/// A matched open/close bracket pair for UAX #9 Rule N0 (BD16).
pub struct BracketPair {
    open_pos: usize,
    close_pos: usize,
}

/// Fixed-capacity stack for BD16 bracket matching (UAX #9 specifies max 63 entries).
pub struct BracketStack {
    open_pos: [63]usize,
    expected_close: [63]u32,
    len_val: usize,

    static fn init(): BracketStack {
        return BracketStack {
            open_pos: [0; 63],
            expected_close: [0; 63],
            len_val: 0,
        };
    }

    fn clear(*_) {
        _.len_val = 0;
    }

    fn push(*_, pos: usize, closing_cp: u32): bool {
        if (_.len_val >= 63) return false;
        _.open_pos[_.len_val] = pos;
        _.expected_close[_.len_val] = closing_cp;
        _.len_val += 1;
        return true;
    }

    /// Searches from top of stack for a matching closing bracket (handling canonical equivalents U+2329/U+3008).
    fn findAndPop(*_, cp: u32): usize? {
        let idx = _.len_val;
        while (idx > 0) {
            idx -= 1;
            const exp = _.expected_close[idx];
            if (exp == cp || (exp == 0x232A && cp == 0x3009) || (exp == 0x3009 && cp == 0x232A)) {
                const opened = _.open_pos[idx];
                _.len_val = idx;
                return opened;
            }
        }
        return null;
    }
}

/// Finds all BD16 paired brackets within an isolating run sequence `seq_indices`.
pub fn findBracketPairs(
    alloc: std.mem.Allocator,
    codepoints: []const u32,
    types: []const BidiClass,
    seq_indices: []const usize,
): !std.ArrayListUnmanaged(BracketPair) {
    let pairs = std.ArrayListUnmanaged(BracketPair).empty;
    errdefer pairs.deinit(alloc);

    let stack = BracketStack.init();
    for (s_idx of 0..seq_indices.len) {
        const si: usize = @intCast(s_idx);
        const orig_idx = seq_indices[si];
        if (!types[orig_idx].eql(BidiClass.OtherNeutral)) continue;
        const cp = codepoints[orig_idx];
        if (entry := lookupBracket(cp)) {
            if (entry.kind.eql(BracketType.Open)) {
                if (!stack.push(si, entry.paired)) {
                    // BD16: stop processing bracket pairs if stack overflows 63
                    break;
                }
            } else {
                if (open_si := stack.findAndPop(cp)) {
                    try pairs.append(alloc, BracketPair { open_pos: open_si, close_pos: si });
                }
            }
        }
    }

    // Sort pairs by opening bracket position ascending (insertion sort; usually small)
    if (pairs.items.len > 1) {
        let i: usize = 1;
        while (i < pairs.items.len) {
            const key = pairs.items[i];
            let j: usize = i;
            while (j > 0 && pairs.items[j - 1].open_pos > key.open_pos) {
                pairs.items[j] = pairs.items[j - 1];
                j -= 1;
            }
            pairs.items[j] = key;
            i += 1;
        }
    }
    return pairs;
}

/// Computes UAX #9 paragraph embedding level (Rules P2-P3) from `types`.
/// Skips isolate sequences (LRI/RLI/FSI .. matching PDI).
pub fn paragraphLevel(types: []const BidiClass, respect_pdi: bool, fallback: Direction): Level {
    let isolate_depth: usize = 0;
    for (t of types) {
        if (t.isIsolateInitiator()) {
            isolate_depth += 1;
        } else if (t.eql(BidiClass.PopDirectionalIsolate)) {
            if (isolate_depth > 0) {
                isolate_depth -= 1;
            } else if (respect_pdi) {
                break;
            }
        } else if (isolate_depth == 0) {
            if (t.eql(BidiClass.LeftToRight)) {
                return Level.init(0);
            }
            if (t.eql(BidiClass.RightToLeft) || t.eql(BidiClass.ArabicLetter)) {
                return Level.init(1);
            }
        }
    }
    return if (fallback.isRtl()) Level.init(1) else Level.init(0);
}

/// Returns the length of the contiguous span starting at `start` with identical level.
pub fn spanLen(start: usize, levels: []const Level): usize {
    if (start >= levels.len) return 0;
    const target = levels[start];
    let pos = start + 1;
    while (pos < levels.len && levels[pos].eql(target)) {
        pos += 1;
    }
    return pos - start;
}
