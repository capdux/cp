// impl_more::generics — Generic parameter lists, where-clauses, type paths & field selectors (src/generics.rs)
const std = @import("std");

/// Error set for `impl-more` macro parsing and code generation.
pub const ImplMoreError = error{
    InvalidMacroSyntax,
    UnknownMacroName,
    EmptyTypeName,
    EmptyVariantList,
    InvalidFieldSelector,
    DuplicateVariant,
    MissingFormatString,
    OutOfMemory,
};

/// Kind of Rust generic parameter (`'a`, `T: Clone`, `const N: usize`).
pub const GenericParamKind = enum {
    Lifetime,
    Type,
    Const,

    pub fn label(): []const u8 {
        return switch (_) {
            .Lifetime => "lifetime",
            .Type => "type",
            .Const => "const",
        };
    }
};

/// Single generic parameter declaration (e.g. `T: Debug + Clone` or `'a`).
pub struct GenericParam {
    pub kind: GenericParamKind,
    pub name: []const u8,
    pub bounds: ([]const u8)? = null,
    pub const_type: ([]const u8)? = null,

    pub static fn lifetime(name: []const u8): GenericParam {
        return .{ .kind = .Lifetime, .name = name };
    }

    pub static fn typeParam(name: []const u8, bounds: ([]const u8)?): GenericParam {
        return .{ .kind = .Type, .name = name, .bounds = bounds };
    }

    pub static fn constParam(name: []const u8, ty: []const u8): GenericParam {
        return .{ .kind = .Const, .name = name, .const_type = ty };
    }

    pub fn formatDecl(allocator: std.mem.Allocator): ![]u8 {
        return switch (_.kind) {
            .Lifetime => try allocator.dupe(u8, _.name),
            .Type => if (b := _.bounds)
                try std.fmt.allocPrint(allocator, "{s}: {s}", .{ _.name, b })
            else
                try allocator.dupe(u8, _.name),
            .Const => try std.fmt.allocPrint(allocator, "const {s}: {s}", .{ _.name, _.const_type orelse "usize" }),
        };
    }

    pub fn formatArg(allocator: std.mem.Allocator): ![]u8 {
        return try allocator.dupe(u8, _.name);
    }
}

/// Complete target type specification with optional generics and `where` bounds.
pub struct TypeSpec {
    pub name: []const u8,
    pub generics: []const GenericParam = &.{},
    pub where_bounds: []const []const u8 = &.{},

    pub static fn simple(name: []const u8): TypeSpec {
        return .{ .name = name };
    }

    pub static fn withGenerics(name: []const u8, generics: []const GenericParam): TypeSpec {
        return .{ .name = name, .generics = generics };
    }

    pub fn validate(): !void {
        if (_.name.len == 0) return ImplMoreError.EmptyTypeName;
    }

    /// Format `<T: Clone, const N: usize>` for the `impl<...>` header.
    pub fn formatImplGenerics(allocator: std.mem.Allocator): ![]u8 {
        if (_.generics.len == 0) return try allocator.dupe(u8, "");
        let out: std.ArrayList(u8) = .empty;
        errdefer out.deinit(allocator);
        try out.append(allocator, '<');
        let i: usize = 0;
        while (i < _.generics.len) : (i += 1) {
            if (i > 0) try out.appendSlice(allocator, ", ");
            const d = try _.generics[i].formatDecl(allocator);
            defer allocator.free(d);
            try out.appendSlice(allocator, d);
        }
        try out.append(allocator, '>');
        return try out.toOwnedSlice(allocator);
    }

    /// Format `TypeName<T, N>` for the `for TypeName<...>` position.
    pub fn formatFullType(allocator: std.mem.Allocator): ![]u8 {
        if (_.generics.len == 0) return try allocator.dupe(u8, _.name);
        let out: std.ArrayList(u8) = .empty;
        errdefer out.deinit(allocator);
        try out.appendSlice(allocator, _.name);
        try out.append(allocator, '<');
        let i: usize = 0;
        while (i < _.generics.len) : (i += 1) {
            if (i > 0) try out.appendSlice(allocator, ", ");
            const a = try _.generics[i].formatArg(allocator);
            defer allocator.free(a);
            try out.appendSlice(allocator, a);
        }
        try out.append(allocator, '>');
        return try out.toOwnedSlice(allocator);
    }

    /// Format optional ` where A: B, C: D` clause.
    pub fn formatWhereClause(allocator: std.mem.Allocator): ![]u8 {
        if (_.where_bounds.len == 0) return try allocator.dupe(u8, "");
        let out: std.ArrayList(u8) = .empty;
        errdefer out.deinit(allocator);
        try out.appendSlice(allocator, "\nwhere\n");
        for (wb of _.where_bounds) {
            const line = try std.fmt.allocPrint(allocator, "    {s},\n", .{wb});
            defer allocator.free(line);
            try out.appendSlice(allocator, line);
        }
        return try out.toOwnedSlice(allocator);
    }
}

/// Selector for accessing a struct field (`self.0` for tuple newtypes, `self.inner` for named structs).
pub const FieldSelector = union(enum) {
    tuple_index: usize,
    named: []const u8,

    pub static fn index(i: usize): FieldSelector {
        return .{ .tuple_index = i };
    }

    pub static fn field(name: []const u8): FieldSelector {
        return .{ .named = name };
    }

    pub fn formatSelfAccess(allocator: std.mem.Allocator): ![]u8 {
        return switch (_) {
            .tuple_index => |i| try std.fmt.allocPrint(allocator, "self.{d}", .{i}),
            .named => |n| try std.fmt.allocPrint(allocator, "self.{s}", .{n}),
        };
    }

    pub fn formatMember(allocator: std.mem.Allocator): ![]u8 {
        return switch (_) {
            .tuple_index => |i| try std.fmt.allocPrint(allocator, "{d}", .{i}),
            .named => |n| try allocator.dupe(u8, n),
        };
    }
};

/// Render a standard `impl<...> Trait for Type<...> where ... { body }` block.
pub fn renderImplBlock(
    allocator: std.mem.Allocator,
    ty: TypeSpec,
    trait_path: []const u8,
    body: []const u8,
): ![]u8 {
    try ty.validate();
    const impl_gen = try ty.formatImplGenerics(allocator);
    defer allocator.free(impl_gen);
    const full_ty = try ty.formatFullType(allocator);
    defer allocator.free(full_ty);
    const where_cl = try ty.formatWhereClause(allocator);
    defer allocator.free(where_cl);

    return try std.fmt.allocPrint(
        allocator,
        "impl{s} {s} for {s}{s} {{\n{s}}}\n",
        .{ impl_gen, trait_path, full_ty, where_cl, body },
    );
}
