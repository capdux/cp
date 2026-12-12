// `EnumImpl` builder and `deriveTrait` codegen mirroring `derive_utils/src/parse.rs`.

const std = @import("std");
import { DeriveUtilsError, EnumData } from "./ast.cp";

pub enum FnArgKind {
    Receiver,
    Typed,
}

pub struct TraitFnArg {
    pub kind: FnArgKind,
    /// For `Receiver`: raw receiver syntax (`&self`, `&mut self`, `self`, `self: Self`, `self: &Self`).
    /// For `Typed`: argument pattern/ident (`x`).
    pub pat: []const u8,
    pub ty: []const u8,

    pub static fn receiver(raw: []const u8): TraitFnArg {
        return .{ .kind = .Receiver, .pat = raw, .ty = "" };
    }

    pub static fn typed(pat: []const u8, ty: []const u8): TraitFnArg {
        return .{ .kind = .Typed, .pat = pat, .ty = ty };
    }
}

pub struct TraitMethodDef {
    pub attrs: []const []const u8,
    pub is_unsafe: bool,
    pub ident: []const u8,
    pub generics: []const u8,
    pub args: []const TraitFnArg,
    pub return_type: []const u8,
    pub where_clause: []const u8,
    pub has_default_body: bool,
}

pub enum TraitItemKind {
    Type,
    Fn,
    Const,
}

pub struct TraitItemDef {
    pub kind: TraitItemKind,
    pub assoc_type_ident: []const u8,
    pub has_generics: bool,
    pub method: TraitMethodDef?,

    pub static fn assocType(ident: []const u8): TraitItemDef {
        return .{ .kind = .Type, .assoc_type_ident = ident, .has_generics = false, .method = null };
    }

    pub static fn fnItem(m: TraitMethodDef): TraitItemDef {
        return .{ .kind = .Fn, .assoc_type_ident = "", .has_generics = false, .method = m };
    }
}

pub struct TraitDef {
    pub is_unsafe: bool,
    pub ident: []const u8,
    pub generics: []const u8,
    pub ty_generics: []const u8,
    pub supertrait: ([]const u8)?,
    pub where_clause: []const u8,
    pub items: []const TraitItemDef,
}

/// Validate a method receiver matches `&(mut) self`, `(mut) self`, `self: Self`, or `self: &(mut) Self`.
pub fn validateReceiver(raw: []const u8): !void {
    const t = std.mem.trim(u8, raw, " \t\r\n");
    if (std.mem.eql(u8, t, "self") or std.mem.eql(u8, t, "mut self") or
        std.mem.eql(u8, t, "&self") or std.mem.eql(u8, t, "&mut self"))
    {
        return;
    }
    if (colon := std.mem.indexOfScalar(u8, t, ':')) {
        const lhs = std.mem.trim(u8, t[0..colon], " \t\r\n");
        const rhs = std.mem.trim(u8, t[colon + 1 ..], " \t\r\n");
        if ((std.mem.eql(u8, lhs, "self") or std.mem.eql(u8, lhs, "mut self")) and
            (std.mem.eql(u8, rhs, "Self") or std.mem.eql(u8, rhs, "&Self") or std.mem.eql(u8, rhs, "&mut Self")))
        {
            return;
        }
    }
    return DeriveUtilsError.UnsupportedReceiverType;
}

fn isIdentChar(c: u8): bool {
    return (c >= 'a' and c <= 'z') or (c >= 'A' and c <= 'Z') or (c >= '0' and c <= '9') or c == '_';
}

/// Extract type parameter identifiers from `<'a, A: Clone, B>` (skipping lifetimes and consts).
pub fn extractTypeParams(allocator: std.mem.Allocator, generics: []const u8): ![][]const u8 {
    let out: std.ArrayListUnmanaged([]const u8) = .empty;
    errdefer out.deinit(allocator);

    const t = std.mem.trim(u8, generics, " \t\r\n");
    if (t.len < 2 or t[0] != '<' or t[t.len - 1] != '>') return out.toOwnedSlice(allocator);
    const inner = std.mem.trim(u8, t[1 .. t.len - 1], " \t\r\n");
    if (inner.len == 0) return out.toOwnedSlice(allocator);

    let depth: usize = 0;
    let start: usize = 0;
    let i: usize = 0;
    while (i <= inner.len) {
        if (i < inner.len) {
            if (inner[i] == '<' or inner[i] == '(') depth += 1;
            if ((inner[i] == '>' or inner[i] == ')') and depth > 0) depth -= 1;
        }
        if ((i == inner.len or inner[i] == ',') and depth == 0) {
            const seg = std.mem.trim(u8, inner[start..i], " \t\r\n");
            if (seg.len > 0 and seg[0] != '\'' and !std.mem.startsWith(u8, seg, "const ")) {
                const col = std.mem.indexOfScalar(u8, seg, ':') orelse seg.len;
                const eq = std.mem.indexOfScalar(u8, seg[0..col], '=') orelse col;
                const id = std.mem.trim(u8, seg[0..eq], " \t\r\n");
                if (id.len > 0) try out.append(allocator, id);
            }
            start = i + 1;
        }
        i += 1;
    }
    return out.toOwnedSlice(allocator);
}

/// Return true if `ty` references any identifier in `type_params`.
pub fn typeContainsAnyParam(ty: []const u8, type_params: []const []const u8): bool {
    let p: usize = 0;
    while (p < type_params.len) {
        const needle = type_params[p];
        let i: usize = 0;
        while (i + needle.len <= ty.len) {
            if (std.mem.eql(u8, ty[i .. i + needle.len], needle)) {
                const left_ok = i == 0 or !isIdentChar(ty[i - 1]);
                const right_ok = (i + needle.len == ty.len) or !isIdentChar(ty[i + needle.len]);
                if (left_ok and right_ok) return true;
            }
            i += 1;
        }
        p += 1;
    }
    return false;
}

/// Builder for implementing a trait (or inherent methods) on an enum by delegating across all variants.
pub struct EnumImpl {
    pub data: EnumData,
    pub defaultness: bool,
    pub unsafety: bool,
    pub trait_path: ([]const u8)?,
    pub extra_generics: std.ArrayListUnmanaged([]const u8),
    pub where_predicates: std.ArrayListUnmanaged([]u8),
    pub items: std.ArrayListUnmanaged([]u8),

    pub static fn init(data: EnumData): EnumImpl {
        return .{
            .data = data,
            .defaultness = false,
            .unsafety = false,
            .trait_path = null,
            .extra_generics = .empty,
            .where_predicates = .empty,
            .items = .empty,
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.extra_generics.deinit(allocator);
        let i: usize = 0;
        while (i < _.where_predicates.items.len) {
            allocator.free(_.where_predicates.items[i]);
            i += 1;
        }
        _.where_predicates.deinit(allocator);
        i = 0;
        while (i < _.items.items.len) {
            allocator.free(_.items.items[i]);
            i += 1;
        }
        _.items.deinit(allocator);
    }

    pub fn setTrait(*_, path: []const u8) {
        _.trait_path = path;
    }

    pub fn pushGenericParam(*_, allocator: std.mem.Allocator, param: []const u8): !void {
        try _.extra_generics.append(allocator, param);
    }

    pub fn pushWherePredicate(*_, allocator: std.mem.Allocator, pred: []const u8): !void {
        try _.where_predicates.append(allocator, try allocator.dupe(u8, pred));
    }

    pub fn pushItem(*_, allocator: std.mem.Allocator, raw_item: []const u8): !void {
        try _.items.append(allocator, try allocator.dupe(u8, raw_item));
    }

    /// Append a delegated method `match self { Enum::V(x) => <T as Trait>::method(x, args...) }`.
    pub fn pushMethod(*_, allocator: std.mem.Allocator, method: TraitMethodDef): !void {
        if (method.has_default_body) return DeriveUtilsError.MethodHasBody;
        if (method.args.len == 0 or method.args[0].kind != .Receiver) {
            return DeriveUtilsError.MethodMissingReceiver;
        }
        try validateReceiver(method.args[0].pat);

        let sig_args: std.ArrayListUnmanaged(u8) = .empty;
        defer sig_args.deinit(allocator);
        let call_args: std.ArrayListUnmanaged(u8) = .empty;
        defer call_args.deinit(allocator);

        try sig_args.appendSlice(allocator, method.args[0].pat);
        let a: usize = 1;
        while (a < method.args.len) {
            if (method.args[a].kind == .Receiver) return DeriveUtilsError.ReceiverNotFirstArg;
            try sig_args.appendSlice(allocator, ", ");
            try sig_args.appendSlice(allocator, method.args[a].pat);
            try sig_args.appendSlice(allocator, ": ");
            try sig_args.appendSlice(allocator, method.args[a].ty);

            if (a > 1) try call_args.appendSlice(allocator, ", ");
            try call_args.appendSlice(allocator, method.args[a].pat);
            a += 1;
        }

        let arms: std.ArrayListUnmanaged(u8) = .empty;
        defer arms.deinit(allocator);
        let vi: usize = 0;
        while (vi < _.data.variants.len) {
            const v = _.data.variants[vi];
            if (tr := _.trait_path) {
                const line = if (call_args.items.len > 0)
                    try std.fmt.allocPrint(
                        allocator,
                        "            {s}::{s}(x) => <{s} as {s}>::{s}(x, {s}),\n",
                        .{ _.data.ident, v.ident, v.field_type, tr, method.ident, call_args.items },
                    )
                else
                    try std.fmt.allocPrint(
                        allocator,
                        "            {s}::{s}(x) => <{s} as {s}>::{s}(x),\n",
                        .{ _.data.ident, v.ident, v.field_type, tr, method.ident },
                    );
                defer allocator.free(line);
                try arms.appendSlice(allocator, line);
            } else {
                const line = try std.fmt.allocPrint(
                    allocator,
                    "            {s}::{s}(x) => x.{s}({s}),\n",
                    .{ _.data.ident, v.ident, method.ident, call_args.items },
                );
                defer allocator.free(line);
                try arms.appendSlice(allocator, line);
            }
            vi += 1;
        }

        let attrs_buf: std.ArrayListUnmanaged(u8) = .empty;
        defer attrs_buf.deinit(allocator);
        let ai: usize = 0;
        while (ai < method.attrs.len) {
            try attrs_buf.appendSlice(allocator, "    #[");
            try attrs_buf.appendSlice(allocator, method.attrs[ai]);
            try attrs_buf.appendSlice(allocator, "]\n");
            ai += 1;
        }

        const unsafe_kw = if (method.is_unsafe) "unsafe " else "";
        const ret_part = if (method.return_type.len > 0)
            try std.fmt.allocPrint(allocator, " -> {s}", .{method.return_type})
        else
            try allocator.dupe(u8, "");
        defer allocator.free(ret_part);
        const where_part = if (method.where_clause.len > 0)
            try std.fmt.allocPrint(allocator, " {s}", .{method.where_clause})
        else
            try allocator.dupe(u8, "");
        defer allocator.free(where_part);

        const rendered = try std.fmt.allocPrint(
            allocator,
            "{s}    {s}fn {s}{s}({s}){s}{s} {{\n        match self {{\n{s}        }}\n    }}\n",
            .{ attrs_buf.items, unsafe_kw, method.ident, method.generics, sig_args.items, ret_part, where_part, arms.items },
        );
        try _.items.append(allocator, rendered);
    }

    /// Append associated types and methods from a `TraitDef`.
    pub fn appendItemsFromTrait(*_, allocator: std.mem.Allocator, trait_def: TraitDef): !void {
        const fst = _.data.firstFieldType();
        const tr = _.trait_path orelse trait_def.ident;
        let i: usize = 0;
        while (i < trait_def.items.len) {
            const item = trait_def.items[i];
            switch (item.kind) {
                .Type => {
                    if (!item.has_generics) {
                        const ty_line = try std.fmt.allocPrint(
                            allocator,
                            "    type {s} = <{s} as {s}>::{s};\n",
                            .{ item.assoc_type_ident, fst, tr, item.assoc_type_ident },
                        );
                        try _.items.append(allocator, ty_line);
                    }
                },
                .Fn => {
                    if (m := item.method) {
                        try _.pushMethod(allocator, m);
                    }
                },
                .Const => {},
            }
            i += 1;
        }
    }

    /// Build the complete `#[automatically_derived] impl ... { ... }` Rust code string.
    pub fn build(allocator: std.mem.Allocator): ![]u8 {
        // Merge enum generics + extra_generics
        let gen_buf: std.ArrayListUnmanaged(u8) = .empty;
        defer gen_buf.deinit(allocator);
        let base_gen = std.mem.trim(u8, _.data.generics, " \t\r\n");
        if (base_gen.len >= 2 and base_gen[0] == '<' and base_gen[base_gen.len - 1] == '>') {
            base_gen = std.mem.trim(u8, base_gen[1 .. base_gen.len - 1], " \t\r\n");
        }
        if (base_gen.len > 0 or _.extra_generics.items.len > 0) {
            try gen_buf.append(allocator, '<');
            let need_comma = false;
            if (base_gen.len > 0) {
                try gen_buf.appendSlice(allocator, base_gen);
                need_comma = true;
            }
            let gi: usize = 0;
            while (gi < _.extra_generics.items.len) {
                if (need_comma) try gen_buf.appendSlice(allocator, ", ");
                try gen_buf.appendSlice(allocator, _.extra_generics.items[gi]);
                need_comma = true;
                gi += 1;
            }
            try gen_buf.append(allocator, '>');
        }

        // Merge where predicates
        let where_buf: std.ArrayListUnmanaged(u8) = .empty;
        defer where_buf.deinit(allocator);
        const base_where = std.mem.trim(u8, _.data.where_clause, " \t\r\n");
        if (base_where.len > 0 or _.where_predicates.items.len > 0) {
            try where_buf.appendSlice(allocator, "\nwhere\n");
            if (base_where.len > 0) {
                let bw = base_where;
                if (std.mem.startsWith(u8, bw, "where")) {
                    bw = std.mem.trim(u8, bw[5..], " \t\r\n");
                }
                try where_buf.appendSlice(allocator, "    ");
                try where_buf.appendSlice(allocator, bw);
                try where_buf.appendSlice(allocator, ",\n");
            }
            let wi: usize = 0;
            while (wi < _.where_predicates.items.len) {
                try where_buf.appendSlice(allocator, "    ");
                try where_buf.appendSlice(allocator, _.where_predicates.items[wi]);
                try where_buf.appendSlice(allocator, ",\n");
                wi += 1;
            }
        }

        let items_buf: std.ArrayListUnmanaged(u8) = .empty;
        defer items_buf.deinit(allocator);
        let ii: usize = 0;
        while (ii < _.items.items.len) {
            try items_buf.appendSlice(allocator, _.items.items[ii]);
            ii += 1;
        }

        const def_kw = if (_.defaultness) "default " else "";
        const unsafe_kw = if (_.unsafety) "unsafe " else "";
        const trait_for = if (tr := _.trait_path)
            try std.fmt.allocPrint(allocator, "{s} for ", .{tr})
        else
            try allocator.dupe(u8, "");
        defer allocator.free(trait_for);

        return std.fmt.allocPrint(
            allocator,
            "#[automatically_derived]\n{s}{s}impl{s} {s}{s}{s}{s} {{\n{s}}}",
            .{ def_kw, unsafe_kw, gen_buf.items, trait_for, _.data.ident, _.data.ty_generics, where_buf.items, items_buf.items },
        );
    }

    /// Construct an `EnumImpl` from a `TraitDef`, automatically generating `where` bounds for all variant types.
    pub static fn fromTrait(
        allocator: std.mem.Allocator,
        data: EnumData,
        trait_path: []const u8,
        supertrait_assoc_types: []const []const u8,
        trait_def: TraitDef,
    ): !EnumImpl {
        let impl_obj = EnumImpl.init(data);
        errdefer impl_obj.deinit(allocator);
        impl_obj.unsafety = trait_def.is_unsafe;

        const full_trait = if (trait_def.ty_generics.len > 0)
            try std.fmt.allocPrint(allocator, "{s}{s}", .{ trait_path, trait_def.ty_generics })
        else
            try allocator.dupe(u8, trait_path);
        defer allocator.free(full_trait);
        impl_obj.setTrait(trait_path);

        // Collect associated type names (trait's own + supertrait's)
        let assoc_names: std.ArrayListUnmanaged(struct { is_super: bool, name: []const u8 }) = .empty;
        defer assoc_names.deinit(allocator);
        let has_method = false;
        let i: usize = 0;
        while (i < trait_def.items.len) {
            if (trait_def.items[i].kind == .Type) {
                try assoc_names.append(allocator, .{ .is_super = false, .name = trait_def.items[i].assoc_type_ident });
            } else if (trait_def.items[i].kind == .Fn) {
                has_method = true;
            }
            i += 1;
        }
        if (trait_def.supertrait != null) {
            let si: usize = 0;
            while (si < supertrait_assoc_types.len) {
                try assoc_names.append(allocator, .{ .is_super = true, .name = supertrait_assoc_types[si] });
                si += 1;
            }
        }

        const type_params = try extractTypeParams(allocator, data.generics);
        defer allocator.free(type_params);

        const fst = data.firstFieldType();
        if (!has_method or type_params.len > 0) {
            if (!has_method or typeContainsAnyParam(fst, type_params)) {
                const p0 = try std.fmt.allocPrint(allocator, "{s}: {s}", .{ fst, full_trait });
                defer allocator.free(p0);
                try impl_obj.pushWherePredicate(allocator, p0);
            }
            let vi: usize = 1;
            while (vi < data.variants.len) {
                const vty = data.variants[vi].field_type;
                if ((!has_method or typeContainsAnyParam(vty, type_params)) and !std.mem.eql(u8, vty, fst)) {
                    if (assoc_names.items.len == 0) {
                        const pv = try std.fmt.allocPrint(allocator, "{s}: {s}", .{ vty, full_trait });
                        defer allocator.free(pv);
                        try impl_obj.pushWherePredicate(allocator, pv);
                    } else {
                        let bindings: std.ArrayListUnmanaged(u8) = .empty;
                        defer bindings.deinit(allocator);
                        let ai: usize = 0;
                        while (ai < assoc_names.items.len) {
                            if (ai > 0) try bindings.appendSlice(allocator, ", ");
                            const an = assoc_names.items[ai];
                            const bound_tr = if (an.is_super) (trait_def.supertrait orelse trait_path) else trait_path;
                            const b = try std.fmt.allocPrint(allocator, "{s} = <{s} as {s}>::{s}", .{ an.name, fst, bound_tr, an.name });
                            defer allocator.free(b);
                            try bindings.appendSlice(allocator, b);
                            ai += 1;
                        }
                        const pv = try std.fmt.allocPrint(allocator, "{s}: {s}<{s}>", .{ vty, trait_path, bindings.items });
                        defer allocator.free(pv);
                        try impl_obj.pushWherePredicate(allocator, pv);
                    }
                }
                vi += 1;
            }
        }

        try impl_obj.appendItemsFromTrait(allocator, trait_def);
        return impl_obj;
    }
}

/// Top-level `derive_trait` helper mirroring `derive_utils::derive_trait`.
pub fn deriveTrait(
    allocator: std.mem.Allocator,
    data: EnumData,
    trait_path: []const u8,
    supertrait_assoc_types: []const []const u8,
    trait_def: TraitDef,
): ![]u8 {
    let impl_obj = try EnumImpl.fromTrait(allocator, data, trait_path, supertrait_assoc_types, trait_def);
    defer impl_obj.deinit(allocator);
    return impl_obj.build(allocator);
}
