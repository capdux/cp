// RFC 6570 Level 1-4 URI Template parser and expander.
// Supports simple `{var}`, reserved `{+var}`, fragment `{#var}`, label `{.var}`,
// path `{/var}`, parameter `{;var}`, query `{?var}`, continuation `{&var}`,
// prefix modifiers `:max`, and explode `*` modifiers over string & list variables.
const std = @import("std");
import { isUnreserved, isReserved, HEX_UPPER } from "./utility.cp";

pub error TemplateError {
    UnclosedExpression,
    UnexpectedCloseBrace,
    EmptyExpression,
    InvalidOperator,
    InvalidVarName,
    InvalidPrefixLength,
    OutOfMemory,
}

/// RFC 6570 expression operator.
pub enum TemplateOp {
    Simple,       // {var}
    Reserved,     // {+var}
    Fragment,     // {#var}
    Label,        // {.var}
    PathSegment,  // {/var}
    PathParam,    // {;var}
    FormQuery,    // {?var}
    FormContinue, // {&var}

    pub fn firstPrefix(): []const u8 {
        return switch (_) {
            .Simple => "",
            .Reserved => "",
            .Fragment => "#",
            .Label => ".",
            .PathSegment => "/",
            .PathParam => ";",
            .FormQuery => "?",
            .FormContinue => "&",
        };
    }

    pub fn separator(): []const u8 {
        return switch (_) {
            .Simple => ",",
            .Reserved => ",",
            .Fragment => ",",
            .Label => ".",
            .PathSegment => "/",
            .PathParam => ";",
            .FormQuery => "&",
            .FormContinue => "&",
        };
    }

    pub fn isNamed(): bool {
        return _ == .PathParam || _ == .FormQuery || _ == .FormContinue;
    }

    pub fn ifEmpty(): []const u8 {
        return switch (_) {
            .PathParam => "",
            .FormQuery, .FormContinue => "=",
            else => "",
        };
    }

    pub fn allowReserved(): bool {
        return _ == .Reserved || _ == .Fragment;
    }
}

/// A single variable value in a `TemplateContext` (scalar string or list of strings).
pub enum TemplateVarKind {
    String,
    List,
}

pub struct TemplateVar {
    pub name: []const u8,
    pub kind: TemplateVarKind,
    pub str_val: []const u8,
    pub list_val: []const []const u8,

    pub static fn string(name: []const u8, val: []const u8): TemplateVar {
        return TemplateVar {
            name: name,
            kind: .String,
            str_val: val,
            list_val: &.{},
        };
    }

    pub static fn list(name: []const u8, vals: []const []const u8): TemplateVar {
        return TemplateVar {
            name: name,
            kind: .List,
            str_val: "",
            list_val: vals,
        };
    }
}

/// Variable binding context passed to `expandUriTemplate`.
pub struct TemplateContext {
    pub alloc: std.mem.Allocator,
    pub vars: std.ArrayListUnmanaged(TemplateVar),

    pub static fn init(alloc: std.mem.Allocator): TemplateContext {
        return TemplateContext { alloc: alloc, vars: .empty };
    }

    pub fn deinit(*_) {
        _.vars.deinit(_.alloc);
    }

    pub fn setString(*_, name: []const u8, val: []const u8): !void {
        for (i of 0.._.vars.items.len) {
            if (std.mem.eql(u8, _.vars.items[i].name, name)) {
                _.vars.items[i] = TemplateVar.string(name, val);
                return;
            }
        }
        try _.vars.append(_.alloc, TemplateVar.string(name, val));
    }

    pub fn setList(*_, name: []const u8, vals: []const []const u8): !void {
        for (i of 0.._.vars.items.len) {
            if (std.mem.eql(u8, _.vars.items[i].name, name)) {
                _.vars.items[i] = TemplateVar.list(name, vals);
                return;
            }
        }
        try _.vars.append(_.alloc, TemplateVar.list(name, vals));
    }

    pub fn get(name: []const u8): TemplateVar? {
        for (i of 0.._.vars.items.len) {
            if (std.mem.eql(u8, _.vars.items[i].name, name)) {
                return _.vars.items[i];
            }
        }
        return null;
    }
}

struct VarSpec {
    name: []const u8,
    max_len: usize?,
    explode: bool,
}

fn isVarNameChar(b: u8): bool {
    return (b >= 'a' && b <= 'z') || (b >= 'A' && b <= 'Z') ||
        (b >= '0' && b <= '9') || b == '_' || b == '.';
}

fn parseVarSpec(raw: []const u8): TemplateError!VarSpec {
    if (raw.len == 0) return TemplateError.InvalidVarName;
    if (raw[raw.len - 1] == '*') {
        const name = raw[0 .. raw.len - 1];
        if (name.len == 0) return TemplateError.InvalidVarName;
        for (i of 0..name.len) {
            if (!isVarNameChar(name[i])) return TemplateError.InvalidVarName;
        }
        return VarSpec { name: name, max_len: null, explode: true };
    }
    if (colon := std.mem.indexOfScalar(u8, raw, ':')) {
        const name = raw[0..colon];
        const num_s = raw[colon + 1 ..];
        if (name.len == 0 || num_s.len == 0 || num_s.len > 4) return TemplateError.InvalidPrefixLength;
        for (i of 0..name.len) {
            if (!isVarNameChar(name[i])) return TemplateError.InvalidVarName;
        }
        const n = std.fmt.parseInt(usize, num_s, 10) catch return TemplateError.InvalidPrefixLength;
        if (n == 0 || n >= 10000) return TemplateError.InvalidPrefixLength;
        return VarSpec { name: name, max_len: n, explode: false };
    }
    for (i of 0..raw.len) {
        if (!isVarNameChar(raw[i])) return TemplateError.InvalidVarName;
    }
    return VarSpec { name: raw, max_len: null, explode: false };
}

fn appendTemplateEncoded(
    out: *std.ArrayListUnmanaged(u8),
    alloc: std.mem.Allocator,
    val: []const u8,
    allow_reserved: bool,
    max_len: usize?,
): !void {
    const limit = if (m := max_len) @min(m, val.len) else val.len;
    for (i of 0..limit) {
        const b = val[i];
        const keep = isUnreserved(b) || (allow_reserved && isReserved(b));
        if (keep) {
            try out.append(alloc, b);
        } else {
            try out.append(alloc, '%');
            try out.append(alloc, HEX_UPPER[@as(usize, b >> 4)]);
            try out.append(alloc, HEX_UPPER[@as(usize, b & 0x0F)]);
        }
    }
}

fn expandExpression(
    expr: []const u8,
    ctx: *const TemplateContext,
    out: *std.ArrayListUnmanaged(u8),
    alloc: std.mem.Allocator,
): !void {
    if (expr.len == 0) return TemplateError.EmptyExpression;

    let op: TemplateOp = .Simple;
    let body = expr;
    const c0 = expr[0];
    if (c0 == '+') {
        op = .Reserved;
        body = expr[1..];
    } else if (c0 == '#') {
        op = .Fragment;
        body = expr[1..];
    } else if (c0 == '.') {
        op = .Label;
        body = expr[1..];
    } else if (c0 == '/') {
        op = .PathSegment;
        body = expr[1..];
    } else if (c0 == ';') {
        op = .PathParam;
        body = expr[1..];
    } else if (c0 == '?') {
        op = .FormQuery;
        body = expr[1..];
    } else if (c0 == '&') {
        op = .FormContinue;
        body = expr[1..];
    } else if (c0 == '=' || c0 == ',' || c0 == '!' || c0 == '@' || c0 == '|') {
        return TemplateError.InvalidOperator;
    }

    if (body.len == 0) return TemplateError.EmptyExpression;

    let first_defined = true;
    let it = std.mem.splitScalar(u8, body, ',');
    while (spec_raw := it.next()) {
        const spec = try parseVarSpec(spec_raw);
        const var_opt = ctx.get(spec.name);
        if (var_opt == null) continue;
        const v = var_opt.?;

        if (v.kind == .List && v.list_val.len == 0) continue;

        if (first_defined) {
            try out.appendSlice(alloc, op.firstPrefix());
            first_defined = false;
        } else {
            try out.appendSlice(alloc, op.separator());
        }

        if (v.kind == .String) {
            if (op.isNamed()) {
                try out.appendSlice(alloc, spec.name);
                if (v.str_val.len == 0) {
                    try out.appendSlice(alloc, op.ifEmpty());
                } else {
                    try out.append(alloc, '=');
                    try appendTemplateEncoded(out, alloc, v.str_val, op.allowReserved(), spec.max_len);
                }
            } else {
                try appendTemplateEncoded(out, alloc, v.str_val, op.allowReserved(), spec.max_len);
            }
        } else {
            if (!spec.explode) {
                if (op.isNamed()) {
                    try out.appendSlice(alloc, spec.name);
                    try out.append(alloc, '=');
                }
                for (j of 0..v.list_val.len) {
                    if (j > 0) try out.append(alloc, ',');
                    try appendTemplateEncoded(out, alloc, v.list_val[j], op.allowReserved(), null);
                }
            } else {
                for (j of 0..v.list_val.len) {
                    if (j > 0) try out.appendSlice(alloc, op.separator());
                    if (op.isNamed()) {
                        try out.appendSlice(alloc, spec.name);
                        if (v.list_val[j].len == 0) {
                            try out.appendSlice(alloc, op.ifEmpty());
                        } else {
                            try out.append(alloc, '=');
                            try appendTemplateEncoded(out, alloc, v.list_val[j], op.allowReserved(), null);
                        }
                    } else {
                        try appendTemplateEncoded(out, alloc, v.list_val[j], op.allowReserved(), null);
                    }
                }
            }
        }
    }
}

/// Expands an RFC 6570 URI Template string using bindings in `ctx`.
pub fn expandUriTemplate(alloc: std.mem.Allocator, template: []const u8, ctx: *const TemplateContext): ![]u8 {
    let out: std.ArrayListUnmanaged(u8) = .empty;
    errdefer out.deinit(alloc);

    let i: usize = 0;
    while (i < template.len) {
        const ch = template[i];
        if (ch == '{') {
            const close = std.mem.indexOfScalarPos(u8, template, i + 1, '}') orelse return TemplateError.UnclosedExpression;
            try expandExpression(template[i + 1 .. close], ctx, &out, alloc);
            i = close + 1;
        } else if (ch == '}') {
            return TemplateError.UnexpectedCloseBrace;
        } else {
            try out.append(alloc, ch);
            i += 1;
        }
    }
    return try out.toOwnedSlice(alloc);
}

/// Extracts all unique variable names referenced by an RFC 6570 URI Template.
pub fn extractTemplateVariables(
    alloc: std.mem.Allocator,
    template: []const u8,
): !std.ArrayListUnmanaged([]u8) {
    let names: std.ArrayListUnmanaged([]u8) = .empty;
    errdefer {
        for (i of 0..names.items.len) unsafe { alloc.free(names.items[i]); }
        names.deinit(alloc);
    }

    let i: usize = 0;
    while (i < template.len) {
        if (template[i] == '{') {
            const close = std.mem.indexOfScalarPos(u8, template, i + 1, '}') orelse return TemplateError.UnclosedExpression;
            let body = template[i + 1 .. close];
            if (body.len > 0 && (body[0] == '+' || body[0] == '#' || body[0] == '.' || body[0] == '/' || body[0] == ';' || body[0] == '?' || body[0] == '&')) {
                body = body[1..];
            }
            let it = std.mem.splitScalar(u8, body, ',');
            while (part := it.next()) {
                const spec = try parseVarSpec(part);
                let exists = false;
                for (k of 0..names.items.len) {
                    if (std.mem.eql(u8, names.items[k], spec.name)) {
                        exists = true;
                        break;
                    }
                }
                if (!exists) {
                    try names.append(alloc, try unsafe { alloc.dupe(u8, spec.name) });
                }
            }
            i = close + 1;
        } else {
            i += 1;
        }
    }
    return names;
}
