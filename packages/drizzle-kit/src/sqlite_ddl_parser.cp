// SQLite `CREATE TABLE` DDL Parser (for `sqlite_master.sql` introspection).
// Extracts columns, types, PRIMARY KEY, AUTOINCREMENT, NOT NULL, DEFAULT,
// GENERATED ALWAYS AS, CHECK constraints, and FOREIGN KEY definitions.
// Ported from drizzle-kit@0.31.11 (src/serializer/sqliteSerializer.ts).
const std = @import("std");
import {
    SqlBuilder,
    trimSpaces,
    stripOuterQuotes,
    eqlIgnoreCase,
    startsWithIgnoreCase,
    containsIgnoreCase,
} from "./types.cp";
import {
    SqliteColumn,
    SqliteForeignKey,
    SqlitePrimaryKey,
    SqliteCheckConstraint,
    SqliteGeneratedColumn,
    SqliteGeneratedType,
    SqliteTable,
} from "./sqlite_schema.cp";
import { normalizeSqliteType } from "./sqlite_serializer.cp";

// ============================================================================
// Top-Level SQLite CREATE TABLE Parser
// ============================================================================

/// Parses a SQLite `CREATE TABLE ... (...)` DDL string into a `SqliteTable`.
pub fn parseSqliteCreateTableDdl(allocator: std.mem.Allocator, ddl: []const u8): !SqliteTable {
    let tbl = SqliteTable.init("");
    errdefer tbl.deinit(allocator);

    const trimmed = trimSpaces(ddl);
    const lp_opt = std.mem.indexOfScalar(u8, trimmed, '(');
    const rp_opt = std.mem.lastIndexOfScalar(u8, trimmed, ')');
    if (lp_opt == null or rp_opt == null) return tbl;
    const lp = lp_opt.?;
    const rp = rp_opt.?;
    if (rp <= lp) return tbl;

    // Extract table name from header before `(`
    const header = trimSpaces(trimmed[0..lp]);
    tbl.name = extractTableNameFromHeader(header);

    // Split top-level comma-separated entries inside `(...)`
    const body = trimmed[lp + 1 .. rp];
    let items = try splitTopLevelCommas(allocator, body);
    defer items.deinit(allocator);

    let fk_idx: usize = 0;
    let chk_idx: usize = 0;
    for (raw_item of items.items) {
        const item = trimSpaces(raw_item);
        if (item.len == 0) continue;

        if (startsWithIgnoreCase(item, "PRIMARY KEY")) {
            let pk = try parseSqliteTablePk(allocator, tbl.name, item);
            try tbl.addCompositePrimaryKey(allocator, pk);
        } else if (startsWithIgnoreCase(item, "FOREIGN KEY")) {
            const fk = try parseSqliteTableFk(allocator, tbl.name, item, fk_idx);
            try tbl.addForeignKey(allocator, fk);
            fk_idx += 1;
        } else if (startsWithIgnoreCase(item, "CONSTRAINT")) {
            try parseSqliteNamedConstraint(allocator, &tbl, item, &fk_idx, &chk_idx);
        } else if (startsWithIgnoreCase(item, "CHECK")) {
            if (expr := extractFirstParenContent(item)) {
                const cname = try std.fmt.allocPrint(allocator, "{s}_check_{d}", .{ tbl.name, chk_idx });
                try tbl.addCheckConstraint(allocator, SqliteCheckConstraint.init(cname, expr));
                chk_idx += 1;
            }
        } else if (startsWithIgnoreCase(item, "UNIQUE")) {
            // Table-level UNIQUE(...) — skipped or handled via sqlite_master indexes
            continue;
        } else {
            const col = try parseSqliteColumnClause(allocator, item);
            if (col.name.len > 0) {
                try tbl.addColumn(allocator, col);
            }
        }
    }

    return tbl;
}

/// Parses an individual SQLite column definition clause like:
/// `` `id` integer PRIMARY KEY AUTOINCREMENT NOT NULL `` or
/// `` `full_name` text GENERATED ALWAYS AS (first || ' ' || last) STORED ``.
pub fn parseSqliteColumnClause(allocator: std.mem.Allocator, clause: []const u8): !SqliteColumn {
    let s = trimSpaces(clause);
    if (s.len == 0) return SqliteColumn{};

    // Read column name (quoted or bare)
    const name_tok = readFirstToken(s);
    const col_name = stripOuterQuotes(name_tok.token);
    s = trimSpaces(name_tok.rest);

    // Read column type (up to next constraint keyword or end)
    const type_tok = readSqliteTypeToken(s);
    const norm_type = if (type_tok.token.len > 0)
        try normalizeSqliteType(allocator, type_tok.token)
    else
        try allocator.dupe(u8, "text");
    const rest = trimSpaces(type_tok.rest);

    let col = SqliteColumn.init(col_name, norm_type);
    if (containsIgnoreCase(rest, "PRIMARY KEY")) {
        col.primary_key = true;
        col.not_null = true;
    }
    if (containsIgnoreCase(rest, "AUTOINCREMENT")) {
        col.autoincrement = true;
    }
    if (containsIgnoreCase(rest, "NOT NULL")) {
        col.not_null = true;
    }
    if (def_val := extractDefaultClause(rest)) {
        col.default_val = def_val;
    }
    if (gen_col := extractGeneratedClause(rest)) {
        col.generated = gen_col;
    }
    return col;
}

fn parseSqliteTablePk(allocator: std.mem.Allocator, table_name: []const u8, clause: []const u8): !SqlitePrimaryKey {
    const pk_name = try std.fmt.allocPrint(allocator, "{s}_pk", .{table_name});
    let pk = SqlitePrimaryKey.init(pk_name);
    if (inner := extractFirstParenContent(clause)) {
        let cols = try splitTopLevelCommas(allocator, inner);
        defer cols.deinit(allocator);
        for (c of cols.items) {
            const cn = stripOuterQuotes(trimSpaces(c));
            if (cn.len > 0) try pk.addColumn(allocator, cn);
        }
    }
    return pk;
}

fn parseSqliteTableFk(
    allocator: std.mem.Allocator,
    table_name: []const u8,
    clause: []const u8,
    idx: usize,
): !SqliteForeignKey {
    const fk_name = try std.fmt.allocPrint(allocator, "{s}_fk_{d}", .{ table_name, idx });
    let fk = SqliteForeignKey.init(fk_name, table_name, "");

    const ref_pos_opt = indexOfIgnoreCase(clause, "REFERENCES");
    if (ref_pos_opt == null) return fk;
    const ref_pos = ref_pos_opt.?;

    const before_ref = clause[0..ref_pos];
    const after_ref = trimSpaces(clause[ref_pos + "REFERENCES".len ..]);

    // Source columns inside FOREIGN KEY (...)
    let from_cols = std.ArrayListUnmanaged([]const u8).empty;
    defer from_cols.deinit(allocator);
    if (inner := extractFirstParenContent(before_ref)) {
        let parts = try splitTopLevelCommas(allocator, inner);
        defer parts.deinit(allocator);
        for (p of parts.items) {
            try from_cols.append(allocator, stripOuterQuotes(trimSpaces(p)));
        }
    }

    // Target table & columns inside REFERENCES `target` (...)
    const target_tok = readFirstToken(after_ref);
    fk.table_to = stripOuterQuotes(target_tok.token);
    const after_target = trimSpaces(target_tok.rest);

    let to_cols = std.ArrayListUnmanaged([]const u8).empty;
    defer to_cols.deinit(allocator);
    if (inner := extractFirstParenContent(after_target)) {
        let parts = try splitTopLevelCommas(allocator, inner);
        defer parts.deinit(allocator);
        for (p of parts.items) {
            try to_cols.append(allocator, stripOuterQuotes(trimSpaces(p)));
        }
    }

    let k: usize = 0;
    while (k < from_cols.items.len and k < to_cols.items.len) {
        try fk.addMapping(allocator, from_cols.items[k], to_cols.items[k]);
        k += 1;
    }

    fk.on_delete = extractReferentialAction(after_target, "ON DELETE");
    fk.on_update = extractReferentialAction(after_target, "ON UPDATE");
    return fk;
}

fn parseSqliteNamedConstraint(
    allocator: std.mem.Allocator,
    tbl: *SqliteTable,
    clause: []const u8,
    fk_idx: *usize,
    chk_idx: *usize,
): !void {
    const after_kw = trimSpaces(clause["CONSTRAINT".len..]);
    const name_tok = readFirstToken(after_kw);
    const cname = stripOuterQuotes(name_tok.token);
    const rest = trimSpaces(name_tok.rest);

    if (startsWithIgnoreCase(rest, "CHECK")) {
        if (expr := extractFirstParenContent(rest)) {
            try tbl.addCheckConstraint(allocator, SqliteCheckConstraint.init(cname, expr));
            chk_idx.* += 1;
        }
    } else if (startsWithIgnoreCase(rest, "FOREIGN KEY")) {
        let fk = try parseSqliteTableFk(allocator, tbl.name, rest, fk_idx.*);
        if (cname.len > 0) fk.name = cname;
        try tbl.addForeignKey(allocator, fk);
        fk_idx.* += 1;
    } else if (startsWithIgnoreCase(rest, "PRIMARY KEY")) {
        let pk = try parseSqliteTablePk(allocator, tbl.name, rest);
        if (cname.len > 0) pk.name = cname;
        try tbl.addCompositePrimaryKey(allocator, pk);
    }
}

// ============================================================================
// Parsing Utility Helpers
// ============================================================================

struct TokenRest {
    token: []const u8,
    rest: []const u8,
}

fn readFirstToken(s: []const u8): TokenRest {
    const t = trimSpaces(s);
    if (t.len == 0) return TokenRest{ .token = "", .rest = "" };
    if (t[0] == '`' or t[0] == '"' or t[0] == '[') {
        const close: u8 = if (t[0] == '[') ']' else t[0];
        let i: usize = 1;
        while (i < t.len and t[i] != close) i += 1;
        const end = if (i < t.len) i + 1 else t.len;
        return TokenRest{ .token = t[0..end], .rest = t[end..] };
    }
    let i: usize = 0;
    while (i < t.len and t[i] != ' ' and t[i] != '\t' and t[i] != '(' and t[i] != ',') i += 1;
    return TokenRest{ .token = t[0..i], .rest = t[i..] };
}

fn readSqliteTypeToken(s: []const u8): TokenRest {
    const t = trimSpaces(s);
    if (t.len == 0) return TokenRest{ .token = "", .rest = "" };
    if (startsWithIgnoreCase(t, "PRIMARY ") or
        startsWithIgnoreCase(t, "NOT ") or
        startsWithIgnoreCase(t, "DEFAULT ") or
        startsWithIgnoreCase(t, "UNIQUE") or
        startsWithIgnoreCase(t, "CHECK") or
        startsWithIgnoreCase(t, "GENERATED "))
    {
        return TokenRest{ .token = "", .rest = t };
    }
    let i: usize = 0;
    let paren: i32 = 0;
    while (i < t.len) {
        const c = t[i];
        if (c == '(') {
            paren += 1;
        } else if (c == ')') {
            if (paren > 0) paren -= 1;
            if (paren == 0) {
                i += 1;
                break;
            }
        } else if ((c == ' ' or c == '\t') and paren == 0) {
            break;
        }
        i += 1;
    }
    return TokenRest{ .token = t[0..i], .rest = t[i..] };
}

fn extractTableNameFromHeader(header: []const u8): []const u8 {
    let i: usize = header.len;
    while (i > 0 and (header[i - 1] == ' ' or header[i - 1] == '\t')) i -= 1;
    const end = i;
    while (i > 0 and header[i - 1] != ' ' and header[i - 1] != '\t' and header[i - 1] != '.') i -= 1;
    return stripOuterQuotes(header[i..end]);
}

fn extractDefaultClause(rest: []const u8): ([]const u8)? {
    const pos = indexOfIgnoreCase(rest, "DEFAULT ") orelse return null;
    const after = trimSpaces(rest[pos + "DEFAULT ".len ..]);
    if (after.len == 0) return null;
    if (after[0] == '(') {
        let depth: i32 = 0;
        let i: usize = 0;
        while (i < after.len) {
            if (after[i] == '(') depth += 1;
            if (after[i] == ')') {
                depth -= 1;
                if (depth == 0) return after[0 .. i + 1];
            }
            i += 1;
        }
        return after;
    }
    if (after[0] == '\'') {
        let i: usize = 1;
        while (i < after.len) {
            if (after[i] == '\'') {
                if (i + 1 < after.len and after[i + 1] == '\'') {
                    i += 2;
                    continue;
                }
                return after[0 .. i + 1];
            }
            i += 1;
        }
        return after;
    }
    let i: usize = 0;
    while (i < after.len and after[i] != ' ' and after[i] != '\t' and after[i] != ',') i += 1;
    return after[0..i];
}

fn extractGeneratedClause(rest: []const u8): SqliteGeneratedColumn? {
    const pos = indexOfIgnoreCase(rest, "GENERATED ALWAYS AS") orelse return null;
    const after = rest[pos + "GENERATED ALWAYS AS".len ..];
    const expr = extractFirstParenContent(after) orelse return null;
    const gen_type: SqliteGeneratedType = if (containsIgnoreCase(after, "STORED")) .stored else .virtual;
    return SqliteGeneratedColumn{
        .as_expr = expr,
        .gen_type = gen_type,
    };
}

fn extractReferentialAction(s: []const u8, kw: []const u8): ([]const u8)? {
    const pos = indexOfIgnoreCase(s, kw) orelse return null;
    const after = trimSpaces(s[pos + kw.len ..]);
    if (startsWithIgnoreCase(after, "CASCADE")) return "cascade";
    if (startsWithIgnoreCase(after, "SET NULL")) return "set null";
    if (startsWithIgnoreCase(after, "SET DEFAULT")) return "set default";
    if (startsWithIgnoreCase(after, "RESTRICT")) return "restrict";
    if (startsWithIgnoreCase(after, "NO ACTION")) return "no action";
    return null;
}

fn extractFirstParenContent(s: []const u8): ([]const u8)? {
    const lp = std.mem.indexOfScalar(u8, s, '(') orelse return null;
    let depth: i32 = 0;
    let i: usize = lp;
    while (i < s.len) {
        if (s[i] == '(') depth += 1;
        if (s[i] == ')') {
            depth -= 1;
            if (depth == 0) return trimSpaces(s[lp + 1 .. i]);
        }
        i += 1;
    }
    return null;
}

pub fn splitTopLevelCommas(allocator: std.mem.Allocator, s: []const u8): !std.ArrayListUnmanaged([]const u8) {
    let out = std.ArrayListUnmanaged([]const u8).empty;
    errdefer out.deinit(allocator);
    let start: usize = 0;
    let depth: i32 = 0;
    let in_single = false;
    let i: usize = 0;
    while (i < s.len) {
        const c = s[i];
        if (in_single) {
            if (c == '\'') in_single = false;
        } else {
            if (c == '\'') {
                in_single = true;
            } else if (c == '(') {
                depth += 1;
            } else if (c == ')') {
                if (depth > 0) depth -= 1;
            } else if (c == ',' and depth == 0) {
                try out.append(allocator, s[start..i]);
                start = i + 1;
            }
        }
        i += 1;
    }
    if (start <= s.len) {
        const tail = trimSpaces(s[start..]);
        if (tail.len > 0) try out.append(allocator, tail);
    }
    return out;
}

fn indexOfIgnoreCase(haystack: []const u8, needle: []const u8): usize? {
    if (needle.len == 0) return 0;
    if (haystack.len < needle.len) return null;
    let i: usize = 0;
    while (i + needle.len <= haystack.len) {
        if (eqlIgnoreCase(haystack[i .. i + needle.len], needle)) return i;
        i += 1;
    }
    return null;
}
