// Observability & Distributed Tracing: W3C Trace Context, Span Tree & Critical Path,
// ASCII/JSON Waterfall Renderers, Cost/Token/Latency Aggregator, Z-Score Anomaly
// Detector, and OpenTelemetry OTLP/JSON Batch Exporter (100% pure CP).

import {
    currentTimeMs,
    trimWhitespace,
    startsWith,
    eqlIgnoreCase,
} from "./util.cp";
const std = @import("std");

import { ManagedVec, OwnedBytes } from "cap:col";

fn appendEscapedJsonOwned(buf: *OwnedBytes, s: string)! {
    try buf.appendByte('"');
    for (c of s) {
        switch (c) {
            '"' => try buf.appendSlice("\\\""),
            '\\' => try buf.appendSlice("\\\\"),
            '\n' => try buf.appendSlice("\\n"),
            '\r' => try buf.appendSlice("\\r"),
            '\t' => try buf.appendSlice("\\t"),
            0x08 => try buf.appendSlice("\\b"),
            0x0C => try buf.appendSlice("\\f"),
            else => {
                if (c < 0x20) {
                    const hex = "0123456789abcdef";
                    try buf.appendSlice("\\u00");
                    try buf.appendByte(hex[(c >> 4) & 0xF]);
                    try buf.appendByte(hex[c & 0xF]);
                } else {
                    try buf.appendByte(c);
                }
            },
        }
    }
    try buf.appendByte('"');
}

// ============================================================================
// Section 1: W3C Trace Context (TraceParent & TraceState)
// ============================================================================

pub const TRACE_FLAG_SAMPLED: u8 = 0x01;
pub const MAX_TRACESTATE_ENTRIES: usize = 32;

pub struct TraceParent {
    version: u8 = 0,
    trace_id: [16]u8 = [0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0],
    parent_id: [8]u8 = [0, 0, 0, 0, 0, 0, 0, 0],
    trace_flags: u8 = TRACE_FLAG_SAMPLED,

    pub fn isSampled(): bool {
        return (_.trace_flags & TRACE_FLAG_SAMPLED) != 0;
    }

    pub fn isValid(): bool {
        if (_.version == 0xFF) { return false; }
        let trace_nz = false;
        for (b of _.trace_id) {
            if (b != 0) { trace_nz = true; break; }
        }
        if (!trace_nz) { return false; }
        let span_nz = false;
        for (b of _.parent_id) {
            if (b != 0) { span_nz = true; break; }
        }
        return span_nz;
    }

    pub fn traceIdHex(allocator: std.mem.Allocator): !string {
        return try bytesToHexLower(allocator, &_.trace_id);
    }

    pub fn parentIdHex(allocator: std.mem.Allocator): !string {
        return try bytesToHexLower(allocator, &_.parent_id);
    }
}

pub fn parseTraceParent(header_raw: string): !TraceParent {
    let header = trimWhitespace(header_raw);
    // Exact W3C format: 2 + 1 + 32 + 1 + 16 + 1 + 2 = 55 chars
    if (header.len < 55) { return error.InvalidTraceParent; }
    if (header[2] != '-' || header[35] != '-' || header[52] != '-') {
        return error.InvalidTraceParent;
    }
    let version = try parseHexByteLower(header[0], header[1]);
    if (version == 0xFF) { return error.InvalidTraceParentVersion; }
    if (version == 0 && header.len != 55) { return error.InvalidTraceParent; }

    let tp = TraceParent{ version: version };
    let i: usize = 0;
    while (i < 16) {
        tp.trace_id[i] = try parseHexByteLower(header[3 + i * 2], header[4 + i * 2]);
        i += 1;
    }
    let j: usize = 0;
    while (j < 8) {
        tp.parent_id[j] = try parseHexByteLower(header[36 + j * 2], header[37 + j * 2]);
        j += 1;
    }
    tp.trace_flags = try parseHexByteLower(header[53], header[54]);
    if (!tp.isValid()) { return error.ZeroTraceOrSpanId; }
    return tp;
}

pub fn formatTraceParent(allocator: std.mem.Allocator, tp: TraceParent): !string {
    let out = try unsafe { allocator.alloc(u8, 55) };
    writeHexByteLower(out, 0, tp.version);
    out[2] = '-';
    let i: usize = 0;
    while (i < 16) {
        writeHexByteLower(out, 3 + i * 2, tp.trace_id[i]);
        i += 1;
    }
    out[35] = '-';
    let j: usize = 0;
    while (j < 8) {
        writeHexByteLower(out, 36 + j * 2, tp.parent_id[j]);
        j += 1;
    }
    out[52] = '-';
    writeHexByteLower(out, 53, tp.trace_flags);
    return out;
}

pub fn generateTraceIdBytes(seed: u64): [16]u8 {
    let out: [16]u8 = [0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0];
    let s1 = splitmix64(if (seed == 0) 0xA5A5A5A55A5A5A5A else seed);
    let s2 = splitmix64(s1 ^ 0x9E3779B97F4A7C15);
    if (s1 == 0 && s2 == 0) { s1 = 1; }
    let i: usize = 0;
    while (i < 8) {
        let shift: u6 = @intCast((7 - i) * 8);
        out[i] = @intCast((s1 >> shift) & 0xFF);
        out[8 + i] = @intCast((s2 >> shift) & 0xFF);
        i += 1;
    }
    return out;
}

pub fn generateSpanIdBytes(seed: u64): [8]u8 {
    let out: [8]u8 = [0, 0, 0, 0, 0, 0, 0, 0];
    let s = splitmix64(if (seed == 0) 0x517CC1B727220A95 else seed);
    if (s == 0) { s = 1; }
    let i: usize = 0;
    while (i < 8) {
        let shift: u6 = @intCast((7 - i) * 8);
        out[i] = @intCast((s >> shift) & 0xFF);
        i += 1;
    }
    return out;
}

pub fn createChildTraceParent(parent: TraceParent, child_seed: u64): TraceParent {
    return TraceParent{
        version: 0,
        trace_id: parent.trace_id,
        parent_id: generateSpanIdBytes(child_seed),
        trace_flags: parent.trace_flags,
    };
}

pub struct TraceStateEntry {
    key: string = "",
    value: string = "",
}

pub struct TraceState {
    entries: ManagedVec<TraceStateEntry> = ManagedVec<TraceStateEntry>.init(std.heap.page_allocator),

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        * = allocator;
        _.entries.deinit();
    }

    pub fn get(key: string): string? {
        for (e of _.entries.items) {
            if (std.mem.eql(u8, e.key, key)) { return e.value; }
        }
        return null;
    }

    pub fn set(*_, allocator: std.mem.Allocator, key: string, value: string): !void {
        if (!isValidTraceStateKey(key) || !isValidTraceStateValue(value)) {
            return error.InvalidTraceState;
        }
        // Remove existing if present, then insert at front per W3C spec
        let i: usize = 0;
        while (i < _.entries.items.len) {
            if (std.mem.eql(u8, _.entries.items[i].key, key)) {
                * = _.entries.orderedRemove(i);
                break;
            }
            i += 1;
        }
        if (_.entries.items.len >= MAX_TRACESTATE_ENTRIES) {
            * = _.entries.pop();
        }
        if (_.entries.buf.len == 0) _.entries.alloc = allocator;
        try _.entries.insert(0, TraceStateEntry{ key: key, value: value });
    }

    pub fn remove(*_, key: string): bool {
        let i: usize = 0;
        while (i < _.entries.items.len) {
            if (std.mem.eql(u8, _.entries.items[i].key, key)) {
                * = _.entries.orderedRemove(i);
                return true;
            }
            i += 1;
        }
        return false;
    }
}

pub fn parseTraceState(allocator: std.mem.Allocator, header: string): !TraceState {
    let ts = TraceState{ entries: ManagedVec<TraceStateEntry>.init(allocator) };
    errdefer ts.deinit(allocator);
    let iter = std.mem.splitScalar(u8, header, ',');
    while (part_raw := iter.next()) {
        let part = trimWhitespace(part_raw);
        if (part.len == 0) { continue; }
        let eq_idx = std.mem.indexOfScalar(u8, part, '=');
        if (eq_idx == null) { continue; }
        let eq = eq_idx.?;
        let key = part[0..eq];
        let val = part[eq + 1..];
        if (!isValidTraceStateKey(key) || !isValidTraceStateValue(val)) { continue; }
        if (ts.entries.items.len < MAX_TRACESTATE_ENTRIES) {
            try ts.entries.push(TraceStateEntry{ key: key, value: val });
        }
    }
    return ts;
}

pub fn formatTraceState(allocator: std.mem.Allocator, ts: *const TraceState): !string {
    let out = OwnedBytes.init(allocator);
    let i: usize = 0;
    while (i < ts.entries.items.len) {
        if (i > 0) { try out.appendByte(','); }
        try out.appendSlice(ts.entries.items[i].key);
        try out.appendByte('=');
        try out.appendSlice(ts.entries.items[i].value);
        i += 1;
    }
    return try out.toOwnedSlice();
}

fn isValidTraceStateKey(key: string): bool {
    if (key.len == 0 || key.len > 256) { return false; }
    let first = key[0];
    let first_ok = (first >= 'a' && first <= 'z') || (first >= '0' && first <= '9');
    if (!first_ok) { return false; }
    for (c of key) {
        let ok = (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') ||
            c == '_' || c == '-' || c == '*' || c == '/' || c == '@';
        if (!ok) { return false; }
    }
    return true;
}

fn isValidTraceStateValue(val: string): bool {
    if (val.len == 0 || val.len > 256) { return false; }
    for (c of val) {
        if (c < 0x20 || c > 0x7E || c == ',' || c == '=') { return false; }
    }
    return true;
}

// ============================================================================
// Section 2: Span Tree Builder & Critical Path Analyzer
// ============================================================================

pub enum ObsSpanKind {
    Internal,
    Server,
    Client,
    Producer,
    Consumer,

    pub fn otlpCode(): u8 {
        return switch (_) {
            .Internal => 1,
            .Server => 2,
            .Client => 3,
            .Producer => 4,
            .Consumer => 5,
        };
    }
}

pub enum SpanStatus {
    Unset,
    Ok,
    Error,

    pub fn otlpCode(): u8 {
        return switch (_) {
            .Unset => 0,
            .Ok => 1,
            .Error => 2,
        };
    }

    pub fn toString(): string {
        return switch (_) {
            .Unset => "unset",
            .Ok => "ok",
            .Error => "error",
        };
    }
}

pub enum AttrValueKind {
    String,
    Int,
    Float,
    Bool,
}

pub struct ObsSpanAttribute {
    key: string = "",
    kind: AttrValueKind = .String,
    str_val: string = "",
    int_val: i64 = 0,
    float_val: f64 = 0.0,
    bool_val: bool = false,

    pub static fn str(key: string, v: string): ObsSpanAttribute {
        return ObsSpanAttribute{ key: key, kind: .String, str_val: v };
    }

    pub static fn int(key: string, v: i64): ObsSpanAttribute {
        return ObsSpanAttribute{ key: key, kind: .Int, int_val: v };
    }

    pub static fn float(key: string, v: f64): ObsSpanAttribute {
        return ObsSpanAttribute{ key: key, kind: .Float, float_val: v };
    }

    pub static fn boolean(key: string, v: bool): ObsSpanAttribute {
        return ObsSpanAttribute{ key: key, kind: .Bool, bool_val: v };
    }
}

pub struct ObsSpanEvent {
    name: string = "",
    timestamp_ms: i64 = 0,
    detail: string = "",
}

pub struct TraceSpan {
    trace_id: string = "",
    span_id: string = "",
    parent_span_id: string = "",
    name: string = "",
    kind: ObsSpanKind = .Internal,
    status: SpanStatus = .Ok,
    status_message: string = "",
    start_ms: i64 = 0,
    end_ms: i64 = 0,
    model_id: string = "",
    tool_name: string = "",
    input_tokens: u64 = 0,
    output_tokens: u64 = 0,
    cost_usd: f64 = 0.0,
    attributes: []const ObsSpanAttribute = [],
    events: []const ObsSpanEvent = [],

    pub fn durationMs(): i64 {
        return if (_.end_ms >= _.start_ms) _.end_ms - _.start_ms else 0;
    }
}

pub struct SpanNode {
    span_index: usize = 0,
    parent_node: usize? = null,
    depth: u32 = 0,
    duration_ms: i64 = 0,
    self_time_ms: i64 = 0,
    subtree_critical_ms: i64 = 0,
    critical_child: usize? = null,
    on_critical_path: bool = false,
    children: ManagedVec<usize> = ManagedVec<usize>.init(std.heap.page_allocator),

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        * = allocator;
        _.children.deinit();
    }
}

pub struct SpanTree {
    nodes: ManagedVec<SpanNode> = ManagedVec<SpanNode>.init(std.heap.page_allocator),
    roots: ManagedVec<usize> = ManagedVec<usize>.init(std.heap.page_allocator),
    trace_start_ms: i64 = 0,
    trace_end_ms: i64 = 0,
    critical_path_ms: i64 = 0,
    critical_root: usize? = null,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        let i: usize = 0;
        while (i < _.nodes.items.len) {
            _.nodes.items[i].deinit(allocator);
            i += 1;
        }
        _.nodes.deinit();
        _.roots.deinit();
    }

    pub fn totalDurationMs(): i64 {
        return if (_.trace_end_ms >= _.trace_start_ms) _.trace_end_ms - _.trace_start_ms else 0;
    }
}

pub fn buildSpanTree(allocator: std.mem.Allocator, spans: []const TraceSpan): !SpanTree {
    let tree = SpanTree{
        nodes: ManagedVec<SpanNode>.init(allocator),
        roots: ManagedVec<usize>.init(allocator),
    };
    errdefer tree.deinit(allocator);
    if (spans.len == 0) { return tree; }

    tree.trace_start_ms = spans[0].start_ms;
    tree.trace_end_ms = spans[0].end_ms;

    let i: usize = 0;
    while (i < spans.len) {
        let sp = spans[i];
        if (sp.start_ms < tree.trace_start_ms) { tree.trace_start_ms = sp.start_ms; }
        if (sp.end_ms > tree.trace_end_ms) { tree.trace_end_ms = sp.end_ms; }
        let dur = sp.durationMs();
        try tree.nodes.push(SpanNode{
            span_index: i,
            duration_ms: dur,
            self_time_ms: dur,
            subtree_critical_ms: dur,
            children: ManagedVec<usize>.init(allocator),
        });
        i += 1;
    }

    // Link parent -> child relationships
    let c: usize = 0;
    while (c < spans.len) {
        let p_id = spans[c].parent_span_id;
        let parent_idx: usize? = null;
        if (p_id.len > 0) {
            let p: usize = 0;
            while (p < spans.len) {
                if (p != c && std.mem.eql(u8, spans[p].span_id, p_id)) {
                    parent_idx = p;
                    break;
                }
                p += 1;
            }
        }
        if (pidx := parent_idx) {
            tree.nodes.items[c].parent_node = pidx;
            try tree.nodes.items[pidx].children.push(c);
        } else {
            try tree.roots.push(c);
        }
        c += 1;
    }

    // Compute depths, self-times, and critical path via DFS
    let best_root_ms: i64 = -1;
    for (root_idx of tree.roots.items) {
        assignDepthAndCritical(&tree, spans, root_idx, 0, 0);
        let crit = tree.nodes.items[root_idx].subtree_critical_ms;
        if (crit > best_root_ms) {
            best_root_ms = crit;
            tree.critical_root = root_idx;
        }
    }
    if (best_root_ms > 0) {
        tree.critical_path_ms = best_root_ms;
    }
    if (cr := tree.critical_root) {
        markCriticalPath(&tree, cr);
    }
    return tree;
}

fn assignDepthAndCritical(
    tree: *SpanTree,
    spans: []const TraceSpan,
    node_idx: usize,
    depth: u32,
    guard: u32
) {
    if (guard > 128) { return; }
    tree.nodes.items[node_idx].depth = depth;
    let dur = tree.nodes.items[node_idx].duration_ms;

    let child_sum: i64 = 0;
    let max_child_crit: i64 = 0;
    let best_child: usize? = null;

    for (ch_idx of tree.nodes.items[node_idx].children.items) {
        assignDepthAndCritical(tree, spans, ch_idx, depth + 1, guard + 1);
        child_sum += tree.nodes.items[ch_idx].duration_ms;
        let c_crit = tree.nodes.items[ch_idx].subtree_critical_ms;
        if (c_crit > max_child_crit) {
            max_child_crit = c_crit;
            best_child = ch_idx;
        }
    }

    let self_ms = if (dur > child_sum) dur - child_sum else 0;
    tree.nodes.items[node_idx].self_time_ms = self_ms;
    tree.nodes.items[node_idx].critical_child = best_child;
    let crit_total = @max(dur, self_ms + max_child_crit);
    tree.nodes.items[node_idx].subtree_critical_ms = crit_total;
}

fn markCriticalPath(tree: *SpanTree, start_idx: usize) {
    let cur_opt: usize? = start_idx;
    let guard: u32 = 0;
    while (cur_opt != null && guard < 128) {
        let idx = cur_opt.?;
        tree.nodes.items[idx].on_critical_path = true;
        cur_opt = tree.nodes.items[idx].critical_child;
        guard += 1;
    }
}

pub fn computeCriticalPathMs(tree: *const SpanTree): i64 {
    return tree.critical_path_ms;
}

pub fn getCriticalPathSpanIds(
    allocator: std.mem.Allocator,
    tree: *const SpanTree,
    spans: []const TraceSpan
): ![]string {
    let out = ManagedVec<string>.init(allocator);
    let cur_opt = tree.critical_root;
    let guard: u32 = 0;
    while (cur_opt != null && guard < 128) {
        let idx = cur_opt.?;
        try out.push(spans[tree.nodes.items[idx].span_index].span_id);
        cur_opt = tree.nodes.items[idx].critical_child;
        guard += 1;
    }
    return try out.toOwnedSlice();
}

// ============================================================================
// Section 3: ASCII & JSON Waterfall Timeline Renderers
// ============================================================================

pub struct WaterfallOptions {
    bar_width: usize = 40,
    name_width: usize = 28,
    show_tokens: bool = true,
    show_cost: bool = true,
    highlight_critical_path: bool = true,
}

pub fn renderTraceWaterfallAscii(
    allocator: std.mem.Allocator,
    tree: *const SpanTree,
    spans: []const TraceSpan,
    opts: WaterfallOptions
): !string {
    let out = OwnedBytes.init(allocator);

    let total_ms = @max(1, tree.totalDurationMs());
    let hdr = try std.fmt.allocPrint(
        allocator,
        "Trace Waterfall | total={d}ms | critical_path={d}ms | spans={d}\n",
        .{ tree.totalDurationMs(), tree.critical_path_ms, spans.len }
    );
    defer { unsafe { allocator.free(hdr); } }
    try out.appendSlice(hdr);

    for (root_idx of tree.roots.items) {
        try appendAsciiNode(allocator, &out, tree, spans, root_idx, total_ms, opts, 0);
    }
    return try out.toOwnedSlice();
}

fn appendAsciiNode(
    allocator: std.mem.Allocator,
    out: *OwnedBytes,
    tree: *const SpanTree,
    spans: []const TraceSpan,
    node_idx: usize,
    total_ms: i64,
    opts: WaterfallOptions,
    guard: u32
): !void {
    if (guard > 64) { return; }
    let node = tree.nodes.items[node_idx];
    let sp = spans[node.span_index];

    let label = OwnedBytes.init(allocator);
    let d: u32 = 0;
    while (d < node.depth) {
        try label.appendSlice("  ");
        d += 1;
    }
    if (node.depth > 0) {
        try label.appendSlice("|-");
    }
    try label.appendSlice(sp.name);

    let col_w = @max(12, opts.name_width);
    if (label.items.len >= col_w) {
        try out.appendSlice(label.items[0..col_w]);
    } else {
        try out.appendSlice(label.items);
        let pad = col_w - label.items.len;
        let k: usize = 0;
        while (k < pad) {
            try out.appendByte(' ');
            k += 1;
        }
    }

    try out.appendSlice(" |");
    let bar_w = @max(10, opts.bar_width);
    let offset_ms = if (sp.start_ms >= tree.trace_start_ms) sp.start_ms - tree.trace_start_ms else 0;
    let start_col: usize = @intCast(@min(@as(i64, @intCast(bar_w - 1)), @divTrunc(offset_ms * @as(i64, @intCast(bar_w)), total_ms)));
    let span_cols_raw: i64 = @divTrunc(node.duration_ms * @as(i64, @intCast(bar_w)), total_ms);
    let span_cols: usize = @intCast(@max(1, span_cols_raw));
    let end_col = @min(bar_w, start_col + span_cols);

    let fill_ch: u8 = if (sp.status == .Error) '!' else if (opts.highlight_critical_path && node.on_critical_path) '#' else '=';
    let col: usize = 0;
    while (col < bar_w) {
        if (col >= start_col && col < end_col) {
            try out.appendByte(fill_ch);
        } else {
            try out.appendByte('.');
        }
        col += 1;
    }

    let suffix = try std.fmt.allocPrint(allocator, "| {d}ms (self {d}ms)", .{ node.duration_ms, node.self_time_ms });
    defer { unsafe { allocator.free(suffix); } }
    try out.appendSlice(suffix);

    if (opts.show_tokens && (sp.input_tokens > 0 || sp.output_tokens > 0)) {
        let tok_s = try std.fmt.allocPrint(allocator, " tok={d}/{d}", .{ sp.input_tokens, sp.output_tokens });
        defer { unsafe { allocator.free(tok_s); } }
        try out.appendSlice(tok_s);
    }
    if (opts.show_cost && sp.cost_usd > 0.0) {
        let cost_s = try std.fmt.allocPrint(allocator, " ${d:.5}", .{sp.cost_usd});
        defer { unsafe { allocator.free(cost_s); } }
        try out.appendSlice(cost_s);
    }
    if (node.on_critical_path && opts.highlight_critical_path) {
        try out.appendSlice(" [CRIT]");
    }
    try out.appendByte('\n');

    for (ch_idx of node.children.items) {
        try appendAsciiNode(allocator, out, tree, spans, ch_idx, total_ms, opts, guard + 1);
    }
}

pub fn renderTraceWaterfallJson(
    allocator: std.mem.Allocator,
    tree: *const SpanTree,
    spans: []const TraceSpan
): !string {
    let out = OwnedBytes.init(allocator);

    let trace_id = if (spans.len > 0) spans[0].trace_id else "";
    try out.appendSlice("{\"traceId\":");
    try appendEscapedJsonOwned(&out, trace_id);
    let meta = try std.fmt.allocPrint(
        allocator,
        ",\"startMs\":{d},\"endMs\":{d},\"totalDurationMs\":{d},\"criticalPathMs\":{d},\"nodes\":[",
        .{ tree.trace_start_ms, tree.trace_end_ms, tree.totalDurationMs(), tree.critical_path_ms }
    );
    defer { unsafe { allocator.free(meta); } }
    try out.appendSlice(meta);

    let i: usize = 0;
    while (i < tree.nodes.items.len) {
        if (i > 0) { try out.appendByte(','); }
        let n = tree.nodes.items[i];
        let sp = spans[n.span_index];
        let offset = if (sp.start_ms >= tree.trace_start_ms) sp.start_ms - tree.trace_start_ms else 0;
        try out.appendSlice("{\"spanId\":");
        try appendEscapedJsonOwned(&out, sp.span_id);
        try out.appendSlice(",\"parentSpanId\":");
        try appendEscapedJsonOwned(&out, sp.parent_span_id);
        try out.appendSlice(",\"name\":");
        try appendEscapedJsonOwned(&out, sp.name);
        try out.appendSlice(",\"status\":");
        try appendEscapedJsonOwned(&out, sp.status.toString());
        let nums = try std.fmt.allocPrint(
            allocator,
            ",\"depth\":{d},\"offsetMs\":{d},\"durationMs\":{d},\"selfTimeMs\":{d},\"onCriticalPath\":{s},\"inputTokens\":{d},\"outputTokens\":{d},\"costUsd\":{d:.6}}}",
            .{
                n.depth,
                offset,
                n.duration_ms,
                n.self_time_ms,
                if (n.on_critical_path) "true" else "false",
                sp.input_tokens,
                sp.output_tokens,
                sp.cost_usd,
            }
        );
        defer { unsafe { allocator.free(nums); } }
        try out.appendSlice(nums);
        i += 1;
    }
    try out.appendSlice("]}");
    return try out.toOwnedSlice();
}

// ============================================================================
// Section 4: Per-Model & Per-Tool Cost/Token/Latency Aggregator
// ============================================================================

pub struct ObsModelPricing {
    model_prefix: string = "",
    input_per_1m_usd: f64 = 0.0,
    output_per_1m_usd: f64 = 0.0,
}

pub const DEFAULT_MODEL_PRICING: [6]ObsModelPricing = [
    ObsModelPricing{ model_prefix: "gpt-4o-mini", input_per_1m_usd: 0.15, output_per_1m_usd: 0.60 },
    ObsModelPricing{ model_prefix: "gpt-4o", input_per_1m_usd: 2.50, output_per_1m_usd: 10.00 },
    ObsModelPricing{ model_prefix: "claude-3-5-sonnet", input_per_1m_usd: 3.00, output_per_1m_usd: 15.00 },
    ObsModelPricing{ model_prefix: "claude-3-5-haiku", input_per_1m_usd: 0.80, output_per_1m_usd: 4.00 },
    ObsModelPricing{ model_prefix: "gemini-2.0-flash", input_per_1m_usd: 0.10, output_per_1m_usd: 0.40 },
    ObsModelPricing{ model_prefix: "gemini-2.5-pro", input_per_1m_usd: 1.25, output_per_1m_usd: 10.00 },
];

pub fn estimateModelCostUsd(model_id: string, input_tokens: u64, output_tokens: u64): f64 {
    for (p of DEFAULT_MODEL_PRICING) {
        if (startsWith(model_id, p.model_prefix)) {
            let in_c = (@as(f64, @floatFromInt(input_tokens)) / 1_000_000.0) * p.input_per_1m_usd;
            let out_c = (@as(f64, @floatFromInt(output_tokens)) / 1_000_000.0) * p.output_per_1m_usd;
            return in_c + out_c;
        }
    }
    return 0.0;
}

pub struct ObsLatencyPercentiles {
    p50_ms: f64 = 0.0,
    p95_ms: f64 = 0.0,
    p99_ms: f64 = 0.0,
}

pub struct ModelStats {
    model_id: string = "",
    call_count: u64 = 0,
    error_count: u64 = 0,
    total_input_tokens: u64 = 0,
    total_output_tokens: u64 = 0,
    total_cost_usd: f64 = 0.0,
    min_latency_ms: f64 = 1.0e18,
    max_latency_ms: f64 = 0.0,
    sum_latency_ms: f64 = 0.0,
    latencies: ManagedVec<f64> = ManagedVec<f64>.init(std.heap.page_allocator),

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        * = allocator;
        _.latencies.deinit();
    }

    pub fn avgLatencyMs(): f64 {
        if (_.call_count == 0) { return 0.0; }
        return _.sum_latency_ms / @as(f64, @floatFromInt(_.call_count));
    }

    pub fn errorRate(): f64 {
        if (_.call_count == 0) { return 0.0; }
        return @as(f64, @floatFromInt(_.error_count)) / @as(f64, @floatFromInt(_.call_count));
    }
}

pub struct ToolStats {
    tool_name: string = "",
    call_count: u64 = 0,
    error_count: u64 = 0,
    min_duration_ms: f64 = 1.0e18,
    max_duration_ms: f64 = 0.0,
    sum_duration_ms: f64 = 0.0,
    durations: ManagedVec<f64> = ManagedVec<f64>.init(std.heap.page_allocator),

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        * = allocator;
        _.durations.deinit();
    }

    pub fn avgDurationMs(): f64 {
        if (_.call_count == 0) { return 0.0; }
        return _.sum_duration_ms / @as(f64, @floatFromInt(_.call_count));
    }

    pub fn errorRate(): f64 {
        if (_.call_count == 0) { return 0.0; }
        return @as(f64, @floatFromInt(_.error_count)) / @as(f64, @floatFromInt(_.call_count));
    }
}

pub struct ObservabilityAggregator {
    allocator: std.mem.Allocator,
    models: ManagedVec<ModelStats> = ManagedVec<ModelStats>.init(std.heap.page_allocator),
    tools: ManagedVec<ToolStats> = ManagedVec<ToolStats>.init(std.heap.page_allocator),

    pub static fn init(allocator: std.mem.Allocator): ObservabilityAggregator {
        return ObservabilityAggregator{
            allocator: allocator,
            models: ManagedVec<ModelStats>.init(allocator),
            tools: ManagedVec<ToolStats>.init(allocator),
        };
    }

    pub fn deinit(*_) {
        let i: usize = 0;
        while (i < _.models.items.len) {
            _.models.items[i].deinit(_.allocator);
            i += 1;
        }
        _.models.deinit();
        let j: usize = 0;
        while (j < _.tools.items.len) {
            _.tools.items[j].deinit(_.allocator);
            j += 1;
        }
        _.tools.deinit();
    }

    pub fn recordModelCall(
        *_,
        model_id: string,
        latency_ms: f64,
        input_tokens: u64,
        output_tokens: u64,
        cost_usd: f64,
        is_error: bool
    ): !void {
        let eff_cost = if (cost_usd > 0.0) cost_usd else estimateModelCostUsd(model_id, input_tokens, output_tokens);
        let idx_opt: usize? = null;
        let i: usize = 0;
        while (i < _.models.items.len) {
            if (std.mem.eql(u8, _.models.items[i].model_id, model_id)) {
                idx_opt = i;
                break;
            }
            i += 1;
        }
        let idx: usize = 0;
        if (found := idx_opt) {
            idx = found;
        } else {
            if (_.models.buf.len == 0) _.models.alloc = _.allocator;
            try _.models.push(ModelStats{
                model_id: model_id,
                latencies: ManagedVec<f64>.init(_.allocator),
            });
            idx = _.models.items.len - 1;
        }

        _.models.items[idx].call_count += 1;
        if (is_error) { _.models.items[idx].error_count += 1; }
        _.models.items[idx].total_input_tokens += input_tokens;
        _.models.items[idx].total_output_tokens += output_tokens;
        _.models.items[idx].total_cost_usd += eff_cost;
        if (latency_ms < _.models.items[idx].min_latency_ms) { _.models.items[idx].min_latency_ms = latency_ms; }
        if (latency_ms > _.models.items[idx].max_latency_ms) { _.models.items[idx].max_latency_ms = latency_ms; }
        _.models.items[idx].sum_latency_ms += latency_ms;
        try _.models.items[idx].latencies.push(latency_ms);
    }

    pub fn recordToolCall(*_, tool_name: string, duration_ms: f64, is_error: bool): !void {
        let idx_opt: usize? = null;
        let i: usize = 0;
        while (i < _.tools.items.len) {
            if (std.mem.eql(u8, _.tools.items[i].tool_name, tool_name)) {
                idx_opt = i;
                break;
            }
            i += 1;
        }
        let idx: usize = 0;
        if (found := idx_opt) {
            idx = found;
        } else {
            if (_.tools.buf.len == 0) _.tools.alloc = _.allocator;
            try _.tools.push(ToolStats{
                tool_name: tool_name,
                durations: ManagedVec<f64>.init(_.allocator),
            });
            idx = _.tools.items.len - 1;
        }

        _.tools.items[idx].call_count += 1;
        if (is_error) { _.tools.items[idx].error_count += 1; }
        if (duration_ms < _.tools.items[idx].min_duration_ms) { _.tools.items[idx].min_duration_ms = duration_ms; }
        if (duration_ms > _.tools.items[idx].max_duration_ms) { _.tools.items[idx].max_duration_ms = duration_ms; }
        _.tools.items[idx].sum_duration_ms += duration_ms;
        try _.tools.items[idx].durations.push(duration_ms);
    }

    pub fn recordSpan(*_, sp: TraceSpan): !void {
        let dur: f64 = @floatFromInt(sp.durationMs());
        let is_err = (sp.status == .Error);
        if (sp.model_id.len > 0) {
            try _.recordModelCall(sp.model_id, dur, sp.input_tokens, sp.output_tokens, sp.cost_usd, is_err);
        }
        if (sp.tool_name.len > 0) {
            try _.recordToolCall(sp.tool_name, dur, is_err);
        }
    }

    pub fn getModelStats(model_id: string): ModelStats? {
        for (m of _.models.items) {
            if (std.mem.eql(u8, m.model_id, model_id)) { return m; }
        }
        return null;
    }

    pub fn getToolStats(tool_name: string): ToolStats? {
        for (t of _.tools.items) {
            if (std.mem.eql(u8, t.tool_name, tool_name)) { return t; }
        }
        return null;
    }

    pub fn totalCostUsd(): f64 {
        let sum: f64 = 0.0;
        for (m of _.models.items) { sum += m.total_cost_usd; }
        return sum;
    }

    pub fn summaryJson(allocator: std.mem.Allocator): !string {
        let out = OwnedBytes.init(allocator);
        let hdr = try std.fmt.allocPrint(allocator, "{{\"totalCostUsd\":{d:.6},\"models\":[", .{_.totalCostUsd()});
        defer { unsafe { allocator.free(hdr); } }
        try out.appendSlice(hdr);

        let i: usize = 0;
        while (i < _.models.items.len) {
            if (i > 0) { try out.appendByte(','); }
            let m = _.models.items[i];
            let p = try computeObsLatencyPercentiles(allocator, m.latencies.items);
            try out.appendSlice("{\"modelId\":");
            try appendEscapedJsonOwned(&out, m.model_id);
            let body = try std.fmt.allocPrint(
                allocator,
                ",\"calls\":{d},\"errors\":{d},\"inputTokens\":{d},\"outputTokens\":{d},\"costUsd\":{d:.6},\"avgMs\":{d:.2},\"p50Ms\":{d:.2},\"p95Ms\":{d:.2},\"p99Ms\":{d:.2}}}",
                .{ m.call_count, m.error_count, m.total_input_tokens, m.total_output_tokens, m.total_cost_usd, m.avgLatencyMs(), p.p50_ms, p.p95_ms, p.p99_ms }
            );
            defer { unsafe { allocator.free(body); } }
            try out.appendSlice(body);
            i += 1;
        }

        try out.appendSlice("],\"tools\":[");
        let j: usize = 0;
        while (j < _.tools.items.len) {
            if (j > 0) { try out.appendByte(','); }
            let t = _.tools.items[j];
            try out.appendSlice("{\"toolName\":");
            try appendEscapedJsonOwned(&out, t.tool_name);
            let body = try std.fmt.allocPrint(
                allocator,
                ",\"calls\":{d},\"errors\":{d},\"avgMs\":{d:.2},\"errorRate\":{d:.4}}}",
                .{ t.call_count, t.error_count, t.avgDurationMs(), t.errorRate() }
            );
            defer { unsafe { allocator.free(body); } }
            try out.appendSlice(body);
            j += 1;
        }
        try out.appendSlice("]}");
        return try out.toOwnedSlice();
    }
}

pub fn computeObsLatencyPercentiles(allocator: std.mem.Allocator, values: []const f64): !ObsLatencyPercentiles {
    if (values.len == 0) { return ObsLatencyPercentiles{}; }
    let sorted = try unsafe { allocator.dupe(f64, values) };
    defer { unsafe { allocator.free(sorted); } }
    // Insertion sort (deterministic, zero-dependency, fast for typical trace windows)
    let i: usize = 1;
    while (i < sorted.len) {
        let key = sorted[i];
        let j = i;
        while (j > 0 && sorted[j - 1] > key) {
            sorted[j] = sorted[j - 1];
            j -= 1;
        }
        sorted[j] = key;
        i += 1;
    }
    return ObsLatencyPercentiles{
        p50_ms: pickPercentile(sorted, 0.50),
        p95_ms: pickPercentile(sorted, 0.95),
        p99_ms: pickPercentile(sorted, 0.99),
    };
}

fn pickPercentile(sorted: []const f64, q: f64): f64 {
    if (sorted.len == 0) { return 0.0; }
    if (sorted.len == 1) { return sorted[0]; }
    let pos = q * @as(f64, @floatFromInt(sorted.len - 1));
    let lo: usize = @intFromFloat(@floor(pos));
    let hi = @min(sorted.len - 1, lo + 1);
    let frac = pos - @as(f64, @floatFromInt(lo));
    return sorted[lo] * (1.0 - frac) + sorted[hi] * frac;
}

// ============================================================================
// Section 5: Z-Score Latency Spike & Error-Burst Anomaly Detector
// ============================================================================

pub enum AnomalyKind {
    LatencySpike,
    ErrorBurst,
    TokenSpike,
}

pub enum AnomalySeverity {
    Warning,
    Critical,

    pub fn toString(): string {
        return switch (_) {
            .Warning => "warning",
            .Critical => "critical",
        };
    }
}

pub struct AnomalyConfig {
    latency_window_size: usize = 64,
    min_baseline_samples: usize = 8,
    z_score_warn: f64 = 2.5,
    z_score_critical: f64 = 4.0,
    error_window_size: usize = 20,
    error_rate_warn: f64 = 0.25,
    error_rate_critical: f64 = 0.50,
    min_error_samples: usize = 5,
}

pub struct AnomalyAlert {
    kind: AnomalyKind = .LatencySpike,
    severity: AnomalySeverity = .Warning,
    source_name: string = "",
    observed_value: f64 = 0.0,
    baseline_mean: f64 = 0.0,
    baseline_stddev: f64 = 0.0,
    z_score: f64 = 0.0,
    timestamp_ms: i64 = 0,
    message: string = "",
}

pub struct AnomalyDetector {
    allocator: std.mem.Allocator,
    cfg: AnomalyConfig = AnomalyConfig{},
    latency_window: ManagedVec<f64> = ManagedVec<f64>.init(std.heap.page_allocator),
    error_window: ManagedVec<bool> = ManagedVec<bool>.init(std.heap.page_allocator),
    alerts: ManagedVec<AnomalyAlert> = ManagedVec<AnomalyAlert>.init(std.heap.page_allocator),

    pub static fn init(allocator: std.mem.Allocator, cfg: AnomalyConfig): AnomalyDetector {
        return AnomalyDetector{
            allocator: allocator,
            cfg: cfg,
            latency_window: ManagedVec<f64>.init(allocator),
            error_window: ManagedVec<bool>.init(allocator),
            alerts: ManagedVec<AnomalyAlert>.init(allocator),
        };
    }

    pub fn deinit(*_) {
        _.latency_window.deinit();
        _.error_window.deinit();
        _.alerts.deinit();
    }

    pub fn reset(*_) {
        _.latency_window.clearRetainingCapacity();
        _.error_window.clearRetainingCapacity();
        _.alerts.clearRetainingCapacity();
    }

    pub fn observeLatency(*_, source_name: string, latency_ms: f64, now_ms: i64): !AnomalyAlert? {
        let alert: AnomalyAlert? = null;
        if (_.latency_window.items.len >= _.cfg.min_baseline_samples) {
            let stats = computeMeanAndStddev(_.latency_window.items);
            let denom = @max(1.0, stats.stddev);
            let z = (latency_ms - stats.mean) / denom;
            if (z >= _.cfg.z_score_critical) {
                let a = AnomalyAlert{
                    kind: .LatencySpike,
                    severity: .Critical,
                    source_name: source_name,
                    observed_value: latency_ms,
                    baseline_mean: stats.mean,
                    baseline_stddev: stats.stddev,
                    z_score: z,
                    timestamp_ms: now_ms,
                    message: "critical latency spike detected",
                };
                if (_.alerts.buf.len == 0) _.alerts.alloc = _.allocator;
                try _.alerts.push(a);
                alert = a;
            } else if (z >= _.cfg.z_score_warn) {
                let a = AnomalyAlert{
                    kind: .LatencySpike,
                    severity: .Warning,
                    source_name: source_name,
                    observed_value: latency_ms,
                    baseline_mean: stats.mean,
                    baseline_stddev: stats.stddev,
                    z_score: z,
                    timestamp_ms: now_ms,
                    message: "elevated latency spike detected",
                };
                if (_.alerts.buf.len == 0) _.alerts.alloc = _.allocator;
                try _.alerts.push(a);
                alert = a;
            }
        }

        if (_.latency_window.items.len >= _.cfg.latency_window_size && _.cfg.latency_window_size > 0) {
            * = _.latency_window.orderedRemove(0);
        }
        if (_.latency_window.buf.len == 0) _.latency_window.alloc = _.allocator;
        try _.latency_window.push(latency_ms);
        return alert;
    }

    pub fn observeOutcome(*_, source_name: string, is_error: bool, now_ms: i64): !AnomalyAlert? {
        if (_.error_window.items.len >= _.cfg.error_window_size && _.cfg.error_window_size > 0) {
            * = _.error_window.orderedRemove(0);
        }
        if (_.error_window.buf.len == 0) _.error_window.alloc = _.allocator;
        try _.error_window.push(is_error);

        if (_.error_window.items.len < _.cfg.min_error_samples) { return null; }
        let errs: usize = 0;
        for (e of _.error_window.items) {
            if (e) { errs += 1; }
        }
        let rate = @as(f64, @floatFromInt(errs)) / @as(f64, @floatFromInt(_.error_window.items.len));
        if (rate >= _.cfg.error_rate_critical) {
            let a = AnomalyAlert{
                kind: .ErrorBurst,
                severity: .Critical,
                source_name: source_name,
                observed_value: rate,
                baseline_mean: _.cfg.error_rate_warn,
                timestamp_ms: now_ms,
                message: "critical error burst detected",
            };
            if (_.alerts.buf.len == 0) _.alerts.alloc = _.allocator;
            try _.alerts.push(a);
            return a;
        } else if (rate >= _.cfg.error_rate_warn) {
            let a = AnomalyAlert{
                kind: .ErrorBurst,
                severity: .Warning,
                source_name: source_name,
                observed_value: rate,
                baseline_mean: _.cfg.error_rate_warn,
                timestamp_ms: now_ms,
                message: "warning error rate threshold exceeded",
            };
            if (_.alerts.buf.len == 0) _.alerts.alloc = _.allocator;
            try _.alerts.push(a);
            return a;
        }
        return null;
    }

    pub fn observeSpan(*_, sp: TraceSpan): !usize {
        let count: usize = 0;
        let lat: f64 = @floatFromInt(sp.durationMs());
        let src = if (sp.model_id.len > 0) sp.model_id else sp.name;
        let ts = if (sp.end_ms > 0) sp.end_ms else currentTimeMs();
        if (try _.observeLatency(src, lat, ts) != null) { count += 1; }
        if (try _.observeOutcome(src, sp.status == .Error, ts) != null) { count += 1; }
        return count;
    }
}

struct MeanStddev {
    mean: f64 = 0.0,
    stddev: f64 = 0.0,
}

fn computeMeanAndStddev(values: []const f64): MeanStddev {
    if (values.len == 0) { return MeanStddev{}; }
    let sum: f64 = 0.0;
    for (v of values) { sum += v; }
    let mean = sum / @as(f64, @floatFromInt(values.len));
    let var_sum: f64 = 0.0;
    for (v of values) {
        let d = v - mean;
        var_sum += d * d;
    }
    let variance = var_sum / @as(f64, @floatFromInt(values.len));
    return MeanStddev{ mean: mean, stddev: @sqrt(variance) };
}

// ============================================================================
// Section 6: OpenTelemetry OTLP/JSON Batch Payload Builder
// ============================================================================

pub struct OtlpResourceInfo {
    service_name: string = "ai-sdk-cp",
    service_version: string = "7.1.1",
    deployment_env: string = "production",
    scope_name: string = "cp.ai.telemetry",
    scope_version: string = "7.1.1",
}

pub fn buildOtlpTracePayloadJson(
    allocator: std.mem.Allocator,
    resource: OtlpResourceInfo,
    spans: []const TraceSpan
): !string {
    let out = OwnedBytes.init(allocator);

    try out.appendSlice("{\"resourceSpans\":[{\"resource\":{\"attributes\":[");
    try appendOtlpAttr(allocator, &out, ObsSpanAttribute.str("service.name", resource.service_name));
    try out.appendByte(',');
    try appendOtlpAttr(allocator, &out, ObsSpanAttribute.str("service.version", resource.service_version));
    try out.appendByte(',');
    try appendOtlpAttr(allocator, &out, ObsSpanAttribute.str("deployment.environment", resource.deployment_env));
    try out.appendSlice("]},\"scopeSpans\":[{\"scope\":{\"name\":");
    try appendEscapedJsonOwned(&out, resource.scope_name);
    try out.appendSlice(",\"version\":");
    try appendEscapedJsonOwned(&out, resource.scope_version);
    try out.appendSlice("},\"spans\":[");

    let i: usize = 0;
    while (i < spans.len) {
        if (i > 0) { try out.appendByte(','); }
        try appendOtlpSpan(allocator, &out, spans[i]);
        i += 1;
    }

    try out.appendSlice("]}]}]}");
    return try out.toOwnedSlice();
}

fn appendOtlpSpan(
    allocator: std.mem.Allocator,
    out: *OwnedBytes,
    sp: TraceSpan
): !void {
    try out.appendSlice("{\"traceId\":");
    try appendEscapedJsonOwned(out, sp.trace_id);
    try out.appendSlice(",\"spanId\":");
    try appendEscapedJsonOwned(out, sp.span_id);
    if (sp.parent_span_id.len > 0) {
        try out.appendSlice(",\"parentSpanId\":");
        try appendEscapedJsonOwned(out, sp.parent_span_id);
    }
    try out.appendSlice(",\"name\":");
    try appendEscapedJsonOwned(out, sp.name);
    let start_ns: i128 = @as(i128, sp.start_ms) * 1_000_000;
    let end_ns: i128 = @as(i128, sp.end_ms) * 1_000_000;
    let timing = try std.fmt.allocPrint(
        allocator,
        ",\"kind\":{d},\"startTimeUnixNano\":\"{d}\",\"endTimeUnixNano\":\"{d}\",\"attributes\":[",
        .{ sp.kind.otlpCode(), start_ns, end_ns }
    );
    defer { unsafe { allocator.free(timing); } }
    try out.appendSlice(timing);

    let first_attr = true;
    if (sp.model_id.len > 0) {
        try appendOtlpAttr(allocator, out, ObsSpanAttribute.str("gen_ai.request.model", sp.model_id));
        first_attr = false;
    }
    if (sp.tool_name.len > 0) {
        if (!first_attr) { try out.appendByte(','); }
        try appendOtlpAttr(allocator, out, ObsSpanAttribute.str("gen_ai.tool.name", sp.tool_name));
        first_attr = false;
    }
    if (sp.input_tokens > 0) {
        if (!first_attr) { try out.appendByte(','); }
        try appendOtlpAttr(allocator, out, ObsSpanAttribute.int("gen_ai.usage.input_tokens", @intCast(sp.input_tokens)));
        first_attr = false;
    }
    if (sp.output_tokens > 0) {
        if (!first_attr) { try out.appendByte(','); }
        try appendOtlpAttr(allocator, out, ObsSpanAttribute.int("gen_ai.usage.output_tokens", @intCast(sp.output_tokens)));
        first_attr = false;
    }
    if (sp.cost_usd > 0.0) {
        if (!first_attr) { try out.appendByte(','); }
        try appendOtlpAttr(allocator, out, ObsSpanAttribute.float("gen_ai.usage.cost_usd", sp.cost_usd));
        first_attr = false;
    }
    for (attr of sp.attributes) {
        if (!first_attr) { try out.appendByte(','); }
        try appendOtlpAttr(allocator, out, attr);
        first_attr = false;
    }

    try out.appendSlice("],\"events\":[");
    let e_idx: usize = 0;
    while (e_idx < sp.events.len) {
        if (e_idx > 0) { try out.appendByte(','); }
        let ev = sp.events[e_idx];
        let ev_ns: i128 = @as(i128, ev.timestamp_ms) * 1_000_000;
        let ev_pre = try std.fmt.allocPrint(allocator, "{{\"timeUnixNano\":\"{d}\",\"name\":", .{ev_ns});
        defer { unsafe { allocator.free(ev_pre); } }
        try out.appendSlice(ev_pre);
        try appendEscapedJsonOwned(out, ev.name);
        try out.appendSlice(",\"attributes\":[");
        if (ev.detail.len > 0) {
            try appendOtlpAttr(allocator, out, ObsSpanAttribute.str("detail", ev.detail));
        }
        try out.appendSlice("]}");
        e_idx += 1;
    }

    let st_pre = try std.fmt.allocPrint(allocator, "],\"status\":{{\"code\":{d},\"message\":", .{sp.status.otlpCode()});
    defer { unsafe { allocator.free(st_pre); } }
    try out.appendSlice(st_pre);
    try appendEscapedJsonOwned(out, sp.status_message);
    try out.appendSlice("}}");
}

fn appendOtlpAttr(
    allocator: std.mem.Allocator,
    out: *OwnedBytes,
    attr: ObsSpanAttribute
): !void {
    try out.appendSlice("{\"key\":");
    try appendEscapedJsonOwned(out, attr.key);
    try out.appendSlice(",\"value\":{");
    switch (attr.kind) {
        .String => {
            try out.appendSlice("\"stringValue\":");
            try appendEscapedJsonOwned(out, attr.str_val);
        },
        .Int => {
            let s = try std.fmt.allocPrint(allocator, "\"intValue\":\"{d}\"", .{attr.int_val});
            defer { unsafe { allocator.free(s); } }
            try out.appendSlice(s);
        },
        .Float => {
            let s = try std.fmt.allocPrint(allocator, "\"doubleValue\":{d:.6}", .{attr.float_val});
            defer { unsafe { allocator.free(s); } }
            try out.appendSlice(s);
        },
        .Bool => {
            try out.appendSlice(if (attr.bool_val) "\"boolValue\":true" else "\"boolValue\":false");
        },
    }
    try out.appendSlice("}}");
}

// ============================================================================
// Section 7: Hex Encoding, PRNG & Span Collector Helpers
// ============================================================================

const HEX_LOWER: string = "0123456789abcdef";

fn splitmix64(x_in: u64): u64 {
    let z = x_in +% 0x9E3779B97F4A7C15;
    z = (z ^ (z >> 30)) *% 0xBF58476D1CE4E5B9;
    z = (z ^ (z >> 27)) *% 0x94D049BB133111EB;
    return z ^ (z >> 31);
}

fn parseHexNibbleLower(c: u8): !u8 {
    if (c >= '0' && c <= '9') { return c - '0'; }
    if (c >= 'a' && c <= 'f') { return c - 'a' + 10; }
    return error.InvalidHexChar;
}

fn parseHexByteLower(hi_c: u8, lo_c: u8): !u8 {
    let hi = try parseHexNibbleLower(hi_c);
    let lo = try parseHexNibbleLower(lo_c);
    return (hi << 4) | lo;
}

fn writeHexByteLower(buf: []u8, offset: usize, b: u8) {
    buf[offset] = HEX_LOWER[(b >> 4) & 0x0F];
    buf[offset + 1] = HEX_LOWER[b & 0x0F];
}

pub fn bytesToHexLower(allocator: std.mem.Allocator, bytes: []const u8): !string {
    let out = try unsafe { allocator.alloc(u8, bytes.len * 2) };
    let i: usize = 0;
    while (i < bytes.len) {
        writeHexByteLower(out, i * 2, bytes[i]);
        i += 1;
    }
    return out;
}

pub struct InMemorySpanCollector {
    allocator: std.mem.Allocator,
    spans: ManagedVec<TraceSpan> = ManagedVec<TraceSpan>.init(std.heap.page_allocator),

    pub static fn init(allocator: std.mem.Allocator): InMemorySpanCollector {
        return InMemorySpanCollector{
            allocator: allocator,
            spans: ManagedVec<TraceSpan>.init(allocator),
        };
    }

    pub fn deinit(*_) {
        _.spans.deinit();
    }

    pub fn record(*_, span: TraceSpan): !void {
        if (_.spans.buf.len == 0) _.spans.alloc = _.allocator;
        try _.spans.push(span);
    }

    pub fn filterByTraceId(allocator: std.mem.Allocator, trace_id: string): ![]TraceSpan {
        let out = ManagedVec<TraceSpan>.init(allocator);
        for (sp of _.spans.items) {
            if (std.mem.eql(u8, sp.trace_id, trace_id)) {
                try out.push(sp);
            }
        }
        return try out.toOwnedSlice();
    }

    pub fn clear(*_) {
        _.spans.clearRetainingCapacity();
    }
}

// ============================================================================
// Section 8: Head/Tail Trace Samplers & W3C Baggage Propagation
// ============================================================================

pub enum SamplingDecision {
    Drop,
    RecordOnly,
    RecordAndSample,
}

pub struct TraceIdRatioSampler {
    ratio: f64 = 1.0,
    threshold: u64 = 0xFFFFFFFFFFFFFFFF,

    pub static fn init(ratio_raw: f64): TraceIdRatioSampler {
        let r = if (ratio_raw < 0.0) 0.0 else if (ratio_raw > 1.0) 1.0 else ratio_raw;
        let thresh: u64 = if (r >= 1.0)
            0xFFFFFFFFFFFFFFFF
        else if (r <= 0.0)
            0
        else
            @intFromFloat(r * 18446744073709551615.0);
        return TraceIdRatioSampler{ ratio: r, threshold: thresh };
    }

    pub fn shouldSample(trace_id: [16]u8): SamplingDecision {
        if (_.ratio <= 0.0) { return .Drop; }
        if (_.ratio >= 1.0) { return .RecordAndSample; }
        // Use lower 8 bytes of trace_id per OpenTelemetry spec
        let val: u64 = 0;
        let i: usize = 8;
        while (i < 16) {
            val = (val << 8) | @as(u64, trace_id[i]);
            i += 1;
        }
        return if (val <= _.threshold) .RecordAndSample else .Drop;
    }
}

pub struct TailSamplingPolicy {
    always_sample_errors: bool = true,
    slow_trace_threshold_ms: i64 = 2000,
    high_cost_threshold_usd: f64 = 0.10,
    fallback_ratio: f64 = 0.10,
}

pub fn evaluateTailSampling(
    policy: TailSamplingPolicy,
    spans: []const TraceSpan,
    trace_id: [16]u8
): SamplingDecision {
    let total_cost: f64 = 0.0;
    let min_start: i64 = if (spans.len > 0) spans[0].start_ms else 0;
    let max_end: i64 = if (spans.len > 0) spans[0].end_ms else 0;

    for (sp of spans) {
        if (policy.always_sample_errors && sp.status == .Error) {
            return .RecordAndSample;
        }
        total_cost += sp.cost_usd;
        if (sp.start_ms < min_start) { min_start = sp.start_ms; }
        if (sp.end_ms > max_end) { max_end = sp.end_ms; }
    }
    if (max_end - min_start >= policy.slow_trace_threshold_ms) {
        return .RecordAndSample;
    }
    if (total_cost >= policy.high_cost_threshold_usd) {
        return .RecordAndSample;
    }
    let fallback = TraceIdRatioSampler.init(policy.fallback_ratio);
    return fallback.shouldSample(trace_id);
}

pub struct BaggageMember {
    key: string = "",
    value: string = "",
}

pub struct W3CBaggage {
    members: ManagedVec<BaggageMember> = ManagedVec<BaggageMember>.init(std.heap.page_allocator),

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        * = allocator;
        _.members.deinit();
    }

    pub fn get(key: string): string? {
        for (m of _.members.items) {
            if (std.mem.eql(u8, m.key, key)) { return m.value; }
        }
        return null;
    }

    pub fn set(*_, allocator: std.mem.Allocator, key: string, value: string): !void {
        let i: usize = 0;
        while (i < _.members.items.len) {
            if (std.mem.eql(u8, _.members.items[i].key, key)) {
                _.members.items[i].value = value;
                return;
            }
            i += 1;
        }
        if (_.members.buf.len == 0) _.members.alloc = allocator;
        try _.members.push(BaggageMember{ key: key, value: value });
    }
}

pub fn parseBaggage(allocator: std.mem.Allocator, header: string): !W3CBaggage {
    let bag = W3CBaggage{};
    errdefer bag.deinit(allocator);
    let iter = std.mem.splitScalar(u8, header, ',');
    while (item_raw := iter.next()) {
        let item = trimWhitespace(item_raw);
        if (item.len == 0) { continue; }
        // Strip optional ;properties suffix
        let semi = std.mem.indexOfScalar(u8, item, ';');
        let main_part = if (s_idx := semi) item[0..s_idx] else item;
        let eq_opt = std.mem.indexOfScalar(u8, main_part, '=');
        if (eq := eq_opt) {
            let k = trimWhitespace(main_part[0..eq]);
            let v = trimWhitespace(main_part[eq + 1..]);
            if (k.len > 0) {
                try bag.set(allocator, k, v);
            }
        }
    }
    return bag;
}

pub fn formatBaggage(allocator: std.mem.Allocator, bag: *const W3CBaggage): !string {
    let out = OwnedBytes.init(allocator);
    let i: usize = 0;
    while (i < bag.members.items.len) {
        if (i > 0) { try out.appendByte(','); }
        try out.appendSlice(bag.members.items[i].key);
        try out.appendByte('=');
        try out.appendSlice(bag.members.items[i].value);
        i += 1;
    }
    return try out.toOwnedSlice();
}
