// cap/test/testPkgGraphqlTag.cp — Tests for graphql-tag package
const std = @import("std");
import { test, expect } from "cap:test";
import {
    GqlTagContext,
    GqlTagError,
    GqlArg,
    normalize,
    extractImports,
} from "graphql-tag";

test("graphql-tag: normalize, caching, fragment deduplication, and warnings", () => {
    const alloc = std.testing.allocator;
    const norm = try normalize(alloc, "  query  GetUser( $id: ID! , $flag: Boolean ) {\n  user { id }\n} ");
    defer alloc.free(norm);
    expect(std.mem.eql(u8, norm, "query GetUser( $id: ID! $flag: Boolean ) { user { id } }")).toBe(true);

    let ctx = GqlTagContext.init(alloc);
    defer ctx.deinit();

    // Whitespace-equivalent queries hit the same cache entry
    const d1 = try ctx.gql("query { user { id } }");
    const d2 = try ctx.gql("  query  {\n  user { id }\n} ");
    expect(d1 == d2).toBe(true);
    expect(ctx.cacheSize()).toBe(1);
    expect(d1.operation_count).toBe(1);

    // Duplicate identical fragment in same document is deduplicated without warning
    const frag_doc = try ctx.gql("fragment UserFields on User { id name }");
    const lits: [3][]const u8 = ["query GetUser { user { ...UserFields } }\n", "\n", ""];
    const args: [2]GqlArg = [
        GqlArg { document: frag_doc },
        GqlArg { document: frag_doc },
    ];
    const combined = try ctx.gqlTagged(&lits, &args);
    expect(combined.operation_count).toBe(1);
    expect(combined.fragment_count).toBe(1);
    expect(ctx.fragment_warnings).toBe(0);

    // Conflicting fragment with same name triggers warning
    * = try ctx.gql("fragment UserFields on User { id email }");
    expect(ctx.fragment_warnings).toBe(1);

    // Invalid GraphQL returns InvalidDocument
    const bad = ctx.gql("query { unclosed");
    expect(bad == GqlTagError.InvalidDocument).toBe(true);

    ctx.resetCaches();
    expect(ctx.cacheSize()).toBe(0);
});

test("graphql-tag: loader extractImports, oneQuery transitive fragments, multi-op validation", () => {
    const alloc = std.testing.allocator;
    const src =
        "#import \"./fragA.graphql\"\n" ++
        "# import './fragB.graphql'\n" ++
        "\n" ++
        "query Q1 { ...FragA }\n" ++
        "query Q2 { other }\n" ++
        "fragment FragA on Root { ...FragB }\n" ++
        "fragment FragB on Root { id }\n";

    const imports = try extractImports(alloc, src);
    defer alloc.free(imports);
    expect(imports.len).toBe(2);
    expect(std.mem.eql(u8, imports[0], "./fragA.graphql")).toBe(true);
    expect(std.mem.eql(u8, imports[1], "./fragB.graphql")).toBe(true);

    let ctx = GqlTagContext.init(alloc);
    defer ctx.deinit();

    const full_doc = try ctx.gql(src);
    try ctx.validateMultiOperation(full_doc);

    let q1_doc = try ctx.oneQuery(full_doc, "Q1");
    defer q1_doc.deinit(alloc);
    expect(q1_doc.operation_count).toBe(1);
    expect(q1_doc.fragment_count).toBe(2);

    let q2_doc = try ctx.oneQuery(full_doc, "Q2");
    defer q2_doc.deinit(alloc);
    expect(q2_doc.operation_count).toBe(1);
    expect(q2_doc.fragment_count).toBe(0);

    const unnamed = try ctx.gql("query { a } query { b }");
    const v = ctx.validateMultiOperation(unnamed);
    expect(v == GqlTagError.MultipleUnnamedOperations).toBe(true);
});
