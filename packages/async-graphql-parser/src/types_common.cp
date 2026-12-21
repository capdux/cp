// Shared GraphQL AST types: OperationType, Type, Directives, and Arguments.
// Mirrors crates.io/async-graphql-parser types/mod.rs.
const std = @import("std");
import { Name, ConstValue, Value } from "../../async-graphql-value/src/index.cp";
import { Pos } from "./pos.cp";

/// GraphQL operation kind: query, mutation, or subscription.
pub enum OperationType: u8 {
    Query,
    Mutation,
    Subscription,

    pub fn toStr(): []const u8 {
        return switch (_) {
            OperationType.Query => "query",
            OperationType.Mutation => "mutation",
            OperationType.Subscription => "subscription",
        };
    }

    pub static fn fromStr(s: []const u8): OperationType? {
        if (std.mem.eql(u8, s, "query")) return OperationType.Query;
        if (std.mem.eql(u8, s, "mutation")) return OperationType.Mutation;
        if (std.mem.eql(u8, s, "subscription")) return OperationType.Subscription;
        return null;
    }
}

pub enum BaseTypeKind: u8 {
    Named,
    List,
}

/// GraphQL type reference (e.g., `String!`, `[Int!]`, `[[User]!]!`).
pub struct GqlType {
    kind: BaseTypeKind,
    named: Name,
    elem: (*GqlType)?,
    nullable: bool,

    pub static fn namedType(alloc: std.mem.Allocator, name_str: []const u8, nullable: bool): !GqlType {
        return GqlType {
            kind: BaseTypeKind.Named,
            named: try Name.init(alloc, name_str),
            elem: null,
            nullable: nullable,
        };
    }

    pub static fn listType(alloc: std.mem.Allocator, inner: GqlType, nullable: bool): !GqlType {
        let ptr = try unsafe { alloc.create(GqlType) };
        ptr.* = inner;
        return GqlType {
            kind: BaseTypeKind.List,
            named: Name.borrowed(""),
            elem: ptr,
            nullable: nullable,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.kind == BaseTypeKind.Named) {
            _.named.deinit(alloc);
        } else if (_.kind == BaseTypeKind.List) {
            if (p := _.elem) {
                p.deinit(alloc);
                unsafe { alloc.destroy(p); }
                _.elem = null;
            }
        }
    }

    pub fn formatTo(alloc: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8)): !void {
        if (_.kind == BaseTypeKind.Named) {
            try out.appendSlice(alloc, _.named.asStr());
        } else {
            try out.append(alloc, '[');
            if (p := _.elem) {
                try p.formatTo(alloc, out);
            }
            try out.append(alloc, ']');
        }
        if (!_.nullable) try out.append(alloc, '!');
    }

    pub fn toString(alloc: std.mem.Allocator): ![]u8 {
        let out: std.ArrayListUnmanaged(u8) = .empty;
        errdefer out.deinit(alloc);
        try _.formatTo(alloc, &out);
        return try out.toOwnedSlice(alloc);
    }
}

/// Constant argument `(name: ConstValue)`.
pub struct ConstArgument {
    pos: Pos,
    name: Name,
    value: ConstValue,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.name.deinit(alloc);
        _.value.deinit(alloc);
    }
}

/// Dynamic argument `(name: Value)` that may contain variables.
pub struct Argument {
    pos: Pos,
    name: Name,
    value: Value,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.name.deinit(alloc);
        _.value.deinit(alloc);
    }
}

/// Constant directive `@name(arg: constVal)` used in schemas and variable definitions.
pub struct ConstDirective {
    pos: Pos,
    name: Name,
    arguments: std.ArrayListUnmanaged(ConstArgument),

    pub static fn init(alloc: std.mem.Allocator, pos: Pos, name_str: []const u8): !ConstDirective {
        return ConstDirective {
            pos: pos,
            name: try Name.init(alloc, name_str),
            arguments: .empty,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.name.deinit(alloc);
        for (*a of _.arguments.items) a.deinit(alloc);
        _.arguments.deinit(alloc);
    }

    pub fn getArgument(arg_name: []const u8): (*const ConstValue)? {
        const items = _.arguments.items;
        let i: usize = 0;
        while (i < items.len) {
            if (items[i].name.eqlStr(arg_name)) return &items[i].value;
            i += 1;
        }
        return null;
    }
}

/// Directive `@name(arg: val)` used in executable queries.
pub struct Directive {
    pos: Pos,
    name: Name,
    arguments: std.ArrayListUnmanaged(Argument),

    pub static fn init(alloc: std.mem.Allocator, pos: Pos, name_str: []const u8): !Directive {
        return Directive {
            pos: pos,
            name: try Name.init(alloc, name_str),
            arguments: .empty,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.name.deinit(alloc);
        for (*a of _.arguments.items) a.deinit(alloc);
        _.arguments.deinit(alloc);
    }

    pub fn getArgument(arg_name: []const u8): (*const Value)? {
        const items = _.arguments.items;
        let i: usize = 0;
        while (i < items.len) {
            if (items[i].name.eqlStr(arg_name)) return &items[i].value;
            i += 1;
        }
        return null;
    }
}
