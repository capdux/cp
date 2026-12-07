// cap/test/testPkgGraphqlParser.cp — Comprehensive tests for graphql-parser package
const std = @import("std");
import { test, expect } from "cap:test";
import {
    Pos,
    Style,
    TokenStream,
    parseQuery,
    formatQuery,
    minifyQuery,
    parseSchema,
    formatSchema,
    DirectiveLocation,
} from "graphql-parser";

test("graphql-parser: parse, format, and minify GraphQL query with fragments and variables", () => {
    const alloc = std.heap.page_allocator;
    const src =
        "# Fetch user profile\n" ++
        "query GetUser($id: ID!, $withPosts: Boolean = true) {\n" ++
        "  me: user(id: $id, filter: { active: true, limit: 10 }) @include(if: $withPosts) {\n" ++
        "    ...UserFields\n" ++
        "    ... on Admin {\n" ++
        "      role\n" ++
        "    }\n" ++
        "  }\n" ++
        "}\n" ++
        "fragment UserFields on User {\n" ++
        "  id\n" ++
        "  name\n" ++
        "}\n";

    let doc = try parseQuery(alloc, src);
    defer doc.deinit();
    expect(doc.definitionCount() == 2).toBe(true);

    const formatted = try formatQuery(alloc, &doc);
    defer alloc.free(formatted);
    expect(std.mem.indexOf(u8, formatted, "query GetUser($id: ID!, $withPosts: Boolean = true) {") != null).toBe(true);
    expect(std.mem.indexOf(u8, formatted, "me: user(id: $id, filter: {active: true, limit: 10}) @include(if: $withPosts) {") != null).toBe(true);
    expect(std.mem.indexOf(u8, formatted, "fragment UserFields on User {") != null).toBe(true);

    // Round-trip re-parse the formatted output
    let doc2 = try parseQuery(alloc, formatted);
    defer doc2.deinit();
    expect(doc2.definitionCount() == 2).toBe(true);

    // Minify query
    const mini = try minifyQuery(alloc, "query MyQuery { field1, field2 # comment\n }");
    defer alloc.free(mini);
    expect(std.mem.eql(u8, mini, "query MyQuery{field1 field2}")).toBe(true);
});

test("graphql-parser: parse and format full GraphQL SDL schema with extensions and directives", () => {
    const alloc = std.heap.page_allocator;
    const sdl =
        "schema { query: Query mutation: Mutation }\n" ++
        "scalar DateTime\n" ++
        "directive @auth(requires: Role = USER) repeatable on OBJECT | FIELD_DEFINITION\n" ++
        "enum Role { ADMIN USER }\n" ++
        "interface Node { id: ID! }\n" ++
        "\"\"\"\n  User object type\n\"\"\"\n" ++
        "type User implements Node @auth(requires: ADMIN) {\n" ++
        "  id: ID!\n" ++
        "  name: String!\n" ++
        "  createdAt: DateTime\n" ++
        "}\n" ++
        "union SearchResult = User\n" ++
        "input CreateUserInput { name: String! }\n" ++
        "type Query { user(id: ID!): User }\n" ++
        "type Mutation { createUser(input: CreateUserInput!): User }\n" ++
        "extend type User { email: String }\n";

    let sdoc = try parseSchema(alloc, sdl);
    defer sdoc.deinit();
    expect(sdoc.definitionCount() == 11).toBe(true);
    expect(sdoc.schemaDefinition() != null).toBe(true);
    expect(std.mem.eql(u8, sdoc.schemaDefinition().?.query.?, "Query")).toBe(true);

    const user_td = sdoc.findType("User").?;
    expect(std.mem.eql(u8, user_td.typeName(), "User")).toBe(true);
    expect(std.mem.eql(u8, user_td.descriptionText().?, "User object type")).toBe(true);

    const auth_dd = sdoc.findDirective("auth").?;
    expect(auth_dd.repeatable).toBe(true);
    expect(auth_dd.locations.len == 2).toBe(true);
    expect(auth_dd.locations[0] == DirectiveLocation.Object).toBe(true);

    const formatted = try formatSchema(alloc, &sdoc);
    defer alloc.free(formatted);
    expect(std.mem.indexOf(u8, formatted, "type User implements Node @auth(requires: ADMIN) {") != null).toBe(true);
    expect(std.mem.indexOf(u8, formatted, "extend type User {") != null).toBe(true);

    // Round-trip re-parse formatted schema
    let sdoc2 = try parseSchema(alloc, formatted);
    defer sdoc2.deinit();
    expect(sdoc2.definitionCount() == 11).toBe(true);
});
