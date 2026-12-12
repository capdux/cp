// Delegated method input, argument modifier, closure/match target, and turbofish helpers.

const std = @import("std");
import { DelegateError } from "./attributes.cp";

/// Parameter-level modifier (`#[into]`, `#[as_ref]`, `#[newtype]`).
pub enum ArgumentModifier {
    None,
    Into,
    AsRef,
    Newtype,

    pub static fn parse(raw_attr: []const u8): !ArgumentModifier {
        const t = std.mem.trim(u8, raw_attr, " \t\r\n");
        if (std.mem.eql(u8, t, "into")) return .Into;
        if (std.mem.eql(u8, t, "as_ref")) return .AsRef;
        if (std.mem.eql(u8, t, "newtype")) return .Newtype;
        return DelegateError.InvalidArgumentModifier;
    }

    pub fn applyToArg(allocator: std.mem.Allocator, ident: []const u8): ![]u8 {
        return switch (_) {
            .None => allocator.dupe(u8, ident),
            .Into => std.fmt.allocPrint(allocator, "{s}.into()", .{ident}),
            .AsRef => std.fmt.allocPrint(allocator, "{s}.as_ref()", .{ident}),
            .Newtype => std.fmt.allocPrint(allocator, "{s}.0", .{ident}),
        };
    }
}

pub enum DelegatedInputKind {
    /// Receiver (`self`, `&self`, `&mut self`)
    Receiver,
    /// Regular typed parameter (`x: T` with optional `#[into]`/`#[as_ref]`/`#[newtype]`)
    TypedParam,
    /// Bracketed argument expression (`[ self.a ]`) omitted from outer signature, passed to inner call
    BracketedArg,
}

pub struct DelegatedInput {
    pub kind: DelegatedInputKind,
    /// For `Receiver`: raw receiver string (`&self`, `&mut self`, `self`).
    /// For `TypedParam`: parameter identifier (`x`).
    /// For `BracketedArg`: expression inside brackets (`self.a`).
    pub name_or_expr: []const u8,
    /// For `TypedParam`: parameter type string.
    pub ty: []const u8,
    pub modifier: ArgumentModifier,

    pub static fn receiver(raw: []const u8): DelegatedInput {
        return .{ .kind = .Receiver, .name_or_expr = raw, .ty = "", .modifier = .None };
    }

    pub static fn param(name: []const u8, ty: []const u8): DelegatedInput {
        return .{ .kind = .TypedParam, .name_or_expr = name, .ty = ty, .modifier = .None };
    }

    pub static fn paramWithModifier(name: []const u8, ty: []const u8, mod: ArgumentModifier): DelegatedInput {
        return .{ .kind = .TypedParam, .name_or_expr = name, .ty = ty, .modifier = mod };
    }

    pub static fn bracketedArg(expr: []const u8): DelegatedInput {
        return .{ .kind = .BracketedArg, .name_or_expr = expr, .ty = "", .modifier = .None };
    }
}

pub struct DelegatedMethod {
    pub attrs: []const []const u8,
    pub visibility: []const u8,
    pub is_const: bool,
    pub is_async: bool,
    pub is_unsafe: bool,
    pub ident: []const u8,
    /// Generic parameters string (e.g. `<'a, A, const N: usize>`).
    pub generics: []const u8,
    pub inputs: []const DelegatedInput,
    /// Return type without leading `->` (empty string for default `()`).
    pub return_type: []const u8,
    pub where_clause: []const u8,

    pub fn hasReceiver(): bool {
        let i: usize = 0;
        while (i < _.inputs.len) {
            if (_.inputs[i].kind == .Receiver) return true;
            i += 1;
        }
        return false;
    }
}

pub struct MatchArm {
    pub pattern: []const u8,
    pub body: []const u8,
}

pub enum TargetExprKind {
    /// Direct expression like `self.inner`, `self.0`, `A`
    Expr,
    /// Closure like `|k: u32| self.content(k)` adding `closure_params` to method signature
    Closure,
    /// Match expression `match self { A(a) => a, B(b) => b }` distributing calls into each arm
    Match,
}

const EMPTY_INPUTS_BACKING: [1]DelegatedInput = .{DelegatedInput.receiver("&self")};
const EMPTY_INPUTS: []const DelegatedInput = EMPTY_INPUTS_BACKING[0..0];
const EMPTY_ARMS_BACKING: [1]MatchArm = .{.{ .pattern = "", .body = "" }};
const EMPTY_ARMS: []const MatchArm = EMPTY_ARMS_BACKING[0..0];

pub struct TargetExpr {
    pub kind: TargetExprKind,
    /// For `Expr`: expression string; for `Closure`: closure body; for `Match`: scrutinee (e.g. `self`).
    pub expr: []const u8,
    /// For `Closure`: additional typed parameters (`k: u32`).
    pub closure_params: []const DelegatedInput,
    /// For `Match`: match arms.
    pub match_arms: []const MatchArm,

    pub static fn simple(expr: []const u8): TargetExpr {
        return .{
            .kind = .Expr,
            .expr = expr,
            .closure_params = EMPTY_INPUTS,
            .match_arms = EMPTY_ARMS,
        };
    }

    pub static fn closure(params: []const DelegatedInput, body: []const u8): TargetExpr {
        return .{
            .kind = .Closure,
            .expr = body,
            .closure_params = params,
            .match_arms = EMPTY_ARMS,
        };
    }

    pub static fn matchExpr(scrutinee: []const u8, arms: []const MatchArm): TargetExpr {
        return .{
            .kind = .Match,
            .expr = scrutinee,
            .closure_params = EMPTY_INPUTS,
            .match_arms = arms,
        };
    }
}

pub struct DelegatedSegment {
    pub attrs: []const []const u8,
    pub target: TargetExpr,
    pub methods: []const DelegatedMethod,
}

/// Convert generic declaration parameters `<'a, A: Clone, const N: usize>` into turbofish `::<A, N>`,
/// intentionally omitting lifetimes (mirrors upstream issue #85 fix).
pub fn formatTurbofishGenerics(allocator: std.mem.Allocator, generics: []const u8): ![]u8 {
    let t = std.mem.trim(u8, generics, " \t\r\n");
    if (t.len < 2 or t[0] != '<' or t[t.len - 1] != '>') {
        return allocator.dupe(u8, "");
    }
    const inner = std.mem.trim(u8, t[1 .. t.len - 1], " \t\r\n");
    if (inner.len == 0) return allocator.dupe(u8, "");

    let params: std.ArrayListUnmanaged([]const u8) = .empty;
    defer params.deinit(allocator);

    let depth: usize = 0;
    let start: usize = 0;
    let i: usize = 0;
    while (i <= inner.len) {
        if (i < inner.len) {
            if (inner[i] == '<' or inner[i] == '(' or inner[i] == '[') depth += 1;
            if (inner[i] == '>' or inner[i] == ')' or inner[i] == ']') {
                if (depth > 0) depth -= 1;
            }
        }
        if ((i == inner.len or inner[i] == ',') and depth == 0) {
            const seg = std.mem.trim(u8, inner[start..i], " \t\r\n");
            if (seg.len > 0 and seg[0] != '\'') {
                let param = seg;
                if (std.mem.startsWith(u8, param, "const ") or std.mem.startsWith(u8, param, "const\t")) {
                    param = std.mem.trimStart(u8, param[5..], " \t\r\n");
                }
                const end_col = std.mem.indexOfScalar(u8, param, ':') orelse param.len;
                const end_eq = std.mem.indexOfScalar(u8, param[0..end_col], '=') orelse end_col;
                const ident = std.mem.trim(u8, param[0..end_eq], " \t\r\n");
                if (ident.len > 0) try params.append(allocator, ident);
            }
            start = i + 1;
        }
        i += 1;
    }

    if (params.items.len == 0) return allocator.dupe(u8, "");
    let out: std.ArrayListUnmanaged(u8) = .empty;
    errdefer out.deinit(allocator);
    try out.appendSlice(allocator, "::<");
    let k: usize = 0;
    while (k < params.items.len) {
        if (k > 0) try out.appendSlice(allocator, ", ");
        try out.appendSlice(allocator, params.items[k]);
        k += 1;
    }
    try out.append(allocator, '>');
    return out.toOwnedSlice(allocator);
}
