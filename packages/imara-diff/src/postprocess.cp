// Diff postprocessor that merges adjacent hunks, aligns modifications, and
// applies a slider heuristic (such as `IndentHeuristic`) to place ambiguous
// insertions/deletions at natural boundaries.
// Ported from imara-diff (src/postprocess.rs).

const std = @import("std");
import { Token, RangeU32, Interner } from "./intern.cp";
import { Hunk, findHunkEnd, findHunkStart } from "./util.cp";
import { IndentHeuristic, NoSliderHeuristic } from "./slider_heuristic.cp";

/// Tagged heuristic dispatch so postprocessing works cleanly with both
/// `NoSliderHeuristic` and `IndentHeuristic`.
pub const HeuristicMode = union(enum) {
    none: NoSliderHeuristic,
    indent: IndentHeuristic,

    pub fn bestSliderEnd(tokens: []const Token, hunk: RangeU32, earliest_end: u32): u32 {
        return switch (_.*) {
            .none => |h| h.bestSliderEnd(tokens, hunk, earliest_end),
            .indent => |h| h.bestSliderEnd(tokens, hunk, earliest_end),
        };
    }
};

struct Postprocessor {
    added: []bool,
    removed: []const bool,
    tokens: []const Token,
    hunk: Hunk,
    heuristic: HeuristicMode,

    pub static fn init(
        added: []bool,
        removed: []const bool,
        tokens: []const Token,
        heuristic: HeuristicMode,
    ): Postprocessor {
        return Postprocessor {
            added: added,
            removed: removed,
            tokens: tokens,
            hunk: Hunk.default(),
            heuristic: heuristic,
        };
    }

    pub fn run(*_) {
        while (true) {
            if (!_.hunk.nextHunk(_.removed, _.added)) {
                break;
            }

            let earliest_end: u32 = 0;
            let is_modification = false;
            while (true) {
                while (_.slideUp()) {}
                earliest_end = _.hunk.after.end;
                is_modification = _.hunk.before.start != _.hunk.before.end;

                const hunk_size_unexpanded = _.hunk.after.len();
                while (_.slideDown()) {
                    if (_.hunk.before.start != _.hunk.before.end) {
                        is_modification = true;
                    }
                }
                if (hunk_size_unexpanded == _.hunk.after.len()) {
                    break;
                }
            }

            if (_.hunk.after.end == earliest_end) {
                continue;
            }
            if (is_modification) {
                while (_.hunk.before.start == _.hunk.before.end) {
                    const ok = _.slideUp();
                    if (!ok) {
                        break;
                    }
                }
            } else {
                const slider_end = _.heuristic.bestSliderEnd(_.tokens, _.hunk.after, earliest_end);
                let steps = if (_.hunk.after.end > slider_end) _.hunk.after.end - slider_end else 0;
                while (steps > 0) {
                    const ok = _.slideUp();
                    if (!ok) {
                        break;
                    }
                    steps -= 1;
                }
            }
        }
    }

    /// Slide the current hunk downward by one token, potentially merging with a following hunk.
    fn slideDown(*_): bool {
        const end_idx: usize = @as(usize, _.hunk.after.end);
        if (end_idx >= _.tokens.len) {
            return false;
        }
        const start_idx: usize = @as(usize, _.hunk.after.start);
        if (_.tokens[start_idx].id != _.tokens[end_idx].id) {
            return false;
        }
        _.added[start_idx] = false;
        _.added[end_idx] = true;
        _.hunk.after.start += 1;
        _.hunk.after.end = findHunkEnd(_.added, _.hunk.after.end);
        _.hunk.before.start = _.hunk.before.end + 1;
        _.hunk.before.end = findHunkEnd(_.removed, _.hunk.before.start);
        return true;
    }

    /// Slide the current hunk upward by one token, potentially merging with a previous hunk.
    fn slideUp(*_): bool {
        if (_.hunk.after.start == 0) {
            return false;
        }
        const prev_start: usize = @as(usize, _.hunk.after.start - 1);
        const prev_end: usize = @as(usize, _.hunk.after.end - 1);
        if (_.tokens[prev_start].id != _.tokens[prev_end].id) {
            return false;
        }
        _.added[prev_start] = true;
        _.added[prev_end] = false;
        _.hunk.after.end -= 1;
        _.hunk.after.start = findHunkStart(_.added, _.hunk.after.start - 1);
        _.hunk.before.end = _.hunk.before.start - 1;
        _.hunk.before.start = findHunkStart(_.removed, _.hunk.before.start - 1);
        return true;
    }
}

/// Run two-pass postprocessing (first on `after`/`added`, then on `before`/`removed`).
pub fn postprocessWith(
    before: []const Token,
    after: []const Token,
    removed: []bool,
    added: []bool,
    heuristic: HeuristicMode,
) {
    let p_after = Postprocessor.init(added, removed, after, heuristic);
    p_after.run();
    let p_before = Postprocessor.init(removed, added, before, heuristic);
    p_before.run();
}

/// Postprocess using `NoSliderHeuristic` (merges hunks and slides downward).
pub fn postprocessNoHeuristic(
    before: []const Token,
    after: []const Token,
    removed: []bool,
    added: []bool,
) {
    postprocessWith(before, after, removed, added, .{ .none = NoSliderHeuristic.init() });
}

/// Postprocess using the line-indentation heuristic with tab width 8.
pub fn postprocessLines(
    before: []const Token,
    after: []const Token,
    removed: []bool,
    added: []bool,
    interner: *const Interner,
) {
    postprocessWith(before, after, removed, added, .{ .indent = IndentHeuristic.init(interner, 8) });
}
