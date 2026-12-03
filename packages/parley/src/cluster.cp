// Pure CP cluster, run, style metrics, and spacing resolution for parley.
// 1:1 port of parley::layout::{cluster.rs, data.rs, run.rs, style_metrics.rs, spacing.rs}.

import {
    LineHeight,
    VerticalAlign,
    InlineBox,
} from "./style.cp";

import {
    StyleRange,
    ResolvedStyle,
} from "./resolve.cp";

// ============================================================================
// Whitespace, BreakReason, Affinity, ClusterSide, ClusterPath, ClusterInfo
// ============================================================================

pub enum Whitespace {
    None,
    Space,
    NoBreakSpace,
    Tab,
    Other,
    Newline,

    fn isSpaceOrNbsp(): bool {
        return _ == .Space || _ == .NoBreakSpace;
    }

    fn isAnyWhitespace(): bool {
        return _ != .None;
    }

    fn isWordSeparator(): bool {
        return _ == .Space || _ == .NoBreakSpace;
    }
}

pub enum BreakReason {
    None,
    Regular,
    Explicit,
    Emergency,
}

pub enum ClusterSide {
    Left,
    Right,
}

pub enum Affinity {
    Downstream,
    Upstream,

    fn invert(): Affinity {
        return switch (_) {
            .Downstream => .Upstream,
            .Upstream => .Downstream,
        };
    }
}

pub struct ClusterPath {
    line_index: u32 = 0;
    run_index: u32 = 0;
    cluster_index: u32 = 0;

    static fn new(line_index: u32, run_index: u32, cluster_index: u32): ClusterPath {
        return ClusterPath{
            line_index: line_index,
            run_index: run_index,
            cluster_index: cluster_index,
        };
    }

    fn lineIndex(): usize {
        return _.line_index as usize;
    }

    fn runIndex(): usize {
        return _.run_index as usize;
    }

    fn clusterIndex(): usize {
        return _.cluster_index as usize;
    }

    fn eql(other: ClusterPath): bool {
        return _.line_index == other.line_index &&
            _.run_index == other.run_index &&
            _.cluster_index == other.cluster_index;
    }
}

pub const CLUSTER_FLAG_WORD_BOUNDARY: u16 = 1 << 0;
pub const CLUSTER_FLAG_LIGATURE_START: u16 = 1 << 1;
pub const CLUSTER_FLAG_LIGATURE_CONT: u16 = 1 << 2;
pub const CLUSTER_FLAG_PUNCTUATION: u16 = 1 << 3;
pub const CLUSTER_FLAG_EMOJI: u16 = 1 << 4;
pub const CLUSTER_FLAG_DEFAULT_IGNORABLE: u16 = 1 << 5;
pub const CLUSTER_FLAG_SOFT_LINE_BREAK: u16 = 1 << 6;
pub const CLUSTER_FLAG_HARD_LINE_BREAK: u16 = 1 << 7;
pub const CLUSTER_FLAG_INLINE_BOX: u16 = 1 << 8;

pub struct ClusterInfo {
    whitespace: Whitespace = .None;
    flags: u16 = 0;

    static fn empty(): ClusterInfo {
        return ClusterInfo{};
    }

    static fn fromCodepoint(cp: u21, is_word_boundary: bool): ClusterInfo {
        let info = ClusterInfo{};
        if (cp == '\n' || cp == '\r' || cp == 0x2028 || cp == 0x2029) {
            info.whitespace = .Newline;
            info.flags |= CLUSTER_FLAG_HARD_LINE_BREAK;
        } else if (cp == ' ') {
            info.whitespace = .Space;
        } else if (cp == 0x00A0) {
            info.whitespace = .NoBreakSpace;
        } else if (cp == '\t') {
            info.whitespace = .Tab;
        } else if (cp == 0x3000 || cp == 0x2000 || cp == 0x2002 || cp == 0x2003) {
            info.whitespace = .Other;
        } else if (cp == 0xFFFC) {
            info.flags |= CLUSTER_FLAG_INLINE_BOX;
        } else if (isAsciiPunctuation(cp)) {
            info.flags |= CLUSTER_FLAG_PUNCTUATION;
        } else if (cp >= 0x1F300 && cp <= 0x1FAFF) {
            info.flags |= CLUSTER_FLAG_EMOJI;
        } else if (cp == 0x200B || cp == 0x200C || cp == 0x200D || cp == 0xFEFF) {
            info.flags |= CLUSTER_FLAG_DEFAULT_IGNORABLE;
        }
        if (is_word_boundary) {
            info.flags |= CLUSTER_FLAG_WORD_BOUNDARY;
        }
        return info;
    }

    fn isWhitespace(): bool {
        return _.whitespace.isAnyWhitespace();
    }

    fn isSpaceOrNbsp(): bool {
        return _.whitespace.isSpaceOrNbsp();
    }

    fn isHardLineBreak(): bool {
        return _.whitespace == .Newline || (_.flags & CLUSTER_FLAG_HARD_LINE_BREAK) != 0;
    }

    fn isSoftLineBreak(): bool {
        return (_.flags & CLUSTER_FLAG_SOFT_LINE_BREAK) != 0;
    }

    fn isWordBoundary(): bool {
        return (_.flags & CLUSTER_FLAG_WORD_BOUNDARY) != 0;
    }

    fn isLigatureStart(): bool {
        return (_.flags & CLUSTER_FLAG_LIGATURE_START) != 0;
    }

    fn isLigatureContinuation(): bool {
        return (_.flags & CLUSTER_FLAG_LIGATURE_CONT) != 0;
    }

    fn isPunctuation(): bool {
        return (_.flags & CLUSTER_FLAG_PUNCTUATION) != 0;
    }

    fn isEmoji(): bool {
        return (_.flags & CLUSTER_FLAG_EMOJI) != 0;
    }

    fn isDefaultIgnorable(): bool {
        return (_.flags & CLUSTER_FLAG_DEFAULT_IGNORABLE) != 0;
    }

    fn isInlineBox(): bool {
        return (_.flags & CLUSTER_FLAG_INLINE_BOX) != 0;
    }
}

fn isAsciiPunctuation(cp: u21): bool {
    return (cp >= 0x21 && cp <= 0x2F) ||
        (cp >= 0x3A && cp <= 0x40) ||
        (cp >= 0x5B && cp <= 0x60) ||
        (cp >= 0x7B && cp <= 0x7E);
}

// ============================================================================
// RunMetrics, BoxMetrics, StyleMetrics, InlineBoxPlacement (style_metrics.rs)
// ============================================================================

pub struct RunMetrics {
    ascent: f32 = 12.0;
    descent: f32 = 4.0;
    leading: f32 = 0.0;
    x_height: f32 = 8.0;
    cap_height: f32 = 11.0;
    underline_offset: f32 = -2.0;
    underline_size: f32 = 1.0;
    strikethrough_offset: f32 = 5.0;
    strikethrough_size: f32 = 1.0;

    static fn fallback(font_size: f32): RunMetrics {
        const ascent = font_size * 0.8;
        const descent = font_size * 0.2;
        const line_gap = font_size * 0.15;
        return RunMetrics{
            ascent: ascent,
            descent: descent,
            leading: line_gap,
            x_height: ascent * 0.56,
            cap_height: ascent * 0.72,
            underline_offset: -(font_size * 0.1),
            underline_size: if (font_size * 0.06 < 1.0) 1.0 else font_size * 0.06,
            strikethrough_offset: ascent * 0.35,
            strikethrough_size: if (font_size * 0.06 < 1.0) 1.0 else font_size * 0.06,
        };
    }

    fn lineHeight(): f32 {
        return _.ascent + _.descent + _.leading;
    }

    fn resolveLineHeight(lh: LineHeight, font_size: f32, quantize: bool): f32 {
        const raw = lh.resolve(font_size, _.lineHeight());
        return if (quantize) @round(raw) else raw;
    }
}

pub struct BoxMetrics {
    ascent: f32 = 0.0;
    descent: f32 = 0.0;
    over: f32 = 0.0;
    under: f32 = 0.0;

    static fn fromFont(font: RunMetrics, line_height: f32, quantize: bool): BoxMetrics {
        const ascent = if (quantize) @round(font.ascent) else font.ascent;
        const descent = if (quantize) @round(font.descent) else font.descent;
        const half_leading = (line_height - (ascent + descent)) * 0.5;
        const over = if (quantize) ascent + @floor(half_leading) else ascent + half_leading;
        return BoxMetrics{
            ascent: ascent,
            descent: descent,
            over: over,
            under: line_height - over,
        };
    }
}

pub struct StyleMetrics {
    ascent: f32 = 0.0;
    descent: f32 = 0.0;
    leading: f32 = 0.0;
    x_height: f32 = 0.0;
    over: f32 = 0.0;
    under: f32 = 0.0;
    baseline_offset: f32 = 0.0;
    exact_baseline_offset: f32 = 0.0;
    aligned_subtree_root: u16 = 0;
    parent: u16 = 0;
    font_size: f32 = 16.0;
    underline_offset: f32 = -2.0;
    underline_size: f32 = 1.0;
    strikethrough_offset: f32 = 5.0;
    strikethrough_size: f32 = 1.0;

    static fn fromFont(font: RunMetrics, line_height: f32, font_size: f32, quantize: bool): StyleMetrics {
        const bm = BoxMetrics.fromFont(font, line_height, quantize);
        const x_h = if (font.x_height > 0.0) font.x_height else bm.ascent * 0.56;
        return StyleMetrics{
            ascent: bm.ascent,
            descent: bm.descent,
            leading: line_height - (bm.ascent + bm.descent),
            x_height: if (quantize) @round(x_h) else x_h,
            over: bm.over,
            under: bm.under,
            baseline_offset: 0.0,
            exact_baseline_offset: 0.0,
            aligned_subtree_root: 0,
            parent: 0,
            font_size: font_size,
            underline_offset: font.underline_offset,
            underline_size: font.underline_size,
            strikethrough_offset: font.strikethrough_offset,
            strikethrough_size: font.strikethrough_size,
        };
    }
}

pub fn isLineRelativeAlign(va: VerticalAlign): bool {
    return va == .Top || va == .Bottom;
}

pub fn shiftFromParent(va: VerticalAlign, over: f32, under: f32, parent: StyleMetrics): f32 {
    return switch (va) {
        .Baseline => 0.0,
        .TextTop => parent.ascent - over,
        .TextBottom => under - parent.descent,
        .Middle => (parent.x_height * 0.5) - ((over - under) * 0.5),
        .Sub => -(parent.font_size / 5.0),
        .Super => parent.font_size / 3.0,
        .Top => 0.0,
        .Bottom => 0.0,
        .Offset => |off| off,
    };
}

pub fn resolveStyleMetrics(
    allocator: std.mem.Allocator,
    styles: []const ResolvedStyle,
    quantize: bool,
    out: *std.ArrayList(StyleMetrics),
)! {
    out.clearRetainingCapacity();
    let idx: usize = 0;
    while (idx < styles.len) : (idx += 1) {
        const style = styles[idx];
        const font_metrics = RunMetrics.fallback(style.font_size);
        const lh = font_metrics.resolveLineHeight(style.line_height, style.font_size, quantize);
        let m = StyleMetrics.fromFont(font_metrics, lh, style.font_size, quantize);
        if (off := style.underline.offset) m.underline_offset = off;
        if (sz := style.underline.size) m.underline_size = sz;
        if (off := style.strikethrough.offset) m.strikethrough_offset = off;
        if (sz := style.strikethrough.size) m.strikethrough_size = sz;

        if (idx == 0) {
            m.parent = 0;
            m.baseline_offset = 0.0;
            m.exact_baseline_offset = 0.0;
            m.aligned_subtree_root = 0;
        } else {
            let parent_index: usize = style.parent as usize;
            if (parent_index >= idx) parent_index = 0;
            m.parent = @intCast(parent_index);
            const parent = out.items[parent_index];
            if (isLineRelativeAlign(style.vertical_align)) {
                m.baseline_offset = 0.0;
                m.exact_baseline_offset = 0.0;
                m.aligned_subtree_root = @intCast(idx);
            } else {
                const shift = shiftFromParent(style.vertical_align, m.over, m.under, parent);
                m.exact_baseline_offset = parent.exact_baseline_offset + shift;
                m.baseline_offset = if (quantize) @round(m.exact_baseline_offset) else m.exact_baseline_offset;
                m.aligned_subtree_root = parent.aligned_subtree_root;
            }
        }
        out.append(allocator, m)?;
    }
}

pub struct InlineBoxPlacement {
    aligned_subtree_root: u16 = 0;
    baseline_offset: f32 = 0.0;
    ascent: f32 = 0.0;
    descent: f32 = 0.0;
}

pub fn computeInlineBoxPlacement(
    box: InlineBox,
    baseline: f32?,
    parent_style: u16,
    style_metrics: []const StyleMetrics,
    quantize: bool,
): InlineBoxPlacement {
    const ascent = baseline ?? box.height;
    const descent = box.height - ascent;
    let parent = StyleMetrics{};
    const p_idx: usize = parent_style as usize;
    if (p_idx < style_metrics.len) {
        parent = style_metrics[p_idx];
    }
    const shift = shiftFromParent(box.vertical_align, ascent, descent, parent);
    const exact_offset = parent.exact_baseline_offset + shift;
    return InlineBoxPlacement{
        aligned_subtree_root: parent.aligned_subtree_root,
        baseline_offset: if (quantize) @round(exact_offset) else exact_offset,
        ascent: ascent,
        descent: descent,
    };
}

// ============================================================================
// Spacing, Gaps, Justification, SpacingResolver (spacing.rs)
// ============================================================================

pub struct Gaps {
    before: f32 = 0.0;
    after: f32 = 0.0;

    static fn zero(): Gaps {
        return Gaps{ before: 0.0, after: 0.0 };
    }

    fn total(): f32 {
        return _.before + _.after;
    }
}

pub struct Justification {
    amount_per_opportunity: f32 = 0.0;
    justification_end_cluster: u32 = std.math.maxInt(u32);

    static fn none(): Justification {
        return Justification{
            amount_per_opportunity: 0.0,
            justification_end_cluster: std.math.maxInt(u32),
        };
    }
}

pub struct SpacingResolver {
    letter_spacing: f32 = 0.0;
    word_spacing: f32 = 0.0;
    tab_size: f32 = 8.0;
    is_cursive: bool = false;
    justification: Justification = Justification.none();

    static fn new(letter_spacing: f32, word_spacing: f32, tab_size: f32, is_cursive: bool): SpacingResolver {
        if (is_cursive) {
            return SpacingResolver{
                letter_spacing: 0.0,
                word_spacing: word_spacing + letter_spacing,
                tab_size: if (tab_size > 0.0) tab_size else 8.0,
                is_cursive: true,
                justification: Justification.none(),
            };
        }
        return SpacingResolver{
            letter_spacing: letter_spacing,
            word_spacing: word_spacing,
            tab_size: if (tab_size > 0.0) tab_size else 8.0,
            is_cursive: false,
            justification: Justification.none(),
        };
    }

    fn withJustification(justification: Justification): SpacingResolver {
        return SpacingResolver{
            letter_spacing: _.letter_spacing,
            word_spacing: _.word_spacing,
            tab_size: _.tab_size,
            is_cursive: _.is_cursive,
            justification: justification,
        };
    }

    fn isZero(): bool {
        return _.letter_spacing == 0.0 && _.word_spacing == 0.0 && _.justification.amount_per_opportunity == 0.0;
    }

    fn gapsForCluster(info: ClusterInfo, cluster_global_index: u32): Gaps {
        if (info.whitespace == .Newline) {
            return Gaps.zero();
        }
        let gaps = Gaps{
            before: 0.0,
            after: if (info.isDefaultIgnorable()) 0.0 else _.letter_spacing,
        };
        if (info.whitespace.isWordSeparator()) {
            gaps.after += _.word_spacing;
            if (cluster_global_index < _.justification.justification_end_cluster) {
                gaps.after += _.justification.amount_per_opportunity;
            }
        }
        return gaps;
    }

    fn tabAdvance(current_x: f32, space_advance: f32): f32 {
        const tab_width = (space_advance + _.letter_spacing + _.word_spacing) * _.tab_size;
        if (tab_width <= 0.0) return space_advance;
        const stops = @floor(current_x / tab_width) + 1.0;
        const next_stop = stops * tab_width;
        const adv = next_stop - current_x;
        return if (adv > 0.0) adv else tab_width;
    }

    fn applyToClusters(clusters_list: *std.ArrayList(ClusterData), base_index: u32, space_advance: f32, start_x: f32): f32 {
        let clusters = clusters_list.items;
        let x = start_x;
        let i: usize = 0;
        while (i < clusters.len) : (i += 1) {
            if (clusters[i].info.whitespace == .Tab) {
                clusters[i].advance = _.tabAdvance(x, space_advance);
                clusters[i].gap_before = 0.0;
                clusters[i].gap_after = 0.0;
            } else {
                const g = _.gapsForCluster(clusters[i].info, base_index + @as(u32, @intCast(i)));
                clusters[i].gap_before = g.before;
                clusters[i].gap_after = g.after;
            }
            x += clusters[i].effectiveAdvance();
        }
        return x - start_x;
    }
}

// ============================================================================
// ClusterData, RunData, LineMetrics, LineData, ClusterLayout, Cluster
// ============================================================================

pub struct ClusterData {
    text_start: usize = 0;
    text_end: usize = 0;
    glyph_start: u32 = 0;
    glyph_end: u32 = 0;
    advance: f32 = 0.0;
    gap_before: f32 = 0.0;
    gap_after: f32 = 0.0;
    style_index: u16 = 0;
    info: ClusterInfo = ClusterInfo.empty();

    fn textRange(): StyleRange {
        return StyleRange{ start: _.text_start, end: _.text_end };
    }

    fn effectiveAdvance(): f32 {
        return _.advance + _.gap_before + _.gap_after;
    }
}

pub struct RunData {
    line_index: u32 = 0;
    run_index: u32 = 0;
    cluster_start: usize = 0;
    cluster_end: usize = 0;
    text_start: usize = 0;
    text_end: usize = 0;
    bidi_level: u8 = 0;
    font_size: f32 = 16.0;
    advance: f32 = 0.0;
    style_index: u16 = 0;
    metrics: RunMetrics = RunMetrics.fallback(16.0);

    fn isRtl(): bool {
        return (_.bidi_level & 1) != 0;
    }

    fn clusterCount(): usize {
        if (_.cluster_end <= _.cluster_start) return 0;
        return _.cluster_end - _.cluster_start;
    }

    fn textRange(): StyleRange {
        return StyleRange{ start: _.text_start, end: _.text_end };
    }

    fn logicalToVisual(logical_idx: usize): usize {
        const count = _.clusterCount();
        if (count == 0) return 0;
        const clamped = if (logical_idx >= count) count - 1 else logical_idx;
        return if (_.isRtl()) (count - 1) - clamped else clamped;
    }

    fn visualToLogical(visual_idx: usize): usize {
        return _.logicalToVisual(visual_idx);
    }
}

pub struct LineMetrics {
    ascent: f32 = 12.0;
    descent: f32 = 4.0;
    leading: f32 = 0.0;
    line_height: f32 = 16.0;
    baseline: f32 = 12.0;
    offset: f32 = 0.0;
    advance: f32 = 0.0;
    trailing_whitespace: f32 = 0.0;
    min_coord: f32 = 0.0;
    max_coord: f32 = 16.0;
    inline_min_coord: f32 = 0.0;
    inline_max_coord: f32 = 0.0;
}

pub struct LineData {
    text_start: usize = 0;
    text_end: usize = 0;
    run_start: usize = 0;
    run_end: usize = 0;
    metrics: LineMetrics = LineMetrics{},
    break_reason: BreakReason = .None;
    max_advance: f32 = 0.0;
    num_justification_opportunities: u32 = 0;

    fn runCount(): usize {
        if (_.run_end <= _.run_start) return 0;
        return _.run_end - _.run_start;
    }

    fn textRange(): StyleRange {
        return StyleRange{ start: _.text_start, end: _.text_end };
    }
}

pub struct ClusterHit {
    path: ClusterPath = ClusterPath{},
    side: ClusterSide = .Left,
}

pub struct Cluster {
    layout: *const ClusterLayout;
    path: ClusterPath;
    global_cluster_index: usize;

    fn data(): ClusterData {
        return _.layout.clusters.items[_.global_cluster_index];
    }

    fn lineData(): LineData {
        return _.layout.lines.items[_.path.lineIndex()];
    }

    fn runData(): RunData {
        const line = _.lineData();
        return _.layout.runs.items[line.run_start + _.path.runIndex()];
    }

    fn textRange(): StyleRange {
        return _.data().textRange();
    }

    fn styleIndex(): u16 {
        return _.data().style_index;
    }

    fn advance(): f32 {
        return _.data().effectiveAdvance();
    }

    fn isRtl(): bool {
        return _.runData().isRtl();
    }

    fn isWhitespace(): bool {
        return _.data().info.isWhitespace();
    }

    fn isSpaceOrNbsp(): bool {
        return _.data().info.isSpaceOrNbsp();
    }

    fn isHardLineBreak(): bool {
        return _.data().info.isHardLineBreak();
    }

    fn isSoftLineBreak(): bool {
        const line = _.lineData();
        return _.isEndOfLine() && (line.break_reason == .Regular || line.break_reason == .Emergency);
    }

    fn isWordBoundary(): bool {
        return _.data().info.isWordBoundary();
    }

    fn isLigatureStart(): bool {
        return _.data().info.isLigatureStart();
    }

    fn isLigatureContinuation(): bool {
        return _.data().info.isLigatureContinuation();
    }

    fn isPunctuation(): bool {
        return _.data().info.isPunctuation();
    }

    fn isEmoji(): bool {
        return _.data().info.isEmoji();
    }

    fn isLineLeftEndOfRun(): bool {
        const run = _.runData();
        const count = run.clusterCount();
        if (count == 0) return true;
        if (run.isRtl()) {
            return _.path.clusterIndex() + 1 == count;
        }
        return _.path.clusterIndex() == 0;
    }

    fn isLineRightEndOfRun(): bool {
        const run = _.runData();
        const count = run.clusterCount();
        if (count == 0) return true;
        if (run.isRtl()) {
            return _.path.clusterIndex() == 0;
        }
        return _.path.clusterIndex() + 1 == count;
    }

    fn isStartOfLine(): bool {
        return _.path.run_index == 0 && _.isLineLeftEndOfRun();
    }

    fn isEndOfLine(): bool {
        const line = _.lineData();
        const last_run = if (line.runCount() > 0) line.runCount() - 1 else 0;
        return _.path.runIndex() == last_run && _.isLineRightEndOfRun();
    }

    fn isLineBreak(): BreakReason? {
        if (_.isEndOfLine()) {
            return _.lineData().break_reason;
        }
        return null;
    }

    fn nextLogical(): Cluster? {
        const run = _.runData();
        const next_in_run = _.path.clusterIndex() + 1;
        if (next_in_run < run.clusterCount()) {
            return _.layout.clusterAtPath(ClusterPath.new(_.path.line_index, _.path.run_index, @intCast(next_in_run)));
        }
        const end_byte = _.textRange().end;
        if (end_byte >= _.layout.text.items.len) return null;
        return _.layout.clusterFromByteIndex(end_byte);
    }

    fn previousLogical(): Cluster? {
        if (_.path.cluster_index > 0) {
            return _.layout.clusterAtPath(ClusterPath.new(_.path.line_index, _.path.run_index, _.path.cluster_index - 1));
        }
        const start_byte = _.textRange().start;
        if (start_byte == 0) return null;
        return _.layout.clusterFromByteIndex(start_byte - 1);
    }

    fn nextVisual(): Cluster? {
        const run = _.runData();
        if (run.isRtl()) {
            if (_.path.cluster_index > 0) {
                return _.layout.clusterAtPath(ClusterPath.new(_.path.line_index, _.path.run_index, _.path.cluster_index - 1));
            }
        } else {
            if (_.path.clusterIndex() + 1 < run.clusterCount()) {
                return _.layout.clusterAtPath(ClusterPath.new(_.path.line_index, _.path.run_index, _.path.cluster_index + 1));
            }
        }
        // Advance to next run / line in visual order
        let line_idx = _.path.lineIndex();
        let run_idx = _.path.runIndex() + 1;
        while (line_idx < _.layout.lines.items.len) : (line_idx += 1) {
            const line = _.layout.lines.items[line_idx];
            while (run_idx < line.runCount()) : (run_idx += 1) {
                const r = _.layout.runs.items[line.run_start + run_idx];
                if (r.clusterCount() > 0) {
                    const logical_first = r.visualToLogical(0);
                    return _.layout.clusterAtPath(ClusterPath.new(@intCast(line_idx), @intCast(run_idx), @intCast(logical_first)));
                }
            }
            run_idx = 0;
        }
        return null;
    }

    fn previousVisual(): Cluster? {
        const run = _.runData();
        if (run.isRtl()) {
            if (_.path.clusterIndex() + 1 < run.clusterCount()) {
                return _.layout.clusterAtPath(ClusterPath.new(_.path.line_index, _.path.run_index, _.path.cluster_index + 1));
            }
        } else {
            if (_.path.cluster_index > 0) {
                return _.layout.clusterAtPath(ClusterPath.new(_.path.line_index, _.path.run_index, _.path.cluster_index - 1));
            }
        }
        // Step back to previous run / line in visual order
        let line_idx: isize = @intCast(_.path.lineIndex());
        let has_run_limit = true;
        let run_limit: usize = _.path.runIndex();
        while (line_idx >= 0) : (line_idx -= 1) {
            const line = _.layout.lines.items[@as(usize, @intCast(line_idx))];
            const upper = if (has_run_limit) run_limit else line.runCount();
            has_run_limit = false;
            if (upper > 0) {
                let r_i: usize = upper;
                while (r_i > 0) {
                    r_i -= 1;
                    const r = _.layout.runs.items[line.run_start + r_i];
                    const cnt = r.clusterCount();
                    if (cnt > 0) {
                        const logical_last = r.visualToLogical(cnt - 1);
                        return _.layout.clusterAtPath(ClusterPath.new(@intCast(line_idx), @intCast(r_i), @intCast(logical_last)));
                    }
                }
            }
        }
        return null;
    }

    fn nextLogicalWord(): Cluster? {
        let cur = _;
        while (nxt := cur.nextLogical()) {
            if (nxt.isWordBoundary()) return nxt;
            cur = nxt;
        }
        return null;
    }

    fn previousLogicalWord(): Cluster? {
        let cur = _;
        while (prev := cur.previousLogical()) {
            if (prev.isWordBoundary()) return prev;
            cur = prev;
        }
        return null;
    }

    fn nextVisualWord(): Cluster? {
        let cur = _;
        while (nxt := cur.nextVisual()) {
            if (nxt.isWordBoundary()) return nxt;
            cur = nxt;
        }
        return null;
    }

    fn previousVisualWord(): Cluster? {
        let cur = _;
        while (prev := cur.previousVisual()) {
            if (prev.isWordBoundary()) return prev;
            cur = prev;
        }
        return null;
    }

    fn visualOffset(): f32 {
        const line = _.lineData();
        let offset = line.metrics.offset + line.metrics.inline_min_coord;
        let r_i: usize = 0;
        while (r_i <= _.path.runIndex()) : (r_i += 1) {
            const r = _.layout.runs.items[line.run_start + r_i];
            if (r_i < _.path.runIndex()) {
                offset += r.advance;
            } else {
                const count = r.clusterCount();
                let v_i: usize = 0;
                while (v_i < count) : (v_i += 1) {
                    const log_i = r.visualToLogical(v_i);
                    if (log_i == _.path.clusterIndex()) break;
                    offset += _.layout.clusters.items[r.cluster_start + log_i].effectiveAdvance();
                }
            }
        }
        return offset;
    }
}

pub struct ClusterLayout {
    text: std.ArrayList(u8) = .empty;
    lines: std.ArrayList(LineData) = .empty;
    runs: std.ArrayList(RunData) = .empty;
    clusters: std.ArrayList(ClusterData) = .empty;
    styles: std.ArrayList(ResolvedStyle) = .empty;
    style_metrics: std.ArrayList(StyleMetrics) = .empty;
    width: f32 = 0.0;
    height: f32 = 0.0;
    is_rtl: bool = false;

    static fn init(): ClusterLayout {
        return ClusterLayout{};
    }

    fn deinit(*_, allocator: std.mem.Allocator) {
        _.text.deinit(allocator);
        _.lines.deinit(allocator);
        _.runs.deinit(allocator);
        _.clusters.deinit(allocator);
        _.styles.deinit(allocator);
        _.style_metrics.deinit(allocator);
    }

    fn clear(*_) {
        _.text.clearRetainingCapacity();
        _.lines.clearRetainingCapacity();
        _.runs.clearRetainingCapacity();
        _.clusters.clearRetainingCapacity();
        _.styles.clearRetainingCapacity();
        _.style_metrics.clearRetainingCapacity();
        _.width = 0.0;
        _.height = 0.0;
    }

    fn lineCount(): usize {
        return _.lines.items.len;
    }

    fn clusterAtPath(path: ClusterPath): Cluster? {
        if (path.lineIndex() >= _.lines.items.len) return null;
        const line = _.lines.items[path.lineIndex()];
        if (path.runIndex() >= line.runCount()) return null;
        const run = _.runs.items[line.run_start + path.runIndex()];
        if (path.clusterIndex() >= run.clusterCount()) return null;
        return Cluster{
            layout: _,
            path: path,
            global_cluster_index: run.cluster_start + path.clusterIndex(),
        };
    }

    fn lineIndexForByteIndex(byte_index: usize): usize? {
        if (_.lines.items.len == 0) return null;
        let i: usize = 0;
        while (i < _.lines.items.len) : (i += 1) {
            const line = _.lines.items[i];
            if (byte_index >= line.text_start && byte_index < line.text_end) {
                return i;
            }
        }
        return null;
    }

    fn lineIndexForOffset(y: f32): usize? {
        if (_.lines.items.len == 0) return null;
        let i: usize = 0;
        while (i < _.lines.items.len) : (i += 1) {
            const m = _.lines.items[i].metrics;
            if (y >= m.min_coord && y <= m.max_coord) {
                return i;
            }
        }
        if (y < _.lines.items[0].metrics.min_coord) return 0;
        return _.lines.items.len - 1;
    }

    fn clusterFromByteIndex(byte_index: usize): Cluster? {
        let line_idx: usize = 0;
        if (li := _.lineIndexForByteIndex(byte_index)) {
            line_idx = li;
        } else {
            return null;
        }
        const line = _.lines.items[line_idx];
        let r_i: usize = 0;
        while (r_i < line.runCount()) : (r_i += 1) {
            const run = _.runs.items[line.run_start + r_i];
            if (byte_index >= run.text_start && byte_index < run.text_end) {
                let c_i: usize = 0;
                const count = run.clusterCount();
                while (c_i < count) : (c_i += 1) {
                    const c = _.clusters.items[run.cluster_start + c_i];
                    if (byte_index >= c.text_start && byte_index < c.text_end) {
                        return Cluster{
                            layout: _,
                            path: ClusterPath.new(@intCast(line_idx), @intCast(r_i), @intCast(c_i)),
                            global_cluster_index: run.cluster_start + c_i,
                        };
                    }
                }
            }
        }
        return null;
    }

    fn clusterFromPoint(x: f32, y: f32): ClusterHit? {
        return _.clusterFromPointImpl(x, y, false);
    }

    fn clusterFromPointExact(x: f32, y: f32): ClusterHit? {
        return _.clusterFromPointImpl(x, y, true);
    }

    fn clusterFromPointImpl(x: f32, y: f32, exact: bool): ClusterHit? {
        if (_.lines.items.len == 0) return null;
        let line_idx: usize = 0;
        if (exact) {
            let found_line: usize? = null;
            let i: usize = 0;
            while (i < _.lines.items.len) : (i += 1) {
                const m = _.lines.items[i].metrics;
                if (y >= m.min_coord && y <= m.max_coord) {
                    found_line = i;
                    break;
                }
            }
            if (fl := found_line) {
                line_idx = fl;
            } else {
                return null;
            }
        } else {
            if (fl := _.lineIndexForOffset(y)) {
                line_idx = fl;
            } else {
                return null;
            }
        }

        const line = _.lines.items[line_idx];
        const run_count = line.runCount();
        if (run_count == 0) return null;
        const last_run_index = run_count - 1;
        let offset = line.metrics.offset + line.metrics.inline_min_coord;

        let r_i: usize = 0;
        while (r_i < run_count) : (r_i += 1) {
            const is_last_run = (r_i == last_run_index);
            const run = _.runs.items[line.run_start + r_i];
            if (x > offset + run.advance && (exact || !is_last_run)) {
                offset += run.advance;
                continue;
            }
            const count = run.clusterCount();
            let v_i: usize = 0;
            while (v_i < count) : (v_i += 1) {
                const log_i = run.visualToLogical(v_i);
                const is_last_cluster = is_last_run && (v_i + 1 == count);
                const c = _.clusters.items[run.cluster_start + log_i];
                const adv = c.effectiveAdvance();
                const edge = offset;
                offset += adv;
                if (x > offset && (exact || !is_last_cluster)) {
                    continue;
                }
                if (x < edge && exact) {
                    continue;
                }
                const side: ClusterSide = if (x <= edge + adv * 0.5) .Left else .Right;
                return ClusterHit{
                    path: ClusterPath.new(@intCast(line_idx), @intCast(r_i), @intCast(log_i)),
                    side: side,
                };
            }
        }

        if (y <= 0.0 && !exact) {
            const first_run = _.runs.items[line.run_start];
            if (first_run.clusterCount() > 0) {
                return ClusterHit{
                    path: ClusterPath.new(@intCast(line_idx), 0, 0),
                    side: .Left,
                };
            }
        }
        return null;
    }

    // Convenience plain-text layout builder (monospace/proportional approximate advance)
    // so Cluster & PlainEditor can operate standalone with full multi-line metrics.
    fn buildFromPlainText(
        *_,
        allocator: std.mem.Allocator,
        source: string,
        font_size: f32,
        max_advance: f32?,
        spacing: SpacingResolver,
    )! {
        _.clear();
        _.text.appendSlice(allocator, source)?;

        let root_style = ResolvedStyle.default();
        root_style.font_size = font_size;
        _.styles.append(allocator, root_style)?;
        resolveStyleMetrics(allocator, _.styles.items, false, &_.style_metrics)?;

        const run_metrics = RunMetrics.fallback(font_size);
        const lh = run_metrics.lineHeight();
        const char_adv = font_size * 0.6;
        const space_adv = font_size * 0.35;

        let line_y: f32 = 0.0;
        let pos: usize = 0;
        let line_idx: u32 = 0;
        let prev_is_word = false;

        // Always emit at least one line (even for empty text)
        while (true) {
            const line_text_start = pos;
            const run_start = _.runs.items.len;
            const cluster_start = _.clusters.items.len;
            let line_x: f32 = 0.0;
            let break_reason: BreakReason = .None;
            let broke_explicit = false;

            while (pos < source.len) {
                const b0 = source[pos];
                const seq_len: usize = if (b0 < 0x80) 1 else if ((b0 & 0xE0) == 0xC0) 2 else if ((b0 & 0xF0) == 0xE0) 3 else if ((b0 & 0xF8) == 0xF0) 4 else 1;
                const next_pos = if (pos + seq_len <= source.len) pos + seq_len else source.len;
                const cp: u21 = if (seq_len == 1) (b0 as u21) else (std.unicode.utf8Decode(source[pos..next_pos]) catch 0xFFFD);

                const is_word_char = (cp >= 'A' && cp <= 'Z') || (cp >= 'a' && cp <= 'z') || (cp >= '0' && cp <= '9') || cp == '_' || cp >= 0x80;
                const is_boundary = (pos == 0) || (is_word_char != prev_is_word);
                prev_is_word = is_word_char;

                const info = ClusterInfo.fromCodepoint(cp, is_boundary);
                let adv: f32 = if (cp == '\n' || cp == '\r') 0.0 else if (cp == ' ') space_adv else if (cp == '\t') spacing.tabAdvance(line_x, space_adv) else if (cp >= 0x3000) font_size else char_adv;
                const g = spacing.gapsForCluster(info, @intCast(_.clusters.items.len));
                const eff = adv + g.total();

                if (limit := max_advance) {
                    if (_.clusters.items.len > cluster_start && line_x + eff > limit && !info.isHardLineBreak()) {
                        break_reason = .Regular;
                        break;
                    }
                }

                _.clusters.append(allocator, ClusterData{
                    text_start: pos,
                    text_end: next_pos,
                    glyph_start: @intCast(_.clusters.items.len),
                    glyph_end: @intCast(_.clusters.items.len + 1),
                    advance: adv,
                    gap_before: g.before,
                    gap_after: g.after,
                    style_index: 0,
                    info: info,
                })?;

                line_x += eff;
                pos = next_pos;

                if (info.isHardLineBreak()) {
                    break_reason = .Explicit;
                    broke_explicit = true;
                    break;
                }
            }

            const cluster_end = _.clusters.items.len;
            if (cluster_end > cluster_start) {
                _.runs.append(allocator, RunData{
                    line_index: line_idx,
                    run_index: 0,
                    cluster_start: cluster_start,
                    cluster_end: cluster_end,
                    text_start: line_text_start,
                    text_end: pos,
                    bidi_level: 0,
                    font_size: font_size,
                    advance: line_x,
                    style_index: 0,
                    metrics: run_metrics,
                })?;
            }

            const lm = LineMetrics{
                ascent: run_metrics.ascent,
                descent: run_metrics.descent,
                leading: run_metrics.leading,
                line_height: lh,
                baseline: line_y + run_metrics.ascent,
                offset: 0.0,
                advance: line_x,
                trailing_whitespace: 0.0,
                min_coord: line_y,
                max_coord: line_y + lh,
                inline_min_coord: 0.0,
                inline_max_coord: line_x,
            };

            _.lines.append(allocator, LineData{
                text_start: line_text_start,
                text_end: pos,
                run_start: run_start,
                run_end: _.runs.items.len,
                metrics: lm,
                break_reason: break_reason,
                max_advance: line_x,
                num_justification_opportunities: 0,
            })?;

            if (line_x > _.width) _.width = line_x;
            line_y += lh;
            line_idx += 1;

            if (pos >= source.len) {
                if (broke_explicit) {
                    // Trailing empty line after explicit newline
                    const empty_lm = LineMetrics{
                        ascent: run_metrics.ascent,
                        descent: run_metrics.descent,
                        leading: run_metrics.leading,
                        line_height: lh,
                        baseline: line_y + run_metrics.ascent,
                        offset: 0.0,
                        advance: 0.0,
                        trailing_whitespace: 0.0,
                        min_coord: line_y,
                        max_coord: line_y + lh,
                        inline_min_coord: 0.0,
                        inline_max_coord: 0.0,
                    };
                    _.lines.append(allocator, LineData{
                        text_start: pos,
                        text_end: pos,
                        run_start: _.runs.items.len,
                        run_end: _.runs.items.len,
                        metrics: empty_lm,
                        break_reason: .None,
                        max_advance: 0.0,
                        num_justification_opportunities: 0,
                    })?;
                    line_y += lh;
                }
                break;
            }
        }
        _.height = line_y;
    }
}
