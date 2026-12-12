// Full-automatic tuple trait implementation generator mirroring `full_automatic.rs`.

const std = @import("std");
import {
    ImplTuplesError,
    buildImplGenerics,
    formatTupleSelfType,
    freeOwnedStrings,
    generateTupleElementIdents,
    isReferenceType,
    isUnitReturnType,
} from "./utils.cp";

pub enum TraitItemKind {
    Fn,
    Type,
    Const,
    Macro,
}

pub struct FnArgDef {
    pub is_receiver: bool,
    pub pat: []const u8,
    pub ty: []const u8,

    pub static fn receiver(raw: []const u8): FnArgDef {
        return .{ .is_receiver = true, .pat = raw, .ty = "" };
    }

    pub static fn typed(pat: []const u8, ty: []const u8): FnArgDef {
        return .{ .is_receiver = false, .pat = pat, .ty = ty };
    }
}

pub struct TraitMethodDef {
    pub ident: []const u8,
    pub is_unsafe: bool,
    pub is_async: bool,
    pub generics: []const u8,
    pub args: []const FnArgDef,
    pub return_type: []const u8,
    pub has_default_body: bool,
}

pub struct TraitItemDef {
    pub kind: TraitItemKind,
    pub method: TraitMethodDef?,
    pub raw_decl: []const u8,

    pub static fn fnItem(m: TraitMethodDef): TraitItemDef {
        return .{ .kind = .Fn, .method = m, .raw_decl = "" };
    }

    pub static fn assocType(raw: []const u8): TraitItemDef {
        return .{ .kind = .Type, .method = null, .raw_decl = raw };
    }

    pub static fn assocConst(raw: []const u8): TraitItemDef {
        return .{ .kind = .Const, .method = null, .raw_decl = raw };
    }
}

pub struct TraitDef {
    pub ident: []const u8,
    pub visibility: []const u8,
    pub is_unsafe: bool,
    pub generics: []const u8,
    pub ty_generics: []const u8,
    pub where_clause: []const u8,
    pub items: []const TraitItemDef,
}

/// Validate that a trait definition satisfies full-automatic constraints:
/// only `fn` items (no associated types/consts/macros) and only default or `()` return types.
pub fn checkTraitDeclaration(def: TraitDef): !void {
    let i: usize = 0;
    while (i < def.items.len) {
        const item = def.items[i];
        if (item.kind != .Fn) return ImplTuplesError.FullAutoUnsupportedItem;
        if (m := item.method) {
            if (!isUnitReturnType(m.return_type)) {
                return ImplTuplesError.FullAutoUnsupportedReturnType;
            }
        }
        i += 1;
    }
}

/// Collect deduplicated non-reference argument types that require `: Clone` bounds.
pub fn collectNonReferenceArgTypes(allocator: std.mem.Allocator, def: TraitDef): ![][]const u8 {
    let out: std.ArrayListUnmanaged([]const u8) = .empty;
    errdefer out.deinit(allocator);

    let i: usize = 0;
    while (i < def.items.len) {
        if (m := def.items[i].method) {
            let a: usize = 0;
            while (a < m.args.len) {
                const arg = m.args[a];
                if (!arg.is_receiver and arg.ty.len > 0 and !isReferenceType(arg.ty)) {
                    let exists = false;
                    let k: usize = 0;
                    while (k < out.items.len) {
                        if (std.mem.eql(u8, out.items[k], arg.ty)) {
                            exists = true;
                            break;
                        }
                        k += 1;
                    }
                    if (!exists) try out.append(allocator, arg.ty);
                }
                a += 1;
            }
        }
        i += 1;
    }
    return out.toOwnedSlice(allocator);
}

/// Build the combined `where` clause adding `T: Clone` for each non-reference parameter type.
pub fn buildFullAutoWhereClause(allocator: std.mem.Allocator, def: TraitDef): ![]u8 {
    const clone_tys = try collectNonReferenceArgTypes(allocator, def);
    defer allocator.free(clone_tys);

    const existing = std.mem.trim(u8, def.where_clause, " \t\r\n");
    if (existing.len == 0 and clone_tys.len == 0) return allocator.dupe(u8, "");

    let out: std.ArrayListUnmanaged(u8) = .empty;
    errdefer out.deinit(allocator);

    if (existing.len > 0) {
        try out.appendSlice(allocator, existing);
        if (clone_tys.len > 0) {
            if (existing[existing.len - 1] != ',') try out.append(allocator, ',');
            try out.append(allocator, ' ');
        }
    } else {
        try out.appendSlice(allocator, " where ");
    }

    let i: usize = 0;
    while (i < clone_tys.len) {
        if (i > 0) try out.appendSlice(allocator, ", ");
        try out.appendSlice(allocator, clone_tys[i]);
        try out.appendSlice(allocator, ": Clone");
        i += 1;
    }
    return out.toOwnedSlice(allocator);
}

/// Generate a single delegated trait method body calling `self.0.foo(...)` or `TupleElement0::foo(...)`.
pub fn generateDelegateMethod(
    allocator: std.mem.Allocator,
    method: TraitMethodDef,
    tuples: []const []const u8,
): ![]u8 {
    const has_self = method.args.len > 0 and method.args[0].is_receiver;

    let sig_args: std.ArrayListUnmanaged(u8) = .empty;
    defer sig_args.deinit(allocator);
    let call_args: std.ArrayListUnmanaged(u8) = .empty;
    defer call_args.deinit(allocator);

    let unique_id: usize = 0;
    let call_count: usize = 0;
    let a: usize = 0;
    while (a < method.args.len) {
        const arg = method.args[a];
        if (a > 0) try sig_args.appendSlice(allocator, ", ");
        if (arg.is_receiver) {
            try sig_args.appendSlice(allocator, arg.pat);
        } else {
            let arg_name_owned: ([]u8)? = null;
            defer if (o := arg_name_owned) allocator.free(o);
            let arg_name = std.mem.trim(u8, arg.pat, " \t\r\n");
            if (std.mem.eql(u8, arg_name, "_")) {
                const gen = try std.fmt.allocPrint(allocator, "tuple_element_unique_ident_{d}", .{unique_id});
                unique_id += 1;
                arg_name_owned = gen;
                arg_name = gen;
            }
            try sig_args.appendSlice(allocator, arg_name);
            try sig_args.appendSlice(allocator, ": ");
            try sig_args.appendSlice(allocator, arg.ty);

            if (call_count > 0) try call_args.appendSlice(allocator, ", ");
            try call_args.appendSlice(allocator, arg_name);
            if (!isReferenceType(arg.ty)) {
                try call_args.appendSlice(allocator, ".clone()");
            }
            call_count += 1;
        }
        a += 1;
    }

    let body: std.ArrayListUnmanaged(u8) = .empty;
    defer body.deinit(allocator);
    let t: usize = 0;
    while (t < tuples.len) {
        if (has_self) {
            const line = try std.fmt.allocPrint(
                allocator,
                "        self.{d}.{s}({s});\n",
                .{ t, method.ident, call_args.items },
            );
            defer allocator.free(line);
            try body.appendSlice(allocator, line);
        } else {
            const line = try std.fmt.allocPrint(
                allocator,
                "        {s}::{s}({s});\n",
                .{ tuples[t], method.ident, call_args.items },
            );
            defer allocator.free(line);
            try body.appendSlice(allocator, line);
        }
        t += 1;
    }

    const unsafe_kw = if (method.is_unsafe) "unsafe " else "";
    const async_kw = if (method.is_async) "async " else "";
    const ret_part = if (method.return_type.len > 0)
        try std.fmt.allocPrint(allocator, " -> {s}", .{method.return_type})
    else
        try allocator.dupe(u8, "");
    defer allocator.free(ret_part);

    return std.fmt.allocPrint(
        allocator,
        "    {s}{s}fn {s}{s}({s}){s} {{\n{s}    }}\n",
        .{ unsafe_kw, async_kw, method.ident, method.generics, sig_args.items, ret_part, body.items },
    );
}

/// Generate a single `#[allow(unused)] impl<...> Trait for (TupleElement0, ...)` block.
pub fn generateTupleImpl(
    allocator: std.mem.Allocator,
    def: TraitDef,
    tuples: []const []const u8,
): ![]u8 {
    const trait_bound = try std.fmt.allocPrint(allocator, "{s}{s}", .{ def.ident, def.ty_generics });
    defer allocator.free(trait_bound);

    const impl_generics = try buildImplGenerics(allocator, def.generics, tuples, trait_bound);
    defer allocator.free(impl_generics);

    const self_ty = try formatTupleSelfType(allocator, tuples, false);
    defer allocator.free(self_ty);

    const where_clause = try buildFullAutoWhereClause(allocator, def);
    defer allocator.free(where_clause);

    let methods_buf: std.ArrayListUnmanaged(u8) = .empty;
    defer methods_buf.deinit(allocator);
    let i: usize = 0;
    while (i < def.items.len) {
        if (m := def.items[i].method) {
            const rendered = try generateDelegateMethod(allocator, m, tuples);
            defer allocator.free(rendered);
            try methods_buf.appendSlice(allocator, rendered);
        }
        i += 1;
    }

    const unsafe_kw = if (def.is_unsafe) "unsafe " else "";
    return std.fmt.allocPrint(
        allocator,
        "#[allow(unused)]\n{s}impl{s} {s}{s} for {s}{s} {{\n{s}}}",
        .{ unsafe_kw, impl_generics, def.ident, def.ty_generics, self_ty, where_clause, methods_buf.items },
    );
}

/// Full-automatic mode entry point: validate trait and emit tuple impls for `min..=max`.
pub fn fullAutomaticImpl(
    allocator: std.mem.Allocator,
    def: TraitDef,
    min_len: usize?,
    max_len: usize,
): ![]u8 {
    try checkTraitDeclaration(def);
    const idents = try generateTupleElementIdents(allocator, max_len);
    defer freeOwnedStrings(allocator, idents);

    let const_idents: std.ArrayListUnmanaged([]const u8) = .empty;
    defer const_idents.deinit(allocator);
    let k: usize = 0;
    while (k < idents.len) {
        try const_idents.append(allocator, idents[k]);
        k += 1;
    }

    let out: std.ArrayListUnmanaged(u8) = .empty;
    errdefer out.deinit(allocator);

    const start = min_len orelse 0;
    let n = start;
    while (n <= max_len) {
        const block = try generateTupleImpl(allocator, def, const_idents.items[0..n]);
        defer allocator.free(block);
        if (out.items.len > 0) try out.appendSlice(allocator, "\n\n");
        try out.appendSlice(allocator, block);
        n += 1;
    }
    return out.toOwnedSlice(allocator);
}
