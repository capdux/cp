// SQL DDL Formatter, Comment Stripper, Minifier, Parenthesis Validator,
// and Statement Inspection Utilities.
const std = @import("std");
import {
    SqlBuilder,
    trimSpaces,
    isAsciiSpace,
} from "./types.cp";
import { splitSqlStatements } from "./sql_parser.cp";

/// Strips `--` line comments and `/* ... */` block comments from SQL while preserving
/// string literals (`'...'`) and quoted identifiers (`"..."`, `` `...` ``).
pub fn stripSqlComments(allocator: std.mem.Allocator, sql: []const u8): ![]u8 {
    let sb = SqlBuilder.init();
    errdefer sb.deinit(allocator);

    let i: usize = 0;
    let in_single = false;
    let in_double = false;
    let in_backtick = false;

    while (i < sql.len) {
        const c = sql[i];
        if (in_single) {
            try sb.appendByte(allocator, c);
            if (c == '\'') {
                if (i + 1 < sql.len and sql[i + 1] == '\'') {
                    try sb.appendByte(allocator, '\'');
                    i += 2;
                    continue;
                }
                in_single = false;
            }
            i += 1;
            continue;
        }
        if (in_double) {
            try sb.appendByte(allocator, c);
            if (c == '"') in_double = false;
            i += 1;
            continue;
        }
        if (in_backtick) {
            try sb.appendByte(allocator, c);
            if (c == '`') in_backtick = false;
            i += 1;
            continue;
        }
        if (c == '-' and i + 1 < sql.len and sql[i + 1] == '-') {
            i += 2;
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
        }
        try sb.appendByte(allocator, c);
        i += 1;
    }

    return try sb.toOwnedSlice(allocator);
}

/// Minifies SQL by stripping comments and collapsing consecutive whitespace outside quotes.
pub fn minifySql(allocator: std.mem.Allocator, sql: []const u8): ![]u8 {
    const no_comments = try stripSqlComments(allocator, sql);
    defer { unsafe { allocator.free(no_comments); } }

    let sb = SqlBuilder.init();
    errdefer sb.deinit(allocator);

    let in_single = false;
    let in_double = false;
    let in_backtick = false;
    let last_was_space = true;

    let i: usize = 0;
    while (i < no_comments.len) {
        const c = no_comments[i];
        if (in_single) {
            try sb.appendByte(allocator, c);
            if (c == '\'') in_single = false;
            last_was_space = false;
            i += 1;
            continue;
        }
        if (in_double) {
            try sb.appendByte(allocator, c);
            if (c == '"') in_double = false;
            last_was_space = false;
            i += 1;
            continue;
        }
        if (in_backtick) {
            try sb.appendByte(allocator, c);
            if (c == '`') in_backtick = false;
            last_was_space = false;
            i += 1;
            continue;
        }
        if (isAsciiSpace(c)) {
            if (!last_was_space) {
                try sb.appendByte(allocator, ' ');
                last_was_space = true;
            }
            i += 1;
            continue;
        }
        if (c == '\'') in_single = true;
        if (c == '"') in_double = true;
        if (c == '`') in_backtick = true;
        try sb.appendByte(allocator, c);
        last_was_space = false;
        i += 1;
    }

    const res = try sb.toOwnedSlice(allocator);
    defer { unsafe { allocator.free(res); } }
    const trimmed = trimSpaces(res);
    return try unsafe { allocator.dupe(u8, trimmed) };
}

/// Validates that parentheses and quotes are balanced across a SQL script.
pub fn validateSqlSyntaxBalance(sql: []const u8): bool {
    let depth: i32 = 0;
    let in_single = false;
    let in_double = false;
    let in_backtick = false;
    let i: usize = 0;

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
        if (c == '\'') {
            in_single = true;
        } else if (c == '"') {
            in_double = true;
        } else if (c == '`') {
            in_backtick = true;
        } else if (c == '(') {
            depth += 1;
        } else if (c == ')') {
            depth -= 1;
            if (depth < 0) return false;
        }
        i += 1;
    }

    return !in_single and !in_double and !in_backtick and depth == 0;
}

/// Counts the number of top-level SQL statements in a script.
pub fn countSqlStatements(allocator: std.mem.Allocator, sql: []const u8): !usize {
    let stmts = try splitSqlStatements(allocator, sql);
    defer stmts.deinit(allocator);
    return stmts.items.len;
}

/// Indents every non-empty line in a SQL block by `spaces` spaces.
pub fn indentSqlBlock(allocator: std.mem.Allocator, sql: []const u8, spaces: usize): ![]u8 {
    let sb = SqlBuilder.init();
    errdefer sb.deinit(allocator);

    let start: usize = 0;
    while (start <= sql.len) {
        const nl = std.mem.indexOfScalarPos(u8, sql, start, '\n') orelse sql.len;
        const line = sql[start..nl];
        if (line.len > 0) {
            let k: usize = 0;
            while (k < spaces) {
                try sb.appendByte(allocator, ' ');
                k += 1;
            }
            try sb.append(allocator, line);
        }
        if (nl < sql.len) {
            try sb.appendByte(allocator, '\n');
            start = nl + 1;
        } else {
            break;
        }
    }
    return try sb.toOwnedSlice(allocator);
}
