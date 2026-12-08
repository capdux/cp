// MySQL `SHOW CREATE TABLE` DDL Parser.
// Extracts columns, types, AUTO_INCREMENT, NOT NULL, DEFAULT, ON UPDATE CURRENT_TIMESTAMP,
// PRIMARY KEY, UNIQUE KEY, KEY/INDEX, FOREIGN KEY, ENGINE, and CHARSET metadata.
const std = @import("std");
import {
    trimSpaces,
    stripOuterQuotes,
    eqlIgnoreCase,
    startsWithIgnoreCase,
    containsIgnoreCase,
} from "./types.cp";
import {
    MysqlColumn,
    MysqlIndex,
    MysqlForeignKey,
    MysqlPrimaryKey,
    MysqlUniqueConstraint,
    MysqlTable,
} from "./mysql_schema.cp";
import { normalizeMysqlType } from "./mysql_serializer.cp";
import { splitTopLevelCommas } from "./sqlite_ddl_parser.cp";

pub struct MysqlTableOptions {
    pub engine: []const u8 = "InnoDB",
    pub charset: []const u8 = "utf8mb4",
    pub collate: []const u8 = "",
}

pub struct ParsedMysqlCreateTable {
    pub table: MysqlTable,
    pub options: MysqlTableOptions = MysqlTableOptions{},

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.table.deinit(allocator);
    }
}

/// Parses a MySQL `CREATE TABLE ... (...) ENGINE=... DEFAULT CHARSET=...;` DDL string.
pub fn parseMysqlCreateTableDdl(allocator: std.mem.Allocator, ddl: []const u8): !ParsedMysqlCreateTable {
    let res = ParsedMysqlCreateTable{
        .table = MysqlTable.init(""),
    };
    errdefer res.deinit(allocator);

    const s = trimSpaces(ddl);
    if (!startsWithIgnoreCase(s, "CREATE TABLE ")) return res;

    const lp_opt = std.mem.indexOfScalar(u8, s, '(');
    const rp_opt = std.mem.lastIndexOfScalar(u8, s, ')');
    if (lp_opt == null or rp_opt == null) return res;
    const lp = lp_opt.?;
    const rp = rp_opt.?;
    if (rp <= lp) return res;

    let hdr = trimSpaces(s["CREATE TABLE ".len .. lp]);
    if (startsWithIgnoreCase(hdr, "IF NOT EXISTS ")) {
        hdr = trimSpaces(hdr["IF NOT EXISTS ".len..]);
    }
    res.table.name = stripOuterQuotes(hdr);

    // Parse trailing table options (`ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=...`)
    const tail = trimSpaces(s[rp + 1 ..]);
    if (eng := extractEqOption(tail, "ENGINE=")) res.options.engine = eng;
    if (cs := extractEqOption(tail, "CHARSET=")) res.options.charset = cs;
    if (col := extractEqOption(tail, "COLLATE=")) res.options.collate = col;

    let items = try splitTopLevelCommas(allocator, s[lp + 1 .. rp]);
    defer items.deinit(allocator);

    for (raw of items.items) {
        const item = trimSpaces(raw);
        if (item.len == 0) continue;

        if (startsWithIgnoreCase(item, "PRIMARY KEY")) {
            let pk = MysqlPrimaryKey.init("PRIMARY");
            if (inner := extractParens(item)) {
                let cols = try splitTopLevelCommas(allocator, inner);
                defer cols.deinit(allocator);
                for (c of cols.items) {
                    const cn = stripOuterQuotes(trimSpaces(c));
                    if (cn.len > 0) try pk.addColumn(allocator, cn);
                }
            }
            if (pk.columns.items.len == 1) {
                for (*col of res.table.columns.items) {
                    if (std.mem.eql(u8, col.name, pk.columns.items[0])) {
                        col.primary_key = true;
                        col.not_null = true;
                    }
                }
                pk.deinit(allocator);
            } else {
                try res.table.addCompositePrimaryKey(allocator, pk);
            }
        } else if (startsWithIgnoreCase(item, "UNIQUE KEY ") or startsWithIgnoreCase(item, "UNIQUE INDEX ")) {
            const kw_len: usize = if (startsWithIgnoreCase(item, "UNIQUE KEY ")) "UNIQUE KEY ".len else "UNIQUE INDEX ".len;
            const after = trimSpaces(item[kw_len..]);
            const lp_i = std.mem.indexOfScalar(u8, after, '(') orelse continue;
            const idx_name = stripOuterQuotes(trimSpaces(after[0..lp_i]));
            let idx = MysqlIndex.init(idx_name);
            idx.is_unique = true;
            if (inner := extractParens(after[lp_i..])) {
                let cols = try splitTopLevelCommas(allocator, inner);
                defer cols.deinit(allocator);
                for (c of cols.items) {
                    const cn = stripOuterQuotes(trimSpaces(c));
                    if (cn.len > 0) try idx.addColumn(allocator, cn);
                }
            }
            try res.table.addIndex(allocator, idx);
        } else if (startsWithIgnoreCase(item, "KEY ") or startsWithIgnoreCase(item, "INDEX ")) {
            const kw_len: usize = if (startsWithIgnoreCase(item, "KEY ")) "KEY ".len else "INDEX ".len;
            const after = trimSpaces(item[kw_len..]);
            const lp_i = std.mem.indexOfScalar(u8, after, '(') orelse continue;
            const idx_name = stripOuterQuotes(trimSpaces(after[0..lp_i]));
            let idx = MysqlIndex.init(idx_name);
            idx.is_unique = false;
            if (inner := extractParens(after[lp_i..])) {
                let cols = try splitTopLevelCommas(allocator, inner);
                defer cols.deinit(allocator);
                for (c of cols.items) {
                    const cn = stripOuterQuotes(trimSpaces(c));
                    if (cn.len > 0) try idx.addColumn(allocator, cn);
                }
            }
            try res.table.addIndex(allocator, idx);
        } else if (startsWithIgnoreCase(item, "CONSTRAINT ")) {
            if (containsIgnoreCase(item, "FOREIGN KEY")) {
                if (fk := try parseMysqlFkClause(allocator, res.table.name, item)) {
                    try res.table.addForeignKey(allocator, fk);
                }
            }
        } else {
            // Column definition
            let name_end: usize = 0;
            if (item[0] == '`') {
                name_end = (std.mem.indexOfScalarPos(u8, item, 1, '`') orelse continue) + 1;
            } else {
                while (name_end < item.len and item[name_end] != ' ' and item[name_end] != '\t') name_end += 1;
            }
            const col_name = stripOuterQuotes(item[0..name_end]);
            const rest = trimSpaces(item[name_end..]);
            if (rest.len == 0) continue;

            let type_end: usize = 0;
            let pdepth: i32 = 0;
            while (type_end < rest.len) {
                if (rest[type_end] == '(') pdepth += 1;
                if (rest[type_end] == ')') {
                    if (pdepth > 0) pdepth -= 1;
                }
                if (pdepth == 0 and (rest[type_end] == ' ' or rest[type_end] == '\t')) {
                    const after_t = trimSpaces(rest[type_end..]);
                    if (startsWithIgnoreCase(after_t, "unsigned")) {
                        type_end += 1;
                        continue;
                    }
                    break;
                }
                type_end += 1;
            }
            const norm_type = try normalizeMysqlType(allocator, trimSpaces(rest[0..type_end]));
            const attrs = trimSpaces(rest[type_end..]);
            let col = MysqlColumn.init(col_name, norm_type);
            if (containsIgnoreCase(attrs, "NOT NULL")) col.not_null = true;
            if (containsIgnoreCase(attrs, "AUTO_INCREMENT")) col.autoincrement = true;
            if (containsIgnoreCase(attrs, "PRIMARY KEY")) {
                col.primary_key = true;
                col.not_null = true;
            }
            if (containsIgnoreCase(attrs, "ON UPDATE CURRENT_TIMESTAMP")) col.on_update = true;
            if (def_pos := findIgnoreCase(attrs, "DEFAULT ")) {
                const after_def = trimSpaces(attrs[def_pos + "DEFAULT ".len ..]);
                let end: usize = 0;
                if (after_def.len > 0 and after_def[0] == '\'') {
                    end = (std.mem.indexOfScalarPos(u8, after_def, 1, '\'') orelse after_def.len - 1) + 1;
                } else {
                    while (end < after_def.len and after_def[end] != ' ' and after_def[end] != '\t') end += 1;
                }
                col.default_val = after_def[0..end];
            }
            try res.table.addColumn(allocator, col);
        }
    }

    return res;
}

fn parseMysqlFkClause(allocator: std.mem.Allocator, table_name: []const u8, clause: []const u8): !MysqlForeignKey? {
    const after_c = trimSpaces(clause["CONSTRAINT ".len..]);
    let name_end: usize = 0;
    if (after_c.len > 0 and after_c[0] == '`') {
        name_end = (std.mem.indexOfScalarPos(u8, after_c, 1, '`') orelse return null) + 1;
    } else {
        while (name_end < after_c.len and after_c[name_end] != ' ') name_end += 1;
    }
    const fk_name = stripOuterQuotes(after_c[0..name_end]);
    const ref_pos = findIgnoreCase(clause, "REFERENCES ") orelse return null;
    const before_ref = clause[0..ref_pos];
    const after_ref = trimSpaces(clause[ref_pos + "REFERENCES ".len ..]);

    let t_end: usize = 0;
    if (after_ref.len > 0 and after_ref[0] == '`') {
        t_end = (std.mem.indexOfScalarPos(u8, after_ref, 1, '`') orelse return null) + 1;
    } else {
        while (t_end < after_ref.len and after_ref[t_end] != '(' and after_ref[t_end] != ' ') t_end += 1;
    }
    const ref_table = stripOuterQuotes(after_ref[0..t_end]);
    let fk = MysqlForeignKey.init(fk_name, table_name, ref_table);

    const f_inner = extractParens(before_ref) orelse return fk;
    const t_inner = extractParens(after_ref[t_end..]) orelse return fk;

    let f_cols = try splitTopLevelCommas(allocator, f_inner);
    defer f_cols.deinit(allocator);
    let t_cols = try splitTopLevelCommas(allocator, t_inner);
    defer t_cols.deinit(allocator);

    let k: usize = 0;
    while (k < f_cols.items.len and k < t_cols.items.len) {
        try fk.addMapping(allocator, stripOuterQuotes(trimSpaces(f_cols.items[k])), stripOuterQuotes(trimSpaces(t_cols.items[k])));
        k += 1;
    }
    return fk;
}

fn extractParens(s: []const u8): ([]const u8)? {
    const lp = std.mem.indexOfScalar(u8, s, '(') orelse return null;
    const rp = std.mem.indexOfScalarPos(u8, s, lp + 1, ')') orelse return null;
    return trimSpaces(s[lp + 1 .. rp]);
}

fn extractEqOption(s: []const u8, key: []const u8): ([]const u8)? {
    const pos = findIgnoreCase(s, key) orelse return null;
    const after = s[pos + key.len ..];
    let end: usize = 0;
    while (end < after.len and after[end] != ' ' and after[end] != '\t' and after[end] != ';') end += 1;
    if (end == 0) return null;
    return after[0..end];
}

fn findIgnoreCase(haystack: []const u8, needle: []const u8): usize? {
    if (needle.len == 0) return 0;
    if (haystack.len < needle.len) return null;
    let i: usize = 0;
    while (i + needle.len <= haystack.len) {
        if (eqlIgnoreCase(haystack[i .. i + needle.len], needle)) return i;
        i += 1;
    }
    return null;
}
