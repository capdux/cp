// logform/src/formats.cp — All 16 built-in logform formatters
const std = @import("std");
import { formatMs } from "ms";
import { stripAnsi } from "strip-ansi";
import {
    LogInfo,
    FieldEntry,
    LevelDef,
    NPM_LEVELS,
    appendJsonEscaped,
    appendFieldValueJson,
    lookupAnsiColor,
} from "./info.cp";

pub struct ColorMapEntry { level: []const u8, color: []const u8 }

pub struct ColorizeOptions {
    all: bool = false,
    level: bool = true,
    message: bool = false,
    colors: []const ColorMapEntry = &.{},
}

pub struct UncolorizeOptions {
    level: bool = true,
    message: bool = true,
    raw: bool = true,
}

pub struct LabelOptions {
    label: []const u8 = "",
    message: bool = false,
}

pub struct TimestampOptions {
    alias: ([]const u8)? = null,
    unix_ms: i64? = null,
}

pub struct PadLevelsOptions {
    levels: []const LevelDef = &NPM_LEVELS,
    filler: []const u8 = " ",
}

pub struct MetadataOptions {
    key: []const u8 = "metadata",
    fill_except: []const []const u8 = &.{},
    fill_with: []const []const u8 = &.{},
}

pub struct ErrorsOptions {
    stack: bool = false,
    cause: bool = false,
}

pub struct JsonOptions {
    space: usize = 0,
}

pub struct PrettyPrintOptions {
    colorize: bool = false,
}

pub struct MsState {
    prev_ms: i64? = null,
}

pub fn applyAlign(alloc: std.mem.Allocator, info: *LogInfo): void! {
    let out: std.ArrayList(u8) = .empty;
    defer out.deinit(alloc);
    try out.append(alloc, '\t');
    try out.appendSlice(alloc, info.message);
    try info.setMessage(alloc, out.items);
}

fn findColorSpec(raw_level: []const u8, custom: []const ColorMapEntry): ([]const u8)? {
    for (i of 0..custom.len) {
        if (std.mem.eql(u8, custom[i].level, raw_level)) return custom[i].color;
    }
    for (i of 0..NPM_LEVELS.len) {
        if (std.mem.eql(u8, NPM_LEVELS[i].name, raw_level)) return NPM_LEVELS[i].color;
    }
    return null;
}

pub fn colorizeString(alloc: std.mem.Allocator, text: []const u8, spec: []const u8): []u8! {
    let cur = try alloc.dupe(u8, text);
    let it = std.mem.tokenizeAny(u8, spec, " \t");
    while (tok := it.next()) {
        if (pair := lookupAnsiColor(tok)) {
            let next: std.ArrayList(u8) = .empty;
            try next.appendSlice(alloc, pair.open);
            try next.appendSlice(alloc, cur);
            try next.appendSlice(alloc, pair.close);
            alloc.free(cur);
            cur = try next.toOwnedSlice(alloc);
        }
    }
    return cur;
}

pub fn applyColorize(alloc: std.mem.Allocator, info: *LogInfo, opts: ColorizeOptions): void! {
    const spec = findColorSpec(info.raw_level, opts.colors) orelse return;
    if (opts.all or opts.level) {
        const colored = try colorizeString(alloc, info.level, spec);
        defer alloc.free(colored);
        try info.setLevel(alloc, colored);
    }
    if (opts.all or opts.message) {
        const colored = try colorizeString(alloc, info.message, spec);
        defer alloc.free(colored);
        try info.setMessage(alloc, colored);
    }
}

fn stripAnsiAlloc(alloc: std.mem.Allocator, input: []const u8): []u8! {
    let buf = try alloc.alloc(u8, input.len);
    const n = stripAnsi(input, buf);
    const res = try alloc.dupe(u8, buf[0..n]);
    alloc.free(buf);
    return res;
}

pub fn applyUncolorize(alloc: std.mem.Allocator, info: *LogInfo, opts: UncolorizeOptions): void! {
    if (opts.level) {
        const clean = try stripAnsiAlloc(alloc, info.level);
        defer alloc.free(clean);
        try info.setLevel(alloc, clean);
    }
    if (opts.message) {
        const clean = try stripAnsiAlloc(alloc, info.message);
        defer alloc.free(clean);
        try info.setMessage(alloc, clean);
    }
    if (opts.raw) {
        if (r := info.rendered) {
            const clean = try stripAnsiAlloc(alloc, r);
            defer alloc.free(clean);
            try info.setRendered(alloc, clean);
        }
    }
}

pub fn applyLabel(alloc: std.mem.Allocator, info: *LogInfo, opts: LabelOptions): void! {
    if (opts.message) {
        let out: std.ArrayList(u8) = .empty;
        defer out.deinit(alloc);
        try out.append(alloc, '[');
        try out.appendSlice(alloc, opts.label);
        try out.appendSlice(alloc, "] ");
        try out.appendSlice(alloc, info.message);
        try info.setMessage(alloc, out.items);
    } else {
        try info.setFieldStr(alloc, "label", opts.label);
    }
}

fn formatIso8601Utc(ms_val: i64, buf: *[64]u8): []const u8 {
    const sec_i: i64 = @divFloor(ms_val, 1000);
    const sec_u: u64 = if (sec_i < 0) 0 else @intCast(sec_i);
    const es = std.time.epoch.EpochSeconds { .secs = sec_u };
    const yd = es.getEpochDay().calculateYearDay();
    const md = yd.calculateMonthDay();
    const ds = es.getDaySeconds();
    return std.fmt.bufPrint(buf, "{d:0>4}-{d:0>2}-{d:0>2}T{d:0>2}:{d:0>2}:{d:0>2}Z", .{
        yd.year,
        md.month.numeric(),
        md.day_index + 1,
        ds.getHoursIntoDay(),
        ds.getMinutesIntoHour(),
        ds.getSecondsIntoMinute(),
    }) catch "1970-01-01T00:00:00Z";
}

pub fn applyTimestamp(alloc: std.mem.Allocator, info: *LogInfo, opts: TimestampOptions): void! {
    const ms_val: i64 = opts.unix_ms orelse 0;
    let buf: [64]u8 = undefined;
    const formatted = formatIso8601Utc(ms_val, &buf);
    try info.setFieldStr(alloc, "timestamp", formatted);
    if (al := opts.alias) try info.setFieldStr(alloc, al, formatted);
}

pub fn applyMs(alloc: std.mem.Allocator, info: *LogInfo, state: *MsState, now_ms: i64): void! {
    let diff: i64 = 0;
    if (prev := state.prev_ms) diff = now_ms - prev;
    state.prev_ms = now_ms;
    let buf: [64]u8 = undefined;
    const n = formatMs(diff, false, &buf);
    let out: std.ArrayList(u8) = .empty;
    defer out.deinit(alloc);
    try out.append(alloc, '+');
    try out.appendSlice(alloc, buf[0..n]);
    try info.setFieldStr(alloc, "ms", out.items);
}

pub fn getLongestLevel(levels: []const LevelDef): usize {
    let max_len: usize = 0;
    for (i of 0..levels.len) {
        if (levels[i].name.len > max_len) max_len = levels[i].name.len;
    }
    return max_len;
}

pub fn paddingForLevel(alloc: std.mem.Allocator, level: []const u8, filler: []const u8, max_len: usize): []u8! {
    const actual_filler = if (filler.len == 0) " " else filler;
    if (level.len >= max_len + 1) return try alloc.alloc(u8, 0);
    const target_len = max_len + 1 - level.len;
    let out: std.ArrayList(u8) = .empty;
    errdefer out.deinit(alloc);
    while (out.items.len < target_len) try out.appendSlice(alloc, actual_filler);
    const res = try alloc.dupe(u8, out.items[0..target_len]);
    out.deinit(alloc);
    return res;
}

pub fn applyPadLevels(alloc: std.mem.Allocator, info: *LogInfo, opts: PadLevelsOptions): void! {
    const max_len = getLongestLevel(opts.levels);
    const pad = try paddingForLevel(alloc, info.raw_level, opts.filler, max_len);
    defer alloc.free(pad);
    let out: std.ArrayList(u8) = .empty;
    defer out.deinit(alloc);
    try out.appendSlice(alloc, pad);
    try out.appendSlice(alloc, info.message);
    try info.setMessage(alloc, out.items);
}

fn sliceContains(list: []const []const u8, target: []const u8): bool {
    for (i of 0..list.len) {
        if (std.mem.eql(u8, list[i], target)) return true;
    }
    return false;
}

pub fn applyMetadata(alloc: std.mem.Allocator, info: *LogInfo, opts: MetadataOptions): void! {
    let meta_json: std.ArrayList(u8) = .empty;
    defer meta_json.deinit(alloc);
    try meta_json.append(alloc, '{');
    let first = true;
    let keep: std.ArrayList(usize) = .empty;
    defer keep.deinit(alloc);

    for (i of 0..info.fields.items.len) {
        const f = info.fields.items[i];
        let include = false;
        if (opts.fill_with.len > 0) {
            include = sliceContains(opts.fill_with, f.key);
        } else {
            include = !sliceContains(opts.fill_except, f.key) and !std.mem.eql(u8, f.key, opts.key);
        }
        if (include) {
            if (!first) try meta_json.append(alloc, ',');
            first = false;
            try appendJsonEscaped(alloc, &meta_json, f.key);
            try meta_json.append(alloc, ':');
            try appendFieldValueJson(alloc, &meta_json, f);
        } else {
            try keep.append(alloc, i);
        }
    }
    try meta_json.append(alloc, '}');

    let kept_fields: std.ArrayList(FieldEntry) = .empty;
    for (i of 0..info.fields.items.len) {
        let is_kept = false;
        for (ki of 0..keep.items.len) { if (keep.items[ki] == i) { is_kept = true; break; } }
        if (is_kept) {
            try kept_fields.append(alloc, info.fields.items[i]);
        } else {
            alloc.free(info.fields.items[i].key);
            if (info.fields.items[i].str_val.len > 0) alloc.free(info.fields.items[i].str_val);
        }
    }
    info.fields.deinit(alloc);
    info.fields = kept_fields;
    try info.setFieldRawJson(alloc, opts.key, meta_json.items);
}

pub fn applyErrors(alloc: std.mem.Allocator, info: *LogInfo, opts: ErrorsOptions): void! {
    if (opts.stack) {
        if (st := info.err_stack) try info.setFieldStr(alloc, "stack", st);
    }
    if (opts.cause) {
        if (ca := info.err_cause) try info.setFieldStr(alloc, "cause", ca);
    }
}

pub fn applySplat(alloc: std.mem.Allocator, info: *LogInfo): void! {
    if (info.splat.len == 0) return;
    let out: std.ArrayList(u8) = .empty;
    defer out.deinit(alloc);
    let tok_idx: usize = 0;
    let i: usize = 0;
    while (i < info.message.len) {
        if (info.message[i] == '%' and i + 1 < info.message.len) {
            const nxt = info.message[i + 1];
            if (nxt == '%') {
                try out.append(alloc, '%');
                i += 2;
                continue;
            }
            if ((nxt == 's' or nxt == 'd' or nxt == 'i' or nxt == 'f' or nxt == 'j' or nxt == 'o' or nxt == 'O') and tok_idx < info.splat.len) {
                try out.appendSlice(alloc, info.splat[tok_idx]);
                tok_idx += 1;
                i += 2;
                continue;
            }
        }
        try out.append(alloc, info.message[i]);
        i += 1;
    }
    try info.setMessage(alloc, out.items);
}

pub fn applySimple(alloc: std.mem.Allocator, info: *LogInfo): void! {
    let out: std.ArrayList(u8) = .empty;
    defer out.deinit(alloc);
    try out.appendSlice(alloc, info.level);
    try out.appendSlice(alloc, ": ");
    try out.appendSlice(alloc, info.message);
    if (info.fields.items.len > 0) {
        try out.appendSlice(alloc, " {");
        for (i of 0..info.fields.items.len) {
            if (i > 0) try out.append(alloc, ',');
            try appendJsonEscaped(alloc, &out, info.fields.items[i].key);
            try out.append(alloc, ':');
            try appendFieldValueJson(alloc, &out, info.fields.items[i]);
        }
        try out.append(alloc, '}');
    }
    try info.setRendered(alloc, out.items);
}

pub fn applyJson(alloc: std.mem.Allocator, info: *LogInfo, opts: JsonOptions): void! {
    let out: std.ArrayList(u8) = .empty;
    defer out.deinit(alloc);
    const nl = opts.space > 0;
    try out.append(alloc, '{');
    if (nl) { try out.append(alloc, '\n'); try out.appendNTimes(alloc, ' ', opts.space); }
    try appendJsonEscaped(alloc, &out, "level");
    try out.appendSlice(alloc, if (nl) ": " else ":");
    try appendJsonEscaped(alloc, &out, info.level);
    try out.append(alloc, ',');
    if (nl) { try out.append(alloc, '\n'); try out.appendNTimes(alloc, ' ', opts.space); }
    try appendJsonEscaped(alloc, &out, "message");
    try out.appendSlice(alloc, if (nl) ": " else ":");
    try appendJsonEscaped(alloc, &out, info.message);
    for (i of 0..info.fields.items.len) {
        try out.append(alloc, ',');
        if (nl) { try out.append(alloc, '\n'); try out.appendNTimes(alloc, ' ', opts.space); }
        try appendJsonEscaped(alloc, &out, info.fields.items[i].key);
        try out.appendSlice(alloc, if (nl) ": " else ":");
        try appendFieldValueJson(alloc, &out, info.fields.items[i]);
    }
    if (nl) try out.append(alloc, '\n');
    try out.append(alloc, '}');
    try info.setRendered(alloc, out.items);
}

pub fn applyLogstash(alloc: std.mem.Allocator, info: *LogInfo): void! {
    let out: std.ArrayList(u8) = .empty;
    defer out.deinit(alloc);
    try out.appendSlice(alloc, "{\"@message\":");
    try appendJsonEscaped(alloc, &out, info.message);
    if (ts := info.getFieldStr("timestamp")) {
        try out.appendSlice(alloc, ",\"@timestamp\":");
        try appendJsonEscaped(alloc, &out, ts);
    }
    try out.appendSlice(alloc, ",\"@fields\":{\"level\":");
    try appendJsonEscaped(alloc, &out, info.level);
    for (i of 0..info.fields.items.len) {
        if (std.mem.eql(u8, info.fields.items[i].key, "timestamp")) continue;
        try out.append(alloc, ',');
        try appendJsonEscaped(alloc, &out, info.fields.items[i].key);
        try out.append(alloc, ':');
        try appendFieldValueJson(alloc, &out, info.fields.items[i]);
    }
    try out.appendSlice(alloc, "}}");
    try info.setRendered(alloc, out.items);
}

pub fn applyPrettyPrint(alloc: std.mem.Allocator, info: *LogInfo, opts: PrettyPrintOptions): void! {
    let out: std.ArrayList(u8) = .empty;
    defer out.deinit(alloc);
    try out.appendSlice(alloc, "{\n  level: ");
    if (opts.colorize) {
        const c = try colorizeString(alloc, info.level, "green");
        defer alloc.free(c);
        try out.append(alloc, '\''); try out.appendSlice(alloc, c); try out.append(alloc, '\'');
    } else {
        try out.append(alloc, '\''); try out.appendSlice(alloc, info.level); try out.append(alloc, '\'');
    }
    try out.appendSlice(alloc, ",\n  message: '");
    try out.appendSlice(alloc, info.message);
    try out.append(alloc, '\'');
    for (i of 0..info.fields.items.len) {
        try out.appendSlice(alloc, ",\n  ");
        try out.appendSlice(alloc, info.fields.items[i].key);
        try out.appendSlice(alloc, ": ");
        try appendFieldValueJson(alloc, &out, info.fields.items[i]);
    }
    try out.appendSlice(alloc, "\n}");
    try info.setRendered(alloc, out.items);
}

pub fn applyCli(alloc: std.mem.Allocator, info: *LogInfo, color_opts: ColorizeOptions, pad_opts: PadLevelsOptions): void! {
    try applyColorize(alloc, info, color_opts);
    try applyPadLevels(alloc, info, pad_opts);
    let out: std.ArrayList(u8) = .empty;
    defer out.deinit(alloc);
    try out.appendSlice(alloc, info.level);
    try out.append(alloc, ':');
    try out.appendSlice(alloc, info.message);
    try info.setRendered(alloc, out.items);
}
