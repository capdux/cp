// Lightweight SQL DDL Lexer, Statement Classifier, and View Definition Normalizer.
// Used across introspection, snapshot diffing, and migration file inspection.
const std = @import("std");
import {
    SqlBuilder,
    trimSpaces,
    eqlIgnoreCase,
    startsWithIgnoreCase,
    isAsciiAlpha,
    isAsciiDigit,
    isAsciiAlnum,
    isAsciiSpace,
} from "./types.cp";

// ============================================================================
// SQL Lexer & Token Model
// ============================================================================

pub enum SqlTokenKind {
    identifier,
    quoted_ident,
    string_literal,
    number,
    lparen,
    rparen,
    comma,
    semicolon,
    dot,
    operator,
    eof,
}

pub struct SqlToken {
    pub kind: SqlTokenKind = .eof,
    pub text: []const u8 = "",
    pub offset: usize = 0,
}

/// Tokenizes a SQL DDL string into a list of `SqlToken`s (skipping `--` line comments
/// and `/* ... */` block comments).
pub fn tokenizeSql(allocator: std.mem.Allocator, sql: []const u8): !std.ArrayListUnmanaged(SqlToken) {
    let tokens = std.ArrayListUnmanaged(SqlToken).empty;
    errdefer tokens.deinit(allocator);

    let i: usize = 0;
    while (i < sql.len) {
        const c = sql[i];
        if (isAsciiSpace(c)) {
            i += 1;
            continue;
        }
        // Single-line comment `-- ...`
        if (c == '-' and i + 1 < sql.len and sql[i + 1] == '-') {
            i += 2;
            while (i < sql.len and sql[i] != '\n') i += 1;
            continue;
        }
        // Block comment `/* ... */`
        if (c == '/' and i + 1 < sql.len and sql[i + 1] == '*') {
            i += 2;
            while (i + 1 < sql.len and !(sql[i] == '*' and sql[i + 1] == '/')) i += 1;
            if (i + 1 < sql.len) i += 2;
            continue;
        }
        // Single-quoted string literal `'...'` (with `''` escape)
        if (c == '\'') {
            const start = i;
            i += 1;
            while (i < sql.len) {
                if (sql[i] == '\'') {
                    if (i + 1 < sql.len and sql[i + 1] == '\'') {
                        i += 2;
                        continue;
                    }
                    i += 1;
                    break;
                }
                i += 1;
            }
            try tokens.append(allocator, SqlToken{
                .kind = .string_literal,
                .text = sql[start..i],
                .offset = start,
            });
            continue;
        }
        // Double-quoted or backtick-quoted identifier
        if (c == '"' or c == '`') {
            const quote = c;
            const start = i;
            i += 1;
            while (i < sql.len) {
                if (sql[i] == quote) {
                    if (i + 1 < sql.len and sql[i + 1] == quote) {
                        i += 2;
                        continue;
                    }
                    i += 1;
                    break;
                }
                i += 1;
            }
            try tokens.append(allocator, SqlToken{
                .kind = .quoted_ident,
                .text = sql[start..i],
                .offset = start,
            });
            continue;
        }
        // Numeric literal
        if (isAsciiDigit(c)) {
            const start = i;
            while (i < sql.len and (isAsciiDigit(sql[i]) or sql[i] == '.')) i += 1;
            try tokens.append(allocator, SqlToken{
                .kind = .number,
                .text = sql[start..i],
                .offset = start,
            });
            continue;
        }
        // Unquoted identifier or keyword
        if (isAsciiAlpha(c) or c == '_') {
            const start = i;
            while (i < sql.len and (isAsciiAlnum(sql[i]) or sql[i] == '_' or sql[i] == '$')) i += 1;
            try tokens.append(allocator, SqlToken{
                .kind = .identifier,
                .text = sql[start..i],
                .offset = start,
            });
            continue;
        }
        // Punctuation & operators
        const single = sql[i .. i + 1];
        switch (c) {
            '(' => try tokens.append(allocator, SqlToken{ .kind = .lparen, .text = single, .offset = i }),
            ')' => try tokens.append(allocator, SqlToken{ .kind = .rparen, .text = single, .offset = i }),
            ',' => try tokens.append(allocator, SqlToken{ .kind = .comma, .text = single, .offset = i }),
            ';' => try tokens.append(allocator, SqlToken{ .kind = .semicolon, .text = single, .offset = i }),
            '.' => try tokens.append(allocator, SqlToken{ .kind = .dot, .text = single, .offset = i }),
            else => {
                // Handle two-char operators like `::`, `!=`, `<>`, `<=`, `>=`, `||`
                let end = i + 1;
                if (i + 1 < sql.len) {
                    const n = sql[i + 1];
                    if ((c == ':' and n == ':') or
                        (c == '!' and n == '=') or
                        (c == '<' and (n == '>' or n == '=')) or
                        (c == '>' and n == '=') or
                        (c == '|' and n == '|'))
                    {
                        end = i + 2;
                    }
                }
                try tokens.append(allocator, SqlToken{
                    .kind = .operator,
                    .text = sql[i..end],
                    .offset = i,
                });
                i = end;
                continue;
            },
        }
        i += 1;
    }

    return tokens;
}

// ============================================================================
// SQL Normalization & Statement Splitting
// ============================================================================

/// Normalizes a SQL view definition by stripping comments, collapsing whitespace,
/// and trimming trailing semicolons so equivalent definitions compare equal.
pub fn normalizeSqlDefinition(allocator: std.mem.Allocator, sql: []const u8): ![]u8 {
    let tokens = try tokenizeSql(allocator, sql);
    defer tokens.deinit(allocator);

    let sb = SqlBuilder.init();
    errdefer sb.deinit(allocator);

    let i: usize = 0;
    while (i < tokens.items.len) {
        const tok = tokens.items[i];
        if (tok.kind == .semicolon and i + 1 == tokens.items.len) break;
        if (sb.len() > 0) {
            const prev = tokens.items[i - 1];
            const no_space = tok.kind == .rparen or tok.kind == .comma or tok.kind == .dot or
                prev.kind == .lparen or prev.kind == .dot or
                std.mem.eql(u8, tok.text, "::") or std.mem.eql(u8, prev.text, "::");
            if (!no_space) {
                try sb.appendByte(allocator, ' ');
            }
        }
        try sb.append(allocator, tok.text);
        i += 1;
    }
    return try sb.toOwnedSlice(allocator);
}

/// Splits a multi-statement SQL script on top-level semicolons (ignoring semicolons inside
/// string literals, comments, or parenthesized expressions).
pub fn splitSqlStatements(
    allocator: std.mem.Allocator,
    sql: []const u8,
): !std.ArrayListUnmanaged([]const u8) {
    let out = std.ArrayListUnmanaged([]const u8).empty;
    errdefer out.deinit(allocator);

    let start: usize = 0;
    let i: usize = 0;
    let in_single = false;
    let in_double = false;
    let in_backtick = false;
    let paren_depth: i32 = 0;

    while (i < sql.len) {
        const c = sql[i];
        if (in_single) {
            if (c == '\'') {
                if (i + 1 < sql.len and sql[i + 1] == '\'') {
                    i += 2;
                    continue;
                }
                in_single = false;
            }
            i += 1;
            continue;
        }
        if (in_double) {
            if (c == '"') in_double = false;
            i += 1;
            continue;
        }
        if (in_backtick) {
            if (c == '`') in_backtick = false;
            i += 1;
            continue;
        }
        if (c == '-' and i + 1 < sql.len and sql[i + 1] == '-') {
            while (i < sql.len and sql[i] != '\n') i += 1;
            continue;
        }
        if (c == '/' and i + 1 < sql.len and sql[i + 1] == '*') {
            i += 2;
            while (i + 1 < sql.len and !(sql[i] == '*' and sql[i + 1] == '/')) i += 1;
            if (i + 1 < sql.len) i += 2;
            continue;
        }
        if (c == '\'') {
            in_single = true;
        } else if (c == '"') {
            in_double = true;
        } else if (c == '`') {
            in_backtick = true;
        } else if (c == '(') {
            paren_depth += 1;
        } else if (c == ')') {
            if (paren_depth > 0) paren_depth -= 1;
        } else if (c == ';' and paren_depth == 0) {
            const chunk = trimSpaces(sql[start .. i + 1]);
            if (chunk.len > 0) try out.append(allocator, chunk);
            start = i + 1;
        }
        i += 1;
    }
    if (start < sql.len) {
        const tail = trimSpaces(sql[start..]);
        if (tail.len > 0) try out.append(allocator, tail);
    }
    return out;
}

/// Classifies the high-level DDL statement category from its leading SQL keywords.
pub enum DdlCategory {
    create_table,
    alter_table,
    drop_table,
    create_index,
    drop_index,
    create_view,
    drop_view,
    create_type,
    alter_type,
    drop_type,
    create_schema,
    drop_schema,
    create_policy,
    drop_policy,
    pragma,
    dml,
    other,

    pub fn asStr(): []const u8 {
        return switch (_) {
            .create_table => "CREATE TABLE",
            .alter_table => "ALTER TABLE",
            .drop_table => "DROP TABLE",
            .create_index => "CREATE INDEX",
            .drop_index => "DROP INDEX",
            .create_view => "CREATE VIEW",
            .drop_view => "DROP VIEW",
            .create_type => "CREATE TYPE",
            .alter_type => "ALTER TYPE",
            .drop_type => "DROP TYPE",
            .create_schema => "CREATE SCHEMA",
            .drop_schema => "DROP SCHEMA",
            .create_policy => "CREATE POLICY",
            .drop_policy => "DROP POLICY",
            .pragma => "PRAGMA",
            .dml => "DML",
            .other => "OTHER",
        };
    }
}

/// Classifies a SQL statement into its `DdlCategory`.
pub fn classifySqlStatement(sql: []const u8): DdlCategory {
    const t = trimSpaces(sql);
    if (startsWithIgnoreCase(t, "CREATE TABLE")) return .create_table;
    if (startsWithIgnoreCase(t, "ALTER TABLE") or startsWithIgnoreCase(t, "RENAME TABLE")) return .alter_table;
    if (startsWithIgnoreCase(t, "DROP TABLE")) return .drop_table;
    if (startsWithIgnoreCase(t, "CREATE INDEX") or startsWithIgnoreCase(t, "CREATE UNIQUE INDEX")) return .create_index;
    if (startsWithIgnoreCase(t, "DROP INDEX")) return .drop_index;
    if (startsWithIgnoreCase(t, "CREATE VIEW") or startsWithIgnoreCase(t, "CREATE MATERIALIZED VIEW") or startsWithIgnoreCase(t, "CREATE OR REPLACE")) return .create_view;
    if (startsWithIgnoreCase(t, "DROP VIEW") or startsWithIgnoreCase(t, "DROP MATERIALIZED VIEW")) return .drop_view;
    if (startsWithIgnoreCase(t, "CREATE TYPE")) return .create_type;
    if (startsWithIgnoreCase(t, "ALTER TYPE")) return .alter_type;
    if (startsWithIgnoreCase(t, "DROP TYPE")) return .drop_type;
    if (startsWithIgnoreCase(t, "CREATE SCHEMA")) return .create_schema;
    if (startsWithIgnoreCase(t, "DROP SCHEMA")) return .drop_schema;
    if (startsWithIgnoreCase(t, "CREATE POLICY")) return .create_policy;
    if (startsWithIgnoreCase(t, "DROP POLICY")) return .drop_policy;
    if (startsWithIgnoreCase(t, "PRAGMA")) return .pragma;
    if (startsWithIgnoreCase(t, "SELECT") or startsWithIgnoreCase(t, "INSERT") or
        startsWithIgnoreCase(t, "UPDATE") or startsWithIgnoreCase(t, "DELETE"))
    {
        return .dml;
    }
    return .other;
}
