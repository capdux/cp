// Source: Absorbed from /data/dev/capsurf/vendor/taffy/src/compute/grid/ | Synced: 2026-12-03
// Pure CP CSS Grid layout algorithm: repeat(count/auto-fill/auto-fit), minmax, sparse/dense auto-placement,
// negative grid lines, ascending-span intrinsic track distribution, iterative fr solving, and track/cell alignment.

import {
    Point,
    Size,
    Rect,
    Line,
    AvailableSpace,
    Layout,
    f32Max,
    f32Min,
    f32Clamp,
    rectHorizontalSum,
    rectVerticalSum,
} from "./geometry.cp";
import {
    Display,
    Position,
    JustifyContent,
    AlignItems,
    AlignContent,
    TrackSizingKind,
    TrackSizingFunction,
    GridPlacement,
    GridTemplateArea,
    NamedGridLine,
    GridAutoFlow,
    Style,
    resolveAlignSelf,
    resolveRectLp,
    resolveRectLpa,
} from "./style.cp";
import {
    NodeId,
    RunMode,
    SizingMode,
    LayoutInput,
    LayoutOutput,
    TaffyStore,
    ComputeChildFn,
    resolveScrollbarGutter,
    applyAspectRatioToSize,
    resolveNodeExplicitSize,
    resolveNodeMinSize,
    resolveNodeMaxSize,
    markHiddenSubtree,
    layoutAbsoluteChildren,
} from "./store.cp";

const INF_TRACK: f32 = 1.0e30;

struct GridItem {
    node: NodeId = 0;
    col_start: usize = 0;
    col_end: usize = 1;
    row_start: usize = 0;
    row_end: usize = 1;
    has_col: bool = false;
    has_row: bool = false;
    col_span: usize = 1;
    row_span: usize = 1;
    margin: Rect<f32> = Rect<f32>{ left: 0.0, right: 0.0, top: 0.0, bottom: 0.0 };
    pb_w: f32 = 0.0;
    pb_h: f32 = 0.0;
    exp_w: f32? = null;
    exp_h: f32? = null;
    min_w: f32? = null;
    max_w: f32? = null;
    min_h: f32? = null;
    max_h: f32? = null;
    justify_self: AlignItems = .Stretch;
    align_self: AlignItems = .Stretch;
    baseline: f32 = 0.0;
    measured_h: f32 = 0.0;
    has_baseline_measured: bool = false;
}

struct GridTrack {
    func: TrackSizingFunction = TrackSizingFunction.auto();
    base_size: f32 = 0.0;
    growth_limit: f32 = INF_TRACK;
    offset: f32 = 0.0;
    is_auto_fit: bool = false;
    is_collapsed: bool = false;
    frozen: bool = false;
}

struct ExpandedTracks {
    tracks: []GridTrack = [];
    len: usize = 0;
}

fn resolveDefiniteTrackSize(kind: TrackSizingKind, val: f32, container_inner: f32?): f32? {
    if (kind == .Length) {
        return f32Max(0.0, val);
    }
    if (kind == .Percent) {
        if (ci := container_inner) {
            return f32Max(0.0, ci * val);
        }
        return null;
    }
    return null;
}

fn autoRepeatTrackMinContribution(tf: TrackSizingFunction, container_inner: f32?): f32 {
    if (tf.kind == .Length) {
        return f32Max(0.0, tf.value);
    }
    if (tf.kind == .Percent) {
        if (ci := container_inner) {
            return f32Max(0.0, ci * tf.value);
        }
        return 0.0;
    }
    if (tf.kind == .MinMax) {
        if (v := resolveDefiniteTrackSize(tf.min_kind, tf.min_value, container_inner)) {
            return v;
        }
        if (v := resolveDefiniteTrackSize(tf.max_kind, tf.max_value, container_inner)) {
            return v;
        }
    }
    return 0.0;
}

fn initGridTrack(tf: TrackSizingFunction, container_inner: f32?, is_auto_fit: bool): GridTrack {
    let base: f32 = 0.0;
    let limit: f32 = INF_TRACK;
    switch (tf.kind) {
        .Length => {
            base = f32Max(0.0, tf.value);
            limit = base;
        }
        .Percent => {
            if (ci := container_inner) {
                base = f32Max(0.0, ci * tf.value);
                limit = base;
            }
        }
        .MinMax => {
            if (min_v := resolveDefiniteTrackSize(tf.min_kind, tf.min_value, container_inner)) {
                base = min_v;
            }
            if (max_v := resolveDefiniteTrackSize(tf.max_kind, tf.max_value, container_inner)) {
                limit = f32Max(base, max_v);
            }
        }
        else => {}
    }
    return GridTrack{
        func: tf,
        base_size: base,
        growth_limit: limit,
        offset: 0.0,
        is_auto_fit: is_auto_fit,
        is_collapsed: false,
        frozen: false,
    };
}

fn computeAutoRepeatCount(
    template: []const TrackSizingFunction,
    auto_idx: usize,
    avail_inner: f32?,
    gap: f32
): usize {
    const avail = avail_inner orelse return 1;
    let non_auto_sum: f32 = 0.0;
    let non_auto_count: usize = 0;

    let i: usize = 0;
    while (i < template.len) {
        if (i != auto_idx) {
            const tf = template[i];
            if (tf.kind == .RepeatCount) {
                const reps: usize = if (tf.repeat_count > 0) (tf.repeat_count as usize) else 1;
                if (tf.repeat_tracks.len > 0) {
                    let j: usize = 0;
                    while (j < tf.repeat_tracks.len) {
                        non_auto_sum += autoRepeatTrackMinContribution(tf.repeat_tracks[j], avail_inner) * (reps as f32);
                        j += 1;
                    }
                    non_auto_count += tf.repeat_tracks.len * reps;
                } else {
                    non_auto_sum += autoRepeatTrackMinContribution(tf.inlineRepeatedTrack(), avail_inner) * (reps as f32);
                    non_auto_count += reps;
                }
            } else if (!tf.isRepeat()) {
                non_auto_sum += autoRepeatTrackMinContribution(tf, avail_inner);
                non_auto_count += 1;
            }
        }
        i += 1;
    }

    const rep_tf = template[auto_idx];
    let rep_sum: f32 = 0.0;
    let rep_len: usize = 0;
    if (rep_tf.repeat_tracks.len > 0) {
        rep_len = rep_tf.repeat_tracks.len;
        let j: usize = 0;
        while (j < rep_len) {
            rep_sum += autoRepeatTrackMinContribution(rep_tf.repeat_tracks[j], avail_inner);
            j += 1;
        }
    } else {
        rep_len = 1;
        rep_sum = autoRepeatTrackMinContribution(rep_tf.inlineRepeatedTrack(), avail_inner);
    }

    const unit_size = rep_sum + (rep_len as f32) * gap;
    if (unit_size <= 0.0001) {
        return 1;
    }

    const avail_for_rep = avail - non_auto_sum - (non_auto_count as f32) * gap;
    if (avail_for_rep <= 0.0) {
        return 1;
    }
    const raw_count = ((avail_for_rep + gap) / unit_size);
    if (raw_count < 1.0) {
        return 1;
    }
    let count = raw_count as usize;
    if (count < 1) {
        count = 1;
    }
    if (count > 256) {
        count = 256;
    }
    return count;
}

fn expandTemplateTracks(
    allocator: std.mem.Allocator,
    template: []const TrackSizingFunction,
    container_inner: f32?,
    avail_for_repeat: f32?,
    gap: f32
): ExpandedTracks {
    if (template.len == 0) {
        return ExpandedTracks{ tracks: [], len: 0 };
    }

    // First pass: calculate total expanded track count
    let total: usize = 0;
    let i: usize = 0;
    while (i < template.len) {
        const tf = template[i];
        if (tf.kind == .RepeatCount) {
            const reps: usize = if (tf.repeat_count > 0) (tf.repeat_count as usize) else 1;
            const unit_len: usize = if (tf.repeat_tracks.len > 0) tf.repeat_tracks.len else 1;
            total += reps * unit_len;
        } else if (tf.kind == .RepeatAutoFill || tf.kind == .RepeatAutoFit) {
            const reps = computeAutoRepeatCount(template, i, avail_for_repeat, gap);
            const unit_len: usize = if (tf.repeat_tracks.len > 0) tf.repeat_tracks.len else 1;
            total += reps * unit_len;
        } else {
            total += 1;
        }
        i += 1;
    }

    if (total == 0) {
        return ExpandedTracks{ tracks: [], len: 0 };
    }

    let out = allocator.alloc(GridTrack, total) catch return ExpandedTracks{ tracks: [], len: 0 };
    let pos: usize = 0;
    i = 0;
    while (i < template.len) {
        const tf = template[i];
        if (tf.kind == .RepeatCount) {
            const reps: usize = if (tf.repeat_count > 0) (tf.repeat_count as usize) else 1;
            let r: usize = 0;
            while (r < reps) {
                if (tf.repeat_tracks.len > 0) {
                    let j: usize = 0;
                    while (j < tf.repeat_tracks.len) {
                        out[pos] = initGridTrack(tf.repeat_tracks[j], container_inner, false);
                        pos += 1;
                        j += 1;
                    }
                } else {
                    out[pos] = initGridTrack(tf.inlineRepeatedTrack(), container_inner, false);
                    pos += 1;
                }
                r += 1;
            }
        } else if (tf.kind == .RepeatAutoFill || tf.kind == .RepeatAutoFit) {
            const is_fit = tf.kind == .RepeatAutoFit;
            const reps = computeAutoRepeatCount(template, i, avail_for_repeat, gap);
            let r: usize = 0;
            while (r < reps) {
                if (tf.repeat_tracks.len > 0) {
                    let j: usize = 0;
                    while (j < tf.repeat_tracks.len) {
                        out[pos] = initGridTrack(tf.repeat_tracks[j], container_inner, is_fit);
                        pos += 1;
                        j += 1;
                    }
                } else {
                    out[pos] = initGridTrack(tf.inlineRepeatedTrack(), container_inner, is_fit);
                    pos += 1;
                }
                r += 1;
            }
        } else {
            out[pos] = initGridTrack(tf, container_inner, false);
            pos += 1;
        }
        i += 1;
    }

    return ExpandedTracks{ tracks: out, len: pos };
}

fn strEq(a: string, b: string): bool {
    if (a.len != b.len) {
        return false;
    }
    let i: usize = 0;
    while (i < a.len) {
        if (a[i] != b[i]) {
            return false;
        }
        i += 1;
    }
    return true;
}

fn strMatchesWithSuffix(full: string, base: string, suffix: string): bool {
    if (full.len != base.len + suffix.len) {
        return false;
    }
    let i: usize = 0;
    while (i < base.len) {
        if (full[i] != base[i]) {
            return false;
        }
        i += 1;
    }
    let j: usize = 0;
    while (j < suffix.len) {
        if (full[base.len + j] != suffix[j]) {
            return false;
        }
        j += 1;
    }
    return true;
}

fn isDotCell(tok: string): bool {
    if (tok.len == 0) {
        return true;
    }
    let i: usize = 0;
    while (i < tok.len) {
        if (tok[i] != '.') {
            return false;
        }
        i += 1;
    }
    return true;
}

fn isSpaceByte(b: u8): bool {
    return b == ' ' || b == '\t' || b == '\r' || b == '\n';
}

struct ParsedTemplateAreas {
    areas: []GridTemplateArea = [];
    len: usize = 0;
    row_count: usize = 0;
    col_count: usize = 0;
}

fn parseAreaRowInto(
    row_str: string,
    row_idx: usize,
    areas_buf: *[]GridTemplateArea,
    areas_len: *usize,
    max_cols: *usize
) {
    let pos: usize = 0;
    let col_idx: usize = 0;
    while (pos < row_str.len) {
        while (pos < row_str.len && isSpaceByte(row_str[pos])) {
            pos += 1;
        }
        if (pos >= row_str.len) {
            break;
        }
        const start = pos;
        while (pos < row_str.len && !isSpaceByte(row_str[pos])) {
            pos += 1;
        }
        const tok = row_str[start..pos];
        if (!isDotCell(tok)) {
            let found = false;
            let ai: usize = 0;
            while (ai < areas_len.*) {
                if (strEq(areas_buf[ai].name, tok)) {
                    const r1: u16 = (row_idx + 1) as u16;
                    const r2: u16 = (row_idx + 2) as u16;
                    const c1: u16 = (col_idx + 1) as u16;
                    const c2: u16 = (col_idx + 2) as u16;
                    if (r1 < areas_buf[ai].row_start) {
                        areas_buf[ai].row_start = r1;
                    }
                    if (r2 > areas_buf[ai].row_end) {
                        areas_buf[ai].row_end = r2;
                    }
                    if (c1 < areas_buf[ai].column_start) {
                        areas_buf[ai].column_start = c1;
                    }
                    if (c2 > areas_buf[ai].column_end) {
                        areas_buf[ai].column_end = c2;
                    }
                    found = true;
                    break;
                }
                ai += 1;
            }
            if (!found && areas_len.* < areas_buf.len) {
                areas_buf[areas_len.*] = GridTemplateArea{
                    name: tok,
                    row_start: (row_idx + 1) as u16,
                    row_end: (row_idx + 2) as u16,
                    column_start: (col_idx + 1) as u16,
                    column_end: (col_idx + 2) as u16,
                };
                areas_len.* += 1;
            }
        }
        col_idx += 1;
    }
    if (col_idx > max_cols.*) {
        max_cols.* = col_idx;
    }
}

pub fn parseGridTemplateAreas(allocator: std.mem.Allocator, area_rows: []const string): []GridTemplateArea {
    const parsed = parseGridTemplateAreasDetailed(allocator, area_rows);
    if (parsed.len == 0) {
        if (parsed.areas.len > 0) {
            allocator.free(parsed.areas);
        }
        return [];
    }
    return parsed.areas[0..parsed.len];
}

fn parseGridTemplateAreasDetailed(allocator: std.mem.Allocator, area_rows: []const string): ParsedTemplateAreas {
    if (area_rows.len == 0) {
        return ParsedTemplateAreas{};
    }
    // Count upper bound of tokens across all rows
    let cap: usize = 16;
    let ri: usize = 0;
    while (ri < area_rows.len) {
        cap += area_rows[ri].len / 2 + 1;
        ri += 1;
    }
    let buf = allocator.alloc(GridTemplateArea, cap) catch return ParsedTemplateAreas{};
    let len: usize = 0;
    let row_count: usize = 0;
    let col_count: usize = 0;

    ri = 0;
    while (ri < area_rows.len) {
        const s = area_rows[ri];
        let has_quote = false;
        let qi: usize = 0;
        while (qi < s.len) {
            if (s[qi] == '"') {
                has_quote = true;
                break;
            }
            qi += 1;
        }
        if (has_quote) {
            let p: usize = 0;
            while (p < s.len) {
                while (p < s.len && s[p] != '"') {
                    p += 1;
                }
                if (p >= s.len) {
                    break;
                }
                p += 1;
                const q_start = p;
                while (p < s.len && s[p] != '"') {
                    p += 1;
                }
                const sub = s[q_start..p];
                parseAreaRowInto(sub, row_count, buf, *len, *col_count);
                row_count += 1;
                if (p < s.len) {
                    p += 1;
                }
            }
        } else {
            parseAreaRowInto(s, row_count, buf, *len, *col_count);
            row_count += 1;
        }
        ri += 1;
    }

    return ParsedTemplateAreas{
        areas: buf,
        len: len,
        row_count: row_count,
        col_count: col_count,
    };
}

fn findNamedArea(areas: []const GridTemplateArea, area_name: string): GridTemplateArea? {
    if (area_name.len == 0) {
        return null;
    }
    let i: usize = 0;
    while (i < areas.len) {
        if (strEq(areas[i].name, area_name)) {
            return areas[i];
        }
        i += 1;
    }
    return null;
}

fn collectMatchingLineIndex(
    name: string,
    nth: i16,
    named_lines: []const NamedGridLine,
    areas: []const GridTemplateArea,
    is_col: bool,
    is_end: bool
): usize? {
    let matches_buf: [64]usize = undefined;
    let mlen: usize = 0;

    // 1. Explicit named grid lines
    let i: usize = 0;
    while (i < named_lines.len && mlen < 64) {
        if (strEq(named_lines[i].name, name) && named_lines[i].line >= 1) {
            matches_buf[mlen] = (named_lines[i].line - 1) as usize;
            mlen += 1;
        }
        i += 1;
    }

    // 2. Implicit <area>-start / <area>-end (and direct <area> shorthand) from grid-template-areas
    i = 0;
    while (i < areas.len && mlen < 64) {
        const a_start: usize = if (is_col) ((areas[i].column_start - 1) as usize) else ((areas[i].row_start - 1) as usize);
        const a_end: usize = if (is_col) ((areas[i].column_end - 1) as usize) else ((areas[i].row_end - 1) as usize);
        if (strMatchesWithSuffix(name, areas[i].name, "-start")) {
            matches_buf[mlen] = a_start;
            mlen += 1;
        } else if (strMatchesWithSuffix(name, areas[i].name, "-end")) {
            matches_buf[mlen] = a_end;
            mlen += 1;
        } else if (strEq(name, areas[i].name)) {
            matches_buf[mlen] = if (is_end) a_end else a_start;
            mlen += 1;
        }
        i += 1;
    }

    if (mlen == 0) {
        return null;
    }

    // Sort matching 0-based line indices ascending (insertion sort)
    let si: usize = 1;
    while (si < mlen) {
        const key = matches_buf[si];
        let sj = si;
        while (sj > 0 && matches_buf[sj - 1] > key) {
            matches_buf[sj] = matches_buf[sj - 1];
            sj -= 1;
        }
        matches_buf[sj] = key;
        si += 1;
    }

    if (nth > 0) {
        const idx = (nth - 1) as usize;
        if (idx < mlen) {
            return matches_buf[idx];
        }
        return matches_buf[mlen - 1] + (idx - (mlen - 1));
    }
    if (nth < 0) {
        const back = (-nth) as usize;
        if (back <= mlen) {
            return matches_buf[mlen - back];
        }
        return 0;
    }
    return matches_buf[0];
}

fn resolveExplicitLineWithNames(
    p: GridPlacement,
    explicit_count: usize,
    named_lines: []const NamedGridLine,
    areas: []const GridTemplateArea,
    is_col: bool,
    is_end: bool
): usize? {
    if (p.isLine()) {
        const raw = p.value;
        if (raw > 0) {
            return (raw - 1) as usize;
        }
        if (raw < 0) {
            const lines_total: i32 = (explicit_count as i32) + 1;
            const resolved: i32 = lines_total + (raw as i32);
            if (resolved >= 0) {
                return resolved as usize;
            }
            return 0;
        }
        return 0;
    }
    if (p.isNamedLine()) {
        return collectMatchingLineIndex(p.name, p.value, named_lines, areas, is_col, is_end);
    }
    return null;
}

fn resolveNamedSpanForward(
    start_line: usize,
    p: GridPlacement,
    named_lines: []const NamedGridLine,
    areas: []const GridTemplateArea,
    is_col: bool
): usize {
    const count: usize = if (p.value > 0) (p.value as usize) else 1;
    let found: usize = 0;
    let best: usize = start_line + count;

    // Collect all candidate lines strictly greater than start_line
    let cands: [64]usize = undefined;
    let clen: usize = 0;
    let i: usize = 0;
    while (i < named_lines.len && clen < 64) {
        if (strEq(named_lines[i].name, p.name) && named_lines[i].line >= 1) {
            const l = (named_lines[i].line - 1) as usize;
            if (l > start_line) {
                cands[clen] = l;
                clen += 1;
            }
        }
        i += 1;
    }
    i = 0;
    while (i < areas.len && clen < 64) {
        const a_start: usize = if (is_col) ((areas[i].column_start - 1) as usize) else ((areas[i].row_start - 1) as usize);
        const a_end: usize = if (is_col) ((areas[i].column_end - 1) as usize) else ((areas[i].row_end - 1) as usize);
        if (strMatchesWithSuffix(p.name, areas[i].name, "-start") && a_start > start_line) {
            cands[clen] = a_start;
            clen += 1;
        } else if (strMatchesWithSuffix(p.name, areas[i].name, "-end") && a_end > start_line) {
            cands[clen] = a_end;
            clen += 1;
        }
        i += 1;
    }
    if (clen > 0) {
        let si: usize = 1;
        while (si < clen) {
            const key = cands[si];
            let sj = si;
            while (sj > 0 && cands[sj - 1] > key) {
                cands[sj] = cands[sj - 1];
                sj -= 1;
            }
            cands[sj] = key;
            si += 1;
        }
        if (count <= clen) {
            best = cands[count - 1];
            found = count;
        }
    }
    if (found == 0) {
        return start_line + count;
    }
    return best;
}

fn resolvePlacementSpan(line: Line<GridPlacement>): usize {
    if (line.start.isSpan() || line.start.isNamedSpan()) {
        return line.start.value as usize;
    }
    if (line.end.isSpan() || line.end.isNamedSpan()) {
        return line.end.value as usize;
    }
    return 1;
}

fn isRegionFree(
    occ: []const bool,
    cols: usize,
    rows: usize,
    c0: usize,
    r0: usize,
    cspan: usize,
    rspan: usize
): bool {
    if (c0 + cspan > cols || r0 + rspan > rows) {
        return false;
    }
    let r = r0;
    while (r < r0 + rspan) {
        let c = c0;
        while (c < c0 + cspan) {
            if (occ[r * cols + c]) {
                return false;
            }
            c += 1;
        }
        r += 1;
    }
    return true;
}

fn markRegion(
    occ: *[]bool,
    cols: usize,
    c0: usize,
    r0: usize,
    cspan: usize,
    rspan: usize
) {
    let r = r0;
    while (r < r0 + rspan) {
        let c = c0;
        while (c < c0 + cspan) {
            occ[r * cols + c] = true;
            c += 1;
        }
        r += 1;
    }
}

fn isIntrinsicMinTrack(func: TrackSizingFunction): bool {
    if (func.kind == .Auto || func.kind == .MinContent || func.kind == .MaxContent) {
        return true;
    }
    if (func.kind == .MinMax) {
        return func.min_kind == .Auto || func.min_kind == .MinContent || func.min_kind == .MaxContent;
    }
    return false;
}

fn isIntrinsicTrack(func: TrackSizingFunction): bool {
    if (func.kind == .Auto || func.kind == .MinContent || func.kind == .MaxContent) {
        return true;
    }
    if (func.kind == .MinMax) {
        if (func.min_kind == .Auto || func.min_kind == .MinContent || func.min_kind == .MaxContent) {
            return true;
        }
        if (func.max_kind == .Auto || func.max_kind == .MinContent || func.max_kind == .MaxContent) {
            return true;
        }
    }
    return false;
}

fn countSpanGaps(tracks: []const GridTrack, start_t: usize, end_t: usize, gap: f32): f32 {
    let active: usize = 0;
    let t = start_t;
    while (t < end_t) {
        if (!tracks[t].is_collapsed) {
            active += 1;
        }
        t += 1;
    }
    if (active > 1) {
        const active_gaps: usize = active - 1;
        return gap * (active_gaps as f32);
    }
    return 0.0;
}

/// CSS Grid §11.5.1 distribute_extra_space: distributes extra intrinsic space across affected tracks,
/// respecting each track's growth_limit by iteratively freezing tracks that hit their limit.
fn distributeExtraSpace(
    tracks: *[]GridTrack,
    start_t: usize,
    end_t: usize,
    extra: f32,
    include_flex: bool
) {
    if (extra <= 0.0001) {
        return;
    }

    // Reset frozen state for the span
    let t = start_t;
    while (t < end_t) {
        tracks[t].frozen = true;
        if (!tracks[t].is_collapsed) {
            if (isIntrinsicTrack(tracks[t].func) || (include_flex && tracks[t].func.isFlexible())) {
                if (tracks[t].base_size < tracks[t].growth_limit - 0.0001) {
                    tracks[t].frozen = false;
                }
            }
        }
        t += 1;
    }

    let remaining = extra;
    let iter: usize = 0;
    const max_iters = (end_t - start_t) + 2;
    while (remaining > 0.0001 && iter < max_iters) {
        let unfrozen_count: usize = 0;
        t = start_t;
        while (t < end_t) {
            if (!tracks[t].frozen) {
                unfrozen_count += 1;
            }
            t += 1;
        }
        if (unfrozen_count == 0) {
            break;
        }

        const share = remaining / (unfrozen_count as f32);
        let hit_limit = false;
        let consumed: f32 = 0.0;

        // First check if any unfrozen track hits its growth_limit with this share
        t = start_t;
        while (t < end_t) {
            if (!tracks[t].frozen) {
                const room = tracks[t].growth_limit - tracks[t].base_size;
                if (room <= share + 0.0001) {
                    tracks[t].base_size = tracks[t].growth_limit;
                    tracks[t].frozen = true;
                    consumed += f32Max(0.0, room);
                    hit_limit = true;
                }
            }
            t += 1;
        }

        if (hit_limit) {
            remaining -= consumed;
        } else {
            // No track hits its limit: distribute share equally and finish
            t = start_t;
            while (t < end_t) {
                if (!tracks[t].frozen) {
                    tracks[t].base_size += share;
                }
                t += 1;
            }
            remaining = 0.0;
            break;
        }
        iter += 1;
    }
}

/// CSS Grid §11.6 maximize_tracks: if free space remains, grow tracks with base_size < growth_limit up to their limit.
fn maximizeTracks(tracks: *[]GridTrack, container_inner: f32?, gap: f32) {
    const ci = container_inner orelse return;
    if (tracks.len == 0) {
        return;
    }

    let used: f32 = countSpanGaps(tracks, 0, tracks.len, gap);
    let t: usize = 0;
    while (t < tracks.len) {
        if (!tracks[t].is_collapsed) {
            used += tracks[t].base_size;
        }
        t += 1;
    }
    let free = ci - used;
    if (free <= 0.0001) {
        return;
    }

    // Only maximize non-flexible tracks that have a finite growth_limit > base_size
    t = 0;
    while (t < tracks.len) {
        tracks[t].frozen = true;
        if (!tracks[t].is_collapsed && !tracks[t].func.isFlexible()) {
            if (tracks[t].growth_limit < INF_TRACK * 0.5 && tracks[t].base_size < tracks[t].growth_limit - 0.0001) {
                tracks[t].frozen = false;
            }
        }
        t += 1;
    }

    let iter: usize = 0;
    while (free > 0.0001 && iter < tracks.len + 2) {
        let unfrozen: usize = 0;
        t = 0;
        while (t < tracks.len) {
            if (!tracks[t].frozen) {
                unfrozen += 1;
            }
            t += 1;
        }
        if (unfrozen == 0) {
            break;
        }
        const share = free / (unfrozen as f32);
        let hit = false;
        let consumed: f32 = 0.0;
        t = 0;
        while (t < tracks.len) {
            if (!tracks[t].frozen) {
                const room = tracks[t].growth_limit - tracks[t].base_size;
                if (room <= share + 0.0001) {
                    tracks[t].base_size = tracks[t].growth_limit;
                    tracks[t].frozen = true;
                    consumed += f32Max(0.0, room);
                    hit = true;
                }
            }
            t += 1;
        }
        if (hit) {
            free -= consumed;
        } else {
            t = 0;
            while (t < tracks.len) {
                if (!tracks[t].frozen) {
                    tracks[t].base_size += share;
                }
                t += 1;
            }
            break;
        }
        iter += 1;
    }
}

/// CSS Grid §11.7 find_size_of_fr: iterative solver that freezes flexible tracks whose base_size
/// exceeds their proportional fr share, redistributing remaining space to other fr tracks.
fn resolveFrTracks(tracks: *[]GridTrack, container_inner: f32?, gap: f32) {
    if (tracks.len == 0) {
        return;
    }
    const ci = container_inner orelse return;
    const total_gaps = countSpanGaps(tracks, 0, tracks.len, gap);

    let i: usize = 0;
    let flex_count: usize = 0;
    while (i < tracks.len) {
        if (!tracks[i].is_collapsed && tracks[i].func.isFlexible()) {
            tracks[i].frozen = false;
            flex_count += 1;
        } else {
            tracks[i].frozen = true;
        }
        i += 1;
    }
    if (flex_count == 0) {
        return;
    }

    let iter: usize = 0;
    while (iter < flex_count + 2) {
        let sum_fr: f32 = 0.0;
        let used_fixed: f32 = total_gaps;
        i = 0;
        while (i < tracks.len) {
            if (!tracks[i].is_collapsed) {
                if (!tracks[i].frozen) {
                    sum_fr += tracks[i].func.frValue();
                } else {
                    used_fixed += tracks[i].base_size;
                }
            }
            i += 1;
        }
        if (sum_fr <= 0.0) {
            break;
        }

        const free_space = f32Max(0.0, ci - used_fixed);
        const denom = f32Max(1.0, sum_fr);
        const fr_unit = free_space / denom;

        // Check if any unfrozen flexible track has base_size > fr_unit * frValue()
        let froze_any = false;
        i = 0;
        while (i < tracks.len) {
            if (!tracks[i].is_collapsed && !tracks[i].frozen) {
                const candidate = fr_unit * tracks[i].func.frValue();
                if (candidate < tracks[i].base_size - 0.0001) {
                    tracks[i].frozen = true;
                    froze_any = true;
                }
            }
            i += 1;
        }

        if (!froze_any) {
            i = 0;
            while (i < tracks.len) {
                if (!tracks[i].is_collapsed && !tracks[i].frozen) {
                    const candidate = fr_unit * tracks[i].func.frValue();
                    if (candidate > tracks[i].base_size) {
                        tracks[i].base_size = candidate;
                    }
                }
                i += 1;
            }
            break;
        }
        iter += 1;
    }
}

fn computeTrackOffsetsWithAlignment(
    tracks: *[]GridTrack,
    gap: f32,
    container_inner: f32?,
    align_mode: AlignContent
): f32 {
    let active_count: usize = 0;
    let sum_sizes: f32 = 0.0;
    let i: usize = 0;
    while (i < tracks.len) {
        if (!tracks[i].is_collapsed) {
            active_count += 1;
            sum_sizes += tracks[i].base_size;
        }
        i += 1;
    }
    const base_gap_n: usize = if (active_count > 1) active_count - 1 else 0;
    const base_gaps: f32 = gap * (base_gap_n as f32);
    const total_used = sum_sizes + base_gaps;

    let start_offset: f32 = 0.0;
    let extra_gap: f32 = 0.0;
    if (ci := container_inner) {
        const free = ci - total_used;
        if (free > 0.0 && active_count > 0) {
            switch (align_mode) {
                .End, .FlexEnd => start_offset = free,
                .Center => start_offset = free * 0.5,
                .SpaceBetween => {
                    if (active_count > 1) {
                        const sb_cnt: usize = active_count - 1;
                        extra_gap = free / (sb_cnt as f32);
                    }
                }
                .SpaceAround => {
                    const step = free / (active_count as f32);
                    start_offset = step * 0.5;
                    extra_gap = step;
                }
                .SpaceEvenly => {
                    const se_cnt: usize = active_count + 1;
                    const step = free / (se_cnt as f32);
                    start_offset = step;
                    extra_gap = step;
                }
                else => {}
            }
        }
    }

    let cursor: f32 = start_offset;
    let seen_active: usize = 0;
    i = 0;
    while (i < tracks.len) {
        tracks[i].offset = cursor;
        if (!tracks[i].is_collapsed) {
            cursor += tracks[i].base_size;
            seen_active += 1;
            if (seen_active < active_count) {
                cursor += gap + extra_gap;
            }
        }
        i += 1;
    }
    return total_used;
}

fn justifyToAlignContent(jc: JustifyContent?): AlignContent {
    if (v := jc) {
        switch (v) {
            .Start => return .Start,
            .End => return .End,
            .FlexStart => return .FlexStart,
            .FlexEnd => return .FlexEnd,
            .Center => return .Center,
            .Stretch => return .Stretch,
            .SpaceBetween => return .SpaceBetween,
            .SpaceEvenly => return .SpaceEvenly,
            .SpaceAround => return .SpaceAround,
        }
    }
    return .Start;
}

pub fn computeGridLayout(
    store: *TaffyStore,
    node_id: NodeId,
    input: LayoutInput,
    compute_child: fn (store: *TaffyStore, node: NodeId, input: LayoutInput) LayoutOutput
): LayoutOutput {
    const style = store.getStyle(node_id);
    const padding = resolveRectLp(style.padding, input.parent_width);
    const border = resolveRectLp(style.border, input.parent_width);
    const margin = resolveRectLpa(style.margin, input.parent_width);
    const pb_w = rectHorizontalSum(padding) + rectHorizontalSum(border);
    const pb_h = rectVerticalSum(padding) + rectVerticalSum(border);
    const scrollbar = resolveScrollbarGutter(style);
    const inset_w = pb_w + scrollbar.width;
    const inset_h = pb_h + scrollbar.height;

    let exp_s = Size<f32?>{ width: null, height: null };
    let min_s = Size<f32?>{ width: null, height: null };
    let max_s = Size<f32?>{ width: null, height: null };
    let aspect_ratio: f32? = null;
    if (input.sizing_mode == .InherentSize) {
        aspect_ratio = style.aspect_ratio;
        exp_s = resolveNodeExplicitSize(style, input.parent_width, input.parent_height, pb_w, pb_h);
        min_s = resolveNodeMinSize(style, input.parent_width, input.parent_height, pb_w, pb_h);
        max_s = resolveNodeMaxSize(style, input.parent_width, input.parent_height, pb_w, pb_h);
    }

    let known_w: f32? = input.known_width orelse exp_s.width;
    let known_h: f32? = input.known_height orelse exp_s.height;
    const ar_known = applyAspectRatioToSize(
        Size<f32?>{ width: known_w, height: known_h },
        aspect_ratio,
        pb_w,
        pb_h,
        style.box_sizing
    );
    known_w = ar_known.width;
    known_h = ar_known.height;

    if (kw := known_w) {
        known_w = f32Max(inset_w, f32Clamp(kw, min_s.width, max_s.width));
    }
    if (kh := known_h) {
        known_h = f32Max(inset_h, f32Clamp(kh, min_s.height, max_s.height));
    }

    let inner_w: f32? = null;
    if (kw := known_w) {
        inner_w = f32Max(0.0, kw - inset_w);
    }
    let inner_h: f32? = null;
    if (kh := known_h) {
        inner_h = f32Max(0.0, kh - inset_h);
    }

    // Available inner size for repeat(auto-fill/auto-fit) resolution
    let avail_rep_w: f32? = inner_w;
    if (avail_rep_w == null) {
        if (mw := max_s.width) {
            avail_rep_w = f32Max(0.0, mw - inset_w);
        } else if (aw := input.avail_width.intoOption()) {
            avail_rep_w = f32Max(0.0, aw - inset_w);
        } else if (mnw := min_s.width) {
            avail_rep_w = f32Max(0.0, mnw - inset_w);
        }
    }
    let avail_rep_h: f32? = inner_h;
    if (avail_rep_h == null) {
        if (mh := max_s.height) {
            avail_rep_h = f32Max(0.0, mh - inset_h);
        } else if (ah := input.avail_height.intoOption()) {
            avail_rep_h = f32Max(0.0, ah - inset_h);
        } else if (mnh := min_s.height) {
            avail_rep_h = f32Max(0.0, mnh - inset_h);
        }
    }

    const col_gap = style.gap.width.resolveOrZero(inner_w);
    const row_gap = style.gap.height.resolveOrZero(inner_h);

    // 0. Expand explicit column & row templates (including repeat(N), repeat(auto-fill), repeat(auto-fit))
    const exp_col_tracks = expandTemplateTracks(store.allocator, style.grid_template_columns, inner_w, avail_rep_w, col_gap);
    defer {
        if (exp_col_tracks.tracks.len > 0) {
            store.allocator.free(exp_col_tracks.tracks);
        }
    }
    const exp_row_tracks = expandTemplateTracks(store.allocator, style.grid_template_rows, inner_h, avail_rep_h, row_gap);
    defer {
        if (exp_row_tracks.tracks.len > 0) {
            store.allocator.free(exp_row_tracks.tracks);
        }
    }

    // 0b. Parse grid-template-areas into named area rects (and implicit <name>-start/<name>-end lines)
    const parsed_areas = parseGridTemplateAreasDetailed(store.allocator, style.grid_template_areas);
    defer {
        if (parsed_areas.areas.len > 0) {
            store.allocator.free(parsed_areas.areas);
        }
    }
    const areas_slice: []const GridTemplateArea = if (parsed_areas.len > 0) parsed_areas.areas[0..parsed_areas.len] else [];

    const explicit_cols = if (exp_col_tracks.len >= parsed_areas.col_count) exp_col_tracks.len else parsed_areas.col_count;
    const explicit_rows = if (exp_row_tracks.len >= parsed_areas.row_count) exp_row_tracks.len else parsed_areas.row_count;

    const child_count = store.nodes[node_id as usize].children_len;

    // 1. Collect in-flow grid items and parse explicit placements (areas, named lines, positive & negative lines)
    let items = store.allocator.alloc(GridItem, if (child_count > 0) child_count else 1) catch return LayoutOutput.fromSize(inset_w, inset_h);
    defer store.allocator.free(items);
    let item_count: usize = 0;

    let num_cols: usize = if (explicit_cols > 0) explicit_cols else 1;
    let num_rows: usize = if (explicit_rows > 0) explicit_rows else 1;

    let ci: usize = 0;
    while (ci < child_count) {
        const cid = store.nodes[node_id as usize].children[ci];
        const cstyle = store.getStyle(cid);
        if (cstyle.display == .None) {
            if (input.run_mode == .PerformLayout) {
                markHiddenSubtree(store, cid);
            }
            ci += 1;
            continue;
        }
        if (cstyle.position == .Absolute) {
            ci += 1;
            continue;
        }

        const cpad = resolveRectLp(cstyle.padding, inner_w);
        const cborder = resolveRectLp(cstyle.border, inner_w);
        const cmargin = resolveRectLpa(cstyle.margin, inner_w);
        const cpb_w = rectHorizontalSum(cpad) + rectHorizontalSum(cborder);
        const cpb_h = rectVerticalSum(cpad) + rectVerticalSum(cborder);

        let item = GridItem{};
        item.node = cid;
        item.margin = cmargin;
        item.pb_w = cpb_w;
        item.pb_h = cpb_h;
        const cexp = resolveNodeExplicitSize(cstyle, inner_w, inner_h, cpb_w, cpb_h);
        const cmin = resolveNodeMinSize(cstyle, inner_w, inner_h, cpb_w, cpb_h);
        const cmax = resolveNodeMaxSize(cstyle, inner_w, inner_h, cpb_w, cpb_h);
        item.exp_w = cexp.width;
        item.exp_h = cexp.height;
        item.min_w = cmin.width;
        item.max_w = cmax.width;
        item.min_h = cmin.height;
        item.max_h = cmax.height;
        item.justify_self = resolveAlignSelf(cstyle.justify_self, style.justify_items, .Stretch);
        item.align_self = resolveAlignSelf(cstyle.align_self, style.align_items, .Stretch);

        // Check named grid_area shortcut first
        const area_opt = findNamedArea(areas_slice, cstyle.grid_area);

        // Resolve column placement (explicit line / named line / area fallback)
        const cs_opt = resolveExplicitLineWithNames(
            cstyle.grid_column.start,
            explicit_cols,
            style.grid_template_column_names,
            areas_slice,
            true,
            false
        );
        const ce_opt = resolveExplicitLineWithNames(
            cstyle.grid_column.end,
            explicit_cols,
            style.grid_template_column_names,
            areas_slice,
            true,
            true
        );
        item.col_span = resolvePlacementSpan(cstyle.grid_column);
        if (cs := cs_opt) {
            item.col_start = cs;
            if (ce := ce_opt) {
                if (ce > cs) {
                    item.col_end = ce;
                } else if (ce < cs) {
                    // Swap inverted line bounds per CSS Grid spec
                    item.col_start = ce;
                    item.col_end = cs;
                } else {
                    item.col_end = cs + 1;
                }
            } else if (cstyle.grid_column.end.isNamedSpan()) {
                item.col_end = resolveNamedSpanForward(
                    cs,
                    cstyle.grid_column.end,
                    style.grid_template_column_names,
                    areas_slice,
                    true
                );
            } else {
                item.col_end = cs + item.col_span;
            }
            item.col_span = item.col_end - item.col_start;
            item.has_col = true;
            if (item.col_end > num_cols) {
                num_cols = item.col_end;
            }
        } else if (ce := ce_opt) {
            const span = item.col_span;
            item.col_start = if (ce >= span) (ce - span) else 0;
            item.col_end = item.col_start + span;
            item.has_col = true;
            if (item.col_end > num_cols) {
                num_cols = item.col_end;
            }
        } else if (area := area_opt) {
            item.col_start = (area.column_start - 1) as usize;
            item.col_end = (area.column_end - 1) as usize;
            if (item.col_end <= item.col_start) {
                item.col_end = item.col_start + 1;
            }
            item.col_span = item.col_end - item.col_start;
            item.has_col = true;
            if (item.col_end > num_cols) {
                num_cols = item.col_end;
            }
        } else if (item.col_span > num_cols) {
            num_cols = item.col_span;
        }

        // Resolve row placement (explicit line / named line / area fallback)
        const rs_opt = resolveExplicitLineWithNames(
            cstyle.grid_row.start,
            explicit_rows,
            style.grid_template_row_names,
            areas_slice,
            false,
            false
        );
        const re_opt = resolveExplicitLineWithNames(
            cstyle.grid_row.end,
            explicit_rows,
            style.grid_template_row_names,
            areas_slice,
            false,
            true
        );
        item.row_span = resolvePlacementSpan(cstyle.grid_row);
        if (rs := rs_opt) {
            item.row_start = rs;
            if (re := re_opt) {
                if (re > rs) {
                    item.row_end = re;
                } else if (re < rs) {
                    item.row_start = re;
                    item.row_end = rs;
                } else {
                    item.row_end = rs + 1;
                }
            } else if (cstyle.grid_row.end.isNamedSpan()) {
                item.row_end = resolveNamedSpanForward(
                    rs,
                    cstyle.grid_row.end,
                    style.grid_template_row_names,
                    areas_slice,
                    false
                );
            } else {
                item.row_end = rs + item.row_span;
            }
            item.row_span = item.row_end - item.row_start;
            item.has_row = true;
            if (item.row_end > num_rows) {
                num_rows = item.row_end;
            }
        } else if (re := re_opt) {
            const span = item.row_span;
            item.row_start = if (re >= span) (re - span) else 0;
            item.row_end = item.row_start + span;
            item.has_row = true;
            if (item.row_end > num_rows) {
                num_rows = item.row_end;
            }
        } else if (area := area_opt) {
            item.row_start = (area.row_start - 1) as usize;
            item.row_end = (area.row_end - 1) as usize;
            if (item.row_end <= item.row_start) {
                item.row_end = item.row_start + 1;
            }
            item.row_span = item.row_end - item.row_start;
            item.has_row = true;
            if (item.row_end > num_rows) {
                num_rows = item.row_end;
            }
        } else if (item.row_span > num_rows) {
            num_rows = item.row_span;
        }

        items[item_count] = item;
        item_count += 1;
        ci += 1;
    }

    // Estimate upper bound for implicit rows/cols during auto-placement
    const is_col_flow = style.grid_auto_flow.isColumn();
    const is_dense = style.grid_auto_flow.isDense();
    let max_cols = num_cols;
    let max_rows = num_rows;
    {
        let sum_cspan: usize = 0;
        let sum_rspan: usize = 0;
        let k: usize = 0;
        while (k < item_count) {
            sum_cspan += items[k].col_span;
            sum_rspan += items[k].row_span;
            k += 1;
        }
        if (is_col_flow) {
            max_cols = num_cols + sum_cspan;
        } else {
            max_rows = num_rows + sum_rspan;
        }
    }

    // 2. Occupancy-based Grid Placement (Pass 2a: definite both, Pass 2b: definite one, Pass 2c: sparse/dense auto)
    let occ = store.allocator.alloc(bool, max_cols * max_rows) catch return LayoutOutput.fromSize(inset_w, inset_h);
    defer store.allocator.free(occ);
    let oi: usize = 0;
    while (oi < occ.len) {
        occ[oi] = false;
        oi += 1;
    }

    // Pass 2a: Definite both axes
    let k: usize = 0;
    while (k < item_count) {
        if (items[k].has_col && items[k].has_row) {
            markRegion(occ, max_cols, items[k].col_start, items[k].row_start, items[k].col_span, items[k].row_span);
        }
        k += 1;
    }

    // Pass 2b: Definite one axis (locked on primary axis, search secondary axis)
    k = 0;
    while (k < item_count) {
        if (items[k].has_row && !items[k].has_col) {
            let c: usize = 0;
            while (c + items[k].col_span <= max_cols) {
                if (isRegionFree(occ, max_cols, max_rows, c, items[k].row_start, items[k].col_span, items[k].row_span)) {
                    items[k].col_start = c;
                    items[k].col_end = c + items[k].col_span;
                    items[k].has_col = true;
                    markRegion(occ, max_cols, items[k].col_start, items[k].row_start, items[k].col_span, items[k].row_span);
                    if (items[k].col_end > num_cols) {
                        num_cols = items[k].col_end;
                    }
                    break;
                }
                c += 1;
            }
        } else if (items[k].has_col && !items[k].has_row) {
            let r: usize = 0;
            while (r + items[k].row_span <= max_rows) {
                if (isRegionFree(occ, max_cols, max_rows, items[k].col_start, r, items[k].col_span, items[k].row_span)) {
                    items[k].row_start = r;
                    items[k].row_end = r + items[k].row_span;
                    items[k].has_row = true;
                    markRegion(occ, max_cols, items[k].col_start, items[k].row_start, items[k].col_span, items[k].row_span);
                    if (items[k].row_end > num_rows) {
                        num_rows = items[k].row_end;
                    }
                    break;
                }
                r += 1;
            }
        }
        k += 1;
    }

    // Pass 2c: Auto-placed items (sparse cursor vs dense hole-filling)
    let cur_c: usize = 0;
    let cur_r: usize = 0;
    k = 0;
    while (k < item_count) {
        if (!items[k].has_col && !items[k].has_row) {
            if (is_dense) {
                cur_c = 0;
                cur_r = 0;
            }
            let placed = false;
            if (!is_col_flow) {
                let r = cur_r;
                while (r + items[k].row_span <= max_rows && !placed) {
                    let c: usize = if (r == cur_r) cur_c else 0;
                    while (c + items[k].col_span <= num_cols) {
                        if (isRegionFree(occ, max_cols, max_rows, c, r, items[k].col_span, items[k].row_span)) {
                            items[k].col_start = c;
                            items[k].col_end = c + items[k].col_span;
                            items[k].row_start = r;
                            items[k].row_end = r + items[k].row_span;
                            items[k].has_col = true;
                            items[k].has_row = true;
                            markRegion(occ, max_cols, c, r, items[k].col_span, items[k].row_span);
                            if (items[k].row_end > num_rows) {
                                num_rows = items[k].row_end;
                            }
                            cur_r = r;
                            cur_c = items[k].col_end;
                            if (cur_c >= num_cols) {
                                cur_c = 0;
                                cur_r += 1;
                            }
                            placed = true;
                            break;
                        }
                        c += 1;
                    }
                    r += 1;
                }
            } else {
                let c = cur_c;
                while (c + items[k].col_span <= max_cols && !placed) {
                    let r: usize = if (c == cur_c) cur_r else 0;
                    while (r + items[k].row_span <= num_rows) {
                        if (isRegionFree(occ, max_cols, max_rows, c, r, items[k].col_span, items[k].row_span)) {
                            items[k].col_start = c;
                            items[k].col_end = c + items[k].col_span;
                            items[k].row_start = r;
                            items[k].row_end = r + items[k].row_span;
                            items[k].has_col = true;
                            items[k].has_row = true;
                            markRegion(occ, max_cols, c, r, items[k].col_span, items[k].row_span);
                            if (items[k].col_end > num_cols) {
                                num_cols = items[k].col_end;
                            }
                            cur_c = c;
                            cur_r = items[k].row_end;
                            if (cur_r >= num_rows) {
                                cur_r = 0;
                                cur_c += 1;
                            }
                            placed = true;
                            break;
                        }
                        r += 1;
                    }
                    c += 1;
                }
            }
        }
        k += 1;
    }

    // 3. Build final column and row track lists (explicit expanded + implicit auto tracks)
    let col_tracks = store.allocator.alloc(GridTrack, num_cols) catch return LayoutOutput.fromSize(inset_w, inset_h);
    defer store.allocator.free(col_tracks);
    let row_tracks = store.allocator.alloc(GridTrack, num_rows) catch return LayoutOutput.fromSize(inset_w, inset_h);
    defer store.allocator.free(row_tracks);

    let ci_t: usize = 0;
    while (ci_t < num_cols) {
        if (ci_t < explicit_cols) {
            col_tracks[ci_t] = exp_col_tracks.tracks[ci_t];
        } else {
            col_tracks[ci_t] = initGridTrack(style.grid_auto_columns, inner_w, false);
        }
        ci_t += 1;
    }

    let ri_t: usize = 0;
    while (ri_t < num_rows) {
        if (ri_t < explicit_rows) {
            row_tracks[ri_t] = exp_row_tracks.tracks[ri_t];
        } else {
            row_tracks[ri_t] = initGridTrack(style.grid_auto_rows, inner_h, false);
        }
        ri_t += 1;
    }

    // Collapse empty repeat(auto-fit) tracks (tracks with no items placed in them)
    {
        let col_used = store.allocator.alloc(bool, num_cols) catch return LayoutOutput.fromSize(inset_w, inset_h);
        defer store.allocator.free(col_used);
        let row_used = store.allocator.alloc(bool, num_rows) catch return LayoutOutput.fromSize(inset_w, inset_h);
        defer store.allocator.free(row_used);
        let t: usize = 0;
        while (t < num_cols) {
            col_used[t] = false;
            t += 1;
        }
        t = 0;
        while (t < num_rows) {
            row_used[t] = false;
            t += 1;
        }
        k = 0;
        while (k < item_count) {
            let c = items[k].col_start;
            while (c < items[k].col_end && c < num_cols) {
                col_used[c] = true;
                c += 1;
            }
            let r = items[k].row_start;
            while (r < items[k].row_end && r < num_rows) {
                row_used[r] = true;
                r += 1;
            }
            k += 1;
        }
        t = 0;
        while (t < num_cols) {
            if (col_tracks[t].is_auto_fit && !col_used[t]) {
                col_tracks[t].is_collapsed = true;
                col_tracks[t].base_size = 0.0;
                col_tracks[t].growth_limit = 0.0;
            }
            t += 1;
        }
        t = 0;
        while (t < num_rows) {
            if (row_tracks[t].is_auto_fit && !row_used[t]) {
                row_tracks[t].is_collapsed = true;
                row_tracks[t].base_size = 0.0;
                row_tracks[t].growth_limit = 0.0;
            }
            t += 1;
        }
    }

    // 4. Size intrinsic column tracks in ascending span order (span = 1, 2, ..., max_col_span)
    let max_col_span: usize = 1;
    k = 0;
    while (k < item_count) {
        if (items[k].col_span > max_col_span) {
            max_col_span = items[k].col_span;
        }
        k += 1;
    }

    let cur_span: usize = 1;
    while (cur_span <= max_col_span) {
        k = 0;
        while (k < item_count) {
            if (items[k].col_span == cur_span) {
                const c0 = items[k].col_start;
                const c1 = items[k].col_end;
                let has_intrinsic = false;
                let spans_flex = false;
                let t = c0;
                while (t < c1) {
                    if (!col_tracks[t].is_collapsed) {
                        if (isIntrinsicTrack(col_tracks[t].func)) {
                            has_intrinsic = true;
                        }
                        if (col_tracks[t].func.isFlexible()) {
                            spans_flex = true;
                        }
                    }
                    t += 1;
                }
                if (has_intrinsic && (!spans_flex || cur_span == 1)) {
                    let need_w: f32 = 0.0;
                    if (ew := items[k].exp_w) {
                        need_w = f32Max(items[k].pb_w, f32Clamp(ew, items[k].min_w, items[k].max_w));
                    } else {
                        const minput = LayoutInput{
                            run_mode: .ComputeSize,
                            known_width: null,
                            known_height: items[k].exp_h,
                            parent_width: inner_w,
                            parent_height: inner_h,
                            avail_width: AvailableSpace.maxContent(),
                            avail_height: AvailableSpace.maxContent(),
                        };
                        const mout = compute_child(store, items[k].node, minput);
                        need_w = f32Max(items[k].pb_w, f32Clamp(mout.size.width, items[k].min_w, items[k].max_w));
                    }
                    need_w += items[k].margin.left + items[k].margin.right;

                    const span_gaps = countSpanGaps(col_tracks, c0, c1, col_gap);
                    let cur_sum: f32 = span_gaps;
                    t = c0;
                    while (t < c1) {
                        if (!col_tracks[t].is_collapsed) {
                            cur_sum += col_tracks[t].base_size;
                        }
                        t += 1;
                    }
                    if (need_w > cur_sum) {
                        distributeExtraSpace(col_tracks, c0, c1, need_w - cur_sum, false);
                    }
                }
            }
            k += 1;
        }
        cur_span += 1;
    }

    // Maximize finite-limit column tracks, solve flexible (fr) tracks, & compute aligned column offsets
    maximizeTracks(col_tracks, inner_w, col_gap);
    resolveFrTracks(col_tracks, inner_w, col_gap);
    const total_cols_w = computeTrackOffsetsWithAlignment(col_tracks, col_gap, inner_w, justifyToAlignContent(style.justify_content));

    // 5. Compute per-row baseline groups (same-track & cross-track baseline items share their start row's baseline)
    let row_max_ascent = store.allocator.alloc(f32, num_rows) catch return LayoutOutput.fromSize(inset_w, inset_h);
    defer store.allocator.free(row_max_ascent);
    let row_has_baseline = store.allocator.alloc(bool, num_rows) catch return LayoutOutput.fromSize(inset_w, inset_h);
    defer store.allocator.free(row_has_baseline);
    {
        let ri: usize = 0;
        while (ri < num_rows) {
            row_max_ascent[ri] = 0.0;
            row_has_baseline[ri] = false;
            ri += 1;
        }
    }

    k = 0;
    while (k < item_count) {
        if (items[k].align_self == .Baseline) {
            const c0 = items[k].col_start;
            const c1 = items[k].col_end;
            const area_w = (col_tracks[c1 - 1].offset + col_tracks[c1 - 1].base_size) - col_tracks[c0].offset;
            let known_child_w: f32? = items[k].exp_w;
            if (known_child_w == null && items[k].justify_self == .Stretch) {
                const stretched_w = f32Max(items[k].pb_w, area_w - items[k].margin.left - items[k].margin.right);
                known_child_w = f32Max(items[k].pb_w, f32Clamp(stretched_w, items[k].min_w, items[k].max_w));
            } else if (cw := known_child_w) {
                known_child_w = f32Max(items[k].pb_w, f32Clamp(cw, items[k].min_w, items[k].max_w));
            }
            let known_child_h: f32? = items[k].exp_h;
            if (ch := known_child_h) {
                known_child_h = f32Max(items[k].pb_h, f32Clamp(ch, items[k].min_h, items[k].max_h));
            }
            const binput = LayoutInput{
                run_mode: .ComputeSize,
                known_width: known_child_w,
                known_height: known_child_h,
                parent_width: area_w,
                parent_height: inner_h,
                avail_width: AvailableSpace.definite(area_w),
                avail_height: AvailableSpace.maxContent(),
            };
            const bout = compute_child(store, items[k].node, binput);
            const mh = f32Max(items[k].pb_h, f32Clamp(bout.size.height, items[k].min_h, items[k].max_h));
            const bl = bout.first_baseline_y orelse mh;
            items[k].measured_h = mh;
            items[k].baseline = bl;
            items[k].has_baseline_measured = true;

            const r0 = items[k].row_start;
            const ascent = items[k].margin.top + bl;
            if (!row_has_baseline[r0] || ascent > row_max_ascent[r0]) {
                row_max_ascent[r0] = ascent;
                row_has_baseline[r0] = true;
            }
        }
        k += 1;
    }

    // 5b. Size intrinsic row tracks in ascending span order using resolved column area widths + baseline shims
    let max_row_span: usize = 1;
    k = 0;
    while (k < item_count) {
        if (items[k].row_span > max_row_span) {
            max_row_span = items[k].row_span;
        }
        k += 1;
    }

    cur_span = 1;
    while (cur_span <= max_row_span) {
        k = 0;
        while (k < item_count) {
            if (items[k].row_span == cur_span) {
                const r0 = items[k].row_start;
                const r1 = items[k].row_end;
                let has_intrinsic = false;
                let spans_flex = false;
                let t = r0;
                while (t < r1) {
                    if (!row_tracks[t].is_collapsed) {
                        if (isIntrinsicTrack(row_tracks[t].func)) {
                            has_intrinsic = true;
                        }
                        if (row_tracks[t].func.isFlexible()) {
                            spans_flex = true;
                        }
                    }
                    t += 1;
                }
                if (has_intrinsic && (!spans_flex || cur_span == 1)) {
                    const c0 = items[k].col_start;
                    const c1 = items[k].col_end;
                    const area_w = (col_tracks[c1 - 1].offset + col_tracks[c1 - 1].base_size) - col_tracks[c0].offset;
                    let known_child_w: f32? = items[k].exp_w;
                    if (known_child_w == null && items[k].justify_self == .Stretch) {
                        const stretched_w = f32Max(items[k].pb_w, area_w - items[k].margin.left - items[k].margin.right);
                        known_child_w = f32Max(items[k].pb_w, f32Clamp(stretched_w, items[k].min_w, items[k].max_w));
                    }

                    let need_h: f32 = 0.0;
                    if (items[k].has_baseline_measured) {
                        need_h = items[k].measured_h;
                    } else if (eh := items[k].exp_h) {
                        need_h = f32Max(items[k].pb_h, f32Clamp(eh, items[k].min_h, items[k].max_h));
                    } else {
                        const minput = LayoutInput{
                            run_mode: .ComputeSize,
                            known_width: known_child_w,
                            known_height: null,
                            parent_width: area_w,
                            parent_height: inner_h,
                            avail_width: AvailableSpace.definite(area_w),
                            avail_height: AvailableSpace.maxContent(),
                        };
                        const mout = compute_child(store, items[k].node, minput);
                        need_h = f32Max(items[k].pb_h, f32Clamp(mout.size.height, items[k].min_h, items[k].max_h));
                    }
                    need_h += items[k].margin.top + items[k].margin.bottom;
                    if (items[k].align_self == .Baseline && row_has_baseline[r0]) {
                        const shim = f32Max(0.0, row_max_ascent[r0] - (items[k].margin.top + items[k].baseline));
                        need_h += shim;
                    }

                    const span_gaps = countSpanGaps(row_tracks, r0, r1, row_gap);
                    let cur_sum: f32 = span_gaps;
                    t = r0;
                    while (t < r1) {
                        if (!row_tracks[t].is_collapsed) {
                            cur_sum += row_tracks[t].base_size;
                        }
                        t += 1;
                    }
                    if (need_h > cur_sum) {
                        distributeExtraSpace(row_tracks, r0, r1, need_h - cur_sum, false);
                    }
                }
            }
            k += 1;
        }
        cur_span += 1;
    }

    // Maximize finite-limit row tracks, solve flexible (fr) tracks, & compute aligned row offsets
    maximizeTracks(row_tracks, inner_h, row_gap);
    resolveFrTracks(row_tracks, inner_h, row_gap);
    const total_rows_h = computeTrackOffsetsWithAlignment(row_tracks, row_gap, inner_h, style.align_content orelse .Start);

    // 6. Final container size
    let final_w = known_w orelse (inset_w + total_cols_w);
    let final_h = known_h orelse (inset_h + total_rows_h);
    final_w = f32Max(inset_w, f32Clamp(final_w, min_s.width, max_s.width));
    final_h = f32Max(inset_h, f32Clamp(final_h, min_s.height, max_s.height));

    const origin_x = border.left + padding.left;
    const origin_y = border.top + padding.top;

    if (input.run_mode == .ComputeSize) {
        let est_bl: f32? = null;
        if (num_rows > 0 && row_has_baseline[0]) {
            est_bl = origin_y + row_tracks[0].offset + row_max_ascent[0];
        }
        return LayoutOutput{
            size: Size<f32>{ width: final_w, height: final_h },
            content_size: Size<f32>{ width: final_w, height: final_h },
            first_baseline_y: est_bl,
        };
    }

    // 7. Layout and position each grid item inside its resolved grid area
    let first_baseline_y: f32? = null;
    let found_explicit_baseline = false;

    k = 0;
    while (k < item_count) {
        const c0 = items[k].col_start;
        const c1 = items[k].col_end;
        const r0 = items[k].row_start;
        const r1 = items[k].row_end;

        const area_x = origin_x + col_tracks[c0].offset;
        const area_y = origin_y + row_tracks[r0].offset;
        const area_w = (col_tracks[c1 - 1].offset + col_tracks[c1 - 1].base_size) - col_tracks[c0].offset;
        const area_h = (row_tracks[r1 - 1].offset + row_tracks[r1 - 1].base_size) - row_tracks[r0].offset;

        let child_known_w: f32? = items[k].exp_w;
        if (cw := child_known_w) {
            child_known_w = f32Max(items[k].pb_w, f32Clamp(cw, items[k].min_w, items[k].max_w));
        } else if (items[k].justify_self == .Stretch) {
            const stretched = f32Max(items[k].pb_w, area_w - items[k].margin.left - items[k].margin.right);
            child_known_w = f32Max(items[k].pb_w, f32Clamp(stretched, items[k].min_w, items[k].max_w));
        }

        let child_known_h: f32? = items[k].exp_h;
        if (ch := child_known_h) {
            child_known_h = f32Max(items[k].pb_h, f32Clamp(ch, items[k].min_h, items[k].max_h));
        } else if (items[k].align_self == .Stretch) {
            const stretched = f32Max(items[k].pb_h, area_h - items[k].margin.top - items[k].margin.bottom);
            child_known_h = f32Max(items[k].pb_h, f32Clamp(stretched, items[k].min_h, items[k].max_h));
        }

        const cinput = LayoutInput{
            run_mode: .PerformLayout,
            known_width: child_known_w,
            known_height: child_known_h,
            parent_width: area_w,
            parent_height: area_h,
            avail_width: AvailableSpace.definite(area_w),
            avail_height: AvailableSpace.definite(area_h),
        };
        const cout = compute_child(store, items[k].node, cinput);
        const actual_bl = cout.first_baseline_y orelse cout.size.height;

        const free_x = area_w - cout.size.width - items[k].margin.left - items[k].margin.right;
        let x = area_x + items[k].margin.left;
        switch (items[k].justify_self) {
            .End, .FlexEnd => x += free_x,
            .Center => x += free_x * 0.5,
            else => {}
        }

        const free_y = area_h - cout.size.height - items[k].margin.top - items[k].margin.bottom;
        let y = area_y + items[k].margin.top;
        switch (items[k].align_self) {
            .End, .FlexEnd => y += free_y,
            .Center => y += free_y * 0.5,
            .Baseline => {
                if (row_has_baseline[r0]) {
                    const shim = f32Max(0.0, row_max_ascent[r0] - (items[k].margin.top + actual_bl));
                    y += shim;
                }
            }
            else => {}
        }

        store.setLocation(items[k].node, x, y);
        if (r0 == 0) {
            if (items[k].align_self == .Baseline && !found_explicit_baseline) {
                first_baseline_y = y + actual_bl;
                found_explicit_baseline = true;
            } else if (first_baseline_y == null) {
                first_baseline_y = y + actual_bl;
            }
        }
        k += 1;
    }

    const content_w = f32Max(final_w, inset_w + total_cols_w);
    const content_h = f32Max(final_h, inset_h + total_rows_h);

    let lay = Layout.zero();
    lay.size = Size<f32>{ width: final_w, height: final_h };
    lay.content_size = Size<f32>{ width: content_w, height: content_h };
    lay.scrollbar_size = scrollbar;
    lay.padding = padding;
    lay.border = border;
    lay.margin = margin;
    store.setLayout(node_id, lay);

    layoutAbsoluteChildren(store, node_id, lay.size, border, compute_child);

    return LayoutOutput{
        size: Size<f32>{ width: final_w, height: final_h },
        content_size: Size<f32>{ width: content_w, height: content_h },
        first_baseline_y: first_baseline_y,
    };
}
