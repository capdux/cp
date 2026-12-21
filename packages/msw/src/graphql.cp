// packages/msw/src/graphql.cp
// `GraphQLHandler`, `graphql.query/mutation/operation/link`, pure-CP GraphQL
// query/mutation/subscription lexer & parser, operation name & variable extraction,
// GraphQL response formatting, and `GraphQLSubscription` protocol framing.
// Mirrors npm/msw@3.0.10 src/graphql/*.
const std = @import("std");
import { OwnedBytes } from "cap:col";

import {
    eqIgnoreCase,
    isSpace,
    isDigit,
    isAlpha,
    isAlnum,
    trim,
    startsWith,
    findByte,
} from "cap:ascii";
import { bytesEq } from "cap:bin";
import {
    MswError,
    MswRequest,
    MswResponse,
    HttpResponseInit,
    CookieMap,
    MatchResult,
    MultipartField,
    extractMultipartBoundary,
    parseMultipartData,
    extractJsonStringField,
    findJsonFieldRawValue,
    appendJsonEscapedString,
    appendUint,
    formatTimestamp,
    getStatusCodeColor,
    createRequestId,
} from "./types.cp";
import {
    ParsedUrl,
    QueryParams,
    SimpleRegex,
    parseUrl,
    toPublicUrl,
    matchRequestUrl,
} from "./url_matching.cp";
import {
    HttpResponse,
    isPassthroughResponse,
} from "./http_response.cp";
import {
    RequestHandlerBase,
    RequestHandlerOptions,
    ResponseResolutionContext,
    HandlerExecutionResult,
} from "./http_handler.cp";

/// GraphQL operation type mirroring `graphql`'s `OperationTypeNode | 'all'`.
pub enum GraphQLOperationType: u8 {
    Query,
    Mutation,
    Subscription,
    All,

    pub fn asStr(): []const u8 {
        return switch (_) {
            GraphQLOperationType.Query => "query",
            GraphQLOperationType.Mutation => "mutation",
            GraphQLOperationType.Subscription => "subscription",
            GraphQLOperationType.All => "all",
        };
    }

    pub static fn fromStr(s: []const u8): GraphQLOperationType? {
        if (bytesEq(s, "query")) return GraphQLOperationType.Query;
        if (bytesEq(s, "mutation")) return GraphQLOperationType.Mutation;
        if (bytesEq(s, "subscription")) return GraphQLOperationType.Subscription;
        if (bytesEq(s, "all")) return GraphQLOperationType.All;
        return null;
    }

    pub fn matches(actual: GraphQLOperationType): bool {
        if (_ == GraphQLOperationType.All) return true;
        return _ == actual;
    }
}

/// GraphQL token kind for the built-in query lexer.
pub enum GqlTokenKind: u8 {
    Name,
    LBrace,
    RBrace,
    LParen,
    RParen,
    LBracket,
    RBracket,
    Colon,
    Equals,
    At,
    Dollar,
    Bang,
    Spread,
    StringLit,
    NumberLit,
    Eof,
}

/// Single GraphQL lexical token.
pub struct GqlToken {
    kind: GqlTokenKind = GqlTokenKind.Eof,
    lexeme: []const u8 = "",
    offset: usize = 0,
}

/// Zero-copy GraphQL lexer supporting comments (`#`), commas (insignificant whitespace),
/// block strings (`"""..."""`), quoted strings, spread (`...`), and punctuators.
pub struct GqlLexer {
    src: []const u8,
    pos: usize = 0,

    pub static fn init(src: []const u8): GqlLexer {
        return GqlLexer { src: src, pos: 0 };
    }

    pub fn skipIgnored(*_) {
        while (_.pos < _.src.len) {
            const c = _.src[_.pos];
            if (isSpace(c) || c == ',') {
                _.pos += 1;
            } else if (c == '#') {
                while (_.pos < _.src.len && _.src[_.pos] != '\n') : (_.pos += 1) {}
            } else {
                break;
            }
        }
    }

    pub fn nextToken(*_): GqlToken {
        _.skipIgnored();
        if (_.pos >= _.src.len) {
            return GqlToken { kind: GqlTokenKind.Eof, lexeme: "", offset: _.pos };
        }
        const start = _.pos;
        const c = _.src[start];

        switch (c) {
            '{' => { _.pos += 1; return GqlToken { kind: GqlTokenKind.LBrace, lexeme: _.src[start.._.pos], offset: start }; },
            '}' => { _.pos += 1; return GqlToken { kind: GqlTokenKind.RBrace, lexeme: _.src[start.._.pos], offset: start }; },
            '(' => { _.pos += 1; return GqlToken { kind: GqlTokenKind.LParen, lexeme: _.src[start.._.pos], offset: start }; },
            ')' => { _.pos += 1; return GqlToken { kind: GqlTokenKind.RParen, lexeme: _.src[start.._.pos], offset: start }; },
            '[' => { _.pos += 1; return GqlToken { kind: GqlTokenKind.LBracket, lexeme: _.src[start.._.pos], offset: start }; },
            ']' => { _.pos += 1; return GqlToken { kind: GqlTokenKind.RBracket, lexeme: _.src[start.._.pos], offset: start }; },
            ':' => { _.pos += 1; return GqlToken { kind: GqlTokenKind.Colon, lexeme: _.src[start.._.pos], offset: start }; },
            '=' => { _.pos += 1; return GqlToken { kind: GqlTokenKind.Equals, lexeme: _.src[start.._.pos], offset: start }; },
            '@' => { _.pos += 1; return GqlToken { kind: GqlTokenKind.At, lexeme: _.src[start.._.pos], offset: start }; },
            '$' => { _.pos += 1; return GqlToken { kind: GqlTokenKind.Dollar, lexeme: _.src[start.._.pos], offset: start }; },
            '!' => { _.pos += 1; return GqlToken { kind: GqlTokenKind.Bang, lexeme: _.src[start.._.pos], offset: start }; },
            '.' => {
                if (start + 2 < _.src.len && _.src[start + 1] == '.' && _.src[start + 2] == '.') {
                    _.pos += 3;
                    return GqlToken { kind: GqlTokenKind.Spread, lexeme: _.src[start.._.pos], offset: start };
                }
                _.pos += 1;
                return GqlToken { kind: GqlTokenKind.Name, lexeme: _.src[start.._.pos], offset: start };
            },
            '"' => {
                // Block string `"""..."""`
                if (start + 2 < _.src.len && _.src[start + 1] == '"' && _.src[start + 2] == '"') {
                    _.pos += 3;
                    while (_.pos + 2 < _.src.len) : (_.pos += 1) {
                        if (_.src[_.pos] == '"' && _.src[_.pos + 1] == '"' && _.src[_.pos + 2] == '"') {
                            _.pos += 3;
                            break;
                        }
                    }
                    return GqlToken { kind: GqlTokenKind.StringLit, lexeme: _.src[start.._.pos], offset: start };
                }
                _.pos += 1;
                while (_.pos < _.src.len) {
                    if (_.src[_.pos] == '\\') {
                        _.pos += 2;
                        continue;
                    }
                    if (_.src[_.pos] == '"') {
                        _.pos += 1;
                        break;
                    }
                    _.pos += 1;
                }
                return GqlToken { kind: GqlTokenKind.StringLit, lexeme: _.src[start.._.pos], offset: start };
            },
            else => {
                if (isAlpha(c) || c == '_') {
                    _.pos += 1;
                    while (_.pos < _.src.len && (isAlnum(_.src[_.pos]) || _.src[_.pos] == '_')) : (_.pos += 1) {}
                    return GqlToken { kind: GqlTokenKind.Name, lexeme: _.src[start.._.pos], offset: start };
                }
                if (isDigit(c) || c == '-') {
                    _.pos += 1;
                    while (_.pos < _.src.len && (isDigit(_.src[_.pos]) || _.src[_.pos] == '.' || _.src[_.pos] == 'e' || _.src[_.pos] == 'E' || _.src[_.pos] == '+' || _.src[_.pos] == '-')) : (_.pos += 1) {}
                    return GqlToken { kind: GqlTokenKind.NumberLit, lexeme: _.src[start.._.pos], offset: start };
                }
                _.pos += 1;
                return GqlToken { kind: GqlTokenKind.Name, lexeme: _.src[start.._.pos], offset: start };
            },
        }
    }
}

/// Parsed GraphQL operation metadata extracted from a query document.
/// Mirrors `src/graphql/parse-graphql-request.ts` (`ParsedGraphQLQuery`).
pub struct ParsedGraphQLQuery {
    operation_type: GraphQLOperationType = GraphQLOperationType.Query,
    operation_name: []u8 = "",
    variable_names: std.ArrayListUnmanaged([]u8) = .empty,
    root_fields: std.ArrayListUnmanaged([]u8) = .empty,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.operation_name.len > 0) unsafe { alloc.free(_.operation_name); }
        let i: usize = 0;
        while (i < _.variable_names.items.len) : (i += 1) {
            unsafe { alloc.free(_.variable_names.items[i]); }
        }
        _.variable_names.deinit(alloc);
        let j: usize = 0;
        while (j < _.root_fields.items.len) : (j += 1) {
            unsafe { alloc.free(_.root_fields.items[j]); }
        }
        _.root_fields.deinit(alloc);
        _.operation_name = "";
    }

    pub fn isAnonymous(): bool {
        return _.operation_name.len == 0;
    }
}

/// Parses a GraphQL document string and extracts operation type, operation name,
/// declared variable names, and top-level selection set field names.
/// Handles shorthand `{ field }`, named operations, multiple definitions, and fragments.
pub fn parseGraphQLQuery(
    alloc: std.mem.Allocator,
    query: []const u8,
    explicit_op_name: ([]const u8)?,
): ParsedGraphQLQuery! {
    let lex = GqlLexer.init(query);
    let fallback: ParsedGraphQLQuery? = null;
    errdefer {
        if (fb := fallback) {
            let owned = fb;
            owned.deinit(alloc);
        }
    }

    while (true) {
        const tok = lex.nextToken();
        if (tok.kind == GqlTokenKind.Eof) break;

        if (tok.kind == GqlTokenKind.LBrace) {
            // Shorthand anonymous query `{ ... }`
            let parsed = ParsedGraphQLQuery {
                operation_type: GraphQLOperationType.Query,
                operation_name: "",
                variable_names: .empty,
                root_fields: .empty,
            };
            errdefer parsed.deinit(alloc);
            try parseSelectionSetTopFields(alloc, *lex, *parsed.root_fields);
            if (explicit_op_name == null) {
                if (fb := fallback) {
                    let owned = fb;
                    owned.deinit(alloc);
                }
                return parsed;
            }
            if (fallback == null) {
                fallback = parsed;
            } else {
                parsed.deinit(alloc);
            }
            continue;
        }

        if (tok.kind == GqlTokenKind.Name) {
            if (bytesEq(tok.lexeme, "fragment")) {
                // Skip `fragment Name on Type { ... }`
                skipBalancedBlock(*lex);
                continue;
            }
            if (op_type := GraphQLOperationType.fromStr(tok.lexeme)) {
                let parsed = ParsedGraphQLQuery {
                    operation_type: op_type,
                    operation_name: "",
                    variable_names: .empty,
                    root_fields: .empty,
                };
                errdefer parsed.deinit(alloc);

                let next = lex.nextToken();
                if (next.kind == GqlTokenKind.Name) {
                    parsed.operation_name = try unsafe { alloc.dupe(u8, next.lexeme) };
                    next = lex.nextToken();
                }

                // Optional variable definitions `($id: ID!, $limit: Int = 10)`
                if (next.kind == GqlTokenKind.LParen) {
                    let depth: usize = 1;
                    while (depth > 0) {
                        const vt = lex.nextToken();
                        if (vt.kind == GqlTokenKind.Eof) return error.InvalidGraphQL;
                        if (vt.kind == GqlTokenKind.LParen) {
                            depth += 1;
                        } else if (vt.kind == GqlTokenKind.RParen) {
                            depth -= 1;
                        } else if (vt.kind == GqlTokenKind.Dollar && depth == 1) {
                            const vn = lex.nextToken();
                            if (vn.kind == GqlTokenKind.Name) {
                                try parsed.variable_names.append(alloc, try unsafe { alloc.dupe(u8, vn.lexeme) });
                            }
                        }
                    }
                    next = lex.nextToken();
                }

                // Skip optional directives `@dir(...)` until `{`
                while (next.kind != GqlTokenKind.LBrace && next.kind != GqlTokenKind.Eof) {
                    next = lex.nextToken();
                }
                if (next.kind != GqlTokenKind.LBrace) {
                    return error.InvalidGraphQL;
                }

                try parseSelectionSetTopFields(alloc, *lex, *parsed.root_fields);

                // If caller asked for a specific operationName, match it
                if (want := explicit_op_name) {
                    if (want.len > 0 && bytesEq(parsed.operation_name, want)) {
                        if (fb := fallback) {
                            let owned = fb;
                            owned.deinit(alloc);
                        }
                        return parsed;
                    }
                } else {
                    if (fb := fallback) {
                        let owned = fb;
                        owned.deinit(alloc);
                    }
                    return parsed;
                }

                if (fallback == null) {
                    fallback = parsed;
                } else {
                    parsed.deinit(alloc);
                }
            }
        }
    }

    if (fb := fallback) {
        return fb;
    }
    return error.InvalidGraphQL;
}

fn parseSelectionSetTopFields(
    alloc: std.mem.Allocator,
    lex: *GqlLexer,
    fields: *std.ArrayListUnmanaged([]u8),
): void! {
    let brace_depth: usize = 1;
    let paren_depth: usize = 0;
    let prev_was_colon: bool = false;
    while (brace_depth > 0) {
        const t = lex.nextToken();
        if (t.kind == GqlTokenKind.Eof) return error.InvalidGraphQL;
        if (t.kind == GqlTokenKind.LBrace) {
            brace_depth += 1;
            prev_was_colon = false;
        } else if (t.kind == GqlTokenKind.RBrace) {
            brace_depth -= 1;
            prev_was_colon = false;
        } else if (t.kind == GqlTokenKind.LParen) {
            paren_depth += 1;
            prev_was_colon = false;
        } else if (t.kind == GqlTokenKind.RParen) {
            if (paren_depth > 0) paren_depth -= 1;
            prev_was_colon = false;
        } else if (t.kind == GqlTokenKind.Colon) {
            prev_was_colon = true;
        } else if (t.kind == GqlTokenKind.Name && brace_depth == 1 && paren_depth == 0) {
            if (!prev_was_colon) {
                try fields.append(alloc, try unsafe { alloc.dupe(u8, t.lexeme) });
            }
            prev_was_colon = false;
        } else {
            prev_was_colon = false;
        }
    }
}

fn skipBalancedBlock(lex: *GqlLexer) {
    while (true) {
        const t = lex.nextToken();
        if (t.kind == GqlTokenKind.Eof) return;
        if (t.kind == GqlTokenKind.LBrace) {
            let depth: usize = 1;
            while (depth > 0) {
                const inner = lex.nextToken();
                if (inner.kind == GqlTokenKind.Eof) return;
                if (inner.kind == GqlTokenKind.LBrace) depth += 1;
                if (inner.kind == GqlTokenKind.RBrace) depth -= 1;
            }
            return;
        }
    }
}

/// Fully parsed GraphQL HTTP request (`GET`, `POST` JSON, `POST` multipart, `POST` `application/graphql`).
/// Mirrors `src/graphql/parse-graphql-request.ts` (`ParsedGraphQLRequest`).
pub struct ParsedGraphQLRequest {
    operation_type: GraphQLOperationType = GraphQLOperationType.Query,
    operation_name: []u8 = "",
    query: []u8 = "",
    variables_json: []u8 = "",

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.operation_name.len > 0) unsafe { alloc.free(_.operation_name); }
        if (_.query.len > 0) unsafe { alloc.free(_.query); }
        if (_.variables_json.len > 0) unsafe { alloc.free(_.variables_json); }
        _.operation_name = "";
        _.query = "";
        _.variables_json = "";
    }
}

/// Parses an incoming HTTP `MswRequest` as a GraphQL request (returns `null` if not a GraphQL request).
/// Mirrors `src/graphql/parse-graphql-request.ts` (`parseGraphQLRequest`).
pub fn parseGraphQLRequest(
    alloc: std.mem.Allocator,
    request: *const MswRequest,
): (ParsedGraphQLRequest?)! {
    let raw_query: []u8 = "";
    defer if (raw_query.len > 0) unsafe { alloc.free(raw_query); }
    let raw_vars: []u8 = "";
    defer if (raw_vars.len > 0) unsafe { alloc.free(raw_vars); }
    let explicit_op: []u8 = "";
    defer if (explicit_op.len > 0) unsafe { alloc.free(explicit_op); }

    if (eqIgnoreCase(request.method, "GET")) {
        let parsed_url = parseUrl(alloc, request.url) catch return null;
        defer parsed_url.deinit(alloc);
        if (parsed_url.search.len == 0) return null;
        let qp = try QueryParams.parse(alloc, parsed_url.search);
        defer qp.deinit(alloc);
        const q = qp.get("query") ?? return null;
        if (q.len == 0) return null;
        raw_query = try unsafe { alloc.dupe(u8, q) };
        if (v := qp.get("variables")) {
            raw_vars = try unsafe { alloc.dupe(u8, v) };
        }
        if (op := qp.get("operationName")) {
            explicit_op = try unsafe { alloc.dupe(u8, op) };
        }
    } else if (eqIgnoreCase(request.method, "POST")) {
        const ct = request.headers.get("content-type") ?? "application/json";
        if (startsWith(ct, "multipart/form-data")) {
            const boundary = extractMultipartBoundary(ct) ?? return null;
            const parts = parseMultipartData(alloc, request.body, boundary) catch return null;
            defer {
                let i: usize = 0;
                while (i < parts.len) : (i += 1) {
                    let p = parts[i];
                    p.deinit(alloc);
                }
                unsafe { alloc.free(parts); }
            }
            let ops_json: []const u8 = "";
            let i: usize = 0;
            while (i < parts.len) : (i += 1) {
                if (bytesEq(parts[i].name, "operations")) {
                    ops_json = parts[i].data;
                    break;
                }
            }
            if (ops_json.len == 0) return null;
            raw_query = (try extractJsonStringField(alloc, ops_json, "query")) ?? return null;
            if (op := try extractJsonStringField(alloc, ops_json, "operationName")) {
                explicit_op = op;
            }
            if (v_raw := findJsonFieldRawValue(ops_json, "variables")) {
                raw_vars = try unsafe { alloc.dupe(u8, v_raw) };
            }
        } else if (startsWith(ct, "application/graphql")) {
            const trimmed = trim(request.body);
            if (trimmed.len == 0) return null;
            raw_query = try unsafe { alloc.dupe(u8, trimmed) };
        } else {
            // Default JSON GraphQL body
            if (request.body.len == 0) return null;
            raw_query = (try extractJsonStringField(alloc, request.body, "query")) ?? return null;
            if (op := try extractJsonStringField(alloc, request.body, "operationName")) {
                explicit_op = op;
            }
            if (v_raw := findJsonFieldRawValue(request.body, "variables")) {
                raw_vars = try unsafe { alloc.dupe(u8, v_raw) };
            }
        }
    } else {
        return null;
    }

    const op_opt: ([]const u8)? = if (explicit_op.len > 0) explicit_op else null;
    let parsed_doc = parseGraphQLQuery(alloc, raw_query, op_opt) catch return null;
    defer parsed_doc.deinit(alloc);

    const final_op_name: []u8 = if (parsed_doc.operation_name.len > 0)
        try unsafe { alloc.dupe(u8, parsed_doc.operation_name) }
    else if (explicit_op.len > 0)
        try unsafe { alloc.dupe(u8, explicit_op) }
    else
        &.{};
    errdefer if (final_op_name.len > 0) unsafe { alloc.free(final_op_name); }

    const query_copy = try unsafe { alloc.dupe(u8, raw_query) };
    errdefer { unsafe { alloc.free(query_copy); } }

    const vars_copy = if (raw_vars.len > 0) try unsafe { alloc.dupe(u8, raw_vars) } else try unsafe { alloc.dupe(u8, "{}") };

    return ParsedGraphQLRequest {
        operation_type: parsed_doc.operation_type,
        operation_name: final_op_name,
        query: query_copy,
        variables_json: vars_copy,
    };
}

/// Structured GraphQL error object for `graphqlErrors()` responses.
pub struct GraphQLErrorItem {
    message: []const u8,
    code: []const u8 = "",
    path: []const u8 = "",
}

/// Builds a GraphQL `{"data": ...}` JSON `MswResponse` (`HttpResponse.json`).
pub fn graphqlData(
    alloc: std.mem.Allocator,
    data_json: []const u8,
    init_opt: HttpResponseInit?,
): MswResponse! {
    let buf = OwnedBytes.init(alloc);
    try buf.appendSlice("{\"data\":");
    try buf.appendSlice(data_json);
    try buf.appendByte('}');
    return try HttpResponse.json(alloc, buf.items, init_opt);
}

/// Builds a GraphQL `{"errors": [...]}` JSON `MswResponse`.
pub fn graphqlErrors(
    alloc: std.mem.Allocator,
    errors: []const GraphQLErrorItem,
    init_opt: HttpResponseInit?,
): MswResponse! {
    let buf = OwnedBytes.init(alloc);
    try buf.appendSlice("{\"errors\":[");
    let i: usize = 0;
    while (i < errors.len) : (i += 1) {
        if (i > 0) try buf.appendByte(',');
        try buf.appendSlice("{\"message\":");
        try appendJsonEscapedString(alloc, *buf, errors[i].message);
        if (errors[i].code.len > 0) {
            try buf.appendSlice(",\"extensions\":{\"code\":");
            try appendJsonEscapedString(alloc, *buf, errors[i].code);
            try buf.appendByte('}');
        }
        if (errors[i].path.len > 0) {
            try buf.appendSlice(",\"path\":[");
            try appendJsonEscapedString(alloc, *buf, errors[i].path);
            try buf.appendByte(']');
        }
        try buf.appendByte('}');
    }
    try buf.appendSlice(alloc, "]}");
    return try HttpResponse.json(alloc, buf.items, init_opt);
}

/// Arguments passed to a GraphQL response resolver.
pub struct GraphQLResolverInfo {
    request: *const MswRequest,
    request_id: []const u8,
    query: []const u8,
    operation_name: []const u8,
    operation_type: GraphQLOperationType,
    variables_json: []const u8,
    cookies: *const CookieMap,
}

/// GraphQL response resolver callback signature.
pub type GraphQLResponseResolverFn = fn (
    alloc: std.mem.Allocator,
    info: *const GraphQLResolverInfo,
): anyerror!(MswResponse?);

/// Operation name predicate kind for `GraphQLHandler`.
pub enum GraphQLNameMatcherKind: u8 {
    Exact,
    Regex,
    Any,
}

let g_gql_handler_counter: u64 = 1;

/// Request handler for GraphQL queries and mutations.
/// Mirrors `src/graphql/graphql-handler.ts` (`GraphQLHandler`).
pub struct GraphQLHandler {
    base: RequestHandlerBase = RequestHandlerBase {},
    operation_type: GraphQLOperationType = GraphQLOperationType.All,
    name_kind: GraphQLNameMatcherKind = GraphQLNameMatcherKind.Any,
    operation_name: []u8 = "",
    name_regex: SimpleRegex? = null,
    endpoint: []u8 = "",
    resolver: GraphQLResponseResolverFn,

    pub static fn init(
        alloc: std.mem.Allocator,
        op_type: GraphQLOperationType,
        op_name: []const u8,
        endpoint: []const u8,
        resolver: GraphQLResponseResolverFn,
        options: RequestHandlerOptions?,
    ): GraphQLHandler! {
        const opts = options ?? RequestHandlerOptions {};
        const id = try createRequestId(alloc, g_gql_handler_counter);
        g_gql_handler_counter += 1;
        errdefer { unsafe { alloc.free(id); } }

        const is_any = op_type == GraphQLOperationType.All && (op_name.len == 0 || bytesEq(op_name, "*"));
        const hdr = if (is_any)
            try unsafe { alloc.dupe(u8, "all (origin: *)") }
        else
            try std.fmt.allocPrint(alloc, "{s} {s} (origin: {s})", .{ op_type.asStr(), op_name, endpoint });
        errdefer { unsafe { alloc.free(hdr); } }

        const ep_dup = try unsafe { alloc.dupe(u8, if (endpoint.len > 0) endpoint else "*") };
        errdefer { unsafe { alloc.free(ep_dup); } }
        const name_dup: []u8 = if (!is_any && op_name.len > 0) try unsafe { alloc.dupe(u8, op_name) } else &.{};

        return GraphQLHandler {
            base: RequestHandlerBase {
                id: id,
                is_used: false,
                once: opts.once,
                header: hdr,
                warning_message: "",
            },
            operation_type: op_type,
            name_kind: if (is_any) GraphQLNameMatcherKind.Any else GraphQLNameMatcherKind.Exact,
            operation_name: name_dup,
            name_regex: null,
            endpoint: ep_dup,
            resolver: resolver,
        };
    }

    pub static fn initRegex(
        alloc: std.mem.Allocator,
        op_type: GraphQLOperationType,
        name_regex_pattern: []const u8,
        endpoint: []const u8,
        resolver: GraphQLResponseResolverFn,
        options: RequestHandlerOptions?,
    ): GraphQLHandler! {
        const opts = options ?? RequestHandlerOptions {};
        const id = try createRequestId(alloc, g_gql_handler_counter);
        g_gql_handler_counter += 1;
        errdefer { unsafe { alloc.free(id); } }

        const rx = try SimpleRegex.compile(alloc, name_regex_pattern, false);
        const hdr = try std.fmt.allocPrint(alloc, "{s} /{s}/ (origin: {s})", .{ op_type.asStr(), name_regex_pattern, endpoint });
        errdefer { unsafe { alloc.free(hdr); } }
        const ep_dup = try unsafe { alloc.dupe(u8, if (endpoint.len > 0) endpoint else "*") };

        return GraphQLHandler {
            base: RequestHandlerBase {
                id: id,
                is_used: false,
                once: opts.once,
                header: hdr,
                warning_message: "",
            },
            operation_type: op_type,
            name_kind: GraphQLNameMatcherKind.Regex,
            operation_name: "",
            name_regex: rx,
            endpoint: ep_dup,
            resolver: resolver,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.base.deinit(alloc);
        if (_.operation_name.len > 0) unsafe { alloc.free(_.operation_name); }
        if (_.endpoint.len > 0) unsafe { alloc.free(_.endpoint); }
        if (rx := _.name_regex) {
            let owned = rx;
            owned.deinit(alloc);
            _.name_regex = null;
        }
        _.operation_name = "";
        _.endpoint = "";
    }

    pub fn clone(alloc: std.mem.Allocator): GraphQLHandler! {
        let out = GraphQLHandler {
            base: try _.base.clone(alloc),
            operation_type: _.operation_type,
            name_kind: _.name_kind,
            operation_name: if (_.operation_name.len > 0) try unsafe { alloc.dupe(u8, _.operation_name) } else "",
            name_regex: null,
            endpoint: if (_.endpoint.len > 0) try unsafe { alloc.dupe(u8, _.endpoint) } else "",
            resolver: _.resolver,
        };
        errdefer out.deinit(alloc);
        if (rx := _.name_regex) {
            out.name_regex = try SimpleRegex.compile(alloc, rx.pattern, rx.ignore_case);
        }
        return out;
    }

    pub fn shouldSkip(): bool {
        return _.base.shouldSkip();
    }

    pub fn restore(*_) {
        _.base.restore();
    }

    /// Runs endpoint matching, GraphQL parsing, operation matching, and resolver execution.
    pub fn run(
        *_,
        alloc: std.mem.Allocator,
        request: *const MswRequest,
        request_id: []const u8,
        context: ResponseResolutionContext,
    ): HandlerExecutionResult! {
        if (_.shouldSkip()) {
            return HandlerExecutionResult { matched: false };
        }

        // 1. Match endpoint URL
        let url_match = try matchRequestUrl(alloc, request.url, _.endpoint, context.base_url);
        defer url_match.deinit(alloc);
        if (!url_match.matches) {
            return HandlerExecutionResult { matched: false };
        }

        // 2. Parse GraphQL request
        const parsed_opt = try parseGraphQLRequest(alloc, request);
        let parsed = parsed_opt ?? return HandlerExecutionResult { matched: false };
        defer parsed.deinit(alloc);

        // 3. Match operation type & name
        if (!_.operation_type.matches(parsed.operation_type)) {
            return HandlerExecutionResult { matched: false };
        }
        const name_matched = switch (_.name_kind) {
            GraphQLNameMatcherKind.Any => true,
            GraphQLNameMatcherKind.Exact => bytesEq(_.operation_name, parsed.operation_name),
            GraphQLNameMatcherKind.Regex => if (rx := _.name_regex) rx.testMatch(parsed.operation_name) else false,
        };
        if (!name_matched) {
            return HandlerExecutionResult { matched: false };
        }

        // 4. Execute resolver
        let cookies = try request.getCookies(alloc);
        defer cookies.deinit(alloc);

        const info = GraphQLResolverInfo {
            request: request,
            request_id: request_id,
            query: parsed.query,
            operation_name: parsed.operation_name,
            operation_type: parsed.operation_type,
            variables_json: parsed.variables_json,
            cookies: &cookies,
        };

        const maybe_res = try _.resolver(alloc, &info);
        _.base.markUsed();

        let result = HandlerExecutionResult {
            matched: true,
            handler_header: try unsafe { alloc.dupe(u8, _.base.header) },
            response: maybe_res,
            is_passthrough: false,
            log_entry: "",
        };
        errdefer result.deinit(alloc);

        if (res := result.response) {
            if (isPassthroughResponse(&res)) {
                result.is_passthrough = true;
            }
            if (!context.quiet) {
                const ts = try formatTimestamp(alloc, context.epoch_ms, false);
                defer { unsafe { alloc.free(ts); } }
                const op_label = if (parsed.operation_name.len > 0) parsed.operation_name else "anonymous";
                result.log_entry = try std.fmt.allocPrint(
                    alloc,
                    "[MSW] {s} {s} {s} ({d} {s})",
                    .{ ts, parsed.operation_type.asStr(), op_label, res.status, res.status_text },
                );
            }
        }
        return result;
    }
}

/// Scoped GraphQL handler factory bound to a specific endpoint URL (`graphql.link(url)`).
pub struct GraphQLLink {
    endpoint: []u8 = "",

    pub static fn init(alloc: std.mem.Allocator, endpoint: []const u8): GraphQLLink! {
        return GraphQLLink {
            endpoint: try unsafe { alloc.dupe(u8, endpoint) },
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.endpoint.len > 0) unsafe { alloc.free(_.endpoint); }
        _.endpoint = "";
    }

    pub fn query(
        alloc: std.mem.Allocator,
        op_name: []const u8,
        resolver: GraphQLResponseResolverFn,
        options: RequestHandlerOptions?,
    ): GraphQLHandler! {
        return try GraphQLHandler.init(alloc, GraphQLOperationType.Query, op_name, _.endpoint, resolver, options);
    }

    pub fn mutation(
        alloc: std.mem.Allocator,
        op_name: []const u8,
        resolver: GraphQLResponseResolverFn,
        options: RequestHandlerOptions?,
    ): GraphQLHandler! {
        return try GraphQLHandler.init(alloc, GraphQLOperationType.Mutation, op_name, _.endpoint, resolver, options);
    }

    pub fn operation(
        alloc: std.mem.Allocator,
        resolver: GraphQLResponseResolverFn,
        options: RequestHandlerOptions?,
    ): GraphQLHandler! {
        return try GraphQLHandler.init(alloc, GraphQLOperationType.All, "", _.endpoint, resolver, options);
    }
}

/// `graphql-transport-ws` subscription message types.
pub enum GraphQLSubscriptionMessageType: u8 {
    ConnectionInit,
    ConnectionAck,
    Ping,
    Pong,
    Subscribe,
    Next,
    Error,
    Complete,

    pub fn asStr(): []const u8 {
        return switch (_) {
            GraphQLSubscriptionMessageType.ConnectionInit => "connection_init",
            GraphQLSubscriptionMessageType.ConnectionAck => "connection_ack",
            GraphQLSubscriptionMessageType.Ping => "ping",
            GraphQLSubscriptionMessageType.Pong => "pong",
            GraphQLSubscriptionMessageType.Subscribe => "subscribe",
            GraphQLSubscriptionMessageType.Next => "next",
            GraphQLSubscriptionMessageType.Error => "error",
            GraphQLSubscriptionMessageType.Complete => "complete",
        };
    }

    pub static fn fromStr(s: []const u8): GraphQLSubscriptionMessageType? {
        if (bytesEq(s, "connection_init")) return GraphQLSubscriptionMessageType.ConnectionInit;
        if (bytesEq(s, "connection_ack")) return GraphQLSubscriptionMessageType.ConnectionAck;
        if (bytesEq(s, "ping")) return GraphQLSubscriptionMessageType.Ping;
        if (bytesEq(s, "pong")) return GraphQLSubscriptionMessageType.Pong;
        if (bytesEq(s, "subscribe")) return GraphQLSubscriptionMessageType.Subscribe;
        if (bytesEq(s, "next")) return GraphQLSubscriptionMessageType.Next;
        if (bytesEq(s, "error")) return GraphQLSubscriptionMessageType.Error;
        if (bytesEq(s, "complete")) return GraphQLSubscriptionMessageType.Complete;
        return null;
    }
}

/// Framed `graphql-transport-ws` subscription message.
/// Mirrors `src/graphql/graphql-subscription.ts` & `graphql-subscription-event.ts`.
pub struct GraphQLSubscriptionMessage {
    msg_type: GraphQLSubscriptionMessageType = GraphQLSubscriptionMessageType.Next,
    id: []u8 = "",
    payload_json: []u8 = "",

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.id.len > 0) unsafe { alloc.free(_.id); }
        if (_.payload_json.len > 0) unsafe { alloc.free(_.payload_json); }
        _.id = "";
        _.payload_json = "";
    }

    /// Serializes this message as a `graphql-transport-ws` JSON frame.
    pub fn serialize(alloc: std.mem.Allocator): ([]u8)! {
        let buf = OwnedBytes.init(alloc);
        try buf.appendSlice("{\"type\":");
        try appendJsonEscapedString(alloc, *buf, _.msg_type.asStr());
        if (_.id.len > 0) {
            try buf.appendSlice(",\"id\":");
            try appendJsonEscapedString(alloc, *buf, _.id);
        }
        if (_.payload_json.len > 0) {
            try buf.appendSlice(",\"payload\":");
            try buf.appendSlice(_.payload_json);
        }
        try buf.appendByte('}');
        return try buf.toOwnedSlice(alloc);
    }

    /// Parses a `graphql-transport-ws` JSON frame into `GraphQLSubscriptionMessage`.
    pub static fn parse(alloc: std.mem.Allocator, raw_json: []const u8): GraphQLSubscriptionMessage! {
        const type_str = (try extractJsonStringField(alloc, raw_json, "type")) orelse return error.InvalidGraphQL;
        defer { unsafe { alloc.free(type_str); } }
        const msg_type = GraphQLSubscriptionMessageType.fromStr(type_str) ?? return error.InvalidGraphQL;

        let msg = GraphQLSubscriptionMessage {
            msg_type: msg_type,
            id: "",
            payload_json: "",
        };
        errdefer msg.deinit(alloc);

        if (id_val := try extractJsonStringField(alloc, raw_json, "id")) {
            msg.id = id_val;
        }
        if (payload_raw := findJsonFieldRawValue(raw_json, "payload")) {
            msg.payload_json = try unsafe { alloc.dupe(u8, payload_raw) };
        }
        return msg;
    }
}

/// Namespace mirroring MSW's `graphql` object (`graphql.query`, `graphql.mutation`, `graphql.operation`, `graphql.link`).
pub struct graphql {
    pub static fn query(
        alloc: std.mem.Allocator,
        op_name: []const u8,
        resolver: GraphQLResponseResolverFn,
        options: RequestHandlerOptions?,
    ): GraphQLHandler! {
        return try GraphQLHandler.init(alloc, GraphQLOperationType.Query, op_name, "*", resolver, options);
    }

    pub static fn mutation(
        alloc: std.mem.Allocator,
        op_name: []const u8,
        resolver: GraphQLResponseResolverFn,
        options: RequestHandlerOptions?,
    ): GraphQLHandler! {
        return try GraphQLHandler.init(alloc, GraphQLOperationType.Mutation, op_name, "*", resolver, options);
    }

    pub static fn operation(
        alloc: std.mem.Allocator,
        resolver: GraphQLResponseResolverFn,
        options: RequestHandlerOptions?,
    ): GraphQLHandler! {
        return try GraphQLHandler.init(alloc, GraphQLOperationType.All, "", "*", resolver, options);
    }

    pub static fn link(alloc: std.mem.Allocator, endpoint: []const u8): GraphQLLink! {
        return try GraphQLLink.init(alloc, endpoint);
    }
}

/// Active GraphQL subscription record tracked by `GraphQLSubscriptionSession`.
pub struct ActiveGraphQLSubscription {
    id: []u8 = "",
    operation_name: []u8 = "",
    query: []u8 = "",
    variables_json: []u8 = "",
    completed: bool = false,
    emitted_count: usize = 0,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.id.len > 0) unsafe { alloc.free(_.id); }
        if (_.operation_name.len > 0) unsafe { alloc.free(_.operation_name); }
        if (_.query.len > 0) unsafe { alloc.free(_.query); }
        if (_.variables_json.len > 0) unsafe { alloc.free(_.variables_json); }
        _.id = "";
        _.operation_name = "";
        _.query = "";
        _.variables_json = "";
    }
}

/// Stateful `graphql-transport-ws` subscription session manager.
/// Handles `connection_init` -> `connection_ack`, `ping` -> `pong`,
/// `subscribe`, `next`, `error`, and `complete` lifecycle transitions.
/// Mirrors `src/graphql/graphql-subscription.ts`.
pub struct GraphQLSubscriptionSession {
    acknowledged: bool = false,
    subscriptions: std.ArrayListUnmanaged(ActiveGraphQLSubscription) = .empty,
    outbound_frames: std.ArrayListUnmanaged([]u8) = .empty,

    pub static fn init(): GraphQLSubscriptionSession {
        return GraphQLSubscriptionSession {};
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        let i: usize = 0;
        while (i < _.subscriptions.items.len) : (i += 1) {
            _.subscriptions.items[i].deinit(alloc);
        }
        _.subscriptions.deinit(alloc);
        let j: usize = 0;
        while (j < _.outbound_frames.items.len) : (j += 1) {
            unsafe { alloc.free(_.outbound_frames.items[j]); }
        }
        _.outbound_frames.deinit(alloc);
    }

    pub fn activeCount(): usize {
        let n: usize = 0;
        let i: usize = 0;
        while (i < _.subscriptions.items.len) : (i += 1) {
            if (!_.subscriptions.items[i].completed) n += 1;
        }
        return n;
    }

    pub fn outboundCount(): usize {
        return _.outbound_frames.items.len;
    }

    /// Processes an incoming client `graphql-transport-ws` JSON frame.
    /// Automatically queues `connection_ack` for `connection_init` and `pong` for `ping`.
    pub fn handleClientFrame(*_, alloc: std.mem.Allocator, raw_json: []const u8): GraphQLSubscriptionMessageType! {
        let msg = try GraphQLSubscriptionMessage.parse(alloc, raw_json);
        defer msg.deinit(alloc);

        switch (msg.msg_type) {
            GraphQLSubscriptionMessageType.ConnectionInit => {
                _.acknowledged = true;
                let ack = GraphQLSubscriptionMessage {
                    msg_type: GraphQLSubscriptionMessageType.ConnectionAck,
                };
                const frame = try ack.serialize(alloc);
                try _.outbound_frames.append(alloc, frame);
            },
            GraphQLSubscriptionMessageType.Ping => {
                let pong = GraphQLSubscriptionMessage {
                    msg_type: GraphQLSubscriptionMessageType.Pong,
                };
                const frame = try pong.serialize(alloc);
                try _.outbound_frames.append(alloc, frame);
            },
            GraphQLSubscriptionMessageType.Subscribe => {
                let sub = ActiveGraphQLSubscription {
                    id: try unsafe { alloc.dupe(u8, msg.id) },
                };
                errdefer sub.deinit(alloc);
                if (msg.payload_json.len > 0) {
                    if (q := try extractJsonStringField(alloc, msg.payload_json, "query")) {
                        sub.query = q;
                        if (parsed := parseGraphQLQuery(alloc, q, null) catch null) {
                            let pd = parsed;
                            defer pd.deinit(alloc);
                            if (pd.operation_name.len > 0) {
                                sub.operation_name = try unsafe { alloc.dupe(u8, pd.operation_name) };
                            }
                        }
                    }
                    if (op := try extractJsonStringField(alloc, msg.payload_json, "operationName")) {
                        if (sub.operation_name.len > 0) unsafe { alloc.free(sub.operation_name); }
                        sub.operation_name = op;
                    }
                    if (vars := findJsonFieldRawValue(msg.payload_json, "variables")) {
                        sub.variables_json = try unsafe { alloc.dupe(u8, vars) };
                    }
                }
                try _.subscriptions.append(alloc, sub);
            },
            GraphQLSubscriptionMessageType.Complete => {
                let i: usize = 0;
                while (i < _.subscriptions.items.len) : (i += 1) {
                    if (bytesEq(_.subscriptions.items[i].id, msg.id)) {
                        _.subscriptions.items[i].completed = true;
                    }
                }
            },
            else => {},
        }
        return msg.msg_type;
    }

    /// Emits a `next` data frame to a specific subscription ID.
    pub fn emitNext(*_, alloc: std.mem.Allocator, sub_id: []const u8, data_json: []const u8): void! {
        let payload_buf = OwnedBytes.init(alloc);
        try payload_buf.appendSlice("{\"data\":");
        try payload_buf.appendSlice(data_json);
        try payload_buf.appendByte('}');

        let msg = GraphQLSubscriptionMessage {
            msg_type: GraphQLSubscriptionMessageType.Next,
            id: try unsafe { alloc.dupe(u8, sub_id) },
            payload_json: try payload_buf.toOwnedSlice(alloc),
        };
        defer msg.deinit(alloc);

        const frame = try msg.serialize(alloc);
        try _.outbound_frames.append(alloc, frame);

        let i: usize = 0;
        while (i < _.subscriptions.items.len) : (i += 1) {
            if (bytesEq(_.subscriptions.items[i].id, sub_id)) {
                _.subscriptions.items[i].emitted_count += 1;
            }
        }
    }

    /// Emits a `complete` frame for a specific subscription ID and marks it completed.
    pub fn emitComplete(*_, alloc: std.mem.Allocator, sub_id: []const u8): void! {
        let msg = GraphQLSubscriptionMessage {
            msg_type: GraphQLSubscriptionMessageType.Complete,
            id: try unsafe { alloc.dupe(u8, sub_id) },
        };
        defer msg.deinit(alloc);
        const frame = try msg.serialize(alloc);
        try _.outbound_frames.append(alloc, frame);

        let i: usize = 0;
        while (i < _.subscriptions.items.len) : (i += 1) {
            if (bytesEq(_.subscriptions.items[i].id, sub_id)) {
                _.subscriptions.items[i].completed = true;
            }
        }
    }

    /// Broadcasts `next` data to all active subscriptions matching `operation_name`.
    pub fn broadcastToOperation(
        *_,
        alloc: std.mem.Allocator,
        operation_name: []const u8,
        data_json: []const u8,
    ): usize! {
        let count: usize = 0;
        let i: usize = 0;
        while (i < _.subscriptions.items.len) : (i += 1) {
            const sub = _.subscriptions.items[i];
            if (!sub.completed && bytesEq(sub.operation_name, operation_name)) {
                try _.emitNext(alloc, sub.id, data_json);
                count += 1;
            }
        }
        return count;
    }
}
