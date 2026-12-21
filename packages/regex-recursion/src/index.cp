// Source: npm/regex-recursion@6.0.2 (https://github.com/slevithan/regex-recursion, MIT) | Upstream LOC: 365 -> CP LOC: 395 (108.2%)
const std = @import("std");
import { ManagedVec, OwnedBytes } from "cap:col";

import { isDigit } from "cap:ascii";

pub const RecursionError = error{
    InvalidMaxDepth, DefineNotAllowed, OverlappingRecursion,
    NumberedBackrefNotAllowed, RecursiveOutsideGroup, UnclosedGroup, OutOfMemory,
};

pub enum RecursionMode { plugin, external }
pub struct CaptureTransfer { to: usize, from: []usize }
pub struct RecursionOptions {
    mode: RecursionMode = .plugin,
    hidden_captures: []const usize = &.{},
    capture_transfers: []const CaptureTransfer = &.{},
}
pub struct RecursionResult {
    pattern: []u8,
    hidden_captures: []usize,
    capture_transfers: []CaptureTransfer,
    pub fn deinit(*_, alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.pattern); }
        unsafe { alloc.free(_.hidden_captures); }
        for (i of 0.._.capture_transfers.len) unsafe { alloc.free(_.capture_transfers[i].from); }
        unsafe { alloc.free(_.capture_transfers); }
    }
}

struct OpenGroup { num: usize = 0, name: ([]const u8)? = null, has_recursed_within: bool = false }
struct GrToken { name_or_num: []const u8, depth_str: []const u8, end: usize }

fn assertMaxInBounds(max_str: []const u8): usize! {
    if (max_str.len == 0 or max_str[0] < '1' or max_str[0] > '9') return RecursionError.InvalidMaxDepth;
    for (i of 1..max_str.len) { if (!isDigit(max_str[i])) return RecursionError.InvalidMaxDepth; }
    const val = std.fmt.parseInt(usize, max_str, 10) catch return RecursionError.InvalidMaxDepth;
    if (val < 2 or val > 100) return RecursionError.InvalidMaxDepth;
    return val;
}

fn matchNamedCapture(pat: []const u8, pos: usize): struct { name: []const u8, end: usize }? {
    if (pos + 3 >= pat.len or pat[pos] != '(' or pat[pos + 1] != '?' or pat[pos + 2] != '<') return null;
    if (pat[pos + 3] == '=' or pat[pos + 3] == '!') return null;
    if (gt := std.mem.indexOfScalarPos(u8, pat, pos + 3, '>')) {
        if (gt > pos + 3) return .{ .name = pat[pos + 3 .. gt], .end = gt + 1 };
    }
    return null;
}

fn matchGlobalRecToken(pat: []const u8, pos: usize): struct { depth_str: []const u8, end: usize }? {
    if (pos + 4 >= pat.len or !std.mem.startsWith(u8, pat[pos..], "(?R=")) return null;
    if (close := std.mem.indexOfScalarPos(u8, pat, pos + 4, ')')) {
        if (close > pos + 4) return .{ .depth_str = pat[pos + 4 .. close], .end = close + 1 };
    }
    return null;
}

fn matchGrToken(pat: []const u8, pos: usize): GrToken? {
    if (pos + 6 >= pat.len or !std.mem.startsWith(u8, pat[pos..], "\\g<")) return null;
    if (gt := std.mem.indexOfScalarPos(u8, pat, pos + 3, '>')) {
        const inner = pat[pos + 3 .. gt];
        if (amp := std.mem.indexOf(u8, inner, "&R=")) {
            if (amp > 0 and amp + 3 < inner.len) return GrToken { name_or_num: inner[0..amp], depth_str: inner[amp + 3 ..], end: gt + 1 };
        }
    }
    return null;
}

fn hasUnescapedSubstr(pat: []const u8, needle: []const u8): bool {
    let in_class: usize = 0;
    let i: usize = 0;
    while (i < pat.len) {
        if (pat[i] == '\\') { i += if (i + 1 < pat.len) @as(usize, 2) else 1; continue; }
        if (pat[i] == '[') { in_class += 1; i += 1; continue; }
        if (pat[i] == ']' and in_class > 0) { in_class -= 1; i += 1; continue; }
        if (in_class == 0 and std.mem.startsWith(u8, pat[i..], needle)) return true;
        i += 1;
    }
    return false;
}

fn hasUnescapedRecToken(pat: []const u8): bool {
    let in_class: usize = 0;
    let i: usize = 0;
    while (i < pat.len) {
        if (in_class == 0 and (matchGlobalRecToken(pat, i) != null or matchGrToken(pat, i) != null)) return true;
        if (pat[i] == '\\') { i += if (i + 1 < pat.len) @as(usize, 2) else 1; continue; }
        if (pat[i] == '[') { in_class += 1; i += 1; continue; }
        if (pat[i] == ']' and in_class > 0) { in_class -= 1; i += 1; continue; }
        i += 1;
    }
    return false;
}

fn hasUnescapedNumberedBackref(pat: []const u8): bool {
    let in_class: usize = 0;
    let i: usize = 0;
    while (i < pat.len) {
        if (pat[i] == '\\' and i + 1 < pat.len) {
            if (in_class == 0 and pat[i + 1] >= '1' and pat[i + 1] <= '9') return true;
            i += 2;
            continue;
        }
        if (pat[i] == '[') in_class += 1 else if (pat[i] == ']' and in_class > 0) in_class -= 1;
        i += 1;
    }
    return false;
}

fn countUnescapedCaptures(pat: []const u8): usize {
    let in_class: usize = 0;
    let count: usize = 0;
    let i: usize = 0;
    while (i < pat.len) {
        if (pat[i] == '\\') { i += if (i + 1 < pat.len) @as(usize, 2) else 1; continue; }
        if (pat[i] == '[') { in_class += 1; i += 1; continue; }
        if (pat[i] == ']' and in_class > 0) { in_class -= 1; i += 1; continue; }
        if (in_class == 0 and pat[i] == '(') {
            if (nc := matchNamedCapture(pat, i)) { count += 1; i = nc.end; continue; }
            if (i + 1 >= pat.len or pat[i + 1] != '?') count += 1;
        }
        i += 1;
    }
    return count;
}

fn getGroupContents(pat: []const u8, start_pos: usize): []const u8! {
    let depth: usize = 1;
    let in_class: usize = 0;
    let i = start_pos;
    while (i < pat.len) {
        if (pat[i] == '\\') { i += if (i + 1 < pat.len) @as(usize, 2) else 1; continue; }
        if (pat[i] == '[') { in_class += 1; i += 1; continue; }
        if (pat[i] == ']' and in_class > 0) { in_class -= 1; i += 1; continue; }
        if (in_class == 0) {
            if (pat[i] == '(') depth += 1
            else if (pat[i] == ')') { depth -= 1; if (depth == 0) return pat[start_pos..i]; }
        }
        i += 1;
    }
    return RecursionError.UnclosedGroup;
}

fn incrementIfAtLeast(arr: []usize, threshold: usize) {
    for (i of 0..arr.len) { if (arr[i] >= threshold) arr[i] += 1; }
}

fn collectNamedCaptures(alloc: std.mem.Allocator, pat: []const u8, set: *std.StringHashMap(void)): void! {
    let in_class: usize = 0;
    let i: usize = 0;
    while (i < pat.len) {
        if (pat[i] == '\\') { i += if (i + 1 < pat.len) @as(usize, 2) else 1; continue; }
        if (pat[i] == '[') { in_class += 1; i += 1; continue; }
        if (pat[i] == ']' and in_class > 0) { in_class -= 1; i += 1; continue; }
        if (in_class == 0) { if (nc := matchNamedCapture(pat, i)) { try set.put(nc.name, {}); i = nc.end; continue; } }
        i += 1;
    }
}

fn repeatWithDepth(alloc: std.mem.Allocator, pat: []const u8, forward: bool, reps: usize, names_in_recursed: (*const std.StringHashMap(void))?, hidden_captures: *std.ArrayList(usize), added_hidden: *std.ArrayList(usize), num_captures_passed: usize): []u8! {
    let out: std.ArrayList(u8) = .empty;
    errdefer out.deinit(alloc);
    let num_buf: [32]u8 = undefined;
    for (rep_idx of 0..reps) {
        const depth_num = if (forward) (rep_idx + 2) else (reps - rep_idx + 1);
        const depth_str = std.fmt.bufPrint(&num_buf, "{d}", .{depth_num}) catch unreachable;
        let in_class: usize = 0;
        let i: usize = 0;
        while (i < pat.len) {
            if (in_class == 0 and pat[i] == '\\' and i + 3 < pat.len and pat[i + 1] == 'k' and pat[i + 2] == '<') {
                if (gt := std.mem.indexOfScalarPos(u8, pat, i + 3, '>')) {
                    const bname = pat[i + 3 .. gt];
                    let should_suffix = true;
                    if (nset := names_in_recursed) { if (!nset.contains(bname)) should_suffix = false; }
                    if (should_suffix) {
                        try out.appendSlice(alloc, "\\k<"); try out.appendSlice(alloc, bname);
                        try out.appendSlice(alloc, "_$"); try out.appendSlice(alloc, depth_str); try out.append(alloc, '>');
                    } else { try out.appendSlice(alloc, pat[i .. gt + 1]); }
                    i = gt + 1;
                    continue;
                }
            }
            if (pat[i] == '\\') { const end = if (i + 1 < pat.len) i + 2 else i + 1; try out.appendSlice(alloc, pat[i..end]); i = end; continue; }
            if (pat[i] == '[') { in_class += 1; try out.append(alloc, '['); i += 1; continue; }
            if (pat[i] == ']' and in_class > 0) { in_class -= 1; try out.append(alloc, ']'); i += 1; continue; }
            if (in_class == 0 and pat[i] == '(') {
                if (nc := matchNamedCapture(pat, i)) {
                    const added_num = num_captures_passed + added_hidden.items.len + 1;
                    try added_hidden.append(alloc, added_num);
                    incrementIfAtLeast(hidden_captures.items, added_num);
                    try out.appendSlice(alloc, "(?<"); try out.appendSlice(alloc, nc.name);
                    try out.appendSlice(alloc, "_$"); try out.appendSlice(alloc, depth_str); try out.append(alloc, '>');
                    i = nc.end;
                    continue;
                }
                if (i + 1 >= pat.len or pat[i + 1] != '?') {
                    const added_num = num_captures_passed + added_hidden.items.len + 1;
                    try added_hidden.append(alloc, added_num);
                    incrementIfAtLeast(hidden_captures.items, added_num);
                }
            }
            try out.append(alloc, pat[i]);
            i += 1;
        }
    }
    return try out.toOwnedSlice(alloc);
}

fn makeRecursive(alloc: std.mem.Allocator, left: []const u8, right: []const u8, reps: usize, is_subpattern: bool, hidden_captures: *std.ArrayList(usize), added_hidden: *std.ArrayList(usize), num_captures_passed: usize): []u8! {
    let names_set = std.StringHashMap(void).init(alloc);
    defer names_set.deinit();
    if (is_subpattern) { try collectNamedCaptures(alloc, left, &names_set); try collectNamedCaptures(alloc, right, &names_set); }
    const names_ptr: (*const std.StringHashMap(void))? = if (is_subpattern) &names_set else null;

    let fwd_pat: std.ArrayList(u8) = .empty;
    defer fwd_pat.deinit(alloc);
    try fwd_pat.appendSlice(alloc, "(?:"); try fwd_pat.appendSlice(alloc, left);
    let bwd_pat: std.ArrayList(u8) = .empty;
    defer bwd_pat.deinit(alloc);
    try bwd_pat.appendSlice(alloc, right); try bwd_pat.append(alloc, ')');

    const fwd = try repeatWithDepth(alloc, fwd_pat.items, true, reps, names_ptr, hidden_captures, added_hidden, num_captures_passed);
    defer { unsafe { alloc.free(fwd); } }
    const bwd = try repeatWithDepth(alloc, bwd_pat.items, false, reps, names_ptr, hidden_captures, added_hidden, num_captures_passed);
    defer { unsafe { alloc.free(bwd); } }

    let res: std.ArrayList(u8) = .empty;
    errdefer res.deinit(alloc);
    try res.appendSlice(alloc, left); try res.appendSlice(alloc, fwd);
    try res.appendSlice(alloc, "(?:)"); try res.appendSlice(alloc, bwd); try res.appendSlice(alloc, right);
    return try res.toOwnedSlice(alloc);
}

fn mapCaptureTransfers(alloc: std.mem.Allocator, transfers: *std.ArrayList(CaptureTransfer), left: []const u8, reps: usize, num_added: usize, num_pre: usize, num_passed: usize): void! {
    if (transfers.items.len == 0 or num_added == 0) return;
    const in_left = countUnescapedCaptures(left);
    const delim_num = num_passed - in_left + num_pre;
    const in_right = (num_added - (in_left * reps)) / reps;
    const added_left = in_left * reps;
    for (idx of 0..transfers.items.len) {
        let tr = &transfers.items[idx];
        if (tr.to > delim_num + in_left) tr.to += num_added;
        let new_from: std.ArrayList(usize) = .empty;
        for (fi of 0..tr.from.len) {
            const f = tr.from[fi];
            if (f <= delim_num) { try new_from.append(alloc, f); }
            else if (f > delim_num + in_left + in_right) { try new_from.append(alloc, f + num_added); }
            else if (f <= delim_num + in_left) { for (k of 0..(reps + 1)) try new_from.append(alloc, f + in_left * k); }
            else { for (k of 0..(reps + 1)) try new_from.append(alloc, f + added_left + in_right * k); }
        }
        unsafe { alloc.free(tr.from); }
        tr.from = try new_from.toOwnedSlice(alloc);
    }
}

pub fn recursion(alloc: std.mem.Allocator, input_pattern: []const u8, opts: RecursionOptions): RecursionResult! {
    let hidden: std.ArrayList(usize) = .empty;
    try hidden.appendSlice(alloc, opts.hidden_captures);
    let transfers: std.ArrayList(CaptureTransfer) = .empty;
    for (i of 0..opts.capture_transfers.len) {
        try transfers.append(alloc, CaptureTransfer { to: opts.capture_transfers[i].to, from: try unsafe { alloc.dupe(usize, opts.capture_transfers[i].from) } });
    }
    if (!hasUnescapedRecToken(input_pattern)) {
        return RecursionResult { pattern: try unsafe { alloc.dupe(u8, input_pattern) }, hidden_captures: try hidden.toOwnedSlice(alloc), capture_transfers: try transfers.toOwnedSlice(alloc) };
    }
    if (opts.mode == .plugin and hasUnescapedSubstr(input_pattern, "(?(DEFINE)")) return RecursionError.DefineNotAllowed;

    let pattern = try unsafe { alloc.dupe(u8, input_pattern) };
    let added_hidden: std.ArrayList(usize) = .empty;
    defer added_hidden.deinit(alloc);
    const has_num_backref = hasUnescapedNumberedBackref(pattern);
    let group_starts = std.StringHashMap(usize).init(alloc);
    defer { let kit = group_starts.keyIterator(); while (k := kit.next()) unsafe { alloc.free(k.*); } group_starts.deinit(); }
    let open_groups = ManagedVec<OpenGroup>.init(alloc);
    let has_recursed = false;
    let in_class: usize = 0;
    let num_captures_passed: usize = 0;
    let pos: usize = 0;

    while (pos < pattern.len) {
        if (in_class == 0) {
            if (gr := matchGlobalRecToken(pattern, pos)) {
                const max_d = try assertMaxInBounds(gr.depth_str);
                if (has_recursed) return RecursionError.OverlappingRecursion;
                if (has_num_backref) return RecursionError.NumberedBackrefNotAllowed;
                const left = pattern[0..pos];
                const right = pattern[gr.end..];
                if (hasUnescapedRecToken(right)) return RecursionError.OverlappingRecursion;
                const reps = max_d - 1;
                const expanded = try makeRecursive(alloc, left, right, reps, false, &hidden, &added_hidden, num_captures_passed);
                try mapCaptureTransfers(alloc, &transfers, left, reps, added_hidden.items.len, 0, num_captures_passed);
                unsafe { alloc.free(pattern); }
                pattern = expanded;
                break;
            }
            if (grt := matchGrToken(pattern, pos)) {
                const max_d = try assertMaxInBounds(grt.depth_str);
                const parsed_num = std.fmt.parseInt(usize, grt.name_or_num, 10) catch 0;
                let within = false;
                for (gi of 0..open_groups.items.len) {
                    const og = open_groups.items[gi];
                    const name_match = if (on := og.name) std.mem.eql(u8, on, grt.name_or_num) else false;
                    if (name_match or (parsed_num > 0 and og.num == parsed_num)) {
                        within = true;
                        if (og.has_recursed_within) return RecursionError.OverlappingRecursion;
                        break;
                    }
                }
                if (!within) return RecursionError.RecursiveOutsideGroup;
                const start_pos = group_starts.get(grt.name_or_num) orelse return RecursionError.RecursiveOutsideGroup;
                const gcontents = try getGroupContents(pattern, start_pos);
                if (has_num_backref and countUnescapedCaptures(gcontents) > 0) return RecursionError.NumberedBackrefNotAllowed;
                const g_left = pattern[start_pos..pos];
                const g_right = gcontents[g_left.len + (grt.end - pos) ..];
                const pre_added = added_hidden.items.len;
                const reps = max_d - 1;
                const exp = try makeRecursive(alloc, g_left, g_right, reps, true, &hidden, &added_hidden, num_captures_passed);
                defer { unsafe { alloc.free(exp); } }
                try mapCaptureTransfers(alloc, &transfers, g_left, reps, added_hidden.items.len - pre_added, pre_added, num_captures_passed);
                let next_pat = OwnedBytes.init(alloc);
                try next_pat.appendSlice(pattern[0..start_pos]); try next_pat.appendSlice(exp); try next_pat.appendSlice(pattern[start_pos + gcontents.len ..]);
                const next_pos = start_pos + exp.len;
                unsafe { alloc.free(pattern); }
                pattern = try next_pat.toOwnedSlice();
                pos = next_pos;
                for (gi of 0..open_groups.items.len) open_groups.items[gi].has_recursed_within = true;
                has_recursed = true;
                continue;
            }
            if (nc := matchNamedCapture(pattern, pos)) {
                num_captures_passed += 1;
                try group_starts.put(try std.fmt.allocPrint(alloc, "{d}", .{num_captures_passed}), nc.end);
                const name_k = try unsafe { alloc.dupe(u8, nc.name) };
                try group_starts.put(name_k, nc.end);
                try open_groups.push(OpenGroup { num: num_captures_passed, name: name_k });
                pos = nc.end;
                continue;
            }
            if (pattern[pos] == '(') {
                const is_unnamed = (pos + 1 >= pattern.len or pattern[pos + 1] != '?');
                if (is_unnamed) {
                    num_captures_passed += 1;
                    try group_starts.put(try std.fmt.allocPrint(alloc, "{d}", .{num_captures_passed}), pos + 1);
                    try open_groups.push(OpenGroup { num: num_captures_passed });
                } else { try open_groups.push(OpenGroup {}); }
                pos += 1;
                continue;
            }
            if (pattern[pos] == ')') { if (open_groups.items.len > 0) * = open_groups.pop(); pos += 1; continue; }
        }
        if (pattern[pos] == '\\') { pos += if (pos + 1 < pattern.len) @as(usize, 2) else 1; continue; }
        if (pattern[pos] == '[') { in_class += 1; pos += 1; continue; }
        if (pattern[pos] == ']' and in_class > 0) { in_class -= 1; pos += 1; continue; }
        pos += 1;
    }
    try hidden.appendSlice(alloc, added_hidden.items);
    return RecursionResult { pattern: pattern, hidden_captures: try hidden.toOwnedSlice(alloc), capture_transfers: try transfers.toOwnedSlice(alloc) };
}

pub fn expandShorthand(alloc: std.mem.Allocator, pat: []const u8, max_depth: usize): RecursionResult! {
    let rewritten = OwnedBytes.init(alloc);
    let depth_buf: [16]u8 = undefined;
    const dstr = std.fmt.bufPrint(&depth_buf, "{d}", .{max_depth}) catch unreachable;
    let i: usize = 0;
    while (i < pat.len) {
        if (pat[i] == '\\') { const end = if (i + 1 < pat.len) i + 2 else i + 1; try rewritten.appendSlice(pat[i..end]); i = end; continue; }
        if (std.mem.startsWith(u8, pat[i..], "(?R)")) {
            try rewritten.appendSlice("(?R="); try rewritten.appendSlice(dstr); try rewritten.appendByte(')');
            i += 4;
            continue;
        }
        if (std.mem.startsWith(u8, pat[i..], "(?&")) {
            if (close := std.mem.indexOfScalarPos(u8, pat, i + 3, ')')) {
                try rewritten.appendSlice("\\g<"); try rewritten.appendSlice(pat[i + 3 .. close]);
                try rewritten.appendSlice("&R="); try rewritten.appendSlice(dstr); try rewritten.appendByte('>');
                i = close + 1;
                continue;
            }
        }
        if (i + 3 < pat.len and pat[i] == '(' and pat[i + 1] == '?' and pat[i + 2] >= '1' and pat[i + 2] <= '9') {
            let p = i + 2;
            while (p < pat.len and isDigit(pat[p])) p += 1;
            if (p < pat.len and pat[p] == ')') {
                try rewritten.appendSlice("\\g<"); try rewritten.appendSlice(pat[i + 2 .. p]);
                try rewritten.appendSlice("&R="); try rewritten.appendSlice(dstr); try rewritten.appendByte('>');
                i = p + 1;
                continue;
            }
        }
        try rewritten.appendByte(pat[i]);
        i += 1;
    }
    return try recursion(alloc, rewritten.items, RecursionOptions {});
}
