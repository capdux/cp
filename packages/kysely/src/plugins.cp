// Kysely Plugin System and Built-in Plugins.
// Implements string case converters (snakeCase, camelCase, pascalCase, kebabCase,
// screamingSnakeCase), KyselyPlugin, PluginPipeline, CamelCasePlugin, WithSchemaPlugin,
// DeduplicateJoinsPlugin, HandleEmptyInListsPlugin, SafeNullComparisonPlugin,
// ParseJSONResultsPlugin (using cap:json), and NoopPlugin.

import { strEq, isAlpha, isDigit, toLowerByte, toUpperByte, trim } from "cap:ascii";
import { JSON, JsonValue, JsonTag } from "cap:json";
import {
    SqlValue,
    SqlField,
    SqlRow,
    QueryResult,
} from "./operation_nodes_core.cp";
import {
    OperationNode,
    OperationNodeTransformer,
    EmptyInListStrategy,
} from "./node_visitor.cp";
import { QueryId } from "./query_compiler.cp";
const std = @import("std");

import { OwnedBytes } from "cap:col";

// ============================================================================
// String Case Conversion Utilities (Kysely snakeCase / camelCase)
// ============================================================================

fn isUpperAscii(b: u8): bool {
    return b >= 'A' && b <= 'Z';
}

fn isLowerAscii(b: u8): bool {
    return b >= 'a' && b <= 'z';
}

pub struct SnakeCaseOptions {
    underscore_before_digits: bool = false,
    underscore_between_uppercase_letters: bool = false,
    maintain_nested_object_keys: bool = false,
}

/// Converts a `camelCase` or `PascalCase` string to `snake_case` (matching Kysely's `snakeCase`).
pub fn snakeCase(allocator: std.mem.Allocator, input: string): string! {
    return try snakeCaseWithOptions(allocator, input, SnakeCaseOptions{});
}

pub fn snakeCaseWithOptions(
    allocator: std.mem.Allocator,
    input: string,
    opts: SnakeCaseOptions,
): string! {
    if (input.len == 0) return try unsafe { allocator.dupe(u8, "") };
    let out = OwnedBytes.init(allocator);
    let i: usize = 0;
    while (i < input.len) : (i += 1) {
        const ch = input[i];
        if (ch == '-' || ch == ' ') {
            if (out.items.len > 0 && out.items[out.items.len - 1] != '_') {
                try out.appendByte('_');
            }
            continue;
        }
        if (isUpperAscii(ch)) {
            if (i > 0) {
                const prev = input[i - 1];
                const next_is_lower = (i + 1 < input.len) && isLowerAscii(input[i + 1]);
                if (isLowerAscii(prev) || isDigit(prev) || (isUpperAscii(prev) && (next_is_lower || opts.underscore_between_uppercase_letters))) {
                    if (out.items.len > 0 && out.items[out.items.len - 1] != '_') {
                        try out.appendByte('_');
                    }
                }
            }
            try out.appendByte(toLowerByte(ch));
        } else if (isDigit(ch) && opts.underscore_before_digits && i > 0 && isAlpha(input[i - 1])) {
            if (out.items.len > 0 && out.items[out.items.len - 1] != '_') {
                try out.appendByte('_');
            }
            try out.appendByte(ch);
        } else {
            try out.appendByte(ch);
        }
    }
    return try out.toOwnedSlice();
}

/// Converts a `snake_case` or `kebab-case` string to `camelCase` (matching Kysely's `camelCase`).
pub fn camelCase(allocator: std.mem.Allocator, input: string): string! {
    if (input.len == 0) return try unsafe { allocator.dupe(u8, "") };
    let out = OwnedBytes.init(allocator);
    let cap_next = false;
    let seen_non_sep = false;
    let i: usize = 0;
    while (i < input.len) : (i += 1) {
        const ch = input[i];
        if (ch == '_' || ch == '-' || ch == ' ') {
            if (seen_non_sep) {
                cap_next = true;
            }
            continue;
        }
        seen_non_sep = true;
        if (cap_next) {
            try out.appendByte(toUpperByte(ch));
            cap_next = false;
        } else if (out.items.len == 0) {
            try out.appendByte(toLowerByte(ch));
        } else {
            try out.appendByte(ch);
        }
    }
    return try out.toOwnedSlice();
}

/// Converts a string to `PascalCase`.
pub fn pascalCase(allocator: std.mem.Allocator, input: string): string! {
    const cc = try camelCase(allocator, input);
    if (cc.len == 0) return cc;
    let out = try unsafe { allocator.dupe(u8, cc) };
    out[0] = toUpperByte(out[0]);
    return out;
}

/// Converts a string to `kebab-case`.
pub fn kebabCase(allocator: std.mem.Allocator, input: string): string! {
    const sc = try snakeCase(allocator, input);
    let out = try unsafe { allocator.dupe(u8, sc) };
    let i: usize = 0;
    while (i < out.len) : (i += 1) {
        if (out[i] == '_') out[i] = '-';
    }
    return out;
}

/// Converts a string to `SCREAMING_SNAKE_CASE`.
pub fn screamingSnakeCase(allocator: std.mem.Allocator, input: string): string! {
    const sc = try snakeCase(allocator, input);
    let out = try unsafe { allocator.dupe(u8, sc) };
    let i: usize = 0;
    while (i < out.len) : (i += 1) {
        out[i] = toUpperByte(out[i]);
    }
    return out;
}

// ============================================================================
// Plugin Hook Args
// ============================================================================

pub struct PluginTransformQueryArgs {
    node: OperationNode,
    query_id: QueryId,

    static fn create(node: OperationNode, query_id: QueryId): PluginTransformQueryArgs {
        return PluginTransformQueryArgs{
            node: node,
            query_id: query_id,
        };
    }
}

pub struct PluginTransformResultArgs {
    result: QueryResult,
    query_id: QueryId,

    static fn create(result: QueryResult, query_id: QueryId): PluginTransformResultArgs {
        return PluginTransformResultArgs{
            result: result,
            query_id: query_id,
        };
    }
}

// ============================================================================
// Built-in Plugins
// ============================================================================

pub struct CamelCasePluginOptions {
    underscore_before_digits: bool = false,
    underscore_between_uppercase_letters: bool = false,
    maintain_nested_object_keys: bool = false,
    upper_case: bool = false,
}

fn camelCasePluginToSnake(allocator: std.mem.Allocator, id: string): anyerror!string {
    return try snakeCase(allocator, id);
}

fn camelCasePluginToUpperSnake(allocator: std.mem.Allocator, id: string): anyerror!string {
    return try screamingSnakeCase(allocator, id);
}

fn mapSqlValueKeysToCamel(allocator: std.mem.Allocator, val: SqlValue, recursive: bool): SqlValue! {
    if (!recursive) return try val.clone(allocator);
    switch (val.kind) {
        .Object => {
            let fields = try unsafe { allocator.alloc(SqlField, val.obj_val.len) };
            let i: usize = 0;
            while (i < val.obj_val.len) : (i += 1) {
                fields[i] = SqlField{
                    key: try camelCase(allocator, val.obj_val[i].key),
                    value: try mapSqlValueKeysToCamel(allocator, val.obj_val[i].value, true),
                };
            }
            return SqlValue.fromObject(fields);
        },
        .Array => {
            let items = try unsafe { allocator.alloc(SqlValue, val.arr_val.len) };
            let i: usize = 0;
            while (i < val.arr_val.len) : (i += 1) {
                items[i] = try mapSqlValueKeysToCamel(allocator, val.arr_val[i], true);
            }
            return SqlValue.fromArray(items);
        },
        else => return try val.clone(allocator),
    }
}

pub struct CamelCasePlugin {
    options: CamelCasePluginOptions = CamelCasePluginOptions{},

    static fn create(): CamelCasePlugin {
        return CamelCasePlugin{ options: CamelCasePluginOptions{} };
    }

    static fn createWithOptions(opts: CamelCasePluginOptions): CamelCasePlugin {
        return CamelCasePlugin{ options: opts };
    }

    fn transformQuery(allocator: std.mem.Allocator, args: PluginTransformQueryArgs): OperationNode! {
        let transformer = OperationNodeTransformer.init(allocator);
        if (_.options.upper_case) {
            transformer.transform_identifier_fn = &camelCasePluginToUpperSnake;
        } else {
            transformer.transform_identifier_fn = &camelCasePluginToSnake;
        }
        return try transformer.transformOperationNode(args.node);
    }

    fn transformResult(allocator: std.mem.Allocator, args: PluginTransformResultArgs): QueryResult! {
        let rows = try unsafe { allocator.alloc(SqlRow, args.result.rows.len) };
        const recurse = !_.options.maintain_nested_object_keys;
        let r: usize = 0;
        while (r < args.result.rows.len) : (r += 1) {
            const row = args.result.rows[r];
            let fields = try unsafe { allocator.alloc(SqlField, row.fields.len) };
            let f: usize = 0;
            while (f < row.fields.len) : (f += 1) {
                fields[f] = SqlField{
                    key: try camelCase(allocator, row.fields[f].key),
                    value: try mapSqlValueKeysToCamel(allocator, row.fields[f].value, recurse),
                };
            }
            rows[r] = SqlRow.fromFields(fields);
        }
        return QueryResult{
            rows: rows,
            insert_id: args.result.insert_id,
            num_affected_rows: args.result.num_affected_rows,
            num_changed_rows: args.result.num_changed_rows,
        };
    }
}

pub struct WithSchemaPlugin {
    schema: string,

    static fn create(schema: string): WithSchemaPlugin {
        return WithSchemaPlugin{ schema: schema };
    }

    fn transformQuery(allocator: std.mem.Allocator, args: PluginTransformQueryArgs): OperationNode! {
        let transformer = OperationNodeTransformer.init(allocator);
        transformer.default_schema = _.schema;
        return try transformer.transformOperationNode(args.node);
    }

    fn transformResult(allocator: std.mem.Allocator, args: PluginTransformResultArgs): QueryResult! {
        * = allocator;
        return args.result;
    }
}

pub struct DeduplicateJoinsPlugin {
    enabled: bool = true,

    static fn create(): DeduplicateJoinsPlugin {
        return DeduplicateJoinsPlugin{ enabled: true };
    }

    fn transformQuery(allocator: std.mem.Allocator, args: PluginTransformQueryArgs): OperationNode! {
        let transformer = OperationNodeTransformer.init(allocator);
        transformer.deduplicate_joins = _.enabled;
        return try transformer.transformOperationNode(args.node);
    }

    fn transformResult(allocator: std.mem.Allocator, args: PluginTransformResultArgs): QueryResult! {
        * = allocator;
        return args.result;
    }
}

pub struct HandleEmptyInListsPlugin {
    strategy: EmptyInListStrategy = .ReplaceWithAlwaysFalse,

    static fn create(strategy: EmptyInListStrategy): HandleEmptyInListsPlugin {
        return HandleEmptyInListsPlugin{ strategy: strategy };
    }

    static fn replaceWithNonMatching(): HandleEmptyInListsPlugin {
        return HandleEmptyInListsPlugin{ strategy: .ReplaceWithAlwaysFalse };
    }

    static fn pushNull(): HandleEmptyInListsPlugin {
        return HandleEmptyInListsPlugin{ strategy: .PushNull };
    }

    fn transformQuery(allocator: std.mem.Allocator, args: PluginTransformQueryArgs): OperationNode! {
        let transformer = OperationNodeTransformer.init(allocator);
        transformer.empty_in_list_strategy = _.strategy;
        return try transformer.transformOperationNode(args.node);
    }

    fn transformResult(allocator: std.mem.Allocator, args: PluginTransformResultArgs): QueryResult! {
        * = allocator;
        return args.result;
    }
}

pub struct SafeNullComparisonPlugin {
    enabled: bool = true,

    static fn create(): SafeNullComparisonPlugin {
        return SafeNullComparisonPlugin{ enabled: true };
    }

    fn transformQuery(allocator: std.mem.Allocator, args: PluginTransformQueryArgs): OperationNode! {
        let transformer = OperationNodeTransformer.init(allocator);
        transformer.safe_null_comparison = _.enabled;
        return try transformer.transformOperationNode(args.node);
    }

    fn transformResult(allocator: std.mem.Allocator, args: PluginTransformResultArgs): QueryResult! {
        * = allocator;
        return args.result;
    }
}

fn jsonValueToSqlValue(allocator: std.mem.Allocator, jv: JsonValue): SqlValue! {
    switch (jv.tag) {
        .Null => return SqlValue.nil(),
        .Bool => return SqlValue.fromBool(jv.bool_val),
        .Number => {
            const as_int: i64 = @intFromFloat(jv.num_val);
            const back: f64 = @floatFromInt(as_int);
            if (back == jv.num_val) {
                return SqlValue.fromInt(as_int);
            }
            return SqlValue.fromFloat(jv.num_val);
        },
        .String => return SqlValue.fromString(try unsafe { allocator.dupe(u8, jv.str_val) }),
        .Array => {
            let items = try unsafe { allocator.alloc(SqlValue, jv.arr_val.len) };
            let i: usize = 0;
            while (i < jv.arr_val.len) : (i += 1) {
                items[i] = try jsonValueToSqlValue(allocator, jv.arr_val[i]);
            }
            return SqlValue.fromArray(items);
        },
        .Object => {
            let fields = try unsafe { allocator.alloc(SqlField, jv.obj_val.len) };
            let i: usize = 0;
            while (i < jv.obj_val.len) : (i += 1) {
                fields[i] = SqlField{
                    key: try unsafe { allocator.dupe(u8, jv.obj_val[i].key) },
                    value: try jsonValueToSqlValue(allocator, jv.obj_val[i].value),
                };
            }
            return SqlValue.fromObject(fields);
        },
    }
}

pub struct ParseJSONResultsPlugin {
    parse_string_columns: bool = true,

    static fn create(): ParseJSONResultsPlugin {
        return ParseJSONResultsPlugin{ parse_string_columns: true };
    }

    fn transformQuery(allocator: std.mem.Allocator, args: PluginTransformQueryArgs): OperationNode! {
        * = allocator;
        return args.node;
    }

    fn parseValue(allocator: std.mem.Allocator, val: SqlValue): SqlValue! {
        if (val.kind == .Json || (_.parse_string_columns && val.kind == .String)) {
            const s = trim(val.str_val);
            if (s.len >= 2 && ((s[0] == '{' && s[s.len - 1] == '}') || (s[0] == '[' && s[s.len - 1] == ']'))) {
                if (JSON.validate(s)) {
                    const parsed = JSON.parse(allocator, s) catch return try val.clone(allocator);
                    return try jsonValueToSqlValue(allocator, parsed);
                }
            }
        }
        return try val.clone(allocator);
    }

    fn transformResult(allocator: std.mem.Allocator, args: PluginTransformResultArgs): QueryResult! {
        let rows = try unsafe { allocator.alloc(SqlRow, args.result.rows.len) };
        let r: usize = 0;
        while (r < args.result.rows.len) : (r += 1) {
            const row = args.result.rows[r];
            let fields = try unsafe { allocator.alloc(SqlField, row.fields.len) };
            let f: usize = 0;
            while (f < row.fields.len) : (f += 1) {
                fields[f] = SqlField{
                    key: try unsafe { allocator.dupe(u8, row.fields[f].key) },
                    value: try _.parseValue(allocator, row.fields[f].value),
                };
            }
            rows[r] = SqlRow.fromFields(fields);
        }
        return QueryResult{
            rows: rows,
            insert_id: args.result.insert_id,
            num_affected_rows: args.result.num_affected_rows,
            num_changed_rows: args.result.num_changed_rows,
        };
    }
}

pub struct NoopPlugin {
    placeholder: u8 = 0,

    static fn create(): NoopPlugin {
        return NoopPlugin{};
    }

    fn transformQuery(allocator: std.mem.Allocator, args: PluginTransformQueryArgs): OperationNode! {
        * = allocator;
        return args.node;
    }

    fn transformResult(allocator: std.mem.Allocator, args: PluginTransformResultArgs): QueryResult! {
        * = allocator;
        return args.result;
    }
}

// ============================================================================
// Unified KyselyPlugin & PluginPipeline
// ============================================================================

pub enum PluginKind {
    Noop,
    CamelCase,
    WithSchema,
    DeduplicateJoins,
    HandleEmptyInLists,
    SafeNullComparison,
    ParseJSONResults,
}

pub struct KyselyPlugin {
    kind: PluginKind = .Noop,
    camel_case: CamelCasePlugin = CamelCasePlugin.create(),
    with_schema: WithSchemaPlugin = WithSchemaPlugin.create(""),
    deduplicate_joins: DeduplicateJoinsPlugin = DeduplicateJoinsPlugin.create(),
    handle_empty_in_lists: HandleEmptyInListsPlugin = HandleEmptyInListsPlugin.replaceWithNonMatching(),
    safe_null_comparison: SafeNullComparisonPlugin = SafeNullComparisonPlugin.create(),
    parse_json_results: ParseJSONResultsPlugin = ParseJSONResultsPlugin.create(),

    static fn noop(): KyselyPlugin {
        return KyselyPlugin{ kind: .Noop };
    }

    static fn camelCase(): KyselyPlugin {
        return KyselyPlugin{
            kind: .CamelCase,
            camel_case: CamelCasePlugin.create(),
        };
    }

    static fn camelCaseWithOptions(opts: CamelCasePluginOptions): KyselyPlugin {
        return KyselyPlugin{
            kind: .CamelCase,
            camel_case: CamelCasePlugin.createWithOptions(opts),
        };
    }

    static fn withSchema(schema: string): KyselyPlugin {
        return KyselyPlugin{
            kind: .WithSchema,
            with_schema: WithSchemaPlugin.create(schema),
        };
    }

    static fn deduplicateJoins(): KyselyPlugin {
        return KyselyPlugin{
            kind: .DeduplicateJoins,
            deduplicate_joins: DeduplicateJoinsPlugin.create(),
        };
    }

    static fn handleEmptyInLists(strategy: EmptyInListStrategy): KyselyPlugin {
        return KyselyPlugin{
            kind: .HandleEmptyInLists,
            handle_empty_in_lists: HandleEmptyInListsPlugin.create(strategy),
        };
    }

    static fn safeNullComparison(): KyselyPlugin {
        return KyselyPlugin{
            kind: .SafeNullComparison,
            safe_null_comparison: SafeNullComparisonPlugin.create(),
        };
    }

    static fn parseJsonResults(): KyselyPlugin {
        return KyselyPlugin{
            kind: .ParseJSONResults,
            parse_json_results: ParseJSONResultsPlugin.create(),
        };
    }

    fn transformQuery(allocator: std.mem.Allocator, args: PluginTransformQueryArgs): OperationNode! {
        switch (_.kind) {
            .Noop => return args.node,
            .CamelCase => return try _.camel_case.transformQuery(allocator, args),
            .WithSchema => return try _.with_schema.transformQuery(allocator, args),
            .DeduplicateJoins => return try _.deduplicate_joins.transformQuery(allocator, args),
            .HandleEmptyInLists => return try _.handle_empty_in_lists.transformQuery(allocator, args),
            .SafeNullComparison => return try _.safe_null_comparison.transformQuery(allocator, args),
            .ParseJSONResults => return args.node,
        }
    }

    fn transformResult(allocator: std.mem.Allocator, args: PluginTransformResultArgs): QueryResult! {
        switch (_.kind) {
            .Noop => return args.result,
            .CamelCase => return try _.camel_case.transformResult(allocator, args),
            .WithSchema => return args.result,
            .DeduplicateJoins => return args.result,
            .HandleEmptyInLists => return args.result,
            .SafeNullComparison => return args.result,
            .ParseJSONResults => return try _.parse_json_results.transformResult(allocator, args),
        }
    }
}

pub struct PluginPipeline {
    plugins: []const KyselyPlugin = [],

    static fn empty(): PluginPipeline {
        return PluginPipeline{ plugins: [] };
    }

    static fn create(plugins: []const KyselyPlugin): PluginPipeline {
        return PluginPipeline{ plugins: plugins };
    }

    fn withPlugin(allocator: std.mem.Allocator, plugin: KyselyPlugin): PluginPipeline! {
        let out = try unsafe { allocator.alloc(KyselyPlugin, _.plugins.len + 1) };
        let i: usize = 0;
        while (i < _.plugins.len) : (i += 1) {
            out[i] = _.plugins[i];
        }
        out[_.plugins.len] = plugin;
        return PluginPipeline{ plugins: out };
    }

    fn transformQuery(allocator: std.mem.Allocator, node: OperationNode, query_id: QueryId): OperationNode! {
        let cur = node;
        let i: usize = 0;
        while (i < _.plugins.len) : (i += 1) {
            cur = try _.plugins[i].transformQuery(allocator, PluginTransformQueryArgs.create(cur, query_id));
        }
        return cur;
    }

    fn transformResult(allocator: std.mem.Allocator, result: QueryResult, query_id: QueryId): QueryResult! {
        let cur = result;
        let i: usize = 0;
        while (i < _.plugins.len) : (i += 1) {
            cur = try _.plugins[i].transformResult(allocator, PluginTransformResultArgs.create(cur, query_id));
        }
        return cur;
    }
}
