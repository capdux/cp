// Source: npm/style-mod@4.1.5 (https://code.haverbeke.berlin/marijn/style-mod, MIT) | Upstream LOC: 202 -> CP LOC: 223 (110.4%)
const std = @import("std");

import { OwnedBytes } from "cap:col";

const NAME_PREFIX: []const u8 = "\xcd\xbc"; // U+037C
let g_name_counter: std.atomic.Value(u64) = std.atomic.Value(u64).init(1);

pub err StyleModError { InvalidNestedProperty, OutOfMemory }
pub enum StyleEntryKind { Decl, Block, AtEmpty }

pub struct StyleEntry {
    key: []const u8;
    kind: StyleEntryKind;
    value: []const u8 = "";
    children: []const StyleEntry = &.{};

    pub static fn decl(prop: []const u8, val: []const u8): StyleEntry {
        return StyleEntry { key: prop, kind: StyleEntryKind.Decl, value: val };
    }
    pub static fn block(selector: []const u8, children: []const StyleEntry): StyleEntry {
        return StyleEntry { key: selector, kind: StyleEntryKind.Block, children: children };
    }
    pub static fn atEmpty(rule: []const u8): StyleEntry {
        return StyleEntry { key: rule, kind: StyleEntryKind.AtEmpty };
    }
}

pub struct StyleOptions { prefix: ([]const u8)? = null; }

pub fn splitSelector(alloc: std.mem.Allocator, selector: []const u8): ![][]u8 {
    let result: std.ArrayList([]u8) = .empty;
    errdefer { for (s of result.items) unsafe { alloc.free(s); } result.deinit(alloc); }
    if (selector.len > 0 && selector[0] == '@') {
        try result.append(alloc, try unsafe { alloc.dupe(u8, selector) });
        return result.toOwnedSlice(alloc);
    }
    let depth: usize = 0;
    let in_str: u8 = 0;
    let last_non_space: usize = 0;
    let cut: usize = 0;
    let i: usize = 0;
    while (i < selector.len) {
        const next = selector[i];
        if (next == '\\') {
            i += 1;
            if (i < selector.len) last_non_space = i + 1;
            i += 1;
            continue;
        } else if (next == '"' || next == '\'') {
            if (next == in_str) in_str = 0 else if (in_str == 0) in_str = next;
        } else if ((next == '[' || next == '(') && in_str == 0) {
            depth += 1;
        } else if ((next == ']' || next == ')') && in_str == 0) {
            if (depth > 0) depth -= 1;
        } else if (next == ',' && depth == 0 && in_str == 0) {
            const end = if (last_non_space > cut) last_non_space else cut;
            try result.append(alloc, try unsafe { alloc.dupe(u8, selector[cut..end]) });
            cut = i + 1;
        }
        if (next != ' ' && next != '\t' && next != '\n' && next != '\r') last_non_space = i + 1
        else if (i == cut) cut += 1;
        i += 1;
    }
    const end = if (last_non_space > cut) last_non_space else cut;
    try result.append(alloc, try unsafe { alloc.dupe(u8, selector[cut..end]) });
    return result.toOwnedSlice(alloc);
}

fn freeSlices(alloc: std.mem.Allocator, slices: [][]u8) {
    for (s of slices) unsafe { alloc.free(s); }
    unsafe { alloc.free(slices); }
}

fn formatPropName(alloc: std.mem.Allocator, raw: []const u8): ![]u8 {
    if (std.mem.startsWith(u8, raw, "--")) return try unsafe { alloc.dupe(u8, raw) };
    const base = if (u := std.mem.indexOfScalar(u8, raw, '_')) raw[0..u] else raw;
    let out = OwnedBytes.init(alloc);
    for (ch of base) {
        if (ch >= 'A' && ch <= 'Z') { try out.appendByte('-'); try out.appendByte(ch + 32); }
        else try out.appendByte(ch);
    }
    return out.toOwnedSlice();
}

fn expandAmpersand(alloc: std.mem.Allocator, prop: []const u8, parents: []const []const u8): ![][]u8 {
    let out: std.ArrayList([]u8) = .empty;
    errdefer { for (s of out.items) unsafe { alloc.free(s); } out.deinit(alloc); }
    let it = std.mem.splitScalar(u8, prop, ',');
    while (raw_part := it.next()) {
        const part = std.mem.trimStart(u8, raw_part, " \t");
        for (sel of parents) {
            if (amp := std.mem.indexOfScalar(u8, part, '&')) {
                try out.append(alloc, try std.mem.concat(alloc, u8, &.{ part[0..amp], sel, part[amp + 1..] }));
            } else {
                try out.append(alloc, try unsafe { alloc.dupe(u8, part) });
            }
        }
    }
    return out.toOwnedSlice(alloc);
}

fn renderRule(
    alloc: std.mem.Allocator,
    selectors: []const []const u8,
    entries: []const StyleEntry,
    is_empty_at: bool,
    target: *std.ArrayList([]u8),
    is_keyframes: bool,
    opts: StyleOptions,
): !void {
    const is_at = selectors.len > 0 && selectors[0].len > 1 && selectors[0][0] == '@';
    const keyframes = is_at && (std.mem.startsWith(u8, selectors[0], "@keyframes ") || std.mem.eql(u8, selectors[0], "@keyframes"));
    if (is_at && is_empty_at) {
        try target.append(alloc, try std.mem.concat(alloc, u8, &.{ selectors[0], ";" }));
        return;
    }
    let local: std.ArrayList([]u8) = .empty;
    defer { for (s of local.items) unsafe { alloc.free(s); } local.deinit(alloc); }
    for (entry of entries) {
        if (std.mem.indexOfScalar(u8, entry.key, '&') != null) {
            const expanded = try expandAmpersand(alloc, entry.key, selectors);
            defer freeSlices(alloc, expanded);
            try renderRule(alloc, expanded, entry.children, entry.kind == StyleEntryKind.AtEmpty, target, false, opts);
        } else if (entry.kind == StyleEntryKind.Block || entry.kind == StyleEntryKind.AtEmpty) {
            if (!is_at) return StyleModError.InvalidNestedProperty;
            const sub_sels = try splitSelector(alloc, entry.key);
            defer freeSlices(alloc, sub_sels);
            try renderRule(alloc, sub_sels, entry.children, entry.kind == StyleEntryKind.AtEmpty, &local, keyframes, opts);
        } else {
            const pname = try formatPropName(alloc, entry.key);
            defer { unsafe { alloc.free(pname); } }
            try local.append(alloc, try std.mem.concat(alloc, u8, &.{ pname, ": ", entry.value, ";" }));
        }
    }
    if (local.items.len > 0 || keyframes) {
        let buf: std.ArrayList(u8) = .empty;
        errdefer buf.deinit(alloc);
        const apply_prefix = !is_at && !is_keyframes && opts.prefix != null;
        for (i of 0..selectors.len) {
            if (i > 0) try buf.appendSlice(alloc, ", ");
            if (apply_prefix) try buf.appendSlice(alloc, opts.prefix.?);
            try buf.appendSlice(alloc, selectors[i]);
        }
        try buf.appendSlice(alloc, " {");
        for (i of 0..local.items.len) {
            if (i > 0) try buf.append(alloc, ' ');
            try buf.appendSlice(alloc, local.items[i]);
        }
        try buf.append(alloc, '}');
        try target.append(alloc, try buf.toOwnedSlice(alloc));
    }
}

pub struct StyleModule {
    rules: std.ArrayList([]u8) = .empty;

    pub static fn init(alloc: std.mem.Allocator, spec: []const StyleEntry, opts: StyleOptions): !StyleModule {
        let m = StyleModule {};
        errdefer m.deinit(alloc);
        for (entry of spec) {
            const sels = try splitSelector(alloc, entry.key);
            defer freeSlices(alloc, sels);
            try renderRule(alloc, sels, entry.children, entry.kind == StyleEntryKind.AtEmpty, &m.rules, false, opts);
        }
        return m;
    }
    pub fn deinit(*_, alloc: std.mem.Allocator) {
        for (r of _.rules.items) unsafe { alloc.free(r); }
        _.rules.deinit(alloc);
    }
    pub fn getRules(alloc: std.mem.Allocator): ![]u8 {
        return try std.mem.join(alloc, "\n", _.rules.items);
    }
    pub static fn newName(alloc: std.mem.Allocator): ![]u8 {
        const id = g_name_counter.fetchAdd(1, .monotonic);
        let digits: [16]u8 = undefined;
        const alphabet = "0123456789abcdefghijklmnopqrstuvwxyz";
        let v = id;
        let len: usize = 0;
        while (v > 0 || len == 0) { digits[len] = alphabet[@as(usize, @intCast(v % 36))]; len += 1; v /= 36; }
        let out = try unsafe { alloc.alloc(u8, NAME_PREFIX.len + len) };
        @memcpy(out[0..NAME_PREFIX.len], NAME_PREFIX);
        for (i of 0..len) out[NAME_PREFIX.len + i] = digits[len - 1 - i];
        return out;
    }
}

pub struct StyleSet {
    modules: std.ArrayList(*const StyleModule) = .empty;
    nonce: ([]u8)? = null;

    pub static fn init(): StyleSet { return StyleSet {}; }
    pub fn deinit(*_, alloc: std.mem.Allocator) { _.modules.deinit(alloc); if (n := _.nonce) unsafe { alloc.free(n); } }
    pub fn setNonce(*_, alloc: std.mem.Allocator, value: []const u8): !void {
        if (old := _.nonce) { if (std.mem.eql(u8, old, value)) return; unsafe { alloc.free(old); } }
        _.nonce = try unsafe { alloc.dupe(u8, value) };
    }
    pub fn mount(*_, alloc: std.mem.Allocator, mods: []const *const StyleModule): !bool {
        let j: usize = 0;
        let changed = false;
        for (m of mods) {
            let idx: usize? = null;
            for (k of 0.._.modules.items.len) { if (_.modules.items[k] == m) { idx = k; break; } }
            if (found := idx) {
                if (found < j) { * = _.modules.orderedRemove(found); changed = true; j -= 1; idx = null; }
            }
            if (idx == null) { try _.modules.insert(alloc, j, m); j += 1; changed = true; }
            else j = idx.? + 1;
        }
        return changed;
    }
    pub fn renderText(alloc: std.mem.Allocator): ![]u8 {
        let out = OwnedBytes.init(alloc);
        for (m of _.modules.items) {
            const rules_text = try m.getRules(alloc);
            defer { unsafe { alloc.free(rules_text); } }
            try out.appendSlice(rules_text);
            try out.appendByte('\n');
        }
        return out.toOwnedSlice();
    }
}
