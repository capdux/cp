// Type definitions for CP

import { GqlLexer, parseGraphql, GQL_TOK_EOF, GQL_TOK_ERROR, GQL_TOK_NAME, GQL_TOK_LBRACE, GQL_TOK_RBRACE, GQL_TOK_LPAREN, GQL_TOK_RPAREN, GQL_TOK_SPREAD, GQL_TOK_COLON, GQL_OP_NONE, GQL_OP_QUERY, GQL_OP_MUTATION, GQL_OP_SUBSCRIPTION } from "graphql";
export class DefinitionNode {
    kind: DefKind,
    op_type: u8,
    name: (&[]u8)?,
    source: &[]u8,
    fragment_refs: []&[]u8,
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export class DocumentNode {
    kind: &[]u8,
    source_body: []u8,
    definitions: []DefinitionNode,
    operation_count: usize,
    fragment_count: usize,
    warning_count: usize,
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export fn isNormSep(c: u8): bool;
export fn normalize(allocator: std.mem.Allocator, src: &[]u8): ![]u8;
export fn extractImports(allocator: std.mem.Allocator, source: &[]u8): ![]&[]u8;
export fn containsStr(list: &[]&[]u8, needle: &[]u8): bool;
export fn parseDefinitions(allocator: std.mem.Allocator, body: &[]u8): ![]DefinitionNode;
export class GqlTagContext {
    allocator: std.mem.Allocator,
    doc_cache: std.StringHashMapUnmanaged(DocumentNode),
    fragment_source_map: std.StringHashMapUnmanaged(std.StringHashMapUnmanaged(void)),
    print_fragment_warnings: bool,
    experimental_fragment_variables: bool,
    fragment_warnings: usize,
    fn init(allocator: std.mem.Allocator): GqlTagContext;
    fn deinit(_: auto);
    fn resetCaches(_: auto);
    fn disableFragmentWarnings(_: auto);
    fn enableExperimentalFragmentVariables(_: auto);
    fn disableExperimentalFragmentVariables(_: auto);
    fn cacheSize(): usize;
    fn processFragments(_: auto, raw_defs: []DefinitionNode): !struct { defs: []DefinitionNode, warnings: usize };
    fn gql(_: auto, source: &[]u8): !&DocumentNode;
    fn gqlTagged(_: auto, literals: &[]&[]u8, args: &[]GqlArg): !&DocumentNode;
    fn validateMultiOperation(doc: &DocumentNode): !void;
    fn oneQuery(doc: &DocumentNode, operation_name: &[]u8): !DocumentNode;
}

