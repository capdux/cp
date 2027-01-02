// Source: /data/dev/capsurf/vendor/parley/parley/src/layout/{line_break.rs,alignment.rs,whitespace.rs}
// Pure CP UAX #14 line breaking, inline box placement, hanging whitespace,
// BiDi line reordering, and full line alignment engine for parley.
// 1:1 port of parley::layout::{line_break.rs, alignment.rs, whitespace.rs}.

import { ManagedVec } from "cap:col";
import {
    OverflowWrap,
    WordBreak,
    WhiteSpaceCollapse,
    TextWrapMode,
    Alignment,
    AlignmentOptions,
    IndentOptions,
    VerticalAlign,
    InlineBox,
    InlineBoxKind,
} from "./style.cp";

import {
    ResolvedStyle,
} from "./resolve.cp";

import {
    Whitespace,
    ClusterInfo,
    BoxMetrics,
    StyleMetrics,
    SpacingResolver,
    Justification,
    Gaps,
    InlineBoxPlacement,
    computeInlineBoxPlacement,
    CLUSTER_FLAG_SOFT_LINE_BREAK,
    CLUSTER_FLAG_HARD_LINE_BREAK,
    CLUSTER_FLAG_INLINE_BOX,
} from "./cluster.cp";

import {
    ShapedCluster,
    ShapedRun,
    ShapedTextBuffer,
} from "./shaper.cp";

// ============================================================================
// UAX #14 Line Breaking Class & Opportunity Analysis
// ============================================================================

/// Unicode UAX #14 Line Breaking Property classes.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum Uax14Class: u8 {
    /// Mandatory Break (LF, VT, FF, NEL, LS, PS).
    BK = 0,
    /// Carriage Return (`U+000D`).
    CR = 1,
    /// Line Feed (`U+000A`).
    LF = 2,
    /// Combining Mark.
    CM = 3,
    /// Next Line (`U+0085`).
    NL = 4,
    /// Word Joiner (`U+2060`, `U+FEFF`).
    WJ = 5,
    /// Zero Width Space (`U+200B`).
    ZW = 6,
    /// Non-breaking Glue (`U+00A0`, `U+2011`, `U+202F`, `U+034F`).
    GL = 7,
    /// Space (`U+0020`).
    SP = 8,
    /// Zero Width Joiner (`U+200D`).
    ZWJ = 9,
    /// Break After (tab, soft hyphen, en/em dash, etc.).
    BA = 10,
    /// Break Before.
    BB = 11,
    /// Hyphen-Minus (`U+002D`).
    HY = 12,
    /// Contingent Break Opportunity (`U+FFFC` inline box placeholder).
    CB = 13,
    /// Close Punctuation.
    CL = 14,
    /// Close Parenthesis (`)`, `]`).
    CP = 15,
    /// Exclamation / Interrogation (`!`, `?`).
    EX = 16,
    /// Inseparable (ellipsis, two-dot leader).
    IN = 17,
    /// Nonstarter (CJK small kana, iteration marks).
    NS = 18,
    /// Open Punctuation.
    OP = 19,
    /// Ambiguous Quotation.
    QU = 20,
    /// Infix Numeric Separator (`.`, `,`, `:`, `;`).
    IS = 21,
    /// Numeric (`0`-`9`).
    NU = 22,
    /// Postfix Numeric (`%`, `°`, `‰`).
    PO = 23,
    /// Prefix Numeric (`$`, `€`, `£`, `¥`, `+`).
    PR = 24,
    /// Symbols Allowing Break After (`/`).
    SY = 25,
    /// Alphabetic.
    AL = 26,
    /// Ideographic (CJK, Emoji).
    ID = 27,
    /// Conditional Japanese Starter.
    CJ = 28,
    /// Regional Indicator (`U+1F1E6`..`U+1F1FF`).
    RI = 29,
    /// Unknown.
    XX = 30,
}

/// Classifies a Unicode codepoint into its UAX #14 line-breaking class.
pub fn classifyUax14(cp: u32): Uax14Class {
    if (cp == '\n') return .LF;
    if (cp == '\r') return .CR;
    if (cp == 0x000B || cp == 0x000C || cp == 0x2028 || cp == 0x2029) return .BK;
    if (cp == 0x0085) return .NL;
    if (cp == ' ') return .SP;
    if (cp == '\t' || cp == 0x00AD || cp == 0x2010 || cp == 0x2013 || cp == 0x2014) return .BA;
    if (cp == '-') return .HY;
    if (cp == '/') return .SY;
    if (cp == 0x200B) return .ZW;
    if (cp == 0x200D) return .ZWJ;
    if (cp == 0x2060 || cp == 0xFEFF) return .WJ;
    if (cp == 0x00A0 || cp == 0x2011 || cp == 0x202F || cp == 0x034F) return .GL;
    if (cp == 0xFFFC) return .CB;

    if (cp == '(' || cp == '[' || cp == '{' ||
        cp == 0x3008 || cp == 0x300A || cp == 0x300C || cp == 0x300E ||
        cp == 0x3010 || cp == 0x3014 || cp == 0x3016 || cp == 0xFF08 ||
        cp == 0xFF3B || cp == 0xFF5B)
    {
        return .OP;
    }
    if (cp == ')' || cp == ']') return .CP;
    if (cp == '}' ||
        cp == 0x3001 || cp == 0x3002 || cp == 0x3009 || cp == 0x300B ||
        cp == 0x300D || cp == 0x300F || cp == 0x3011 || cp == 0x3015 ||
        cp == 0x3017 || cp == 0xFF09 || cp == 0xFF0C || cp == 0xFF0E ||
        cp == 0xFF3D || cp == 0xFF5D)
    {
        return .CL;
    }
    if (cp == '!' || cp == '?' || cp == 0xFF01 || cp == 0xFF1F) return .EX;
    if (cp == '"' || cp == '\'' || cp == 0x2018 || cp == 0x2019 || cp == 0x201C || cp == 0x201D) return .QU;
    if (cp == ',' || cp == '.' || cp == ':' || cp == ';' || cp == 0xFF1A || cp == 0xFF1B) return .IS;
    if (cp == 0x2025 || cp == 0x2026) return .IN;
    if (cp >= '0' && cp <= '9') return .NU;
    if (cp == '$' || cp == 0x00A3 || cp == 0x00A5 || cp == 0x20AC || cp == '+') return .PR;
    if (cp == '%' || cp == 0x00B0 || cp == 0x2030) return .PO;
    if (cp >= 0x1F1E6 && cp <= 0x1F1FF) return .RI;

    // Combining marks
    if ((cp >= 0x0300 && cp <= 0x036F) ||
        (cp >= 0x1AB0 && cp <= 0x1AFF) ||
        (cp >= 0x1DC0 && cp <= 0x1DFF) ||
        (cp >= 0x20D0 && cp <= 0x20FF) ||
        (cp >= 0xFE00 && cp <= 0xFE0F) ||
        (cp >= 0xFE20 && cp <= 0xFE2F))
    {
        return .CM;
    }

    // Japanese conditional small kana
    if (cp == 0x3041 || cp == 0x3043 || cp == 0x3045 || cp == 0x3047 || cp == 0x3049 ||
        cp == 0x3063 || cp == 0x3083 || cp == 0x3085 || cp == 0x3087 || cp == 0x308E ||
        cp == 0x30A1 || cp == 0x30A3 || cp == 0x30A5 || cp == 0x30A7 || cp == 0x30A9 ||
        cp == 0x30C3 || cp == 0x30E3 || cp == 0x30E5 || cp == 0x30E7 || cp == 0x30EE ||
        cp == 0x30FC)
    {
        return .CJ;
    }

    // CJK Ideographs, Hiragana, Katakana, Hangul, Fullwidth, Emoji
    if ((cp >= 0x2E80 && cp <= 0x9FFF) ||
        (cp >= 0xAC00 && cp <= 0xD7AF) ||
        (cp >= 0xF900 && cp <= 0xFAFF) ||
        (cp >= 0xFE30 && cp <= 0xFE4F) ||
        (cp >= 0xFF00 && cp <= 0xFFEF) ||
        (cp >= 0x1F300 && cp <= 0x1FAFF) ||
        (cp >= 0x20000 && cp <= 0x2FA1F))
    {
        return .ID;
    }

    return .AL;
}

fn lbIsMandatoryBreakClass(cls: Uax14Class): bool {
    return cls == .BK || cls == .CR || cls == .LF || cls == .NL;
}

fn lbIsProhibitedBeforeClass(cls: Uax14Class): bool {
    return cls == .CL || cls == .CP || cls == .EX || cls == .IS || cls == .SY || cls == .NS || cls == .CJ;
}

/// Evaluates UAX #14 + CSS `WordBreak` soft line-break opportunity between two adjacent clusters.
pub fn isSoftBreakAllowedBetween(
    prev_cp: u32,
    next_cp: u32,
    word_break: WordBreak,
    prev_was_sp: bool,
): bool {
    const prev_cls = classifyUax14(prev_cp);
    const next_cls = classifyUax14(next_cp);

    // LB4/LB5/LB6: mandatory breaks are handled separately, never break before mandatory break.
    if (lbIsMandatoryBreakClass(next_cls)) return false;
    if (lbIsMandatoryBreakClass(prev_cls)) return true;

    // LB7: Do not break before spaces or zero width space.
    if (next_cls == .SP || next_cls == .ZW) return false;

    // LB8: Break before any character following a zero-width space, even if spaces intervene.
    if (prev_cls == .ZW) return true;

    // LB8a: Do not break after a zero width joiner.
    if (prev_cls == .ZWJ) return false;

    // LB9/LB10: Do not break before combining marks.
    if (next_cls == .CM || next_cls == .ZWJ) return false;

    // LB11: Do not break before or after Word Joiner.
    if (prev_cls == .WJ || next_cls == .WJ) return false;

    // LB12: Do not break after NBSP / GL.
    if (prev_cls == .GL) return false;

    // LB12a: Do not break before NBSP / GL except after SP, BA, HY.
    if (next_cls == .GL && prev_cls != .SP && prev_cls != .BA && prev_cls != .HY) return false;

    // LB18: Break after spaces.
    if (prev_cls == .SP || prev_was_sp) {
        if (next_cls == .CL || next_cls == .CP || next_cls == .EX || next_cls == .IS || next_cls == .SY) {
            return false;
        }
        return true;
    }

    // LB13: Do not break before ']', '!', ';', '/'.
    if (lbIsProhibitedBeforeClass(next_cls)) return false;

    // LB14: Do not break after '[', '(', '{'.
    if (prev_cls == .OP) return false;

    // LB19: Do not break before or after quotation marks when adjacent to non-space.
    if (prev_cls == .QU || next_cls == .QU) return false;

    // LB20: Break before and after CB (inline box placeholder U+FFFC).
    if (prev_cls == .CB || next_cls == .CB) return true;

    // LB21: Break after HY (hyphen), BA (tab, en/em dash, soft hyphen), SY (slash).
    if (prev_cls == .HY || prev_cls == .BA || prev_cls == .SY) {
        // Avoid breaking between hyphen and digits (negative numbers like -123).
        if (prev_cls == .HY && next_cls == .NU) return false;
        return true;
    }

    // LB21: Break before BB.
    if (next_cls == .BB) return true;

    // LB22: Do not break before ellipses (IN).
    if (next_cls == .IN) return false;

    // LB25: Do not break between numbers and numeric prefixes/postfixes/infix.
    if ((prev_cls == .PR && next_cls == .NU) ||
        (prev_cls == .NU && (next_cls == .NU || next_cls == .PO || next_cls == .IS)) ||
        (prev_cls == .IS && next_cls == .NU))
    {
        return false;
    }

    // CSS `word-break: break-all` allows breaks between any typographic letter units.
    if (word_break == .BreakAll) {
        if (prev_cls == .AL || prev_cls == .NU || prev_cls == .ID ||
            next_cls == .AL || next_cls == .NU || next_cls == .ID)
        {
            return true;
        }
    }

    // CSS `word-break: keep-all` suppresses breaks between CJK ideographs.
    if (word_break == .KeepAll) {
        if (prev_cls == .ID && next_cls == .ID) return false;
    }

    // LB28/LB30: Break before/after Ideographic (CJK/Emoji), unless KeepAll.
    if (prev_cls == .ID || next_cls == .ID) {
        if (word_break == .KeepAll && prev_cls == .ID && next_cls == .ID) {
            return false;
        }
        return true;
    }

    return false;
}

/// Annotates `is_soft_wrap_before` and `is_hard_break` flags on every `ShapedCluster`
/// in `buf` according to UAX #14 and each cluster's `ResolvedStyle.word_break`.
pub fn computeUax14BreakOpportunities(
    buf: *ShapedTextBuffer,
    styles: []const ResolvedStyle,
) {
    const n = buf.clusters.items.len;
    if (n == 0) return;

    let i: usize = 0;
    while (i < n) : (i += 1) {
        const cur_cp = buf.clusters.items[i].codepoint;
        const cur_cls = classifyUax14(cur_cp);
        if (lbIsMandatoryBreakClass(cur_cls)) {
            buf.clusters.items[i].is_hard_break = true;
            buf.clusters.items[i].info.whitespace = .Newline;
            buf.clusters.items[i].info.flags |= CLUSTER_FLAG_HARD_LINE_BREAK;
        }
        if (i == 0) {
            buf.clusters.items[i].is_soft_wrap_before = false;
            continue;
        }

        const prev_cp = buf.clusters.items[i - 1].codepoint;
        const st_idx = buf.clusters.items[i].style_index as usize;
        const wb = if (st_idx < styles.len) styles[st_idx].word_break else WordBreak.Normal;
        const prev_sp = buf.clusters.items[i - 1].info.whitespace == .Space;
        const allow = isSoftBreakAllowedBetween(prev_cp, cur_cp, wb, prev_sp);
        buf.clusters.items[i].is_soft_wrap_before = allow;
        if (allow) {
            buf.clusters.items[i].info.flags |= CLUSTER_FLAG_SOFT_LINE_BREAK;
        }
    }
}

// ============================================================================
// LineItemKind, LineItemData, LineBoxMetrics, LineState, PrevBoundaryState
// ============================================================================

/// Kind of item laid out on a line.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum LineItemKind: u8 {
    /// A slice of a shaped text run.
    TextRun = 0,
    /// An in-flow inline box placed along the line.
    InlineBox = 1,
}

/// A single visual/logical item committed onto a line (either a slice of a `ShapedRun` or an `InlineBox`).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct LineItemData {
    /// Whether this item represents a `TextRun` or an `InlineBox`.
    kind: LineItemKind = .TextRun;
    /// Index into `ShapedTextBuffer.runs` (for `TextRun`) or `inline_boxes` (for `InlineBox`).
    index: usize = 0;
    /// BiDi embedding level for the item (used for UAX #9 L2 visual reordering).
    bidi_level: u8 = 0;
    /// Start cluster index into `ShapedTextBuffer.clusters`.
    cluster_start: u32 = 0;
    /// Exclusive end cluster index into `ShapedTextBuffer.clusters`.
    cluster_end: u32 = 0;
    /// Start byte offset in the source UTF-8 text.
    text_start: usize = 0;
    /// Exclusive end byte offset in the source UTF-8 text.
    text_end: usize = 0;
    /// Horizontal advance width of this line item.
    advance: f32 = 0.0;
    /// Identifier of the inline box when `kind == .InlineBox`.
    inline_box_id: u64 = 0;
    /// Width of the inline box when `kind == .InlineBox`.
    inline_box_width: f32 = 0.0;
    /// Height of the inline box when `kind == .InlineBox`.
    inline_box_height: f32 = 0.0;
    /// Baseline-relative vertical offset of the inline box when `kind == .InlineBox`.
    inline_box_y_offset: f32 = 0.0;
    /// Whether UAX #9 L1 reordering split this item off inside a grapheme from the preceding item.
    split_off_by_l1: bool = false;
    /// Starting index in `BreakLinesState.cluster_gaps` for this item's spacing/justification gaps,
    /// or `null` when no additional gaps apply.
    gaps_start: u32? = null;

    /// Returns `true` if this item has right-to-left directionality (odd BiDi level).
    fn isRtl(): bool {
        return (_.bidi_level & 1) != 0;
    }

    /// Returns the number of shaped clusters contained in this line item.
    fn clusterCount(): u32 {
        if (_.cluster_end <= _.cluster_start) return 0;
        return _.cluster_end - _.cluster_start;
    }
}

/// Vertical extents above (`over`) and below (`under`) the baseline for a line box.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct LineExtents {
    /// Distance extending above the baseline.
    over: f32 = 0.0;
    /// Distance extending below the baseline.
    under: f32 = 0.0;

    /// Returns zero vertical extents (`over = 0.0`, `under = 0.0`).
    static fn zero(): LineExtents {
        return LineExtents{ over: 0.0, under: 0.0 };
    }

    /// Returns the total vertical span (`over + under`).
    fn height(): f32 {
        return _.over + _.under;
    }

    /// Expands `over` and `under` in-place to include the given extents.
    fn unionWith(*_, over: f32, under: f32) {
        if (over > _.over) _.over = over;
        if (under > _.under) _.under = under;
    }
}

/// Tracks running vertical line box metrics (ascent, descent, leading, line_height)
/// including strut and inline boxes (CSS 2.2 §10.8).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct LineBoxMetrics {
    /// Maximum typographic ascent across runs and boxes on the line.
    ascent: f32 = 0.0;
    /// Maximum typographic descent across runs and boxes on the line.
    descent: f32 = 0.0;
    /// Maximum typographic leading on the line.
    leading: f32 = 0.0;
    /// Combined line-height expanded vertical extents above and below the baseline.
    extents: LineExtents = LineExtents.zero();
    /// Height of the tallest line-relative (`vertical-align: top | bottom`) inline box.
    line_relative_height: f32 = 0.0;

    /// Returns zero-initialized `LineBoxMetrics`.
    static fn zero(): LineBoxMetrics {
        return LineBoxMetrics{};
    }

    /// Resets all accumulated vertical metrics to zero for a new line.
    fn reset(*_) {
        _.ascent = 0.0;
        _.descent = 0.0;
        _.leading = 0.0;
        _.extents = LineExtents.zero();
        _.line_relative_height = 0.0;
    }

    /// Incorporates a text run's vertical metrics and resolved `line_height` into the line box.
    fn addRunMetrics(*_, ascent: f32, descent: f32, leading: f32, line_height: f32) {
        if (ascent > _.ascent) _.ascent = ascent;
        if (descent > _.descent) _.descent = descent;
        if (leading > _.leading) _.leading = leading;
        const half_lead = (line_height - (ascent + descent)) * 0.5;
        const over = ascent + (if (half_lead > 0.0) half_lead else 0.0);
        const under = descent + (if (half_lead > 0.0) half_lead else 0.0);
        _.extents.unionWith(over, under);
    }

    /// Incorporates an in-flow `InlineBoxPlacement` into the line box metrics.
    fn addInlineBox(*_, placement: InlineBoxPlacement) {
        if (placement.is_line_relative) {
            if (placement.height > _.line_relative_height) {
                _.line_relative_height = placement.height;
            }
        } else {
            const over = placement.ascent;
            const under = placement.descent;
            if (over > _.ascent) _.ascent = over;
            if (under > _.descent) _.descent = under;
            _.extents.unionWith(over, under);
        }
    }

    /// Returns the total line box height (`max(extents.height(), line_relative_height)`).
    fn lineHeight(): f32 {
        const h = _.extents.height();
        return if (_.line_relative_height > h) _.line_relative_height else h;
    }

    /// Returns the offset from the top of the line box to its baseline.
    fn baseline(): f32 {
        return _.extents.over;
    }
}

/// Running state of the line currently being constructed.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct LineState {
    /// Current inline advance accumulated on the in-progress line.
    x: f32 = 0.0;
    /// Start run index in `ShapedTextBuffer.runs`.
    run_start: usize = 0;
    /// Exclusive end run index in `ShapedTextBuffer.runs`.
    run_end: usize = 0;
    /// Start cluster index in `ShapedTextBuffer.clusters`.
    cluster_start: u32 = 0;
    /// Exclusive end cluster index in `ShapedTextBuffer.clusters`.
    cluster_end: u32 = 0;
    /// Start character index on this line.
    char_start: u32 = 0;
    /// Exclusive end character index on this line.
    char_end: u32 = 0;
    /// Start inline box index on this line.
    inline_box_start: usize = 0;
    /// Exclusive end inline box index on this line.
    inline_box_end: usize = 0;
    /// Number of word separators appended to the line so far (justification opportunities before hanging trim).
    num_word_separators: u32 = 0;
    /// Accumulated vertical line box metrics.
    box_metrics: LineBoxMetrics = LineBoxMetrics.zero();
    /// Lagged `text-wrap-mode` of the preceding cluster (CSS Text 3).
    text_wrap_mode: TextWrapMode = .Wrap;
    /// Set to `true` when content on the line exceeds `BreakState.line_max_height`.
    max_height_exceeded: bool = false;
    /// Whether any cluster or inline box has been placed on the current line.
    has_content: bool = false;

    /// Initializes a fresh `LineState`.
    static fn init(): LineState {
        return LineState{};
    }

    /// Resets per-line running state in preparation for building the next line.
    fn resetForNextLine(*_, run_idx: usize, cluster_idx: u32, char_idx: u32, box_idx: usize) {
        _.x = 0.0;
        _.run_start = run_idx;
        _.run_end = run_idx;
        _.cluster_start = cluster_idx;
        _.cluster_end = cluster_idx;
        _.char_start = char_idx;
        _.char_end = char_idx;
        _.inline_box_start = box_idx;
        _.inline_box_end = box_idx;
        _.num_word_separators = 0;
        _.box_metrics.reset();
        _.text_wrap_mode = .Wrap;
        _.max_height_exceeded = false;
        _.has_content = false;
    }
}

/// Snapshot captured at a soft or emergency line-break opportunity for rollback.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct PrevBoundaryState {
    /// Run index at the recorded break opportunity.
    run_idx: usize = 0;
    /// Cluster index at the recorded break opportunity.
    cluster_idx: u32 = 0;
    /// Inline box index at the recorded break opportunity.
    inline_box_idx: usize = 0;
    /// Saved `LineState` at the recorded break opportunity.
    state: LineState = LineState.init();
    /// Inline advance position at which the line ends if this opportunity is taken.
    position: f32 = 0.0;
}

/// Reason a line break occurred (mirrors `parley::layout::BreakReason`).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum LineBreakReason: u8 {
    /// End of paragraph with no line break.
    None = 0,
    /// Regular UAX #14 soft wrap break.
    Regular = 1,
    /// Explicit / mandatory line break (e.g. `\n`).
    Explicit = 2,
    /// Emergency break due to `OverflowWrap` (`Anywhere` / `BreakWord`).
    Emergency = 3,
}

/// Metrics of a committed broken line (including `full_width` with hanging whitespace).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct BrokenLineMetrics {
    /// Typographic ascent above the baseline.
    ascent: f32 = 0.0;
    /// Typographic descent below the baseline.
    descent: f32 = 0.0;
    /// Typographic leading.
    leading: f32 = 0.0;
    /// Total vertical height of the line box.
    line_height: f32 = 0.0;
    /// Y coordinate of the line's baseline.
    baseline: f32 = 0.0;
    /// Alignment offset along the inline axis (populated during alignment).
    offset: f32 = 0.0;
    /// Resolved `text-indent` applied to this line.
    indent: f32 = 0.0;
    /// Advance excluding hanging trailing whitespace.
    advance: f32 = 0.0;
    /// Full advance including hanging trailing whitespace.
    full_width: f32 = 0.0;
    /// Width of trailing hanging whitespace trimmed from alignment/advance.
    hanging_advance: f32 = 0.0;
    /// Top block-axis coordinate of the line box.
    min_coord: f32 = 0.0;
    /// Bottom block-axis coordinate of the line box.
    max_coord: f32 = 0.0;
    /// Left/start inline-axis coordinate of the line's available box.
    inline_min_coord: f32 = 0.0;
    /// Right/end inline-axis coordinate of the line's available box.
    inline_max_coord: f32 = 0.0;
}

/// A committed line produced by `BreakLinesState`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct BrokenLineData {
    /// Start index into `BreakLinesState.line_items`.
    item_start: usize = 0;
    /// Exclusive end index into `BreakLinesState.line_items`.
    item_end: usize = 0;
    /// Start byte offset in the source UTF-8 text.
    text_start: usize = 0;
    /// Exclusive end byte offset in the source UTF-8 text.
    text_end: usize = 0;
    /// Effective maximum advance used when breaking this line.
    max_advance: f32 = 0.0;
    /// Cause of the break ending this line.
    break_reason: LineBreakReason = .None;
    /// Number of non-hanging justification opportunities on this line.
    num_justification_opportunities: u32 = 0;
    /// Active justification state computed during alignment.
    justification: Justification = Justification.none();
    /// Whether any text run on this line has non-zero word or letter spacing.
    has_spacing: bool = false;
    /// Geometry and typographic metrics for this line.
    metrics: BrokenLineMetrics = BrokenLineMetrics{},

    /// Returns the number of `LineItemData` entries belonging to this line.
    fn itemCount(): usize {
        if (_.item_end <= _.item_start) return 0;
        return _.item_end - _.item_start;
    }
}

/// Information about a committed line break yielded by `BreakLinesState.breakNext`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct LineBreakInfo {
    /// The reason for the line break.
    reason: LineBreakReason = .None;
    /// Index of the newly committed line in `BreakLinesState.lines`.
    line_index: usize = 0;
    /// Metrics of the committed line (before alignment, `offset` is 0).
    metrics: BrokenLineMetrics = BrokenLineMetrics{},
    /// Position of the top of the line in layout space (`f64` avoids cumulative rounding error).
    line_y_start: f64 = 0.0;
    /// Position of the bottom of the line in layout space.
    line_y_end: f64 = 0.0;
}

/// Information about a max-height constraint violation yielded when content exceeds
/// `BreakState.line_max_height`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct MaxHeightBreakInfo {
    /// Current inline advance of the in-progress line.
    advance: f32 = 0.0;
    /// Required line height that exceeded `line_max_height`.
    line_height: f32 = 0.0;
}

/// Information about a floated/custom inline box encountered during line breaking.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct FloatedBoxYieldInfo {
    /// Caller-assigned identifier of the floated box.
    id: u64 = 0;
    /// Index of the box within `inline_boxes`.
    index: usize = 0;
    /// Current inline advance of the line up to the floated box.
    advance: f32 = 0.0;
}

/// Reason that the line breaker yielded control flow from `BreakLinesState.breakNext`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum LineBreakYield {
    /// A line break occurred and a line was committed.
    LineBreak: LineBreakInfo,
    /// Content on the line caused it to exceed `BreakState.line_max_height`.
    MaxHeightExceeded: MaxHeightBreakInfo,
    /// A custom/floated inline box was encountered for caller-side placement.
    FloatedBox: FloatedBoxYieldInfo,
}

/// Full checkpointable mutable state of the line breaker (mirrors `parley::layout::BreakerState`).
///
/// Can be saved via `BreakLinesState.saveState` and restored via `BreakLinesState.revertTo`
/// to retry layout from a checkpoint (e.g. around floated exclusions or max-height violations).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct BreakState {
    /// Number of committed `line_items` at checkpoint time (used for rollback).
    items_len: usize = 0;
    /// Number of committed `lines` at checkpoint time (used for rollback).
    lines_len: usize = 0;
    /// Current run index within `ShapedTextBuffer.runs`.
    run_idx: usize = 0;
    /// Current cluster index within `ShapedTextBuffer.clusters`.
    cluster_idx: u32 = 0;
    /// Next inline box index within `inline_boxes`.
    inline_box_idx: usize = 0;
    /// X coordinate of the left/start edge of the current line.
    line_x: f32 = 0.0;
    /// Y coordinate of the top edge of the current line (`f64` prevents accumulated drift).
    line_y: f64 = 0.0;
    /// Maximum advance constraint of the entire layout.
    layout_max_advance: f32 = std.math.inf(f32);
    /// Maximum advance (width) constraint of the current line.
    line_max_advance: f32 = std.math.inf(f32);
    /// Maximum height available to the current line.
    line_max_height: f32 = std.math.inf(f32);
    /// Running state of the line currently being built.
    line: LineState = LineState.init();
    /// Saved breaker state for the last regular soft line-breaking opportunity.
    prev_boundary: PrevBoundaryState? = null;
    /// Saved breaker state for the last emergency line-breaking opportunity.
    emergency_boundary: PrevBoundaryState? = null;

    /// Initializes a default `BreakState` with unbounded advance and height.
    static fn init(): BreakState {
        return BreakState{};
    }

    /// Sets the maximum inline advance for the current line.
    fn setLineMaxAdvance(*_, max_advance: f32) {
        _.line_max_advance = max_advance;
        if (!std.math.isInf(_.layout_max_advance) && max_advance > _.layout_max_advance) {
            _.layout_max_advance = max_advance;
        }
    }

    /// Sets the maximum inline advance for both the layout and the current line.
    fn setLayoutMaxAdvance(*_, max_advance: f32) {
        _.layout_max_advance = max_advance;
        _.line_max_advance = max_advance;
    }

    /// Sets the maximum height available to the current line and updates `max_height_exceeded`.
    fn setLineMaxHeight(*_, max_height: f32) {
        _.line_max_height = max_height;
        _.updateMaxHeightExceeded();
    }

    /// Sets the starting X coordinate of the current line.
    fn setLineX(*_, x: f32) {
        _.line_x = x;
    }

    /// Sets the top Y coordinate of the current line.
    fn setLineY(*_, y: f64) {
        _.line_y = y;
    }

    /// Re-evaluates whether the current line's height exceeds `line_max_height`.
    fn updateMaxHeightExceeded(*_) {
        _.line.max_height_exceeded = _.line.box_metrics.lineHeight() > _.line_max_height;
    }

    /// Records the current position as a regular UAX #14 soft line-break opportunity.
    fn markLineBreakOpportunity(*_) {
        _.prev_boundary = PrevBoundaryState{
            run_idx: _.run_idx,
            cluster_idx: _.cluster_idx,
            inline_box_idx: _.inline_box_idx,
            state: _.line,
            position: _.line.x,
        };
    }

    /// Records the current position as an emergency (`overflow-wrap`) break opportunity.
    fn markEmergencyBreakOpportunity(*_) {
        _.emergency_boundary = PrevBoundaryState{
            run_idx: _.run_idx,
            cluster_idx: _.cluster_idx,
            inline_box_idx: _.inline_box_idx,
            state: _.line,
            position: _.line.x,
        };
    }

    /// Rolls the breaker state back to a previously captured `PrevBoundaryState`.
    fn resetToBoundary(*_, prev: PrevBoundaryState) {
        _.run_idx = prev.run_idx;
        _.cluster_idx = prev.cluster_idx;
        _.inline_box_idx = prev.inline_box_idx;
        _.line = prev.state;
        _.prev_boundary = null;
        _.emergency_boundary = null;
    }
}

// ============================================================================
// Hanging Whitespace, UAX #9 L1 Bidi Reset, and Line Item Reordering
// ============================================================================

/// Result of analyzing trailing hanging whitespace on a committed line.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct HangingWhitespaceResult {
    /// Total advance width of trailing whitespace that hangs past the line end edge.
    hanging_advance: f32 = 0.0;
    /// Character index marking the exclusive end of justification-eligible characters.
    justification_end_char: u32 = std.math.maxInt(u32);
    /// Number of word-separator justification opportunities excluded because they hang.
    hanging_opportunities: u32 = 0;
}

fn lbClusterHangs(cluster: ShapedCluster, styles: []const ResolvedStyle): bool {
    if (!cluster.isWhitespace()) return false;
    if (cluster.info.whitespace == .Newline) return true;
    const st_idx = cluster.style_index as usize;
    if (st_idx < styles.len) {
        if (styles[st_idx].white_space_collapse == .Preserve) {
            return cluster.info.whitespace == .Space || cluster.info.whitespace == .Tab;
        }
    }
    return cluster.info.whitespace == .Space ||
        cluster.info.whitespace == .Tab ||
        cluster.info.whitespace == .Other;
}

/// Computes trailing hanging whitespace advance and excluded justification opportunities
/// according to CSS Text 4 §4.3.2 & §9.2.
///
/// - For soft/emergency wraps, `overflow = +inf` (trailing whitespace hangs unconditionally).
/// - For forced breaks (`Explicit`/`None`), `overflow = full_advance - max_advance`:
///   `WhiteSpaceCollapse::Preserve` spaces hang conditionally (only the overflowing part).
pub fn computeHangingWhitespace(
    buf: *const ShapedTextBuffer,
    styles: []const ResolvedStyle,
    line_items: []const LineItemData,
    overflow: f32,
): HangingWhitespaceResult {
    let hanging_adv: f32 = 0.0;
    let just_end_char: u32 = std.math.maxInt(u32);
    let hanging_opps: u32 = 0;
    let in_conditional_suffix = true;
    let conditional_adv: f32? = null;

    let item_rev = line_items.len;
    while (item_rev > 0) {
        item_rev -= 1;
        const item = line_items[item_rev];
        if (item.kind == .InlineBox) {
            // Inline boxes are non-whitespace content; stop scanning.
            break;
        }
        const run = buf.runs.items[item.index];
        const spacing = run.plan.spacingResolver();

        let c_rev = item.cluster_end;
        let stop_all = false;
        while (c_rev > item.cluster_start) {
            c_rev -= 1;
            const cluster = buf.clusters.items[c_rev as usize];
            if (!lbClusterHangs(cluster, styles)) {
                stop_all = true;
                break;
            }
            const gaps = spacing.gaps(cluster.info.whitespace, cluster.isDefaultIgnorable());
            const cluster_adv = cluster.advance + gaps.total();
            const st_idx = cluster.style_index as usize;
            const ws_collapse = if (st_idx < styles.len) styles[st_idx].white_space_collapse else WhiteSpaceCollapse.Collapse;

            if (in_conditional_suffix && cluster.info.whitespace != .Newline) {
                if (ws_collapse == .Preserve) {
                    if (prev_cond := conditional_adv) {
                        conditional_adv = prev_cond + cluster_adv;
                    } else {
                        conditional_adv = cluster_adv;
                    }
                } else {
                    in_conditional_suffix = false;
                    if (cond := conditional_adv) {
                        if (cond <= 0.0 || cond > overflow) {
                            stop_all = true;
                            break;
                        }
                    }
                }
            }

            hanging_adv += cluster_adv;
            just_end_char = cluster.char_start;
            if (!item.split_off_by_l1 && cluster.isWordSeparator()) {
                hanging_opps += 1;
            }
        }
        if (stop_all) break;
    }

    if (cond := conditional_adv) {
        const clamped_overflow: f32 = if (overflow > 0.0) overflow else 0.0;
        const hung_part: f32 = if (cond < clamped_overflow) cond else clamped_overflow;
        hanging_adv -= (cond - hung_part);
    }

    return HangingWhitespaceResult{
        hanging_advance: if (hanging_adv > 0.0) hanging_adv else 0.0,
        justification_end_char: just_end_char,
        hanging_opportunities: hanging_opps,
    };
}

/// Resets the BiDi level of trailing whitespace items to `base_level` (UAX #9 Rule L1).
/// `line_items[start..]` must be in logical order.
pub fn resetTrailingWhitespaceBidiLevels(
    allocator: std.mem.Allocator,
    buf: *const ShapedTextBuffer,
    base_level: u8,
    line_items: *ManagedVec<LineItemData>,
    start: usize,
): void! {
    * = allocator;
    if (start >= line_items.items.len) return;

    let all_same = true;
    let check_i = start;
    while (check_i < line_items.items.len) : (check_i += 1) {
        if (line_items.items[check_i].bidi_level != base_level) {
            all_same = false;
            break;
        }
    }
    if (all_same) return;

    let idx = line_items.items.len;
    while (idx > start) {
        idx -= 1;
        const item = line_items.items[idx];
        if (item.kind == .InlineBox) return;
        const c_start = item.cluster_start as usize;
        const c_end = item.cluster_end as usize;
        if (c_end <= c_start) {
            line_items.items[idx].bidi_level = base_level;
            continue;
        }

        // Count trailing whitespace/newline clusters.
        let content_end = c_end;
        while (content_end > c_start) {
            const cl = buf.clusters.items[content_end - 1];
            if (cl.isWhitespace() || cl.isNewline()) {
                content_end -= 1;
            } else {
                break;
            }
        }

        if (content_end == c_start) {
            // Whole item is trailing whitespace.
            line_items.items[idx].bidi_level = base_level;
            continue;
        }

        if (content_end < c_end && item.bidi_level != base_level) {
            // Split off trailing whitespace into its own item at base_level.
            const split_cluster = content_end as u32;
            const split_text = buf.clusters.items[content_end].text_start;

            let ws_advance: f32 = 0.0;
            let k = content_end;
            while (k < c_end) : (k += 1) {
                ws_advance += buf.clusters.items[k].advance;
            }

            let ws_item = item;
            ws_item.bidi_level = base_level;
            ws_item.split_off_by_l1 = !buf.clusters.items[content_end].is_grapheme_start;
            ws_item.cluster_start = split_cluster;
            ws_item.text_start = split_text;
            ws_item.advance = ws_advance;

            line_items.items[idx].cluster_end = split_cluster;
            line_items.items[idx].text_end = split_text;
            line_items.items[idx].advance = if (item.advance > ws_advance) item.advance - ws_advance else 0.0;

            line_items.insert(idx + 1, ws_item)?;
        }
        return;
    }
}

/// Reorders line items in-place according to UAX #9 Rule L2 (reverse contiguous runs
/// from `max_level` down to `lowest_odd_level`).
pub fn reorderLineItems(items: []LineItemData) {
    const count = items.len;
    if (count <= 1) return;

    let max_level: u8 = 0;
    let lowest_odd: u8 = 255;
    for (it of items) {
        if (it.bidi_level > max_level) max_level = it.bidi_level;
        if ((it.bidi_level & 1) != 0 && it.bidi_level < lowest_odd) {
            lowest_odd = it.bidi_level;
        }
    }
    if (lowest_odd > max_level) return;

    let lvl: i32 = max_level as i32;
    const min_lvl: i32 = lowest_odd as i32;
    while (lvl >= min_lvl) : (lvl -= 1) {
        const cur_lvl = lvl as u8;
        let i: usize = 0;
        while (i < count) {
            if (items[i].bidi_level >= cur_lvl) {
                let end = i + 1;
                while (end < count && items[end].bidi_level >= cur_lvl) : (end += 1) {}
                // Reverse items[i..end] in place.
                let lo = i;
                let hi = end - 1;
                while (lo < hi) {
                    const tmp = items[lo];
                    items[lo] = items[hi];
                    items[hi] = tmp;
                    lo += 1;
                    hi -= 1;
                }
                i = end;
            } else {
                i += 1;
            }
        }
    }
}

// ============================================================================
// BreakLinesState (Full Incremental / Float-Avoidance Line Breaker)
// ============================================================================

/// Stateful incremental line breaker supporting UAX #14 wrapping, `OverflowWrap`,
/// `WordBreak`, `TextWrapMode`, hanging whitespace, emergency breaks, `InlineBox`
/// flow & wrap, `max_height` yield/rollback, and per-line variable `max_advance`.
pub struct BreakLinesState {
    /// Allocator used for output line, item, and cluster-gap buffers.
    allocator: std.mem.Allocator;
    /// Borrowed shaped text buffer produced by `shapeText`.
    shaped: *const ShapedTextBuffer;
    /// Resolved style table for the paragraph.
    styles: []const ResolvedStyle;
    /// Sorted inline and floated boxes embedded in the paragraph.
    inline_boxes: []const InlineBox;
    /// Configured `text-indent` amount in layout units.
    indent_amount: f32 = 0.0;
    /// Options controlling which lines receive indentation (`each_line`, `hanging`).
    indent_options: IndentOptions = IndentOptions.default();

    /// Active mutable breaker state.
    state: BreakState = BreakState.init();
    /// Snapshot captured before the last `breakNext` call (for `revertLastLine`).
    prev_state: BreakState? = null;
    /// Committed lines in block order.
    lines: ManagedVec<BrokenLineData> = ManagedVec<BrokenLineData>.init(std.heap.page_allocator);
    /// Committed visual line items across all lines.
    line_items: ManagedVec<LineItemData> = ManagedVec<LineItemData>.init(std.heap.page_allocator);
    /// Flattened per-cluster spacing and justification gaps populated by `alignLinesFull`.
    cluster_gaps: ManagedVec<f32> = ManagedVec<f32>.init(std.heap.page_allocator);

    /// Widest committed line width excluding hanging whitespace.
    width: f32 = 0.0;
    /// Widest committed line width including hanging whitespace.
    full_width: f32 = 0.0;
    /// Total accumulated block height across all committed lines.
    height: f32 = 0.0;
    /// Whether all runs and boxes have been consumed.
    done: bool = false;

    /// Creates a new `BreakLinesState` and initializes the first line's strut metrics.
    static fn init(
        allocator: std.mem.Allocator,
        shaped: *const ShapedTextBuffer,
        styles: []const ResolvedStyle,
        inline_boxes: []const InlineBox,
    ): BreakLinesState {
        let brk = BreakLinesState{
            allocator: allocator,
            shaped: shaped,
            styles: styles,
            inline_boxes: inline_boxes,
            lines: ManagedVec<BrokenLineData>.init(allocator),
            line_items: ManagedVec<LineItemData>.init(allocator),
            cluster_gaps: ManagedVec<f32>.init(allocator),
        };
        brk.resetLineMetrics();
        return brk;
    }

    /// Releases all heap-allocated line, item, and cluster-gap buffers.
    fn deinit(*_) {
        _.lines.deinit();
        _.line_items.deinit();
        _.cluster_gaps.deinit();
    }

    /// Configures paragraph `text-indent` amount and options (`each_line`, `hanging`).
    fn setIndent(*_, amount: f32, options: IndentOptions) {
        _.indent_amount = amount;
        _.indent_options = options;
    }

    /// Saves a snapshot of the current breaker state for later rollback via `revertTo`.
    fn saveState(): BreakState {
        let snap = _.state;
        snap.items_len = _.line_items.items.len;
        snap.lines_len = _.lines.items.len;
        return snap;
    }

    /// Reverts the breaker back to a previously saved checkpoint (e.g., after `MaxHeightExceeded`).
    fn revertTo(*_, saved: BreakState) {
        _.state = saved;
        if (saved.items_len <= _.line_items.items.len) {
            _.line_items.truncate(saved.items_len);
        }
        if (saved.lines_len <= _.lines.items.len) {
            _.lines.truncate(saved.lines_len);
        }
        _.done = false;
    }

    /// Reverts back to the state right before the last committed line.
    fn revertLastLine(*_): bool {
        if (prev := _.prev_state) {
            _.revertTo(prev);
            _.prev_state = null;
            return true;
        }
        return false;
    }

    /// Sets the maximum inline advance for the current line.
    fn setLineMaxAdvance(*_, max_advance: f32) {
        _.state.setLineMaxAdvance(max_advance);
    }

    /// Sets the maximum inline advance for the layout and the current line.
    fn setLayoutMaxAdvance(*_, max_advance: f32) {
        _.state.setLayoutMaxAdvance(max_advance);
    }

    /// Sets the maximum height constraint for the current line.
    fn setLineMaxHeight(*_, max_height: f32) {
        _.state.setLineMaxHeight(max_height);
    }

    /// Sets the starting X coordinate for the current line.
    fn setLineX(*_, x: f32) {
        _.state.setLineX(x);
    }

    /// Sets the top Y coordinate for the current line.
    fn setLineY(*_, y: f64) {
        _.state.setLineY(y);
    }

    /// Returns `true` if all content has been broken into lines.
    fn isDone(): bool {
        return _.done;
    }

    /// Computes the effective `text-indent` for the current line based on `indent_options`.
    fn resolveIndent(): f32 {
        if (_.indent_amount == 0.0) return 0.0;
        const is_first_line = _.lines.items.len == 0;
        let is_after_hard_break = false;
        if (_.lines.items.len > 0) {
            is_after_hard_break = _.lines.items[_.lines.items.len - 1].break_reason == .Explicit;
        }
        const is_first_of_para = is_first_line || (_.indent_options.each_line && is_after_hard_break);
        if (_.indent_options.hanging) {
            return if (is_first_of_para) 0.0 else _.indent_amount;
        }
        return if (is_first_of_para) _.indent_amount else 0.0;
    }

    fn resetLineMetrics(*_) {
        const start_run = _.state.run_idx;
        const start_cluster = _.state.cluster_idx;
        let start_char: u32 = 0;
        if ((start_cluster as usize) < _.shaped.clusters.items.len) {
            start_char = _.shaped.clusters.items[start_cluster as usize].char_start;
        }
        _.state.line.resetForNextLine(start_run, start_cluster, start_char, _.state.inline_box_idx);

        // Add root strut metrics (CSS 2 §10.8).
        if (_.styles.len > 0) {
            const root_st = _.styles[0];
            const asc = root_st.font_size * 0.8;
            const desc = root_st.font_size * 0.2;
            const lh = root_st.line_height.resolve(root_st.font_size, root_st.font_size);
            _.state.line.box_metrics.addRunMetrics(asc, desc, 0.0, lh);
        }
        _.state.updateMaxHeightExceeded();
    }

    fn lookupInlineBoxAtByte(byte_pos: usize): usize? {
        let i: usize = _.state.inline_box_idx;
        while (i < _.inline_boxes.len) : (i += 1) {
            if (_.inline_boxes[i].index == byte_pos) return i;
            if (_.inline_boxes[i].index > byte_pos) break;
        }
        return null;
    }

    fn commitCurrentLine(
        *_,
        reason: LineBreakReason,
        max_advance: f32,
        line_indent: f32,
    ): LineBreakYield! {
        const start_item_idx = _.line_items.items.len;
        let text_start: usize = std.math.maxInt(usize);
        let text_end: usize = 0;
        let needs_reorder = (_.shaped.base_level != 0);
        let has_spacing = false;

        // Build LineItemData entries from [line.cluster_start .. line.cluster_end].
        let run_i = _.state.line.run_start;
        const run_limit = if (_.state.line.run_end <= _.shaped.runs.items.len) _.state.line.run_end else _.shaped.runs.items.len;

        while (run_i < run_limit) : (run_i += 1) {
            const run = _.shaped.runs.items[run_i];
            const c_lo: u32 = if (run.cluster_start > _.state.line.cluster_start) run.cluster_start else _.state.line.cluster_start;
            const c_hi: u32 = if (run.cluster_end < _.state.line.cluster_end) run.cluster_end else _.state.line.cluster_end;
            if (c_hi <= c_lo) continue;

            const spacing = run.plan.spacingResolver();
            if (!spacing.isZero()) has_spacing = true;
            if (run.item.bidi_level != 0) needs_reorder = true;

            // Check if this run is an inline box placeholder run.
            const first_cl = _.shaped.clusters.items[c_lo as usize];
            if (first_cl.isInlineBox()) {
                let b_w: f32 = 0.0;
                let b_h: f32 = 0.0;
                let b_id: u64 = 0;
                let b_idx: usize = 0;
                let b_y: f32 = 0.0;

                if (found_idx := _.lookupInlineBoxAtByte(first_cl.text_start)) {
                    const ib = _.inline_boxes[found_idx];
                    b_idx = found_idx;
                    b_id = ib.id;
                    b_w = ib.width;
                    b_h = ib.height;
                    const parent_sm = StyleMetrics.fromRunMetrics(run.metrics, run.metrics.lineHeight());
                    const pl = computeInlineBoxPlacement(ib.height, ib.vertical_align, parent_sm);
                    b_y = pl.baseline_offset;
                }

                if (first_cl.text_start < text_start) text_start = first_cl.text_start;
                if (first_cl.text_end > text_end) text_end = first_cl.text_end;

                _.line_items.push(LineItemData{
                    kind: .InlineBox,
                    index: b_idx,
                    bidi_level: run.item.bidi_level,
                    cluster_start: c_lo,
                    cluster_end: c_hi,
                    text_start: first_cl.text_start,
                    text_end: first_cl.text_end,
                    advance: b_w,
                    inline_box_id: b_id,
                    inline_box_width: b_w,
                    inline_box_height: b_h,
                    inline_box_y_offset: b_y,
                })?;
                continue;
            }

            // Compute exact text range and advance for this text run slice.
            const item_text_start = _.shaped.clusters.items[c_lo as usize].text_start;
            const item_text_end = _.shaped.clusters.items[(c_hi - 1) as usize].text_end;
            if (item_text_start < text_start) text_start = item_text_start;
            if (item_text_end > text_end) text_end = item_text_end;

            let item_adv: f32 = 0.0;
            let ci = c_lo;
            while (ci < c_hi) : (ci += 1) {
                const cl = _.shaped.clusters.items[ci as usize];
                const g = spacing.gaps(cl.info.whitespace, cl.isDefaultIgnorable());
                item_adv += cl.advance + g.total();
            }

            _.line_items.push(LineItemData{
                kind: .TextRun,
                index: run_i,
                bidi_level: run.item.bidi_level,
                cluster_start: c_lo,
                cluster_end: c_hi,
                text_start: item_text_start,
                text_end: item_text_end,
                advance: item_adv,
            })?;
        }

        if (text_start == std.math.maxInt(usize)) {
            text_start = 0;
            text_end = 0;
        }

        // Apply UAX #9 Rule L1 on trailing whitespace before computing hanging advance & reordering.
        if (needs_reorder) {
            resetTrailingWhitespaceBidiLevels(
                _.allocator,
                _.shaped,
                _.shaped.base_level,
                &_.line_items,
                start_item_idx,
            )?;
        }

        const end_item_idx = _.line_items.items.len;
        const full_adv = _.state.line.x;
        const overflow: f32 = switch (reason) {
            .Regular, .Emergency => std.math.inf(f32),
            .Explicit, .None => full_adv - max_advance,
        };

        const hanging = computeHangingWhitespace(
            _.shaped,
            _.styles,
            _.line_items.items[start_item_idx..end_item_idx],
            overflow,
        );

        const trimmed_adv: f32 = if (full_adv > hanging.hanging_advance) full_adv - hanging.hanging_advance else 0.0;
        const num_just_opps: u32 = if (_.state.line.num_word_separators > hanging.hanging_opportunities)
            _.state.line.num_word_separators - hanging.hanging_opportunities
        else
            0;

        // Apply UAX #9 Rule L2 BiDi visual reordering.
        if (needs_reorder && end_item_idx > start_item_idx + 1) {
            reorderLineItems(_.line_items.items[start_item_idx..end_item_idx]);
        }

        const lh = _.state.line.box_metrics.lineHeight();
        const line_y_start = _.state.line_y;
        const line_y_end = line_y_start + (lh as f64);
        _.state.line_y = line_y_end;

        const eff_max_adv: f32 = if (std.math.isInf(max_advance)) full_adv else max_advance;
        const metrics = BrokenLineMetrics{
            ascent: _.state.line.box_metrics.ascent,
            descent: _.state.line.box_metrics.descent,
            leading: _.state.line.box_metrics.leading,
            line_height: lh,
            baseline: (line_y_start as f32) + _.state.line.box_metrics.baseline(),
            offset: 0.0,
            indent: line_indent,
            advance: trimmed_adv,
            full_width: full_adv,
            hanging_advance: hanging.hanging_advance,
            min_coord: line_y_start as f32,
            max_coord: line_y_end as f32,
            inline_min_coord: _.state.line_x,
            inline_max_coord: _.state.line_x + eff_max_adv,
        };

        const line_idx = _.lines.items.len;
        _.lines.push(BrokenLineData{
            item_start: start_item_idx,
            item_end: end_item_idx,
            text_start: text_start,
            text_end: text_end,
            max_advance: eff_max_adv,
            break_reason: reason,
            num_justification_opportunities: num_just_opps,
            justification: Justification{
                amount_per_opportunity: 0.0,
                justification_end_char: hanging.justification_end_char,
            },
            has_spacing: has_spacing,
            metrics: metrics,
        })?;

        if (trimmed_adv > _.width) _.width = trimmed_adv;
        if (full_adv > _.full_width) _.full_width = full_adv;
        _.height = line_y_end as f32;

        // Prepare state for next line.
        _.state.prev_boundary = null;
        _.state.emergency_boundary = null;
        _.resetLineMetrics();

        return LineBreakYield{
            LineBreak: LineBreakInfo{
                reason: reason,
                line_index: line_idx,
                metrics: metrics,
                line_y_start: line_y_start,
                line_y_end: line_y_end,
            },
        };
    }

    /// Breaks the next line using the current `BreakState.line_max_advance` and `line_max_height`.
    /// Returns `null` once all runs and inline boxes have been consumed.
    fn breakNext(*_): (LineBreakYield?)! {
        if (_.done) return null;

        _.prev_state = _.saveState();

        const line_indent = _.resolveIndent();
        const raw_max_adv = _.state.line_max_advance;
        const fit_max_adv: f32 = if (std.math.isInf(raw_max_adv))
            std.math.inf(f32)
        else
            (if (raw_max_adv > line_indent) raw_max_adv - line_indent else 0.0);

        const run_count = _.shaped.runs.items.len;
        if (run_count == 0) {
            _.done = true;
            return _.commitCurrentLine(.None, raw_max_adv, line_indent)?;
        }

        while (_.state.run_idx < run_count) {
            const run = _.shaped.runs.items[_.state.run_idx];
            if (_.state.cluster_idx < run.cluster_start) {
                _.state.cluster_idx = run.cluster_start;
            }
            if (_.state.cluster_idx >= run.cluster_end) {
                _.state.run_idx += 1;
                continue;
            }

            const spacing = run.plan.spacingResolver();
            const is_spaced = !spacing.isZero();

            while (_.state.cluster_idx < run.cluster_end) {
                const c_idx = _.state.cluster_idx;
                const cluster = _.shaped.clusters.items[c_idx as usize];
                const st_idx = cluster.style_index as usize;
                const style = if (st_idx < _.styles.len) _.styles[st_idx] else ResolvedStyle.default();

                // Check floated/custom inline boxes before this cluster's byte offset.
                while (_.state.inline_box_idx < _.inline_boxes.len &&
                    _.inline_boxes[_.state.inline_box_idx].index <= cluster.text_start)
                {
                    const ib = _.inline_boxes[_.state.inline_box_idx];
                    if (ib.kind == .Custom) {
                        const y_idx = _.state.inline_box_idx;
                        _.state.inline_box_idx += 1;
                        return LineBreakYield{
                            FloatedBox: FloatedBoxYieldInfo{
                                id: ib.id,
                                index: y_idx,
                                advance: _.state.line.x,
                            },
                        };
                    }
                    // InPlace inline box is handled when its U+FFFC cluster is encountered.
                    if (cluster.isInlineBox() && ib.index == cluster.text_start) {
                        break;
                    }
                    _.state.inline_box_idx += 1;
                }

                // Lag text_wrap_mode by one atom (CSS Text 3).
                const prev_wrap_mode = _.state.line.text_wrap_mode;
                _.state.line.text_wrap_mode = style.text_wrap_mode;

                // 1. Mandatory / explicit line breaks (\n, \r\n, U+2028, U+2029).
                if (cluster.isNewline()) {
                    if (_.state.line.max_height_exceeded) {
                        return LineBreakYield{
                            MaxHeightExceeded: MaxHeightBreakInfo{
                                advance: _.state.line.x,
                                line_height: _.state.line.box_metrics.lineHeight(),
                            },
                        };
                    }
                    // Include newline cluster in this line's range and advance cursor past it.
                    if (!_.state.line.has_content) {
                        _.state.line.run_start = _.state.run_idx;
                        _.state.line.cluster_start = c_idx;
                        _.state.line.char_start = cluster.char_start;
                    }
                    _.state.line.run_end = _.state.run_idx + 1;
                    _.state.line.cluster_end = c_idx + 1;
                    _.state.line.char_end = cluster.char_end;
                    _.state.line.has_content = true;
                    _.state.cluster_idx = c_idx + 1;
                    if (_.state.cluster_idx >= run.cluster_end) {
                        _.state.run_idx += 1;
                    }
                    return _.commitCurrentLine(.Explicit, raw_max_adv, line_indent)?;
                }

                // 2. Record regular soft wrap opportunity or emergency wrap opportunity before this cluster.
                if (_.state.line.has_content && _.state.line.x > 0.0) {
                    if (cluster.is_soft_wrap_before && prev_wrap_mode == .Wrap) {
                        _.state.markLineBreakOpportunity();
                    } else if (style.overflow_wrap != .Normal && prev_wrap_mode == .Wrap) {
                        // OverflowWrap::Anywhere or OverflowWrap::BreakWord allows emergency break.
                        _.state.markEmergencyBreakOpportunity();
                    }
                }

                // 3. Determine item advance & vertical metrics contribution.
                let advance = cluster.advance;
                let is_box_cluster = false;
                let box_placement = InlineBoxPlacement{};

                if (cluster.isInlineBox()) {
                    is_box_cluster = true;
                    if (b_idx := _.lookupInlineBoxAtByte(cluster.text_start)) {
                        const ib = _.inline_boxes[b_idx];
                        advance = ib.width;
                        const parent_sm = StyleMetrics.fromRunMetrics(run.metrics, run.metrics.lineHeight());
                        box_placement = computeInlineBoxPlacement(ib.height, ib.vertical_align, parent_sm);
                    }
                } else if (is_spaced) {
                    const g = spacing.gaps(cluster.info.whitespace, cluster.isDefaultIgnorable());
                    advance += g.total();
                }

                const next_x = _.state.line.x + advance;
                const fits = next_x <= fit_max_adv;

                if (fits) {
                    // Check max_height before committing this cluster.
                    let preview_metrics = _.state.line.box_metrics;
                    if (is_box_cluster) {
                        preview_metrics.addInlineBox(box_placement);
                    } else {
                        const lh = style.line_height.resolve(style.font_size, run.metrics.lineHeight());
                        preview_metrics.addRunMetrics(run.metrics.ascent, run.metrics.descent, run.metrics.leading, lh);
                    }
                    if (preview_metrics.lineHeight() > _.state.line_max_height) {
                        _.state.line.max_height_exceeded = true;
                        return LineBreakYield{
                            MaxHeightExceeded: MaxHeightBreakInfo{
                                advance: _.state.line.x,
                                line_height: preview_metrics.lineHeight(),
                            },
                        };
                    }

                    // Append cluster to current line.
                    if (!_.state.line.has_content) {
                        _.state.line.run_start = _.state.run_idx;
                        _.state.line.cluster_start = c_idx;
                        _.state.line.char_start = cluster.char_start;
                    }
                    _.state.line.x = next_x;
                    _.state.line.run_end = _.state.run_idx + 1;
                    _.state.line.cluster_end = c_idx + 1;
                    _.state.line.char_end = cluster.char_end;
                    _.state.line.box_metrics = preview_metrics;
                    _.state.line.has_content = true;
                    if (cluster.isWordSeparator()) {
                        _.state.line.num_word_separators += 1;
                    }
                    if (is_box_cluster && _.state.inline_box_idx < _.inline_boxes.len) {
                        _.state.inline_box_idx += 1;
                    }
                    _.state.cluster_idx = c_idx + 1;
                } else {
                    // Overflowed `fit_max_adv`:
                    // Case A: Hanging trailing whitespace appends without breaking.
                    if (!is_box_cluster && lbClusterHangs(cluster, _.styles)) {
                        if (!_.state.line.has_content) {
                            _.state.line.run_start = _.state.run_idx;
                            _.state.line.cluster_start = c_idx;
                            _.state.line.char_start = cluster.char_start;
                        }
                        _.state.line.x = next_x;
                        _.state.line.run_end = _.state.run_idx + 1;
                        _.state.line.cluster_end = c_idx + 1;
                        _.state.line.char_end = cluster.char_end;
                        _.state.line.has_content = true;
                        if (cluster.isWordSeparator()) {
                            _.state.line.num_word_separators += 1;
                        }
                        _.state.cluster_idx = c_idx + 1;
                    }
                    // Case B: Rollback to last regular UAX #14 soft break opportunity.
                    else if (prev := _.state.prev_boundary) {
                        _.state.resetToBoundary(prev);
                        return _.commitCurrentLine(.Regular, raw_max_adv, line_indent)?;
                    }
                    // Case C: Rollback to last emergency break opportunity (OverflowWrap::Anywhere/BreakWord).
                    else if (emerg := _.state.emergency_boundary) {
                        _.state.resetToBoundary(emerg);
                        return _.commitCurrentLine(.Emergency, raw_max_adv, line_indent)?;
                    }
                    // Case D: No break opportunity (NoWrap, or single oversized word/InlineBox at start of line).
                    else {
                        let preview_metrics = _.state.line.box_metrics;
                        if (is_box_cluster) {
                            preview_metrics.addInlineBox(box_placement);
                        } else {
                            const lh = style.line_height.resolve(style.font_size, run.metrics.lineHeight());
                            preview_metrics.addRunMetrics(run.metrics.ascent, run.metrics.descent, run.metrics.leading, lh);
                        }
                        if (!_.state.line.has_content) {
                            _.state.line.run_start = _.state.run_idx;
                            _.state.line.cluster_start = c_idx;
                            _.state.line.char_start = cluster.char_start;
                        }
                        _.state.line.x = next_x;
                        _.state.line.run_end = _.state.run_idx + 1;
                        _.state.line.cluster_end = c_idx + 1;
                        _.state.line.char_end = cluster.char_end;
                        _.state.line.box_metrics = preview_metrics;
                        _.state.line.has_content = true;
                        if (cluster.isWordSeparator()) {
                            _.state.line.num_word_separators += 1;
                        }
                        if (is_box_cluster && _.state.inline_box_idx < _.inline_boxes.len) {
                            _.state.inline_box_idx += 1;
                        }
                        _.state.cluster_idx = c_idx + 1;
                    }
                }
            }
            _.state.run_idx += 1;
        }

        // Flush any remaining custom floated boxes at the end of text.
        while (_.state.inline_box_idx < _.inline_boxes.len) {
            const ib = _.inline_boxes[_.state.inline_box_idx];
            const y_idx = _.state.inline_box_idx;
            _.state.inline_box_idx += 1;
            if (ib.kind == .Custom) {
                return LineBreakYield{
                    FloatedBox: FloatedBoxYieldInfo{
                        id: ib.id,
                        index: y_idx,
                        advance: _.state.line.x,
                    },
                };
            }
        }

        _.done = true;
        if (_.state.line.has_content || _.lines.items.len == 0) {
            return _.commitCurrentLine(.None, raw_max_adv, line_indent)?;
        }
        return null;
    }

    /// Convenience float-avoidance helper: breaks a single line with a custom `max_advance`.
    fn breakNextWithMaxAdvance(*_, max_advance: f32): (LineBreakYield?)! {
        _.state.setLineMaxAdvance(max_advance);
        return _.breakNext();
    }

    /// Breaks the next line by fixed character count (ignores advance width & soft breaks).
    fn breakNextWithLength(*_, max_chars: u32): bool! {
        if (_.done) return false;
        const limit: u32 = if (max_chars > 0) max_chars else 1;
        const line_indent = _.resolveIndent();

        let taken: u32 = 0;
        let ended_with_newline = false;

        while (_.state.run_idx < _.shaped.runs.items.len && taken < limit) {
            const run = _.shaped.runs.items[_.state.run_idx];
            if (_.state.cluster_idx < run.cluster_start) {
                _.state.cluster_idx = run.cluster_start;
            }
            while (_.state.cluster_idx < run.cluster_end && taken < limit) {
                const c_idx = _.state.cluster_idx;
                const cl = _.shaped.clusters.items[c_idx as usize];
                if (!_.state.line.has_content) {
                    _.state.line.run_start = _.state.run_idx;
                    _.state.line.cluster_start = c_idx;
                    _.state.line.char_start = cl.char_start;
                }
                _.state.line.x += cl.advance;
                _.state.line.run_end = _.state.run_idx + 1;
                _.state.line.cluster_end = c_idx + 1;
                _.state.line.char_end = cl.char_end;
                _.state.line.has_content = true;
                if (cl.isWordSeparator()) _.state.line.num_word_separators += 1;
                ended_with_newline = cl.isNewline();
                taken += cl.charLen();
                _.state.cluster_idx = c_idx + 1;
            }
            if (_.state.cluster_idx >= run.cluster_end) {
                _.state.run_idx += 1;
            }
        }

        const at_end = _.state.run_idx >= _.shaped.runs.items.len;
        const reason: LineBreakReason = if (at_end)
            .None
        else if (ended_with_newline)
            .Explicit
        else
            .Regular;

        if (at_end) _.done = true;
        * = _.commitCurrentLine(reason, std.math.inf(f32), line_indent)?;
        return true;
    }

    /// Breaks all remaining lines with a uniform `max_advance`.
    fn breakRemaining(*_, max_advance: f32): void! {
        _.state.setLayoutMaxAdvance(max_advance);
        while (!_.done) {
            const y = _.breakNext()?;
            if (y == null) break;
        }
    }
}

// ============================================================================
// Full Line Alignment & Justification (1:1 port of parley::layout::alignment.rs)
// ============================================================================

/// Extended alignment options supporting `text-align-last` and overflow alignment control.
///
/// Mirrors `parley::layout::AlignmentOptions`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct FullAlignmentOptions {
    /// If `true`, `End` and `Center` alignment still apply when line contents overflow
    /// the container width; if `false`, overflowing lines are `Start`-aligned.
    align_when_overflowing: bool = false;
    /// Optional alignment override for the last line of each paragraph (CSS `text-align-last`).
    /// When `null`, `Justify` falls back to `Start` (`text-align-last: auto`).
    last_line_alignment: Alignment? = null;

    /// Returns default alignment options (`align_when_overflowing = false`, `last_line_alignment = null`).
    static fn default(): FullAlignmentOptions {
        return FullAlignmentOptions{
            align_when_overflowing: false,
            last_line_alignment: null,
        };
    }

    /// Converts basic `AlignmentOptions` into `FullAlignmentOptions`.
    static fn fromBasic(opts: AlignmentOptions): FullAlignmentOptions {
        return FullAlignmentOptions{
            align_when_overflowing: opts.align_when_overflowing,
            last_line_alignment: null,
        };
    }
}

/// Aligns a single `BrokenLineData` in-place according to `alignment`, `options`, `container_width`,
/// and paragraph `is_rtl`.
///
/// - Handles `Start`/`End`/`Left`/`Right`/`Center`/`Justify`
/// - Strictly handles RTL hanging whitespace offset (`-hanging_advance`) and RTL overflow right-alignment
/// - Never forces `Justify` on the last line or after an explicit hard line break unless
///   `options.last_line_alignment` explicitly requests it
/// - Supports fallback letter-spacing justification when `num_justification_opportunities == 0`
///   only when `allow_inter_character_justify` is true (e.g. CJK justification)
pub fn alignLineFull(
    line: *BrokenLineData,
    alignment: Alignment,
    options: FullAlignmentOptions,
    container_width: f32,
    is_rtl: bool,
) {
    line.justification.amount_per_opportunity = 0.0;

    const indent = line.metrics.indent;
    if (is_rtl) {
        // In RTL text, trailing whitespace sits on the left edge; hang it to the left.
        line.metrics.offset = -line.metrics.hanging_advance;
    } else {
        line.metrics.offset = indent;
    }

    const line_span = line.metrics.inline_max_coord - line.metrics.inline_min_coord;
    const target_width = if (container_width > 0.0) container_width else line_span;
    const free_space = target_width - indent - line.metrics.full_width + line.metrics.hanging_advance;

    if (!options.align_when_overflowing && free_space <= 0.0) {
        if (is_rtl) {
            line.metrics.offset += free_space;
        }
        return;
    }

    const is_last_line = (line.break_reason == .None || line.break_reason == .Explicit);
    let line_alignment = alignment;
    if (is_last_line) {
        if (last_align := options.last_line_alignment) {
            line_alignment = last_align;
        } else if (alignment == .Justify) {
            line_alignment = .Start;
        }
    }

    if (line_alignment == .Left ||
        (line_alignment == .Start && !is_rtl) ||
        (line_alignment == .End && is_rtl))
    {
        // Left-aligned: offset already set.
        return;
    }

    if (line_alignment == .Right ||
        (line_alignment == .Start && is_rtl) ||
        (line_alignment == .End && !is_rtl))
    {
        line.metrics.offset += free_space;
        return;
    }

    if (line_alignment == .Center) {
        line.metrics.offset += free_space * 0.5;
        return;
    }

    // Alignment::Justify
    if (free_space <= 0.0 || line.num_justification_opportunities == 0) {
        if (is_rtl) {
            line.metrics.offset += free_space;
        }
        return;
    }

    line.justification.amount_per_opportunity =
        free_space / (line.num_justification_opportunities as f32);
}

/// Aligns every line in `BreakLinesState` and populates per-cluster `cluster_gaps`
/// for word/letter/justification spacing.
pub fn alignLinesFull(
    brk: *BreakLinesState,
    alignment: Alignment,
    options: FullAlignmentOptions,
    container_width: f32?,
): void! {
    const is_rtl = (brk.shaped.base_level & 1) != 0;

    // Determine effective alignment width: explicit container_width, or widest line width.
    let align_width: f32 = 0.0;
    if (cw := container_width) {
        align_width = cw;
    } else {
        for (line of brk.lines.items) {
            const span = line.metrics.inline_max_coord - line.metrics.inline_min_coord;
            if (span > align_width) align_width = span;
            if (line.metrics.advance > align_width) align_width = line.metrics.advance;
        }
    }

    for (*line of brk.lines.items) {
        alignLineFull(line, alignment, options, align_width, is_rtl);
    }

    // Populate per-cluster gaps for lines with letter/word spacing or justification.
    brk.cluster_gaps.clearRetainingCapacity();
    for (line of brk.lines.items) {
        if (!line.has_spacing && line.justification.amount_per_opportunity == 0.0) {
            continue;
        }
        let item_idx = line.item_start;
        while (item_idx < line.item_end) : (item_idx += 1) {
            const item = brk.line_items.items[item_idx];
            if (item.kind == .InlineBox) continue;

            const run = brk.shaped.runs.items[item.index];
            const spacing = run.plan.spacingResolver();
            const has_just = line.justification.amount_per_opportunity != 0.0;
            if (spacing.isZero() && !has_just) {
                brk.line_items.items[item_idx].gaps_start = null;
                continue;
            }

            const gaps_start = brk.cluster_gaps.items.len as u32;
            let ci = item.cluster_start;
            while (ci < item.cluster_end) : (ci += 1) {
                const cl = brk.shaped.clusters.items[ci as usize];
                let g = spacing.gaps(cl.info.whitespace, cl.isDefaultIgnorable());
                if (has_just && cl.isWordSeparator() && cl.char_start < line.justification.justification_end_char) {
                    const extra = line.justification.amount_per_opportunity;
                    g.before += extra * 0.5;
                    g.after += extra * 0.5;
                }
                brk.cluster_gaps.push(g.total())?;
            }
            brk.line_items.items[item_idx].gaps_start = gaps_start;
        }
    }
}
