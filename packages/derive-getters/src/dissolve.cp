// Dissolve codegen internals mirroring `derive_getters::dissolve`.

const std = @import("std");
import { DeriveGettersError } from "./faultmsg.cp";
import { DataKind, DeriveInput, FieldInput } from "./getters.cp";

pub enum IndexOrNameKind {
    Index,
    Name,
}

pub struct DissolveField {
    pub ty: []const u8,
    pub kind: IndexOrNameKind,
    pub name: []const u8,
    pub index: usize,
}

/// Parse `rename = "new_name"` inside `#[dissolve(...)]`.
pub fn parseDissolveRename(raw: []const u8): ![]const u8 {
    const t = std.mem.trim(u8, raw, " \t\r\n");
    if (t.len == 0) return DeriveGettersError.EmptyGrouping;
    if (!std.mem.startsWith(u8, t, "rename")) return DeriveGettersError.InvalidAttribute;
    const after_kw = std.mem.trimStart(u8, t[6..], " \t\r\n");
    if (after_kw.len == 0 or after_kw[0] != '=') return DeriveGettersError.InvalidAttribute;
    const after_eq = std.mem.trimStart(u8, after_kw[1..], " \t\r\n");
    if (after_eq.len < 2 or after_eq[0] != '"') return DeriveGettersError.InvalidAttribute;
    const close_q = std.mem.indexOfScalarPos(u8, after_eq, 1, '"') orelse return DeriveGettersError.InvalidAttribute;
    const trailing = std.mem.trim(u8, after_eq[close_q + 1 ..], " \t\r\n");
    if (trailing.len != 0) return DeriveGettersError.TokensFollowNewName;
    const ident = after_eq[1..close_q];
    if (ident.len == 0) return DeriveGettersError.InvalidAttribute;
    return ident;
}

/// Scan struct-level outer attributes for `#[dissolve(rename = "...")]`.
pub fn dissolveRenameFrom(attrs: []const []const u8): !(([]const u8)?) {
    let current: ([]const u8)? = null;
    let i: usize = 0;
    while (i < attrs.len) {
        const raw = std.mem.trim(u8, attrs[i], " \t\r\n");
        if (std.mem.startsWith(u8, raw, "dissolve(") and raw[raw.len - 1] == ')') {
            current = try parseDissolveRename(raw[9 .. raw.len - 1]);
        } else if (std.mem.eql(u8, raw, "dissolve")) {
            return DeriveGettersError.NoGrouping;
        }
        i += 1;
    }
    return current;
}

/// Extract dissolve fields from either a named or unnamed (tuple) struct.
pub fn extractDissolveFields(allocator: std.mem.Allocator, input: DeriveInput): ![]DissolveField {
    switch (input.data_kind) {
        .NamedStruct => {
            let out: std.ArrayListUnmanaged(DissolveField) = .empty;
            errdefer out.deinit(allocator);
            let i: usize = 0;
            while (i < input.fields.len) {
                const n = input.fields[i].name orelse return DeriveGettersError.UnnamedField;
                try out.append(allocator, .{
                    .ty = input.fields[i].ty,
                    .kind = .Name,
                    .name = n,
                    .index = i,
                });
                i += 1;
            }
            return out.toOwnedSlice(allocator);
        },
        .UnnamedStruct => {
            let out: std.ArrayListUnmanaged(DissolveField) = .empty;
            errdefer out.deinit(allocator);
            let i: usize = 0;
            while (i < input.fields.len) {
                try out.append(allocator, .{
                    .ty = input.fields[i].ty,
                    .kind = .Index,
                    .name = "",
                    .index = i,
                });
                i += 1;
            }
            return out.toOwnedSlice(allocator);
        },
        .UnitStruct => return DeriveGettersError.UnitStruct,
        .Enum => return DeriveGettersError.NotNamedStructEnum,
        .Union => return DeriveGettersError.NotNamedStructUnion,
    }
}

/// Emit `impl ... { pub fn dissolve(self) -> (T1, T2, ...) { (self.a, self.b, ...) } }`.
pub fn emitDissolve(allocator: std.mem.Allocator, input: DeriveInput): ![]u8 {
    const fields = try extractDissolveFields(allocator, input);
    defer allocator.free(fields);

    const rename_opt = try dissolveRenameFrom(input.attrs);
    const fn_name = rename_opt orelse "dissolve";

    let ret_ty: std.ArrayListUnmanaged(u8) = .empty;
    defer ret_ty.deinit(allocator);
    if (fields.len > 1) {
        try ret_ty.append(allocator, '(');
        let i: usize = 0;
        while (i < fields.len) {
            if (i > 0) try ret_ty.appendSlice(allocator, ", ");
            try ret_ty.appendSlice(allocator, fields[i].ty);
            i += 1;
        }
        try ret_ty.append(allocator, ')');
    } else if (fields.len == 1) {
        try ret_ty.appendSlice(allocator, fields[0].ty);
    } else {
        try ret_ty.appendSlice(allocator, "()");
    }

    let body: std.ArrayListUnmanaged(u8) = .empty;
    defer body.deinit(allocator);
    if (fields.len > 0) {
        try body.appendSlice(allocator, "( ");
        let i: usize = 0;
        while (i < fields.len) {
            if (i > 0) try body.appendSlice(allocator, ", ");
            switch (fields[i].kind) {
                .Name => {
                    try body.appendSlice(allocator, "self.");
                    try body.appendSlice(allocator, fields[i].name);
                },
                .Index => {
                    const idx_expr = try std.fmt.allocPrint(allocator, "self.{d}", .{fields[i].index});
                    defer allocator.free(idx_expr);
                    try body.appendSlice(allocator, idx_expr);
                },
            }
            i += 1;
        }
        try body.appendSlice(allocator, " )");
    }

    return std.fmt.allocPrint(
        allocator,
        "#[doc = \" Auto-generated by `derive_getters::Dissolve`.\"]\nimpl{s} {s}{s}{s} {{\n    #[doc = \" Dissolve `{s}` into a tuple consisting of its fields in order of declaration.\"]\n    pub fn {s}(self) -> {s} {{\n        {s}\n    }}\n}}",
        .{
            input.impl_generics,
            input.ident,
            input.ty_generics,
            input.where_clause,
            input.ident,
            fn_name,
            ret_ty.items,
            body.items,
        },
    );
}
