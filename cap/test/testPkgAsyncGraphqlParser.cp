// Comprehensive tests for packages/async-graphql-parser (crates.io/async-graphql-parser@7.2.1)
const std = @import("std");
import {
    Pos,
    blockStringValue,
    OperationType,
    SelectionKind,
    TypeKindTag,
    DirectiveLocation,
    parseQuery,
    parseSchema,
} from "../../packages/async-graphql-parser/src/index.cp";

fn assertTrue(cond: bool): !void {
    if (!cond) return error.TestAssertionFailed;
}

fn assertEqStr(actual: []const u8, expected: []const u8): !void {
    if (!std.mem.eql(u8, actual, expected)) {
        std.debug.print("ASSERT FAILED: actual='{s}' expected='{s}'\n", .{ actual, expected });
        return error.TestAssertionFailed;
    }
}

fn testBlockStringAndQuery(alloc: std.mem.Allocator): !void {
    const dedented = try blockStringValue(alloc, "\n    Hello,\n      World!\n\n    Yours,\n      GraphQL.\n  ");
    defer alloc.free(dedented);
    try assertEqStr(dedented, "Hello,\n  World!\n\nYours,\n  GraphQL.");

    const q =
        \\# Fetch user profile
        \\query GetUser($id: ID!, $withPosts: Boolean = true) @cached(ttl: 60) {
        \\  user: findUser(id: $id) {
        \\    id
        \\    name
        \\    ...UserFields
        \\    ... on Admin @include(if: $withPosts) {
        \\      role
        \\    }
        \\  }
        \\}
        \\fragment UserFields on User {
        \\  email
        \\}
    ;

    let doc = try parseQuery(alloc, q);
    defer doc.deinit(alloc);

    try assertTrue(doc.operations.items.len == 1);
    try assertTrue(doc.fragments.items.len == 1);

    const op = doc.findOperation("GetUser").?;
    try assertTrue(op.ty == OperationType.Query);
    try assertTrue(op.variable_definitions.items.len == 2);
    try assertEqStr(op.variable_definitions.items[0].name.asStr(), "id");
    const ty0 = try op.variable_definitions.items[0].var_type.toString(alloc);
    defer alloc.free(ty0);
    try assertEqStr(ty0, "ID!");

    try assertTrue(op.directives.items.len == 1);
    try assertEqStr(op.directives.items[0].name.asStr(), "cached");

    try assertTrue(op.selection_set.items.items.len == 1);
    const root_sel = &op.selection_set.items.items[0];
    try assertTrue(root_sel.kind == SelectionKind.Field);
    const root_field = root_sel.field.?;
    try assertEqStr(root_field.responseKey(), "user");
    try assertEqStr(root_field.name.asStr(), "findUser");
    try assertTrue(root_field.selection_set.items.items.len == 4);

    const frag = doc.findFragment("UserFields").?;
    try assertEqStr(frag.type_condition.asStr(), "User");
}

fn testSchemaSdlParsing(alloc: std.mem.Allocator): !void {
    const sdl =
        \\schema {
        \\  query: Query
        \\  mutation: Mutation
        \\}
        \\
        \\"""A registered user account."""
        \\type User implements Node & Timestamped @key(fields: "id") {
        \\  id: ID!
        \\  tags(limit: Int = 10): [String!]!
        \\}
        \\
        \\enum Role {
        \\  ADMIN
        \\  MEMBER
        \\}
        \\
        \\union SearchResult = User | Post
        \\
        \\input CreateUserInput {
        \\  name: String!
        \\}
        \\
        \\directive @auth(role: Role = MEMBER) repeatable on FIELD_DEFINITION | OBJECT
    ;

    let sdoc = try parseSchema(alloc, sdl);
    defer sdoc.deinit(alloc);

    try assertTrue(sdoc.definitions.items.len == 6);
    const user_td = sdoc.findType("User").?;
    try assertTrue(user_td.kind == TypeKindTag.Object);
    try assertEqStr(user_td.description.?, "A registered user account.");
    try assertTrue(user_td.implements.items.len == 2);
    try assertTrue(user_td.fields.items.len == 2);

    const tags_ty = try user_td.fields.items[1].ty.toString(alloc);
    defer alloc.free(tags_ty);
    try assertEqStr(tags_ty, "[String!]!");

    const role_td = sdoc.findType("Role").?;
    try assertTrue(role_td.kind == TypeKindTag.Enum && role_td.enum_values.items.len == 2);

    const union_td = sdoc.findType("SearchResult").?;
    try assertTrue(union_td.kind == TypeKindTag.Union && union_td.members.items.len == 2);

    const dir_def = sdoc.definitions.items[5].directive.?;
    try assertEqStr(dir_def.name.asStr(), "auth");
    try assertTrue(dir_def.is_repeatable);
    try assertTrue(dir_def.locations.items.len == 2);
    try assertTrue(dir_def.locations.items[0] == DirectiveLocation.FieldDefinition);

    const p = Pos.init(3, 10);
    const ps = try p.toString(alloc);
    defer alloc.free(ps);
    try assertEqStr(ps, "3:10");
}

fn main(): !void {
    const alloc = std.heap.page_allocator;
    try testBlockStringAndQuery(alloc);
    try testSchemaSdlParsing(alloc);
    std.debug.print("PASS: testPkgAsyncGraphqlParser\n", .{});
}
