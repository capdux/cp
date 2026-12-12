// Getters codegen internals mirroring `derive_getters::getters`.

const std = @import("std");
import { DeriveGettersError, StructIs } from "./faultmsg.cp";

pub enum ActionKind {
    Skip,
    Rename,
    Copy,
}

pub struct Action {
    pub kind: ActionKind,
    pub renamed: []const u8,

    pub static fn skip(): Action {
        return .{ .kind = .Skip, .renamed = "" };
    }

    pub static fn copy(): Action {
        return .{ .kind = .Copy, .renamed = "" };
    }

    pub static fn rename(new_name: []const u8): Action {
        return .{ .kind = .Rename, .renamed = new_name };
    }

    pub fn eql(other: Action): bool {
        if (_.kind != other.kind) return false;
        return std.mem.eql(u8, _.renamed, other.renamed);
    }
}

/// Parse the inner argument of `#[getter(...)]` (`skip`, `copy`, or `rename = "ident"`).
pub fn parseAction(raw: []const u8): !Action {
    const t = std.mem.trim(u8, raw, " \t\r\n");
    if (t.len == 0) return DeriveGettersError.EmptyGrouping;

    if (std.mem.startsWith(u8, t, "skip")) {
        const rest = std.mem.trim(u8, t[4..], " \t\r\n");
        if (rest.len != 0) return DeriveGettersError.TokensFollowSkip;
        return Action.skip();
    }
    if (std.mem.startsWith(u8, t, "copy")) {
        const rest = std.mem.trim(u8, t[4..], " \t\r\n");
        if (rest.len != 0) return DeriveGettersError.TokensFollowCopy;
        return Action.copy();
    }
    if (std.mem.startsWith(u8, t, "rename")) {
        const after_kw = std.mem.trimStart(u8, t[6..], " \t\r\n");
        if (after_kw.len == 0 or after_kw[0] != '=') return DeriveGettersError.InvalidAttribute;
        const after_eq = std.mem.trimStart(u8, after_kw[1..], " \t\r\n");
        if (after_eq.len < 2 or after_eq[0] != '"') return DeriveGettersError.InvalidAttribute;
        const close_q = std.mem.indexOfScalarPos(u8, after_eq, 1, '"') orelse return DeriveGettersError.InvalidAttribute;
        const trailing = std.mem.trim(u8, after_eq[close_q + 1 ..], " \t\r\n");
        if (trailing.len != 0) return DeriveGettersError.TokensFollowNewName;
        const ident = after_eq[1..close_q];
        if (ident.len == 0) return DeriveGettersError.InvalidAttribute;
        return Action.rename(ident);
    }
    return DeriveGettersError.InvalidAttribute;
}

pub enum ReturnKind {
    Copy,
    Reference,
}

/// Return true if a Rust type string is a known `Copy` primitive, bare fn, never (`!`),
/// fixed array `[T; N]`, slice `[T]`, or tuple of `Copy` types (mirrors `auto_copy_getters`).
pub fn typeImplementsCopy(ty: []const u8): bool {
    const t = std.mem.trim(u8, ty, " \t\r\n");
    if (t.len == 0) return false;
    if (t[0] == '&' or t[0] == '*') return false;
    if (std.mem.eql(u8, t, "!")) return true;
    if (std.mem.startsWith(u8, t, "fn(") or std.mem.startsWith(u8, t, "extern ")) return true;
    if (std.mem.startsWith(u8, t, "impl ") or std.mem.startsWith(u8, t, "dyn ")) return false;

    // Parenthesized or tuple type
    if (t[0] == '(' and t[t.len - 1] == ')') {
        const inner = std.mem.trim(u8, t[1 .. t.len - 1], " \t\r\n");
        if (inner.len == 0) return true; // unit `()`
        let depth: usize = 0;
        let seg_start: usize = 0;
        let i: usize = 0;
        while (i < inner.len) {
            const c = inner[i];
            if (c == '(' or c == '[' or c == '<') depth += 1;
            if (c == ')' or c == ']' or c == '>') {
                if (depth > 0) depth -= 1;
            }
            if (c == ',' and depth == 0) {
                const seg = std.mem.trim(u8, inner[seg_start..i], " \t\r\n");
                if (seg.len > 0 and !typeImplementsCopy(seg)) return false;
                seg_start = i + 1;
            }
            i += 1;
        }
        const tail = std.mem.trim(u8, inner[seg_start..], " \t\r\n");
        if (tail.len > 0 and !typeImplementsCopy(tail)) return false;
        return true;
    }

    // Array `[T; N]` or slice `[T]`
    if (t[0] == '[' and t[t.len - 1] == ']') {
        const inner = std.mem.trim(u8, t[1 .. t.len - 1], " \t\r\n");
        if (semi := std.mem.indexOfScalar(u8, inner, ';')) {
            return typeImplementsCopy(inner[0..semi]);
        }
        return typeImplementsCopy(inner);
    }

    return typePathImplementsCopy(t);
}

pub fn typePathImplementsCopy(path: []const u8): bool {
    const primitives: [16][]const u8 = .{
        "u8",   "u16",  "u32",  "u64",  "u128",
        "i8",   "i16",  "i32",  "i64",  "i128",
        "f32",  "f64",  "bool", "char", "usize",
        "isize",
    };
    let i: usize = 0;
    while (i < primitives.len) {
        if (std.mem.eql(u8, path, primitives[i])) return true;
        i += 1;
    }
    return false;
}

/// Extract the lifetime prefix (e.g. `'a `) from a reference type `&'a T` or `&'a mut T`.
pub fn extractRefLifetime(ty: []const u8): ([]const u8)? {
    const t = std.mem.trim(u8, ty, " \t\r\n");
    if (t.len == 0 or t[0] != '&') return null;
    const after = std.mem.trimStart(u8, t[1..], " \t\r\n");
    if (after.len > 1 and after[0] == '\'') {
        let i: usize = 1;
        while (i < after.len and ((after[i] >= 'a' and after[i] <= 'z') or (after[i] >= 'A' and after[i] <= 'Z') or (after[i] >= '0' and after[i] <= '9') or after[i] == '_')) {
            i += 1;
        }
        return after[0..i];
    }
    return "";
}

pub struct FieldInput {
    pub name: ([]const u8)?,
    pub ty: []const u8,
    pub attrs: []const []const u8,
}

pub struct GetterField {
    pub ty: []const u8,
    pub name: []const u8,
    pub getter: []const u8,
    pub return_kind: ReturnKind,
    pub docs: [][]const u8,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        if (_.docs.len > 0) allocator.free(_.docs);
    }

    pub fn emit(allocator: std.mem.Allocator, struct_name: []const u8): ![]u8 {
        let out: std.ArrayListUnmanaged(u8) = .empty;
        errdefer out.deinit(allocator);

        if (_.docs.len == 0) {
            const def_doc = try std.fmt.allocPrint(
                allocator,
                "    #[doc = \" Get field `{s}` from instance of `{s}`.\"]\n",
                .{ _.name, struct_name },
            );
            defer allocator.free(def_doc);
            try out.appendSlice(allocator, def_doc);
        } else {
            let i: usize = 0;
            while (i < _.docs.len) {
                try out.appendSlice(allocator, "    #[");
                try out.appendSlice(allocator, _.docs[i]);
                try out.appendSlice(allocator, "]\n");
                i += 1;
            }
        }

        const t = std.mem.trim(u8, _.ty, " \t\r\n");
        if (t.len > 0 and t[0] == '&') {
            const lt = extractRefLifetime(t) orelse "";
            const self_arg = if (lt.len > 0)
                try std.fmt.allocPrint(allocator, "&{s} self", .{lt})
            else
                try allocator.dupe(u8, "&self");
            defer allocator.free(self_arg);
            const sig = try std.fmt.allocPrint(
                allocator,
                "    pub fn {s}({s}) -> {s} {{\n        self.{s}\n    }}\n",
                .{ _.getter, self_arg, _.ty, _.name },
            );
            defer allocator.free(sig);
            try out.appendSlice(allocator, sig);
        } else {
            switch (_.return_kind) {
                .Copy => {
                    const sig = try std.fmt.allocPrint(
                        allocator,
                        "    pub fn {s}(&self) -> {s} {{\n        self.{s}\n    }}\n",
                        .{ _.getter, _.ty, _.name },
                    );
                    defer allocator.free(sig);
                    try out.appendSlice(allocator, sig);
                },
                .Reference => {
                    const sig = try std.fmt.allocPrint(
                        allocator,
                        "    pub fn {s}(&self) -> &{s} {{\n        &self.{s}\n    }}\n",
                        .{ _.getter, _.ty, _.name },
                    );
                    defer allocator.free(sig);
                    try out.appendSlice(allocator, sig);
                },
            }
        }
        return out.toOwnedSlice(allocator);
    }
}

/// Parse field attributes (`#[getter(...)]` and `#[doc = ...]`) into a `GetterField` (or `null` if skipped).
pub fn parseGetterField(allocator: std.mem.Allocator, field: FieldInput, auto_copy: bool): !(GetterField?) {
    const name = field.name orelse return DeriveGettersError.UnnamedField;
    let special: Action? = null;
    let docs: std.ArrayListUnmanaged([]const u8) = .empty;
    errdefer docs.deinit(allocator);

    let i: usize = 0;
    while (i < field.attrs.len) {
        const raw = std.mem.trim(u8, field.attrs[i], " \t\r\n");
        if (std.mem.startsWith(u8, raw, "getter(") and raw[raw.len - 1] == ')') {
            special = try parseAction(raw[7 .. raw.len - 1]);
        } else if (std.mem.eql(u8, raw, "getter")) {
            return DeriveGettersError.NoGrouping;
        } else if (std.mem.startsWith(u8, raw, "doc")) {
            try docs.append(allocator, raw);
        }
        i += 1;
    }

    if (act := special) {
        if (act.kind == .Skip) {
            docs.deinit(allocator);
            return null;
        }
    }

    let getter_name = name;
    let ret_kind: ReturnKind = if (auto_copy and typeImplementsCopy(field.ty)) .Copy else .Reference;
    if (act := special) {
        if (act.kind == .Rename) getter_name = act.renamed;
        if (act.kind == .Copy) ret_kind = .Copy;
    }

    return .{
        .ty = field.ty,
        .name = name,
        .getter = getter_name,
        .return_kind = ret_kind,
        .docs = try docs.toOwnedSlice(allocator),
    };
}

pub enum DataKind {
    NamedStruct,
    UnnamedStruct,
    UnitStruct,
    Enum,
    Union,
}

pub struct DeriveInput {
    pub ident: []const u8,
    pub impl_generics: []const u8,
    pub ty_generics: []const u8,
    pub where_clause: []const u8,
    pub attrs: []const []const u8,
    pub data_kind: DataKind,
    pub fields: []const FieldInput,
}

/// Emit `impl ... { pub fn <getter>(&self) -> ... }` for `#[derive(Getters)]`.
pub fn emitGetters(allocator: std.mem.Allocator, input: DeriveInput, auto_copy: bool): ![]u8 {
    switch (input.data_kind) {
        .NamedStruct => {},
        .UnnamedStruct => return DeriveGettersError.UnnamedField,
        .UnitStruct => return DeriveGettersError.UnitStruct,
        .Enum => return DeriveGettersError.NotNamedStructEnum,
        .Union => return DeriveGettersError.NotNamedStructUnion,
    }

    let methods: std.ArrayListUnmanaged(u8) = .empty;
    defer methods.deinit(allocator);

    let i: usize = 0;
    while (i < input.fields.len) {
        const gf_opt = try parseGetterField(allocator, input.fields[i], auto_copy);
        if (gf := gf_opt) {
            let owned_gf = gf;
            defer owned_gf.deinit(allocator);
            const m = try owned_gf.emit(allocator, input.ident);
            defer allocator.free(m);
            try methods.appendSlice(allocator, m);
        }
        i += 1;
    }

    return std.fmt.allocPrint(
        allocator,
        "#[doc = \" Auto-generated by `derive_getters::Getters`.\"]\nimpl{s} {s}{s}{s} {{\n{s}}}",
        .{ input.impl_generics, input.ident, input.ty_generics, input.where_clause, methods.items },
    );
}
