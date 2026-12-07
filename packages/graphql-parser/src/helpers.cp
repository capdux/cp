// AST inspection, equality, and traversal helpers matching upstream `graphql_parser::helpers`.

const std = @import("std");
import { Value, Type, Directive, Argument } from "./common.cp";
import { QueryDocument, SelectionSet, Selection, OperationDefinition } from "./query_ast.cp";
import { SchemaDocument, TypeDefinition, FieldDef, InputValue } from "./schema_ast.cp";

/// Deep structural equality check for GraphQL `Type` AST nodes.
pub fn typeEql(a: Type, b: Type): bool {
    return switch (a) {
        .NamedType => |an| switch (b) {
            .NamedType => |bn| std.mem.eql(u8, an, bn),
            else => false,
        },
        .ListType => |al| switch (b) {
            .ListType => |bl| typeEql(al[0], bl[0]),
            else => false,
        },
        .NonNullType => |an| switch (b) {
            .NonNullType => |bn| typeEql(an[0], bn[0]),
            else => false,
        },
    };
}

/// Deep structural equality check for GraphQL `Value` AST nodes.
pub fn valueEql(a: Value, b: Value): bool {
    return switch (a) {
        .Variable => |av| switch (b) {
            .Variable => |bv| std.mem.eql(u8, av, bv),
            else => false,
        },
        .Int => |ai| switch (b) {
            .Int => |bi| ai.val == bi.val,
            else => false,
        },
        .Float => |af| switch (b) {
            .Float => |bf| af == bf,
            else => false,
        },
        .String => |astr| switch (b) {
            .String => |bstr| std.mem.eql(u8, astr, bstr),
            else => false,
        },
        .Boolean => |ab| switch (b) {
            .Boolean => |bb| ab == bb,
            else => false,
        },
        .Null => switch (b) {
            .Null => true,
            else => false,
        },
        .Enum => |ae| switch (b) {
            .Enum => |be| std.mem.eql(u8, ae, be),
            else => false,
        },
        .List => |al| switch (b) {
            .List => |bl| blk: {
                if (al.len != bl.len) break :blk false;
                for (i of 0..al.len) {
                    if (!valueEql(al[i], bl[i])) break :blk false;
                }
                break :blk true;
            },
            else => false,
        },
        .Object => |ao| switch (b) {
            .Object => |bo| blk: {
                if (ao.len != bo.len) break :blk false;
                for (i of 0..ao.len) {
                    if (!std.mem.eql(u8, ao[i].name, bo[i].name)) break :blk false;
                    if (!valueEql(ao[i].value, bo[i].value)) break :blk false;
                }
                break :blk true;
            },
            else => false,
        },
    };
}

/// Unwraps `ListType` and `NonNullType` wrappers to return the underlying named type name.
pub fn innermostTypeName(ty: Type): []const u8 {
    return switch (ty) {
        .NamedType => |name| name,
        .ListType => |inner| innermostTypeName(inner[0]),
        .NonNullType => |inner| innermostTypeName(inner[0]),
    };
}

/// Returns true if the given `Type` is a `NonNullType`.
pub fn isNonNullType(ty: Type): bool {
    return switch (ty) {
        .NonNullType => true,
        else => false,
    };
}

/// Returns true if the given `Type` is a `ListType` (or `NonNullType` wrapping a `ListType`).
pub fn isListType(ty: Type): bool {
    return switch (ty) {
        .ListType => true,
        .NonNullType => |inner| switch (inner[0]) {
            .ListType => true,
            else => false,
        },
        else => false,
    };
}

/// Looks up an argument by name in an argument slice.
pub fn findArgument(args: []const Argument, name: []const u8): Value? {
    for (a of args) {
        if (std.mem.eql(u8, a.name, name)) return a.value;
    }
    return null;
}

/// Looks up a directive by name in a directive slice.
pub fn findDirective(dirs: []const Directive, name: []const u8): Directive? {
    for (d of dirs) {
        if (std.mem.eql(u8, d.name, name)) return d;
    }
    return null;
}

/// Checks if a directive slice contains `@deprecated`.
pub fn isDeprecated(dirs: []const Directive): bool {
    return findDirective(dirs, "deprecated") != null;
}

/// Extracts the `@deprecated(reason: "...")` reason string if present.
pub fn deprecationReason(dirs: []const Directive): ([]const u8)? {
    const dir = findDirective(dirs, "deprecated") orelse return null;
    const val = findArgument(dir.arguments, "reason") orelse return null;
    return switch (val) {
        .String => |s| s,
        else => null,
    };
}

/// Counts total field selections recursively within a `SelectionSet`.
pub fn countSelections(ss: SelectionSet): usize {
    let total: usize = 0;
    for (item of ss.items) {
        total += 1;
        switch (item) {
            .Field => |fld| {
                if (fld.selection_set.items.len > 0) {
                    total += countSelections(fld.selection_set);
                }
            },
            .InlineFragment => |inf| {
                total += countSelections(inf.selection_set);
            },
            .FragmentSpread => {},
        }
    }
    return total;
}

/// Counts operations and fragments in a `QueryDocument`.
pub struct QueryStats {
    queries: usize = 0;
    mutations: usize = 0;
    subscriptions: usize = 0;
    shorthand_ops: usize = 0;
    fragments: usize = 0;
    total_selections: usize = 0;
}

/// Computes summary statistics for a parsed `QueryDocument`.
pub fn analyzeQuery(doc: *const QueryDocument): QueryStats {
    let stats = QueryStats{};
    for (def of doc.definitions) {
        switch (def) {
            .Fragment => |frag| {
                stats.fragments += 1;
                stats.total_selections += countSelections(frag.selection_set);
            },
            .Operation => |op| switch (op) {
                .SelectionSet => |ss| {
                    stats.shorthand_ops += 1;
                    stats.total_selections += countSelections(ss);
                },
                .Query => |q| {
                    stats.queries += 1;
                    stats.total_selections += countSelections(q.selection_set);
                },
                .Mutation => |m| {
                    stats.mutations += 1;
                    stats.total_selections += countSelections(m.selection_set);
                },
                .Subscription => |s| {
                    stats.subscriptions += 1;
                    stats.total_selections += countSelections(s.selection_set);
                },
            },
        }
    }
    return stats;
}

/// Summary statistics for a parsed `SchemaDocument`.
pub struct SchemaStats {
    scalars: usize = 0;
    objects: usize = 0;
    interfaces: usize = 0;
    unions: usize = 0;
    enums: usize = 0;
    input_objects: usize = 0;
    directives: usize = 0;
    extensions: usize = 0;
}

/// Computes summary statistics for a parsed `SchemaDocument`.
pub fn analyzeSchema(doc: *const SchemaDocument): SchemaStats {
    let stats = SchemaStats{};
    for (def of doc.definitions) {
        switch (def) {
            .SchemaDefinition => {},
            .DirectiveDefinition => stats.directives += 1,
            .TypeExtension => stats.extensions += 1,
            .TypeDefinition => |td| switch (td) {
                .Scalar => stats.scalars += 1,
                .Object => stats.objects += 1,
                .Interface => stats.interfaces += 1,
                .Union => stats.unions += 1,
                .Enum => stats.enums += 1,
                .InputObject => stats.input_objects += 1,
            },
        }
    }
    return stats;
}

/// Looks up an `InputValue` argument by name in a `FieldDef`.
pub fn findFieldArg(fld: FieldDef, name: []const u8): InputValue? {
    for (a of fld.arguments) {
        if (std.mem.eql(u8, a.name, name)) return a;
    }
    return null;
}
