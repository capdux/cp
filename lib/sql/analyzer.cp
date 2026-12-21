// Source: cp/lib/sql_ast/analyzer.cp (SQL Fingerprint Normalization, Table Extraction & Read-Only Guard)

const std = @import("std");
import { OwnedBytes, ManagedVec } from "cap:col";
import { SqlError, SqlTokenKind, SqlToken, tokenizeSql, eqIgnoreCase } from "./lexer.cp";
import { parseSql } from "./parser.cp";

fn appendUpper(out: *OwnedBytes, s: string): !void {
    let i: usize = 0;
    while (i < s.len) {
        let c = s[i];
        if (c >= 'a' && c <= 'z') {
            c = c - 32;
        }
        out.appendByte(c) catch return SqlError.OutOfMemory;
        i += 1;
    }
}

fn appendStr(out: *OwnedBytes, s: string): !void {
    out.appendSlice(s) catch return SqlError.OutOfMemory;
}

fn needsSpaceBetween(prev: SqlToken, curr: SqlToken): bool {
    if (curr.kind == SqlTokenKind.Comma || curr.kind == SqlTokenKind.Semicolon || curr.kind == SqlTokenKind.RParen || curr.kind == SqlTokenKind.Dot) {
        return false;
    }
    if (prev.kind == SqlTokenKind.LParen || prev.kind == SqlTokenKind.Dot) {
        return false;
    }
    if (prev.kind == SqlTokenKind.Operator && std.mem.eql(u8, prev.lexeme, "::")) {
        return false;
    }
    if (curr.kind == SqlTokenKind.Operator && std.mem.eql(u8, curr.lexeme, "::")) {
        return false;
    }
    if (curr.kind == SqlTokenKind.LParen && (prev.kind == SqlTokenKind.Identifier || prev.kind == SqlTokenKind.QuotedIdentifier)) {
        return false;
    }
    return true;
}

pub fn normalizeSqlFingerprint(alloc: std.mem.Allocator, sql: string): !string {
    const tokens = try tokenizeSql(alloc, sql);
    defer unsafe { alloc.free(tokens); }

    let out = OwnedBytes.init(alloc);
    errdefer out.deinit();

    let has_prev = false;
    let prev = SqlToken{ .kind = SqlTokenKind.Eof, .lexeme = "", .line = 0, .col = 0 };

    let i: usize = 0;
    while (i < tokens.len) {
        const tok = tokens[i];
        if (tok.kind == SqlTokenKind.Eof) {
            break;
        }

        if (has_prev && needsSpaceBetween(prev, tok)) {
            out.appendByte(' ') catch return SqlError.OutOfMemory;
        }

        if (tok.kind == SqlTokenKind.StringLiteral || tok.kind == SqlTokenKind.NumberLiteral || tok.kind == SqlTokenKind.Placeholder) {
            out.appendByte('?') catch return SqlError.OutOfMemory;
        } else if (tok.kind == SqlTokenKind.Keyword) {
            try appendUpper(&out, tok.lexeme);
        } else {
            try appendStr(&out, tok.lexeme);
        }

        prev = tok;
        has_prev = true;
        i += 1;
    }

    return out.toOwnedSlice() catch return SqlError.OutOfMemory;
}

fn addUniqueTable(list: *ManagedVec<string>, name: string): !void {
    let i: usize = 0;
    while (i < list.items.len) {
        if (std.mem.eql(u8, list.items[i], name)) {
            return;
        }
        i += 1;
    }
    list.push(name) catch return SqlError.OutOfMemory;
}

pub fn extractTableNames(alloc: std.mem.Allocator, sql: string): ![]string {
    let stmt = try parseSql(alloc, sql);
    defer stmt.deinit(alloc);

    let tables = ManagedVec<string>.init(alloc);
    errdefer tables.deinit();

    if (sel := stmt.select_stmt) {
        if (ft := sel.from_table) {
            try addUniqueTable(&tables, ft);
        }
        let i: usize = 0;
        while (i < sel.joins.len) {
            try addUniqueTable(&tables, sel.joins[i].table_name);
            i += 1;
        }
    } else if (ins := stmt.insert_stmt) {
        try addUniqueTable(&tables, ins.table_name);
    } else if (upd := stmt.update_stmt) {
        try addUniqueTable(&tables, upd.table_name);
    } else if (del := stmt.delete_stmt) {
        try addUniqueTable(&tables, del.table_name);
    } else if (ct := stmt.create_table_stmt) {
        try addUniqueTable(&tables, ct.table_name);
    }

    const slice = unsafe { alloc.alloc(string, tables.items.len) } catch return SqlError.OutOfMemory;
    if (tables.items.len > 0) {
        @memcpy(slice, tables.items);
    }
    tables.deinit();
    return slice;
}

pub fn isReadOnlyQuery(sql: string): bool {
    let i: usize = 0;
    let first_word_checked = false;
    let saw_semicolon = false;

    while (i < sql.len) {
        const c = sql[i];

        if (c == ' ' || c == '\t' || c == '\n' || c == '\r') {
            i += 1;
            continue;
        }

        if (c == '-' && i + 1 < sql.len && sql[i + 1] == '-') {
            i += 2;
            while (i < sql.len && sql[i] != '\n') {
                i += 1;
            }
            continue;
        }

        if (c == '/' && i + 1 < sql.len && sql[i + 1] == '*') {
            i += 2;
            let closed = false;
            while (i + 1 < sql.len) {
                if (sql[i] == '*' && sql[i + 1] == '/') {
                    i += 2;
                    closed = true;
                    break;
                }
                i += 1;
            }
            if (!closed) {
                return false;
            }
            continue;
        }

        if (saw_semicolon) {
            return false;
        }

        if (c == ';') {
            if (!first_word_checked) {
                return false;
            }
            saw_semicolon = true;
            i += 1;
            continue;
        }

        if (c == '\'' || c == '"' || c == '`') {
            if (!first_word_checked) {
                return false;
            }
            const quote = c;
            i += 1;
            let closed = false;
            while (i < sql.len) {
                if (sql[i] == quote) {
                    if (i + 1 < sql.len && sql[i + 1] == quote) {
                        i += 2;
                        continue;
                    }
                    i += 1;
                    closed = true;
                    break;
                }
                i += 1;
            }
            if (!closed) {
                return false;
            }
            continue;
        }

        if (!first_word_checked) {
            if ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '_') {
                const start = i;
                while (i < sql.len && ((sql[i] >= 'a' && sql[i] <= 'z') || (sql[i] >= 'A' && sql[i] <= 'Z') || (sql[i] >= '0' && sql[i] <= '9') || sql[i] == '_')) {
                    i += 1;
                }
                if (!eqIgnoreCase(sql[start..i], "SELECT")) {
                    return false;
                }
                first_word_checked = true;
                continue;
            }
            return false;
        }

        i += 1;
    }

    return first_word_checked;
}
