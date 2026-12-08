import { isAlpha, isDigit } from "cap:ascii";
const std = @import("std");

pub enum Accuracy {
    default_acc,
    strict,
}

pub enum Target {
    auto,
    es2018,
    es2024,
    es2025,
}

pub struct OnigToEsRules {
    allow_orphan_backrefs: bool = false,
    ascii_only: bool = false,
    capture_group: bool = false,
    ignore_unsupported_global_flags: bool = false,
    recursion_limit: u32 = 5,
    singleline: bool = false,
}

pub struct ToRegExpOptions {
    accuracy: Accuracy = .default_acc,
    avoid_subclass: bool = false,
    flags: []const u8 = "",
    global: bool = false,
    has_indices: bool = false,
    lazy_compile_length: u32 = 0,
    max_backtrack_length: u32 = 0,
    rules: OnigToEsRules = OnigToEsRules{},
    target: Target = .auto,
    verbose: bool = false,
}

pub struct ResolvedOptions {
    accuracy: Accuracy,
    avoid_subclass: bool,
    flags: []const u8,
    global: bool,
    has_indices: bool,
    lazy_compile_length: u32,
    rules: OnigToEsRules,
    target: Target,
    verbose: bool,
    use_flag_v: bool,
    use_flag_mods: bool,
}

pub fn targetOrder(t: Target): u8 {
    if (t == .es2018) return 1;
    if (t == .es2024) return 2;
    if (t == .es2025) return 3;
    return 3; // auto resolves to ES2025
}

pub fn isMinTarget(target: Target, min_target: Target): bool {
    return targetOrder(target) >= targetOrder(min_target);
}

pub fn resolveTarget(target: Target): Target {
    if (target == .auto) return .es2025;
    return target;
}

pub fn getOptions(options: ToRegExpOptions): ResolvedOptions {
    const resolved_target = resolveTarget(options.target);
    let rec_limit = options.rules.recursion_limit;
    if (rec_limit < 2) {
        rec_limit = 2;
    } else if (rec_limit > 20) {
        rec_limit = 20;
    }
    const r = OnigToEsRules{
        allow_orphan_backrefs: options.rules.allow_orphan_backrefs,
        ascii_only: options.rules.ascii_only,
        capture_group: options.rules.capture_group,
        ignore_unsupported_global_flags: options.rules.ignore_unsupported_global_flags,
        recursion_limit: rec_limit,
        singleline: options.rules.singleline,
    };
    return ResolvedOptions{
        accuracy: options.accuracy,
        avoid_subclass: options.avoid_subclass,
        flags: options.flags,
        global: options.global,
        has_indices: options.has_indices,
        lazy_compile_length: options.lazy_compile_length,
        rules: r,
        target: resolved_target,
        verbose: options.verbose,
        use_flag_v: isMinTarget(resolved_target, .es2024),
        use_flag_mods: isMinTarget(resolved_target, .es2025),
    };
}

pub struct EsFlagsState {
    dot_all: bool = false,
    global: bool = false,
    has_indices: bool = false,
    ignore_case: bool = false,
    multiline: bool = false,
    sticky: bool = false,
    unicode: bool = false,
    unicode_sets: bool = false,
}

pub fn formatEsFlags(alloc: std.mem.Allocator, st: EsFlagsState): ![]u8 {
    let out: std.ArrayList(u8) = .empty;
    if (st.has_indices) try out.append(alloc, 'd');
    if (st.global) try out.append(alloc, 'g');
    if (st.ignore_case) try out.append(alloc, 'i');
    if (st.multiline) try out.append(alloc, 'm');
    if (st.dot_all) try out.append(alloc, 's');
    if (st.unicode_sets) {
        try out.append(alloc, 'v');
    } else if (st.unicode) {
        try out.append(alloc, 'u');
    }
    if (st.sticky) try out.append(alloc, 'y');
    return out.toOwnedSlice(alloc);
}

pub struct InlineFlagState {
    ignore_case: bool = false,
    dot_all: bool = false,
    extended: bool = false,
}

pub fn applyInlineFlagMods(cur: InlineFlagState, enable: []const u8, disable: []const u8): InlineFlagState {
    let next = InlineFlagState{
        ignore_case: cur.ignore_case,
        dot_all: cur.dot_all,
        extended: cur.extended,
    };
    for (ch of enable) {
        if (ch == 'i') next.ignore_case = true;
        if (ch == 'm') next.dot_all = true;
        if (ch == 'x') next.extended = true;
    }
    for (ch of disable) {
        if (ch == 'i') next.ignore_case = false;
        if (ch == 'm') next.dot_all = false;
        if (ch == 'x') next.extended = false;
    }
    return next;
}

pub fn areInlineFlagsEqual(a: InlineFlagState, b: InlineFlagState): bool {
    return a.ignore_case == b.ignore_case && a.dot_all == b.dot_all;
}

pub fn isValidJsGroupName(name: []const u8): bool {
    if (name.len == 0) return false;
    const first = name[0];
    if (!(isAlpha(first) || first == '_' || first == '$')) return false;
    for (ch of name) {
        if (!(isAlpha(ch) || isDigit(ch) || ch == '_' || ch == '$')) return false;
    }
    return true;
}

pub fn sanitizeJsGroupName(alloc: std.mem.Allocator, name: []const u8, index: u32): ![]u8 {
    if (isValidJsGroupName(name)) {
        return alloc.dupe(u8, name);
    }
    let out: std.ArrayList(u8) = .empty;
    try out.appendSlice(alloc, "_g");
    let num_buf: [16]u8 = undefined;
    const num_s = std.fmt.bufPrint(&num_buf, "{d}_", .{index}) catch "";
    try out.appendSlice(alloc, num_s);
    for (ch of name) {
        if (isAlpha(ch) || isDigit(ch) || ch == '_' || ch == '$') {
            try out.append(alloc, ch);
        } else {
            try out.append(alloc, '_');
        }
    }
    return out.toOwnedSlice(alloc);
}
