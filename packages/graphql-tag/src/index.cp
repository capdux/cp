// Source: npm/graphql-tag@2.12.7 (https://github.com/apollographql/graphql-tag, MIT) | Upstream LOC: 372 -> CP LOC: 420 (112.9%)
const std = @import("std");
import {
    GqlLexer, parseGraphql, GQL_TOK_EOF, GQL_TOK_ERROR, GQL_TOK_NAME,
    GQL_TOK_LBRACE, GQL_TOK_RBRACE, GQL_TOK_LPAREN, GQL_TOK_RPAREN,
    GQL_TOK_SPREAD, GQL_TOK_COLON, GQL_OP_NONE, GQL_OP_QUERY,
    GQL_OP_MUTATION, GQL_OP_SUBSCRIPTION,
} from "../../graphql/src/index.cp";

pub const GqlTagError = error{ InvalidDocument, MultipleUnnamedOperations, OperationNotFound, OutOfMemory };
pub const DefKind = enum { operation, fragment, other };

pub struct DefinitionNode {
    pub kind: DefKind,
    pub op_type: u8,
    pub name: ([]const u8)?,
    pub source: []const u8,
    pub fragment_refs: [][]const u8,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        allocator.free(_.fragment_refs);
    }
}

pub struct DocumentNode {
    pub kind: []const u8 = "Document",
    pub source_body: []u8,
    pub definitions: []DefinitionNode,
    pub operation_count: usize,
    pub fragment_count: usize,
    pub warning_count: usize,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        for (i of 0.._.definitions.len) {
            _.definitions[i].deinit(allocator);
        }
        allocator.free(_.definitions);
        allocator.free(_.source_body);
    }
}

pub const GqlArg = union(enum) { text: []const u8, document: *const DocumentNode };

fn isNormSep(c: u8): bool { return c == ' ' || c == '\t' || c == '\n' || c == '\r' || c == ','; }

/// Strip insignificant whitespace and commas, collapsing runs to a single space and trimming.
pub fn normalize(allocator: std.mem.Allocator, src: []const u8): ![]u8 {
    let out: std.ArrayListUnmanaged(u8) = .empty;
    errdefer out.deinit(allocator);
    let in_sep = true;
    for (i of 0..src.len) {
        const c = src[i];
        if (isNormSep(c)) {
            if (!in_sep) { try out.append(allocator, ' '); in_sep = true; }
        } else {
            try out.append(allocator, c);
            in_sep = false;
        }
    }
    if (out.items.len > 0 && out.items[out.items.len - 1] == ' ') * = out.pop();
    return try out.toOwnedSlice(allocator);
}

/// Extract leading `#import <path>` directives from a `.graphql` source (parity with `loader.js`).
pub fn extractImports(allocator: std.mem.Allocator, source: []const u8): ![][]const u8 {
    let imports: std.ArrayListUnmanaged([]const u8) = .empty;
    errdefer imports.deinit(allocator);

    let pos: usize = 0;
    while (pos < source.len) {
        const line_start = pos;
        while (pos < source.len && source[pos] != '\n' && source[pos] != '\r') {
            pos += 1;
        }
        const line = source[line_start..pos];
        if (pos < source.len && source[pos] == '\r') pos += 1;
        if (pos < source.len && source[pos] == '\n') pos += 1;

        if (line.len == 0) continue;
        if (line[0] != '#') break;

        let rest = line[1..];
        if (rest.len > 0 && (rest[0] == ' ' || rest[0] == '\t')) {
            rest = rest[1..];
        }
        if (std.mem.startsWith(u8, rest, "import ")) {
            const target = std.mem.trim(u8, rest[7..], " \t\"'");
            if (target.len > 0) {
                try imports.append(allocator, target);
            }
        }
    }
    return try imports.toOwnedSlice(allocator);
}

fn containsStr(list: []const []const u8, needle: []const u8): bool {
    for (i of 0..list.len) {
        if (std.mem.eql(u8, list[i], needle)) return true;
    }
    return false;
}

fn parseDefinitions(allocator: std.mem.Allocator, body: []const u8): ![]DefinitionNode {
    let defs: std.ArrayListUnmanaged(DefinitionNode) = .empty;
    errdefer {
        for (i of 0..defs.items.len) defs.items[i].deinit(allocator);
        defs.deinit(allocator);
    }

    let lex = GqlLexer.new(body);
    while (true) {
        const tok = lex.nextToken();
        if (tok.kind == GQL_TOK_EOF) break;
        if (tok.kind == GQL_TOK_ERROR) return GqlTagError.InvalidDocument;

        const def_start = tok.start;
        let kind: DefKind = .other;
        let op_type: u8 = GQL_OP_NONE;
        let name: ([]const u8)? = null;
        let refs: std.ArrayListUnmanaged([]const u8) = .empty;
        errdefer refs.deinit(allocator);

        if (tok.kind == GQL_TOK_LBRACE) {
            kind = .operation;
            op_type = GQL_OP_QUERY;
        } else if (tok.kind == GQL_TOK_NAME) {
            const kw = lex.tokenText(tok);
            if (std.mem.eql(u8, kw, "query") || std.mem.eql(u8, kw, "mutation") || std.mem.eql(u8, kw, "subscription")) {
                kind = .operation;
                if (std.mem.eql(u8, kw, "query")) op_type = GQL_OP_QUERY;
                if (std.mem.eql(u8, kw, "mutation")) op_type = GQL_OP_MUTATION;
                if (std.mem.eql(u8, kw, "subscription")) op_type = GQL_OP_SUBSCRIPTION;
                const peek = lex.peekToken();
                if (peek.kind == GQL_TOK_NAME) {
                    const name_tok = lex.nextToken();
                    name = lex.tokenText(name_tok);
                }
            } else if (std.mem.eql(u8, kw, "fragment")) {
                kind = .fragment;
                const name_tok = lex.nextToken();
                if (name_tok.kind != GQL_TOK_NAME) return GqlTagError.InvalidDocument;
                name = lex.tokenText(name_tok);
            }
        }

        // Advance to opening brace (capturing variable types if present)
        let depth: usize = if (tok.kind == GQL_TOK_LBRACE) 1 else 0;
        let in_vars = false;
        let expect_type = false;
        while (depth == 0) {
            const t = lex.nextToken();
            if (t.kind == GQL_TOK_EOF || t.kind == GQL_TOK_ERROR) break;
            if (t.kind == GQL_TOK_LPAREN) {
                in_vars = true;
            } else if (t.kind == GQL_TOK_RPAREN) {
                in_vars = false;
                expect_type = false;
            } else if (in_vars && t.kind == GQL_TOK_COLON) {
                expect_type = true;
            } else if (in_vars && expect_type && t.kind == GQL_TOK_NAME) {
                const tname = lex.tokenText(t);
                if (!containsStr(refs.items, tname)) try refs.append(allocator, tname);
                expect_type = false;
            } else if (t.kind == GQL_TOK_LBRACE) {
                depth = 1;
            }
        }

        // Scan balanced selection set, collecting `...FragmentSpread` references
        let def_end: usize = lex.pos;
        let prev_spread = false;
        while (depth > 0) {
            const t = lex.nextToken();
            if (t.kind == GQL_TOK_EOF || t.kind == GQL_TOK_ERROR) return GqlTagError.InvalidDocument;
            def_end = t.end;
            if (t.kind == GQL_TOK_LBRACE) { depth += 1; prev_spread = false; }
            else if (t.kind == GQL_TOK_RBRACE) { depth -= 1; prev_spread = false; }
            else if (t.kind == GQL_TOK_SPREAD) { prev_spread = true; }
            else if (prev_spread && t.kind == GQL_TOK_NAME) {
                const spread_name = lex.tokenText(t);
                if (!std.mem.eql(u8, spread_name, "on") && !containsStr(refs.items, spread_name)) {
                    try refs.append(allocator, spread_name);
                }
                prev_spread = false;
            } else { prev_spread = false; }
        }

        try defs.append(allocator, DefinitionNode {
            kind: kind,
            op_type: op_type,
            name: name,
            source: body[def_start..def_end],
            fragment_refs: try refs.toOwnedSlice(allocator),
        });
    }

    return try defs.toOwnedSlice(allocator);
}

/// Stateful `graphql-tag` context holding the document cache and fragment uniqueness registry.
pub struct GqlTagContext {
    allocator: std.mem.Allocator,
    doc_cache: std.StringHashMapUnmanaged(DocumentNode),
    fragment_source_map: std.StringHashMapUnmanaged(std.StringHashMapUnmanaged(u8)),
    pub print_fragment_warnings: bool = true,
    pub experimental_fragment_variables: bool = false,
    pub fragment_warnings: usize = 0,

    pub static fn init(allocator: std.mem.Allocator): GqlTagContext {
        return GqlTagContext {
            allocator: allocator,
            doc_cache: .empty,
            fragment_source_map: .empty,
        };
    }

    pub fn deinit(*_) {
        _.resetCaches();
        _.doc_cache.deinit(_.allocator);
        _.fragment_source_map.deinit(_.allocator);
    }

    pub fn resetCaches(*_) {
        let doc_it = _.doc_cache.iterator();
        while (entry := doc_it.next()) {
            _.allocator.free(entry.key_ptr.*);
            entry.value_ptr.deinit(_.allocator);
        }
        _.doc_cache.clearRetainingCapacity();

        let frag_it = _.fragment_source_map.iterator();
        while (entry := frag_it.next()) {
            _.allocator.free(entry.key_ptr.*);
            let set_it = entry.value_ptr.iterator();
            while (se := set_it.next()) {
                _.allocator.free(se.key_ptr.*);
            }
            entry.value_ptr.deinit(_.allocator);
        }
        _.fragment_source_map.clearRetainingCapacity();
        _.fragment_warnings = 0;
    }

    pub fn disableFragmentWarnings(*_) { _.print_fragment_warnings = false; }
    pub fn enableExperimentalFragmentVariables(*_) { _.experimental_fragment_variables = true; }
    pub fn disableExperimentalFragmentVariables(*_) { _.experimental_fragment_variables = false; }
    pub fn cacheSize(): usize { return _.doc_cache.count(); }

    fn processFragments(*_, raw_defs: []DefinitionNode): !struct { defs: []DefinitionNode, warnings: usize } {
        let seen_keys: std.StringHashMapUnmanaged(u8) = .empty;
        defer {
            let sit = seen_keys.iterator();
            while (e := sit.next()) _.allocator.free(e.key_ptr.*);
            seen_keys.deinit(_.allocator);
        }

        let kept: std.ArrayListUnmanaged(DefinitionNode) = .empty;
        errdefer kept.deinit(_.allocator);
        let warnings: usize = 0;

        for (i of 0..raw_defs.len) {
            let def = raw_defs[i];
            if (def.kind == .fragment && def.name != null) {
                const fname = def.name.?;
                const source_key = try normalize(_.allocator, def.source);
                errdefer _.allocator.free(source_key);

                if (set_ptr := _.fragment_source_map.getPtr(fname)) {
                    if (!set_ptr.contains(source_key)) {
                        if (_.print_fragment_warnings) {
                            warnings += 1;
                            _.fragment_warnings += 1;
                        }
                        const owned_sk = try _.allocator.dupe(u8, source_key);
                        try set_ptr.put(_.allocator, owned_sk, 0);
                    }
                } else {
                    let new_set: std.StringHashMapUnmanaged(u8) = .empty;
                    const owned_sk = try _.allocator.dupe(u8, source_key);
                    try new_set.put(_.allocator, owned_sk, 0);
                    const owned_fn = try _.allocator.dupe(u8, fname);
                    try _.fragment_source_map.put(_.allocator, owned_fn, new_set);
                }

                if (!seen_keys.contains(source_key)) {
                    try seen_keys.put(_.allocator, source_key, 0);
                    try kept.append(_.allocator, def);
                } else {
                    _.allocator.free(source_key);
                    def.deinit(_.allocator);
                }
            } else {
                try kept.append(_.allocator, def);
            }
        }
        _.allocator.free(raw_defs);
        return .{ .defs = try kept.toOwnedSlice(_.allocator), .warnings = warnings };
    }

    /// Parse and cache a GraphQL document string (parity with `gql(source)`).
    pub fn gql(*_, source: []const u8): !*const DocumentNode {
        const cache_key = try normalize(_.allocator, source);
        if (existing := _.doc_cache.getPtr(cache_key)) {
            _.allocator.free(cache_key);
            return existing;
        }
        errdefer _.allocator.free(cache_key);

        const parsed_meta = parseGraphql(source);
        if (!parsed_meta.ok) return GqlTagError.InvalidDocument;

        const body = try _.allocator.dupe(u8, source);
        errdefer _.allocator.free(body);

        const raw_defs = try parseDefinitions(_.allocator, body);
        const proc = try _.processFragments(raw_defs);

        let op_count: usize = 0;
        let frag_count: usize = 0;
        for (i of 0..proc.defs.len) {
            if (proc.defs[i].kind == .operation) op_count += 1;
            if (proc.defs[i].kind == .fragment) frag_count += 1;
        }

        try _.doc_cache.put(_.allocator, cache_key, DocumentNode {
            source_body: body,
            definitions: proc.defs,
            operation_count: op_count,
            fragment_count: frag_count,
            warning_count: proc.warnings,
        });
        return _.doc_cache.getPtr(cache_key).?;
    }

    /// Tagged template literal interpolation supporting both raw strings and `DocumentNode` fragments.
    pub fn gqlTagged(*_, literals: []const []const u8, args: []const GqlArg): !*const DocumentNode {
        let buf: std.ArrayListUnmanaged(u8) = .empty;
        defer buf.deinit(_.allocator);
        if (literals.len > 0) try buf.appendSlice(_.allocator, literals[0]);
        for (i of 0..args.len) {
            switch (args[i]) {
                .text => |t| try buf.appendSlice(_.allocator, t),
                .document => |d| try buf.appendSlice(_.allocator, d.source_body),
            }
            if (i + 1 < literals.len) try buf.appendSlice(_.allocator, literals[i + 1]);
        }
        return _.gql(buf.items);
    }

    /// Validate that multi-operation documents name every operation (parity with `loader.js`).
    pub fn validateMultiOperation(doc: *const DocumentNode): !void {
        const total = doc.operation_count + doc.fragment_count;
        if (total <= 1) return;
        for (i of 0..doc.definitions.len) {
            const def = doc.definitions[i];
            if ((def.kind == .operation || def.kind == .fragment) && def.name == null) {
                return GqlTagError.MultipleUnnamedOperations;
            }
        }
    }

    /// Extract a minimal document containing `operation_name` plus all transitively referenced fragments.
    pub fn oneQuery(doc: *const DocumentNode, operation_name: []const u8): !DocumentNode {
        let root_idx: usize? = null;
        for (i of 0..doc.definitions.len) {
            if (doc.definitions[i].name != null && std.mem.eql(u8, doc.definitions[i].name.?, operation_name)) {
                root_idx = i;
                break;
            }
        }
        if (root_idx == null) return GqlTagError.OperationNotFound;

        let all_refs: std.StringHashMapUnmanaged(u8) = .empty;
        defer all_refs.deinit(_.allocator);
        let queue: std.ArrayListUnmanaged([]const u8) = .empty;
        defer queue.deinit(_.allocator);

        const root_def = doc.definitions[root_idx.?];
        for (i of 0..root_def.fragment_refs.len) try queue.append(_.allocator, root_def.fragment_refs[i]);

        while (queue.items.len > 0) {
            const ref_name = queue.orderedRemove(0);
            if (all_refs.contains(ref_name)) continue;
            try all_refs.put(_.allocator, ref_name, 0);
            for (j of 0..doc.definitions.len) {
                const d = doc.definitions[j];
                if (d.name != null && std.mem.eql(u8, d.name.?, ref_name)) {
                    for (k of 0..d.fragment_refs.len) try queue.append(_.allocator, d.fragment_refs[k]);
                }
            }
        }

        let body_buf: std.ArrayListUnmanaged(u8) = .empty;
        errdefer body_buf.deinit(_.allocator);
        try body_buf.appendSlice(_.allocator, root_def.source);
        for (j of 0..doc.definitions.len) {
            const d = doc.definitions[j];
            if (j != root_idx.? && d.name != null && all_refs.contains(d.name.?)) {
                try body_buf.append(_.allocator, '\n');
                try body_buf.appendSlice(_.allocator, d.source);
            }
        }
        const owned_body = try body_buf.toOwnedSlice(_.allocator);
        errdefer _.allocator.free(owned_body);
        const defs = try parseDefinitions(_.allocator, owned_body);
        let ops: usize = 0;
        let frags: usize = 0;
        for (i of 0..defs.len) {
            if (defs[i].kind == .operation) ops += 1;
            if (defs[i].kind == .fragment) frags += 1;
        }
        return DocumentNode {
            source_body: owned_body,
            definitions: defs,
            operation_count: ops,
            fragment_count: frags,
            warning_count: 0,
        };
    }
}
