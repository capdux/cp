// packages/metro/src/lib/bundleCacheAndPerf.cp — Metro PerfLogger, ActionLog, Multi-tier BundleCache,
// JSC-safe URL codec, and SourceMappingURL comment utilities.
// Integrates `metro-cache` (CacheValue, stableHashHex) and implements helpers used by Server.js & HmrServer.js.
const std = @import("std");
import { OwnedBytes, ManagedVec, ManagedStringMap } from "cap:col";

import { strEq } from "cap:ascii";
import { CacheValue, stableHashHex } from "../../../metro-cache/src/index.cp";
import { MetroError, KeyValue, appendJsonEscaped } from "../types.cp";

// ---------------------------------------------------------------------------
// Metro Action Logger (createActionStartEntry / createActionEndEntry)
// ---------------------------------------------------------------------------

pub enum ActionPhase {
    Start = 0,
    End = 1,
    Point = 2,
}

pub struct ActionLogEntry {
    pub action_name: []const u8 = "",
    pub action_phase: ActionPhase = ActionPhase.Start,
    pub start_timestamp_ms: i64 = 0,
    pub duration_ms: i64 = 0,
    pub log_session: []const u8 = "",
    pub extra_info: []const u8 = "",
}

pub struct MetroActionLogger {
    pub session_id: []const u8 = "metro-session",
    pub entries: ManagedVec<ActionLogEntry> = ManagedVec<ActionLogEntry>.init(std.heap.page_allocator),
    pub logical_clock_ms: i64 = 1000,

    pub static fn init(session_id: []const u8): MetroActionLogger {
        return MetroActionLogger{
            session_id: session_id,
            entries: ManagedVec<ActionLogEntry>.init(std.heap.page_allocator),
            logical_clock_ms: 1000,
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        * = allocator;
        _.entries.deinit();
    }

    pub fn advanceClock(*_, delta_ms: i64) {
        _.logical_clock_ms += delta_ms;
    }

    pub fn createActionStartEntry(
        *_,
        allocator: std.mem.Allocator,
        action_name: []const u8,
        extra_info: []const u8,
    ): !ActionLogEntry {
        if (_.entries.capacity() == 0) { _.entries.alloc = allocator; }
        const entry = ActionLogEntry{
            action_name: action_name,
            action_phase: ActionPhase.Start,
            start_timestamp_ms: _.logical_clock_ms,
            duration_ms: 0,
            log_session: _.session_id,
            extra_info: extra_info,
        };
        try _.entries.push(entry);
        return entry;
    }

    pub fn createActionEndEntry(
        *_,
        allocator: std.mem.Allocator,
        start_entry: ActionLogEntry,
    ): !ActionLogEntry {
        if (_.entries.capacity() == 0) { _.entries.alloc = allocator; }
        const dur = if (_.logical_clock_ms >= start_entry.start_timestamp_ms)
            _.logical_clock_ms - start_entry.start_timestamp_ms
        else
            0;
        const entry = ActionLogEntry{
            action_name: start_entry.action_name,
            action_phase: ActionPhase.End,
            start_timestamp_ms: start_entry.start_timestamp_ms,
            duration_ms: dur,
            log_session: _.session_id,
            extra_info: start_entry.extra_info,
        };
        try _.entries.push(entry);
        return entry;
    }

    pub fn count(): usize {
        return _.entries.items.len;
    }

    pub fn serializeEntriesJson(allocator: std.mem.Allocator): ![]u8 {
        let out = OwnedBytes.init(allocator);
        try out.appendByte('[');
        let idx: usize = 0;
        for (e of _.entries.items) {
            if (idx > 0) { try out.appendByte(','); }
            try out.appendSlice("{\"action_name\":");
            try appendJsonEscaped(&out, e.action_name);
            const phase_str: []const u8 = switch (e.action_phase) {
                ActionPhase.Start => "start",
                ActionPhase.End => "end",
                ActionPhase.Point => "point",
            };
            try out.appendSlice(",\"action_phase\":");
            try appendJsonEscaped(&out, phase_str);
            const nums = try std.fmt.allocPrint(
                allocator,
                ",\"start_timestamp_ms\":{d},\"duration_ms\":{d}}}",
                .{ e.start_timestamp_ms, e.duration_ms },
            );
            defer { unsafe { allocator.free(nums); } }
            try out.appendSlice(nums);
            idx += 1;
        }
        try out.appendByte(']');
        return try out.toOwnedSlice();
    }
}

// ---------------------------------------------------------------------------
// PerfSpan — Hierarchical performance span logger (used in Server.js)
// ---------------------------------------------------------------------------

pub struct PerfPoint {
    pub name: []const u8 = "",
    pub timestamp_ms: i64 = 0,
}

pub struct PerfSpan {
    pub name: []const u8 = "",
    pub start_ms: i64 = 0,
    pub end_ms: i64 = 0,
    pub is_ended: bool = false,
    pub points: ManagedVec<PerfPoint> = ManagedVec<PerfPoint>.init(std.heap.page_allocator),
    pub annotations: ManagedVec<KeyValue> = ManagedVec<KeyValue>.init(std.heap.page_allocator),

    pub static fn start(name: []const u8, start_ms: i64): PerfSpan {
        return PerfSpan{
            name: name,
            start_ms: start_ms,
            end_ms: start_ms,
            is_ended: false,
            points: ManagedVec<PerfPoint>.init(std.heap.page_allocator),
            annotations: ManagedVec<KeyValue>.init(std.heap.page_allocator),
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        * = allocator;
        _.points.deinit();
        _.annotations.deinit();
    }

    pub fn point(*_, allocator: std.mem.Allocator, point_name: []const u8, ts_ms: i64): !void {
        if (_.points.capacity() == 0) { _.points.alloc = allocator; }
        try _.points.push(PerfPoint{
            name: point_name,
            timestamp_ms: ts_ms,
        });
    }

    pub fn annotate(*_, allocator: std.mem.Allocator, key: []const u8, value: []const u8): !void {
        if (_.annotations.capacity() == 0) { _.annotations.alloc = allocator; }
        try _.annotations.push(KeyValue.init(key, value));
    }

    pub fn end(*_, end_ms: i64) {
        _.end_ms = end_ms;
        _.is_ended = true;
    }

    pub fn durationMs(): i64 {
        return if (_.end_ms >= _.start_ms) _.end_ms - _.start_ms else 0;
    }
}

// ---------------------------------------------------------------------------
// MetroBundleCache — Content-addressed cache wrapping metro-cache CacheValue & stableHashHex
// ---------------------------------------------------------------------------

pub struct MetroBundleCache {
    pub entries: ManagedStringMap<CacheValue> = ManagedStringMap<CacheValue>.init(std.heap.page_allocator),
    pub max_entries: usize = 256,
    pub hits: usize = 0,
    pub misses: usize = 0,
    pub writes: usize = 0,

    pub static fn init(max_entries: usize): MetroBundleCache {
        return MetroBundleCache{
            entries: ManagedStringMap<CacheValue>.init(std.heap.page_allocator),
            max_entries: if (max_entries == 0) 64 else max_entries,
            hits: 0,
            misses: 0,
            writes: 0,
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        let slot: usize = 0;
        while (slot < _.entries.slotCount()) : (slot += 1) {
            if (_.entries.isOccupied(slot)) {
                _.entries.valuePtrAt(slot).deinit(allocator);
            }
        }
        _.entries.deinit();
    }

    pub fn computeKey(allocator: std.mem.Allocator, namespace: []const u8, descriptor: []const u8): ![]u8 {
        const raw = try std.fmt.allocPrint(allocator, "\"{s}::{s}\"", .{ namespace, descriptor });
        defer { unsafe { allocator.free(raw); } }
        return try stableHashHex(allocator, raw);
    }

    pub fn get(*_, key: []const u8): ([]const u8)? {
        if (val := _.entries.get(key)) {
            _.hits += 1;
            return val.asString();
        }
        _.misses += 1;
        return null;
    }

    pub fn set(*_, allocator: std.mem.Allocator, key: []const u8, payload: []const u8): !void {
        if (_.entries.capacity() == 0) { _.entries.alloc = allocator; }
        if (_.entries.count() >= _.max_entries && !_.entries.contains(key)) {
            // Simple capacity bound: clear oldest snapshot when full
            _.clear(allocator);
        }
        const cv = try CacheValue.binary(allocator, payload);
        if (existing := _.entries.getPtr(key)) {
            existing.deinit(allocator);
            existing.* = cv;
        } else {
            try _.entries.put(key, cv);
        }
        _.writes += 1;
    }

    pub fn clear(*_, allocator: std.mem.Allocator) {
        let slot: usize = 0;
        while (slot < _.entries.slotCount()) : (slot += 1) {
            if (_.entries.isOccupied(slot)) {
                _.entries.valuePtrAt(slot).deinit(allocator);
            }
        }
        _.entries.clearRetainingCapacity();
    }

    pub fn size(): usize {
        return _.entries.count();
    }

    pub fn hitRate(): f64 {
        const total = _.hits + _.misses;
        if (total == 0) { return 0.0; }
        return @as(f64, @floatFromInt(_.hits)) / @as(f64, @floatFromInt(total));
    }
}

// ---------------------------------------------------------------------------
// jscSafeUrl — Converts bundle URLs to/from JavaScriptCore-safe format
// (JSC stack trace parser splits on `:` and `?`, so Metro encodes `?` -> `//&` etc.)
// ---------------------------------------------------------------------------

pub fn toJscSafeUrl(allocator: std.mem.Allocator, url: []const u8): ![]u8 {
    let out = OwnedBytes.init(allocator);

    let i: usize = 0;
    while (i < url.len) : (i += 1) {
        const c = url[i];
        if (c == '?') {
            try out.appendSlice("//&");
        } else if (c == ' ') {
            try out.appendSlice("%20");
        } else {
            try out.appendByte(c);
        }
    }
    return try out.toOwnedSlice();
}

pub fn toNormalUrl(allocator: std.mem.Allocator, jsc_url: []const u8): ![]u8 {
    let out = OwnedBytes.init(allocator);

    let i: usize = 0;
    while (i < jsc_url.len) {
        if (i + 3 <= jsc_url.len && strEq(jsc_url[i .. i + 3], "//&")) {
            try out.appendByte('?');
            i += 3;
            continue;
        }
        try out.appendByte(jsc_url[i]);
        i += 1;
    }
    return try out.toOwnedSlice();
}

// ---------------------------------------------------------------------------
// SourceMappingURL & SourceURL comment inspection / stripping helpers
// ---------------------------------------------------------------------------

pub const SOURCE_MAPPING_URL_PREFIX: []const u8 = "//# sourceMappingURL=";
pub const SOURCE_URL_PREFIX: []const u8 = "//# sourceURL=";

pub fn extractSourceMappingUrl(code: []const u8): ([]const u8)? {
    if (idx := std.mem.lastIndexOf(u8, code, SOURCE_MAPPING_URL_PREFIX)) {
        const start = idx + SOURCE_MAPPING_URL_PREFIX.len;
        let end = start;
        while (end < code.len && code[end] != '\n' && code[end] != '\r') {
            end += 1;
        }
        return std.mem.trim(u8, code[start..end], " \t");
    }
    return null;
}

pub fn extractSourceUrl(code: []const u8): ([]const u8)? {
    if (idx := std.mem.lastIndexOf(u8, code, SOURCE_URL_PREFIX)) {
        const start = idx + SOURCE_URL_PREFIX.len;
        let end = start;
        while (end < code.len && code[end] != '\n' && code[end] != '\r') {
            end += 1;
        }
        return std.mem.trim(u8, code[start..end], " \t");
    }
    return null;
}

pub fn stripTrailingSourceMapComments(code: []const u8): []const u8 {
    let end = code.len;
    while (end > 0) {
        // Trim trailing whitespace/newlines
        while (end > 0 && (code[end - 1] == '\n' || code[end - 1] == '\r' || code[end - 1] == ' ' || code[end - 1] == '\t')) {
            end -= 1;
        }
        // Find start of last line
        let line_start = end;
        while (line_start > 0 && code[line_start - 1] != '\n') {
            line_start -= 1;
        }
        const last_line = code[line_start..end];
        if (std.mem.startsWith(u8, last_line, SOURCE_MAPPING_URL_PREFIX) ||
            std.mem.startsWith(u8, last_line, SOURCE_URL_PREFIX))
        {
            end = line_start;
            continue;
        }
        break;
    }
    return code[0..end];
}

// ---------------------------------------------------------------------------
// Bundle Statistics Summary
// ---------------------------------------------------------------------------

pub struct BundleMetrics {
    pub total_bytes: usize = 0,
    pub total_lines: usize = 0,
    pub module_count: usize = 0,
    pub has_inline_source_map: bool = false,
    pub has_external_source_map: bool = false,
}

pub fn analyzeBundleMetrics(bundle_code: []const u8): BundleMetrics {
    let lines: usize = if (bundle_code.len == 0) 0 else 1;
    let mod_count: usize = 0;
    let i: usize = 0;
    while (i < bundle_code.len) : (i += 1) {
        if (bundle_code[i] == '\n') {
            lines += 1;
        }
        if (i + 4 <= bundle_code.len && strEq(bundle_code[i .. i + 4], "__d(")) {
            mod_count += 1;
        }
    }

    let has_inline = false;
    let has_external = false;
    if (sm_url := extractSourceMappingUrl(bundle_code)) {
        if (std.mem.startsWith(u8, sm_url, "data:")) {
            has_inline = true;
        } else if (sm_url.len > 0) {
            has_external = true;
        }
    }

    return BundleMetrics{
        total_bytes: bundle_code.len,
        total_lines: lines,
        module_count: mod_count,
        has_inline_source_map: has_inline,
        has_external_source_map: has_external,
    };
}
