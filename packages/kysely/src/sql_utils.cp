// Utility modules for kysely: SQL pretty-printing, parameter interpolation for debug logging,
// query fingerprinting, SqlRow/SqlField object utilities, ConnectionMutex, LogOnce,
// RandomString generator, QueryFinalizer, and StreamChunk iterator.
// Mirrors upstream kysely/dist/util/* and kysely/dist/query-finalizer.js.

import { strEq, eqIgnoreCase, isSpace, toUpperByte, toLowerByte, trim } from "cap:ascii";
import {
    SqlValue,
    SqlField,
    SqlRow,
    QueryResult,
} from "./operation_nodes_core.cp";
import {
    OperationNode,
    OperationNodeVisitor,
} from "./node_visitor.cp";
import {
    QueryId,
    CompiledQuery,
} from "./query_compiler.cp";
import { Dialect } from "./dialects.cp";
const std = @import("std");

import { OwnedBytes } from "cap:col";

// ============================================================================
// Random String & Deterministic Token Generator (dist/util/random-string.js)
// ============================================================================

const RANDOM_CHARS: string = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789";

let g_prng_state: u64 = 0x9E3779B97F4A7C15;

fn nextPrngU64(): u64 {
    let x = g_prng_state;
    x ^= x >> 12;
    x ^= x << 25;
    x ^= x >> 27;
    g_prng_state = x;
    return x *% 2685821657736338717;
}

/// Generates a pseudo-random alphanumeric string of `length` characters (matching Kysely's `randomString`).
pub fn randomString(allocator: std.mem.Allocator, length: usize): string! {
    let buf = try unsafe { allocator.alloc(u8, length) };
    let i: usize = 0;
    while (i < length) : (i += 1) {
        const idx: usize = usize(nextPrngU64() % u64(RANDOM_CHARS.len));
        buf[i] = RANDOM_CHARS[idx];
    }
    return buf;
}

/// Seeds the internal PRNG for reproducible query IDs / random tokens in tests.
pub fn seedRandomString(seed: u64) {
    g_prng_state = if (seed == 0) 0x9E3779B97F4A7C15 else seed;
}

// ============================================================================
// ConnectionMutex (dist/driver/connection-mutex.js)
// ============================================================================

pub err MutexError {
    AlreadyLocked,
    NotLocked,
}

pub struct ConnectionMutex {
    locked: bool = false,
    acquire_count: u64 = 0,
    release_count: u64 = 0,

    static fn create(): ConnectionMutex {
        return ConnectionMutex{};
    }

    fn isLocked(): bool {
        return _.locked;
    }

    fn lock(*_)! {
        if (_.locked) return err.AlreadyLocked;
        _.locked = true;
        _.acquire_count += 1;
    }

    fn unlock(*_)! {
        if (!_.locked) return err.NotLocked;
        _.locked = false;
        _.release_count += 1;
    }
}

// ============================================================================
// LogOnce (dist/util/log-once.js)
// ============================================================================

pub struct LogOnceTracker {
    allocator: std.mem.Allocator,
    seen: std.ArrayListUnmanaged(string) = .empty,

    static fn init(allocator: std.mem.Allocator): LogOnceTracker {
        return LogOnceTracker{ allocator: allocator };
    }

    fn deinit(*_) {
        _.seen.deinit(_.allocator);
    }

    /// Returns `true` the first time `message` is seen, and `false` on subsequent calls.
    fn shouldLog(*_, message: string): bool! {
        let i: usize = 0;
        while (i < _.seen.items.len) : (i += 1) {
            if (strEq(_.seen.items[i], message)) return false;
        }
        try _.seen.append(_.allocator, try unsafe { _.allocator.dupe(u8, message) });
        return true;
    }

    fn count(): usize {
        return _.seen.items.len;
    }

    fn clear(*_) {
        _.seen.clearRetainingCapacity();
    }
}

// ============================================================================
// SqlRow / SqlField Object Utilities (dist/util/object-utils.js)
// ============================================================================

/// Returns a new `SqlRow` containing only fields whose keys are in `keys`.
pub fn pickRowFields(allocator: std.mem.Allocator, row: SqlRow, keys: []const string): SqlRow! {
    let out: std.ArrayListUnmanaged(SqlField) = .empty;
    let i: usize = 0;
    while (i < row.fields.len) : (i += 1) {
        let matched = false;
        let k: usize = 0;
        while (k < keys.len) : (k += 1) {
            if (strEq(row.fields[i].key, keys[k])) {
                matched = true;
                break;
            }
        }
        if (matched) {
            try out.append(allocator, SqlField{
                key: try unsafe { allocator.dupe(u8, row.fields[i].key) },
                value: try row.fields[i].value.clone(allocator),
            });
        }
    }
    return SqlRow.fromFields(try out.toOwnedSlice(allocator));
}

/// Returns a new `SqlRow` omitting any fields whose keys are in `keys`.
pub fn omitRowFields(allocator: std.mem.Allocator, row: SqlRow, keys: []const string): SqlRow! {
    let out: std.ArrayListUnmanaged(SqlField) = .empty;
    let i: usize = 0;
    while (i < row.fields.len) : (i += 1) {
        let excluded = false;
        let k: usize = 0;
        while (k < keys.len) : (k += 1) {
            if (strEq(row.fields[i].key, keys[k])) {
                excluded = true;
                break;
            }
        }
        if (!excluded) {
            try out.append(allocator, SqlField{
                key: try unsafe { allocator.dupe(u8, row.fields[i].key) },
                value: try row.fields[i].value.clone(allocator),
            });
        }
    }
    return SqlRow.fromFields(try out.toOwnedSlice(allocator));
}

/// Merges two `SqlRow` objects, with fields from `overlay` overriding matching keys in `base`.
pub fn mergeRows(allocator: std.mem.Allocator, base: SqlRow, overlay: SqlRow): SqlRow! {
    let out: std.ArrayListUnmanaged(SqlField) = .empty;
    let i: usize = 0;
    while (i < base.fields.len) : (i += 1) {
        if (!overlay.has(base.fields[i].key)) {
            try out.append(allocator, SqlField{
                key: try unsafe { allocator.dupe(u8, base.fields[i].key) },
                value: try base.fields[i].value.clone(allocator),
            });
        }
    }
    let j: usize = 0;
    while (j < overlay.fields.len) : (j += 1) {
        try out.append(allocator, SqlField{
            key: try unsafe { allocator.dupe(u8, overlay.fields[j].key) },
            value: try overlay.fields[j].value.clone(allocator),
        });
    }
    return SqlRow.fromFields(try out.toOwnedSlice(allocator));
}

/// Checks deep structural equality of two `SqlRow` values.
pub fn rowsEqual(a: SqlRow, b: SqlRow): bool {
    if (a.fields.len != b.fields.len) return false;
    let i: usize = 0;
    while (i < a.fields.len) : (i += 1) {
        if (!strEq(a.fields[i].key, b.fields[i].key)) return false;
        if (!a.fields[i].value.equals(b.fields[i].value)) return false;
    }
    return true;
}

/// Extracts all field names from a `SqlRow`.
pub fn rowKeys(allocator: std.mem.Allocator, row: SqlRow): ([]const string)! {
    let out = try unsafe { allocator.alloc(string, row.fields.len) };
    let i: usize = 0;
    while (i < row.fields.len) : (i += 1) {
        out[i] = try unsafe { allocator.dupe(u8, row.fields[i].key) };
    }
    return out;
}

/// Extracts all field values from a `SqlRow`.
pub fn rowValues(allocator: std.mem.Allocator, row: SqlRow): ([]const SqlValue)! {
    let out = try unsafe { allocator.alloc(SqlValue, row.fields.len) };
    let i: usize = 0;
    while (i < row.fields.len) : (i += 1) {
        out[i] = try row.fields[i].value.clone(allocator);
    }
    return out;
}

/// Groups a slice of `SqlRow` by a string column value, returning matching rows for `target_val`.
pub fn filterRowsByField(
    allocator: std.mem.Allocator,
    rows: []const SqlRow,
    field_name: string,
    target_val: SqlValue,
): ([]const SqlRow)! {
    let out: std.ArrayListUnmanaged(SqlRow) = .empty;
    let i: usize = 0;
    while (i < rows.len) : (i += 1) {
        if (v := rows[i].get(field_name)) {
            if (v.equals(target_val)) {
                try out.append(allocator, try rows[i].clone(allocator));
            }
        }
    }
    return try out.toOwnedSlice(allocator);
}

// ============================================================================
// Parameter Interpolation (Debug / Logging / Explain Helper)
// ============================================================================

/// Replaces `$1`, `?`, and `@1` parameter placeholders in a `CompiledQuery` with formatted SQL literals.
/// Intended strictly for logging, debugging, and diagnostics (never for untrusted execution).
pub fn interpolateCompiledQuery(allocator: std.mem.Allocator, compiled: CompiledQuery): string! {
    let out: std.ArrayListUnmanaged(u8) = .empty;
    const sql_s = compiled.sql;
    let in_single_quote = false;
    let in_double_quote = false;
    let param_cursor: usize = 0;
    let i: usize = 0;

    while (i < sql_s.len) : (i += 1) {
        const ch = sql_s[i];
        if (ch == '\'' && !in_double_quote) {
            in_single_quote = !in_single_quote;
            try out.append(allocator, ch);
            continue;
        }
        if (ch == '"' && !in_single_quote) {
            in_double_quote = !in_double_quote;
            try out.append(allocator, ch);
            continue;
        }
        if (!in_single_quote && !in_double_quote) {
            if (ch == '?' && param_cursor < compiled.parameters.len) {
                const lit = try compiled.parameters[param_cursor].formatLiteral(allocator);
                try out.appendSlice(allocator, lit);
                param_cursor += 1;
                continue;
            }
            if ((ch == '$' || ch == '@') && i + 1 < sql_s.len && sql_s[i + 1] >= '0' && sql_s[i + 1] <= '9') {
                let end_d = i + 1;
                let num: usize = 0;
                while (end_d < sql_s.len && sql_s[end_d] >= '0' && sql_s[end_d] <= '9') : (end_d += 1) {
                    num = num * 10 + usize(sql_s[end_d] - '0');
                }
                if (num >= 1 && num <= compiled.parameters.len) {
                    const lit = try compiled.parameters[num - 1].formatLiteral(allocator);
                    try out.appendSlice(allocator, lit);
                    i = end_d - 1;
                    continue;
                }
            }
        }
        try out.append(allocator, ch);
    }

    return try out.toOwnedSlice(allocator);
}

// ============================================================================
// SQL Pretty-Printer & Clause Formatter
// ============================================================================

pub struct SqlFormatOptions {
    uppercase_keywords: bool = false,
    newline_before_clauses: bool = true,
    indent: string = "  ",
}

const MAJOR_CLAUSES: [13]string = [
    "select ",
    "from ",
    "where ",
    "inner join ",
    "left join ",
    "right join ",
    "full join ",
    "cross join ",
    "group by ",
    "having ",
    "order by ",
    "limit ",
    "offset ",
];

fn startsWithIgnoreCase(hay: string, pos: usize, needle: string): bool {
    if (pos + needle.len > hay.len) return false;
    let i: usize = 0;
    while (i < needle.len) : (i += 1) {
        if (toLowerByte(hay[pos + i]) != toLowerByte(needle[i])) return false;
    }
    return true;
}

/// Formats a compiled SQL string with readable line breaks before major clauses and optional keyword casing.
pub fn formatSqlPretty(
    allocator: std.mem.Allocator,
    sql_text: string,
    opts: SqlFormatOptions,
): string! {
    let out = OwnedBytes.init(allocator);
    let in_quote = false;
    let paren_depth: usize = 0;
    let i: usize = 0;

    while (i < sql_text.len) : (i += 1) {
        const ch = sql_text[i];
        if (ch == '\'') {
            in_quote = !in_quote;
            try out.appendByte(ch);
            continue;
        }
        if (!in_quote) {
            if (ch == '(') paren_depth += 1;
            if (ch == ')' && paren_depth > 0) paren_depth -= 1;

            if (paren_depth == 0 && opts.newline_before_clauses && (i == 0 || sql_text[i - 1] == ' ')) {
                let matched_len: usize = 0;
                let c_idx: usize = 0;
                while (c_idx < MAJOR_CLAUSES.len) : (c_idx += 1) {
                    const clause = MAJOR_CLAUSES[c_idx];
                    if (startsWithIgnoreCase(sql_text, i, clause)) {
                        matched_len = clause.len;
                        break;
                    }
                }
                if (matched_len > 0) {
                    if (out.items.len > 0 && out.items[out.items.len - 1] == ' ') {
                        out.items.len -= 1;
                    }
                    if (out.items.len > 0) {
                        try out.appendByte('\n');
                    }
                    let k: usize = 0;
                    while (k < matched_len) : (k += 1) {
                        const c_ch = sql_text[i + k];
                        try out.appendByte(if (opts.uppercase_keywords) toUpperByte(c_ch) else c_ch);
                    }
                    i += matched_len - 1;
                    continue;
                }
            }
        }
        try out.appendByte(ch);
    }

    return try out.toOwnedSlice();
}

// ============================================================================
// SQL Query Fingerprinting & Parameter Normalization
// ============================================================================

/// Normalizes a compiled SQL string into a canonical fingerprint by collapsing whitespace
/// and replacing `$N` / `@N` placeholders with `?`.
pub fn normalizeQueryFingerprint(allocator: std.mem.Allocator, sql_text: string): string! {
    let out = OwnedBytes.init(allocator);
    let in_single = false;
    let prev_space = false;
    let i: usize = 0;

    while (i < sql_text.len) : (i += 1) {
        const ch = sql_text[i];
        if (ch == '\'') {
            if (!in_single) {
                try out.appendByte('?');
            }
            in_single = !in_single;
            prev_space = false;
            continue;
        }
        if (in_single) continue;

        if (isSpace(ch)) {
            if (!prev_space && out.items.len > 0) {
                try out.appendByte(' ');
                prev_space = true;
            }
            continue;
        }
        prev_space = false;

        if ((ch == '$' || ch == '@') && i + 1 < sql_text.len && sql_text[i + 1] >= '0' && sql_text[i + 1] <= '9') {
            try out.appendByte('?');
            while (i + 1 < sql_text.len && sql_text[i + 1] >= '0' && sql_text[i + 1] <= '9') : (i += 1) {}
            continue;
        }
        try out.appendByte(toLowerByte(ch));
    }

    if (out.items.len > 0 && out.items[out.items.len - 1] == ' ') {
        out.items.len -= 1;
    }
    return try out.toOwnedSlice();
}

// ============================================================================
// QueryFinalizer & StreamChunk (dist/query-finalizer.js & streamable.js)
// ============================================================================

pub struct QueryFinalizer {
    allocator: std.mem.Allocator,
    dialect: Dialect,
    node: OperationNode,

    static fn create(allocator: std.mem.Allocator, dialect: Dialect, node: OperationNode): QueryFinalizer {
        return QueryFinalizer{
            allocator: allocator,
            dialect: dialect,
            node: node,
        };
    }

    fn compile(): CompiledQuery! {
        return try _.dialect.compile(_.allocator, _.node);
    }

    fn toOperationNode(): OperationNode {
        return _.node;
    }

    fn prettySql(opts: SqlFormatOptions): string! {
        const compiled = try _.compile();
        return try formatSqlPretty(_.allocator, compiled.sql, opts);
    }

    fn interpolatedSql(): string! {
        const compiled = try _.compile();
        return try interpolateCompiledQuery(_.allocator, compiled);
    }
}

/// Chunked cursor over a `QueryResult` emulating Kysely's `stream(chunkSize)` async iterator.
pub struct ResultStreamCursor {
    rows: []const SqlRow,
    chunk_size: usize,
    offset: usize = 0,

    static fn create(result: QueryResult, chunk_size: usize): ResultStreamCursor {
        return ResultStreamCursor{
            rows: result.rows,
            chunk_size: if (chunk_size == 0) 1 else chunk_size,
            offset: 0,
        };
    }

    fn hasNext(): bool {
        return _.offset < _.rows.len;
    }

    fn nextChunk(*_): ([]const SqlRow)? {
        if (_.offset >= _.rows.len) return null;
        const end = if (_.offset + _.chunk_size < _.rows.len) _.offset + _.chunk_size else _.rows.len;
        const slice = _.rows[_.offset..end];
        _.offset = end;
        return slice;
    }

    fn reset(*_) {
        _.offset = 0;
    }

    fn remaining(): usize {
        if (_.offset >= _.rows.len) return 0;
        return _.rows.len - _.offset;
    }
}

/// Extracts all referenced table and column names from any `OperationNode` using `OperationNodeVisitor`.
pub struct QueryMetadataSummary {
    tables: []const string = [],
    columns: []const string = [],
    node_count: usize = 0,
    join_count: usize = 0,
    value_count: usize = 0,
}

pub fn summarizeOperationNode(allocator: std.mem.Allocator, node: OperationNode): QueryMetadataSummary! {
    let visitor = OperationNodeVisitor.init(allocator);
    defer visitor.deinit();
    try visitor.visitNode(node);

    let tables = try unsafe { allocator.alloc(string, visitor.tables.items.len) };
    let i: usize = 0;
    while (i < visitor.tables.items.len) : (i += 1) {
        tables[i] = try unsafe { allocator.dupe(u8, visitor.tables.items[i]) };
    }
    let columns = try unsafe { allocator.alloc(string, visitor.columns.items.len) };
    let j: usize = 0;
    while (j < visitor.columns.items.len) : (j += 1) {
        columns[j] = try unsafe { allocator.dupe(u8, visitor.columns.items[j]) };
    }

    return QueryMetadataSummary{
        tables: tables,
        columns: columns,
        node_count: visitor.stats.nodes_visited,
        join_count: visitor.stats.join_count,
        value_count: visitor.stats.value_count,
    };
}
