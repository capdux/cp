// GraphQL Query Language recursive-descent parser matching upstream `graphql_parser::query::grammar`.

const std = @import("std");
import { Pos, Span } from "./position.cp";
import { TokenStream } from "./tokenizer.cp";
import {
    ParseError,
    mapTokenErr,
    parseArguments,
    parseDirectives,
    parseType,
    parseDefaultValue,
} from "./common.cp";
import {
    QueryDocument,
    QueryDefinition,
    OperationDefinition,
    QueryOp,
    MutationOp,
    SubscriptionOp,
    FragmentDefinition,
    VariableDefinition,
    SelectionSet,
    Selection,
    Field,
    FragmentSpread,
    TypeCondition,
    InlineFragment,
} from "./query_ast.cp";

/// Parses a GraphQL query document using the default recursion limit (50).
pub fn parseQuery(allocator: std.mem.Allocator, src: []const u8): ParseError!QueryDocument {
    return parseQueryWithLimit(allocator, src, 50);
}

/// Parses a GraphQL query document with an explicit recursion limit.
pub fn parseQueryWithLimit(allocator: std.mem.Allocator, src: []const u8, recursion_limit: usize): ParseError!QueryDocument {
    let arena = allocator.create(std.heap.ArenaAllocator) catch return ParseError.OutOfMemory;
    arena.* = std.heap.ArenaAllocator.init(allocator);
    errdefer {
        arena.deinit();
        allocator.destroy(arena);
    }
    const aa = arena.allocator();

    let ts = TokenStream.initWithRecursionLimit(src, recursion_limit);
    let defs = std.ArrayList(QueryDefinition).empty;

    while (!ts.isEof()) {
        const def = try parseDefinition(aa, &ts);
        defs.append(aa, def) catch return ParseError.OutOfMemory;
    }

    if (defs.items.len == 0) {
        return ParseError.UnexpectedEof;
    }

    const slice = defs.toOwnedSlice(aa) catch return ParseError.OutOfMemory;
    return QueryDocument{
        .backing = allocator,
        .arena = arena,
        .definitions = slice,
    };
}

fn parseDefinition(aa: std.mem.Allocator, ts: *TokenStream): ParseError!QueryDefinition {
    const next_opt = ts.peek() catch |e| return mapTokenErr(e);
    const tok = next_opt orelse return ParseError.UnexpectedEof;

    if (tok.isPunct("{")) {
        const ss = try parseSelectionSet(aa, ts);
        return QueryDefinition{ .Operation = OperationDefinition{ .SelectionSet = ss } };
    }
    if (tok.isName("fragment")) {
        const frag = try parseFragmentDefinition(aa, ts);
        return QueryDefinition{ .Fragment = frag };
    }
    if (tok.isName("query") or tok.isName("mutation") or tok.isName("subscription")) {
        const op = try parseOperationDefinition(aa, ts);
        return QueryDefinition{ .Operation = op };
    }
    return ParseError.UnexpectedToken;
}

fn parseOperationDefinition(aa: std.mem.Allocator, ts: *TokenStream): ParseError!OperationDefinition {
    const kw = ts.nextToken() catch |e| return mapTokenErr(e);

    let name: ([]const u8)? = null;
    const peek1 = ts.peek() catch |e| return mapTokenErr(e);
    if (t := peek1) {
        if (t.kind == .Name) {
            const nt = ts.nextToken() catch |e| return mapTokenErr(e);
            name = nt.value;
        }
    }

    const vars = try parseVariableDefinitions(aa, ts);
    const dirs = try parseDirectives(aa, ts, false);
    const ss = try parseSelectionSet(aa, ts);

    if (std.mem.eql(u8, kw.value, "query")) {
        return OperationDefinition{
            .Query = QueryOp{
                .position = kw.pos,
                .name = name,
                .variable_definitions = vars,
                .directives = dirs,
                .selection_set = ss,
            },
        };
    }
    if (std.mem.eql(u8, kw.value, "mutation")) {
        return OperationDefinition{
            .Mutation = MutationOp{
                .position = kw.pos,
                .name = name,
                .variable_definitions = vars,
                .directives = dirs,
                .selection_set = ss,
            },
        };
    }
    return OperationDefinition{
        .Subscription = SubscriptionOp{
            .position = kw.pos,
            .name = name,
            .variable_definitions = vars,
            .directives = dirs,
            .selection_set = ss,
        },
    };
}

fn parseVariableDefinitions(aa: std.mem.Allocator, ts: *TokenStream): ParseError![]VariableDefinition {
    if (!ts.eatPunct("(")) return aa.alloc(VariableDefinition, 0) catch return ParseError.OutOfMemory;
    let vars = std.ArrayList(VariableDefinition).empty;
    while (!ts.eatPunct(")")) {
        const dollar = ts.expectPunct("$") catch |e| return mapTokenErr(e);
        const name_tok = ts.expectName() catch |e| return mapTokenErr(e);
        * = ts.expectPunct(":") catch |e| return mapTokenErr(e);
        const ty = try parseType(aa, ts);
        const def_val = try parseDefaultValue(aa, ts);
        vars.append(aa, .{
            .position = dollar.pos,
            .name = name_tok.value,
            .var_type = ty,
            .default_value = def_val,
        }) catch return ParseError.OutOfMemory;
    }
    return vars.toOwnedSlice(aa) catch return ParseError.OutOfMemory;
}

fn parseFragmentDefinition(aa: std.mem.Allocator, ts: *TokenStream): ParseError!FragmentDefinition {
    const kw = ts.expectKeyword("fragment") catch |e| return mapTokenErr(e);
    const name_tok = ts.expectName() catch |e| return mapTokenErr(e);
    if (std.mem.eql(u8, name_tok.value, "on")) return ParseError.UnexpectedToken;
    const tc = try parseTypeCondition(ts);
    const dirs = try parseDirectives(aa, ts, false);
    const ss = try parseSelectionSet(aa, ts);
    return FragmentDefinition{
        .position = kw.pos,
        .name = name_tok.value,
        .type_condition = tc,
        .directives = dirs,
        .selection_set = ss,
    };
}

fn parseTypeCondition(ts: *TokenStream): ParseError!TypeCondition {
    * = ts.expectKeyword("on") catch |e| return mapTokenErr(e);
    const name_tok = ts.expectName() catch |e| return mapTokenErr(e);
    return TypeCondition{ .On = name_tok.value };
}

fn parseSelectionSet(aa: std.mem.Allocator, ts: *TokenStream): ParseError!SelectionSet {
    ts.enterRecursion() catch |e| return mapTokenErr(e);
    defer ts.leaveRecursion();

    const open_tok = ts.expectPunct("{") catch |e| return mapTokenErr(e);
    let items = std.ArrayList(Selection).empty;

    while (true) {
        const next_opt = ts.peek() catch |e| return mapTokenErr(e);
        const tok = next_opt orelse return ParseError.UnexpectedEof;
        if (tok.isPunct("}")) break;
        const sel = try parseSelection(aa, ts);
        items.append(aa, sel) catch return ParseError.OutOfMemory;
    }

    const close_tok = ts.expectPunct("}") catch |e| return mapTokenErr(e);
    if (items.items.len == 0) return ParseError.UnexpectedToken;

    const slice = items.toOwnedSlice(aa) catch return ParseError.OutOfMemory;
    return SelectionSet{
        .span = Span.init(open_tok.pos, close_tok.pos),
        .items = slice,
    };
}

fn parseSelection(aa: std.mem.Allocator, ts: *TokenStream): ParseError!Selection {
    const next_opt = ts.peek() catch |e| return mapTokenErr(e);
    const tok = next_opt orelse return ParseError.UnexpectedEof;

    if (tok.isPunct("...")) {
        return try parseFragmentSpreadOrInline(aa, ts);
    }
    const field = try parseField(aa, ts);
    return Selection{ .Field = field };
}

fn parseField(aa: std.mem.Allocator, ts: *TokenStream): ParseError!Field {
    const first = ts.expectName() catch |e| return mapTokenErr(e);
    let alias: ([]const u8)? = null;
    let name: []const u8 = first.value;

    if (ts.eatPunct(":")) {
        const real_name = ts.expectName() catch |e| return mapTokenErr(e);
        alias = first.value;
        name = real_name.value;
    }

    const args = try parseArguments(aa, ts, false);
    const dirs = try parseDirectives(aa, ts, false);

    let ss = SelectionSet{
        .span = Span.init(first.pos, first.pos),
        .items = aa.alloc(Selection, 0) catch return ParseError.OutOfMemory,
    };
    const peek_opt = ts.peek() catch |e| return mapTokenErr(e);
    if (t := peek_opt) {
        if (t.isPunct("{")) {
            ss = try parseSelectionSet(aa, ts);
        }
    }

    return Field{
        .position = first.pos,
        .alias = alias,
        .name = name,
        .arguments = args,
        .directives = dirs,
        .selection_set = ss,
    };
}

fn parseFragmentSpreadOrInline(aa: std.mem.Allocator, ts: *TokenStream): ParseError!Selection {
    const spread_tok = ts.expectPunct("...") catch |e| return mapTokenErr(e);
    const peek_opt = ts.peek() catch |e| return mapTokenErr(e);
    const next = peek_opt orelse return ParseError.UnexpectedEof;

    // Named fragment spread: `...FragName @dirs` (anything other than `on`, `@`, `{`)
    if (next.kind == .Name and !std.mem.eql(u8, next.value, "on")) {
        const fname = ts.nextToken() catch |e| return mapTokenErr(e);
        const dirs = try parseDirectives(aa, ts, false);
        return Selection{
            .FragmentSpread = FragmentSpread{
                .position = spread_tok.pos,
                .fragment_name = fname.value,
                .directives = dirs,
            },
        };
    }

    // Inline fragment: `... (on Type)? @dirs { ... }`
    let tc: TypeCondition? = null;
    if (next.isName("on")) {
        tc = try parseTypeCondition(ts);
    }
    const dirs = try parseDirectives(aa, ts, false);
    const ss = try parseSelectionSet(aa, ts);
    return Selection{
        .InlineFragment = InlineFragment{
            .position = spread_tok.pos,
            .type_condition = tc,
            .directives = dirs,
            .selection_set = ss,
        },
    };
}
