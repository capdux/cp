// dtor::attrs — Attribute parser for #[dtor(...)], used(linker), link_section, crate_path, anonymous
const std = @import("std");

import { OwnedBytes } from "cap:col";

/// Errors produced when parsing `#[dtor(...)]` attributes or function declarations.
pub const DtorError = error{
    InvalidAttribute,
    UnknownAttributeKey,
    DuplicateAttributeKey,
    ExpectedStringLiteral,
    ExpectedPath,
    ExpectedBoolOrFlag,
    ConflictingOptions,
    InvalidLinkSection,
    InvalidFnSignature,
    AsyncNotAllowed,
    ConstNotAllowed,
    GenericNotAllowed,
    ParamsNotAllowed,
    ReturnTypeNotAllowed,
    UnsupportedTarget,
    ReentrantExit,
    AlreadyExited,
    OutOfMemory,
};

/// Linker retention attribute (`#[used]` vs `#[used(linker)]`).
pub const UsedMode = enum {
    Default,
    Linker,

    pub fn rustAttr(): []const u8 {
        return switch (_) {
            .Default => "#[used]",
            .Linker => "#[used(linker)]",
        };
    }
};

/// Parsed `#[dtor(...)]` attribute configuration.
pub struct DtorAttr {
    pub used_mode: UsedMode = .Default,
    pub link_section: ([]u8)? = null,
    pub crate_path: ([]u8)? = null,
    pub anonymous: bool = false,
    pub at_module_exit: bool = false,
    pub priority: u16? = null,

    pub static fn defaults(): DtorAttr {
        return .{};
    }

    pub fn effectiveCratePath(): []const u8 {
        return _.crate_path orelse "::dtor";
    }

    pub fn validate(): !void {
        if (sec := _.link_section) {
            if (sec.len == 0) return DtorError.InvalidLinkSection;
            if (std.mem.indexOfScalar(u8, sec, '\n') != null) return DtorError.InvalidLinkSection;
            if (_.at_module_exit) return DtorError.ConflictingOptions;
        }
    }

    pub fn clone(allocator: std.mem.Allocator): !DtorAttr {
        return .{
            .used_mode = _.used_mode,
            .link_section = if (s := _.link_section) try unsafe { allocator.dupe(u8, s) } else null,
            .crate_path = if (p := _.crate_path) try unsafe { allocator.dupe(u8, p) } else null,
            .anonymous = _.anonymous,
            .at_module_exit = _.at_module_exit,
            .priority = _.priority,
        };
    }

    pub fn format(allocator: std.mem.Allocator): ![]u8 {
        let out = OwnedBytes.init(allocator);
        try out.appendSlice("#[dtor(");
        let first = true;
        if (_.used_mode == .Linker) {
            try out.appendSlice("used(linker)");
            first = false;
        }
        if (sec := _.link_section) {
            if (!first) try out.appendSlice(", ");
            const part = try std.fmt.allocPrint(allocator, "link_section = \"{s}\"", .{sec});
            defer { unsafe { allocator.free(part); } }
            try out.appendSlice(part);
            first = false;
        }
        if (cp := _.crate_path) {
            if (!first) try out.appendSlice(", ");
            const part = try std.fmt.allocPrint(allocator, "crate_path = {s}", .{cp});
            defer { unsafe { allocator.free(part); } }
            try out.appendSlice(part);
            first = false;
        }
        if (_.anonymous) {
            if (!first) try out.appendSlice(", ");
            try out.appendSlice("anonymous");
            first = false;
        }
        if (_.at_module_exit) {
            if (!first) try out.appendSlice(", ");
            try out.appendSlice("at_module_exit");
            first = false;
        }
        if (prio := _.priority) {
            if (!first) try out.appendSlice(", ");
            const part = try std.fmt.allocPrint(allocator, "priority = {d}", .{prio});
            defer { unsafe { allocator.free(part); } }
            try out.appendSlice(part);
        }
        try out.appendSlice(")]");
        return try out.toOwnedSlice();
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        if (s := _.link_section) unsafe { allocator.free(s); }
        if (p := _.crate_path) unsafe { allocator.free(p); }
    }
}

fn trimWs(s: []const u8): []const u8 {
    return std.mem.trim(u8, s, " \t\r\n");
}

fn parseQuotedStr(allocator: std.mem.Allocator, raw: []const u8): ![]u8 {
    const t = trimWs(raw);
    if (t.len < 2 or t[0] != '"' or t[t.len - 1] != '"') {
        return DtorError.ExpectedStringLiteral;
    }
    return try unsafe { allocator.dupe(u8, t[1 .. t.len - 1]) };
}

/// Split top-level comma-separated attribute arguments respecting quotes and parentheses.
pub fn splitAttrArgs(allocator: std.mem.Allocator, raw: []const u8): ![][]const u8 {
    let items: std.ArrayList([]const u8) = .empty;
    errdefer items.deinit(allocator);

    let depth: usize = 0;
    let in_str = false;
    let start: usize = 0;
    let i: usize = 0;

    while (i < raw.len) : (i += 1) {
        const c = raw[i];
        if (c == '"' and (i == 0 or raw[i - 1] != '\\')) {
            in_str = !in_str;
        } else if (!in_str) {
            if (c == '(' or c == '[' or c == '{') {
                depth += 1;
            } else if (c == ')' or c == ']' or c == '}') {
                if (depth > 0) depth -= 1;
            } else if (c == ',' and depth == 0) {
                const seg = trimWs(raw[start..i]);
                if (seg.len > 0) try items.append(allocator, seg);
                start = i + 1;
            }
        }
    }
    const tail = trimWs(raw[start..]);
    if (tail.len > 0) try items.append(allocator, tail);
    return try items.toOwnedSlice(allocator);
}

/// Parse an attribute argument list inside `#[dtor(...)]` into a validated `DtorAttr`.
pub fn parseDtorAttribute(allocator: std.mem.Allocator, raw_args: []const u8): !DtorAttr {
    let attr = DtorAttr.defaults();
    errdefer attr.deinit(allocator);

    const trimmed = trimWs(raw_args);
    if (trimmed.len == 0) return attr;

    const parts = try splitAttrArgs(allocator, trimmed);
    defer { unsafe { allocator.free(parts); } }

    let seen_used = false;
    let seen_section = false;
    let seen_crate = false;
    let seen_anon = false;
    let seen_mod_exit = false;
    let seen_prio = false;

    for (part of parts) {
        if (std.mem.eql(u8, part, "anonymous")) {
            if (seen_anon) return DtorError.DuplicateAttributeKey;
            seen_anon = true;
            attr.anonymous = true;
        } else if (std.mem.eql(u8, part, "at_module_exit")) {
            if (seen_mod_exit) return DtorError.DuplicateAttributeKey;
            seen_mod_exit = true;
            attr.at_module_exit = true;
        } else if (std.mem.eql(u8, part, "used(linker)")) {
            if (seen_used) return DtorError.DuplicateAttributeKey;
            seen_used = true;
            attr.used_mode = .Linker;
        } else if (std.mem.eql(u8, part, "used")) {
            if (seen_used) return DtorError.DuplicateAttributeKey;
            seen_used = true;
            attr.used_mode = .Default;
        } else if (eq_idx := std.mem.indexOfScalar(u8, part, '=')) {
            const key = trimWs(part[0..eq_idx]);
            const val = trimWs(part[eq_idx + 1 ..]);
            if (std.mem.eql(u8, key, "link_section")) {
                if (seen_section) return DtorError.DuplicateAttributeKey;
                seen_section = true;
                attr.link_section = try parseQuotedStr(allocator, val);
            } else if (std.mem.eql(u8, key, "crate_path")) {
                if (seen_crate) return DtorError.DuplicateAttributeKey;
                seen_crate = true;
                if (val.len == 0) return DtorError.ExpectedPath;
                attr.crate_path = try unsafe { allocator.dupe(u8, val) };
            } else if (std.mem.eql(u8, key, "priority")) {
                if (seen_prio) return DtorError.DuplicateAttributeKey;
                seen_prio = true;
                const p = std.fmt.parseInt(u16, val, 10) catch return DtorError.InvalidAttribute;
                attr.priority = p;
            } else {
                return DtorError.UnknownAttributeKey;
            }
        } else {
            return DtorError.UnknownAttributeKey;
        }
    }

    try attr.validate();
    return attr;
}
