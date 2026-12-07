// Horizontal margin & terminal windowing calculation for long source lines.
// Ported 1:1 from annotate-snippets/src/renderer/margin.rs.

const std = @import("std");

/// Padding around spans to leave visual room for `...` / `…` ellipsis markers.
pub const ELLIPSIS_PASSING: usize = 6;
/// Threshold above which leading whitespace is trimmed on the left.
pub const LONG_WHITESPACE: usize = 20;
/// Retained leading whitespace padding when trimming long indentation.
pub const LONG_WHITESPACE_PADDING: usize = 4;

fn satSub(a: usize, b: usize): usize {
    if (a > b) return a - b;
    return 0;
}

fn minUsize(a: usize, b: usize): usize {
    if (a < b) return a;
    return b;
}

fn maxUsize(a: usize, b: usize): usize {
    if (a > b) return a;
    return b;
}

/// Computes horizontal left/right display column bounds for a snippet block
/// so that annotated spans and labels fit within `term_width`.
pub struct Margin {
    /// Available leading whitespace on the left that can be consumed when centering.
    pub whitespace_left: usize,
    /// Column of the beginning of the left-most span (minus ellipsis padding).
    pub span_left: usize,
    /// Column of the end of the right-most span (plus ellipsis padding).
    pub span_right: usize,
    /// Computed beginning column of the line window to be displayed.
    pub computed_left: usize,
    /// Computed ending column of the line window to be displayed.
    pub computed_right: usize,
    /// Available terminal width for the code region (default 140 minus gutter).
    pub term_width: usize,
    /// End column of the right-most span label, including the span and padding.
    pub label_right: usize,

    /// Construct and immediately compute the horizontal display window.
    pub static fn init(
        whitespace_left_in: usize,
        span_left_in: usize,
        span_right_in: usize,
        label_right_in: usize,
        term_width_in: usize,
        max_line_len: usize,
    ): Margin {
        // `whitespace_left` should really be thought of as any whitespace
        // before the left-most span. This avoids trimming an annotation
        // that is itself annotating whitespace.
        const ws_left = minUsize(whitespace_left_in, span_left_in);

        // The 6-column padding gives room for `...` when displaying trimmed lines:
        //   16 | ... fn foo(self) -> Self::Bar {
        //      |                     ^^^^^^^^^
        let m = Margin {
            whitespace_left: satSub(ws_left, ELLIPSIS_PASSING),
            span_left: satSub(span_left_in, ELLIPSIS_PASSING),
            span_right: span_right_in + ELLIPSIS_PASSING,
            computed_left: 0,
            computed_right: 0,
            term_width: term_width_in,
            label_right: label_right_in + ELLIPSIS_PASSING,
        };
        m.compute(max_line_len);
        return m;
    }

    /// Returns `true` if the left edge of the line was trimmed.
    pub fn wasCutLeft(): bool {
        return _.computed_left > 0;
    }

    /// Compute `computed_left` and `computed_right` given `max_line_len`.
    pub fn compute(*_, max_line_len: usize) {
        // When there's a lot of whitespace (>20), trim it while retaining small padding.
        if (_.whitespace_left > LONG_WHITESPACE) {
            _.computed_left = _.whitespace_left - (LONG_WHITESPACE - LONG_WHITESPACE_PADDING);
        } else {
            _.computed_left = 0;
        }

        // Show as much code as possible up to `max_line_len`.
        _.computed_right = maxUsize(max_line_len, _.computed_left);

        if (_.computed_right - _.computed_left > _.term_width) {
            // Trimming only whitespace isn't enough; try progressively tighter windows.
            if (satSub(_.label_right, _.whitespace_left) <= _.term_width &&
                _.label_right >= _.whitespace_left)
            {
                // Fit the code window by trimming only leading whitespace.
                _.computed_left = _.whitespace_left;
                _.computed_right = _.computed_left + _.term_width;
            } else if (_.label_right >= _.span_left &&
                (_.label_right - _.span_left) <= _.term_width)
            {
                // Fit the code window around the spans and labels, centered.
                const padding_left = (_.term_width - (_.label_right - _.span_left)) / 2;
                _.computed_left = satSub(_.span_left, padding_left);
                _.computed_right = _.computed_left + _.term_width;
            } else if (_.span_right >= _.span_left &&
                (_.span_right - _.span_left) <= _.term_width)
            {
                // Fit the code window around the spans with 40% left padding.
                const padding_left = (_.term_width - (_.span_right - _.span_left)) / 5 * 2;
                _.computed_left = satSub(_.span_left, padding_left);
                _.computed_right = _.computed_left + _.term_width;
            } else {
                // Fallback: frame the span itself without showing the full line.
                _.computed_left = _.span_left;
                _.computed_right = _.span_right;
            }
        }
    }

    /// Clamped left display column for a line of display width `line_len`.
    pub fn left(line_len: usize): usize {
        return minUsize(_.computed_left, line_len);
    }

    /// Clamped right display column for a line of display width `line_len`.
    pub fn right(line_len: usize): usize {
        if (satSub(line_len, _.computed_left) <= _.term_width) {
            return line_len;
        }
        return minUsize(line_len, _.computed_right);
    }

    /// Structural equality check between two `Margin` instances.
    pub fn equals(other: Margin): bool {
        return _.whitespace_left == other.whitespace_left &&
            _.span_left == other.span_left &&
            _.span_right == other.span_right &&
            _.computed_left == other.computed_left &&
            _.computed_right == other.computed_right &&
            _.term_width == other.term_width &&
            _.label_right == other.label_right;
    }
}
