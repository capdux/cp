// PostgreSQL DDL Parsers for `pg_indexes.indexdef`, `CREATE TYPE ... AS ENUM`,
// `CREATE TABLE`, and `CREATE [MATERIALIZED] VIEW` statements.
const std = @import("std");
import {
    DEFAULT_PG_SCHEMA,
    trimSpaces,
    stripOuterQuotes,
    eqlIgnoreCase,
    startsWithIgnoreCase,
    containsIgnoreCase,
} from "./types.cp";
import {
    PgColumn,
    PgIndex,
    PgIndexColumn,
    PgNullsOrder,
    PgEnum,
    PgTable,
    PgView,
} from "./pg_schema.cp";
import { normalizePgType } from "./pg_serializer.cp";
import { splitTopLevelCommas } from "./sqlite_ddl_parser.cp";

// ============================================================================
// PostgreSQL `pg_indexes.indexdef` Parser
// ============================================================================

/// Parses a PostgreSQL `CREATE [UNIQUE] INDEX name ON schema.table USING method (cols...) [WHERE ...]`
/// string (as returned by `pg_indexes.indexdef`) into a `PgIndex`.
pub fn parsePgIndexDef(allocator: std.mem.Allocator, indexdef: []const u8): !PgIndex {
    let idx = PgIndex.init("");
    errdefer idx.deinit(allocator);

    const s = trimSpaces(indexdef);
    if (!startsWithIgnoreCase(s, "CREATE ")) return idx;

    let pos: usize = "CREATE ".len;
    if (startsWithIgnoreCase(s[pos..], "UNIQUE ")) {
        idx.is_unique = true;
        pos += "UNIQUE ".len;
    }
    if (!startsWithIgnoreCase(s[pos..], "INDEX ")) return idx;
    pos += "INDEX ".len;

    if (startsWithIgnoreCase(s[pos..], "CONCURRENTLY ")) {
        idx.concurrently = true;
        pos += "CONCURRENTLY ".len;
    }

    // Read index name up to " ON "
    const on_pos_opt = findWordIgnoreCase(s, pos, " ON ");
    if (on_pos_opt == null) return idx;
    const on_pos = on_pos_opt.?;
    idx.name = stripOuterQuotes(trimSpaces(s[pos..on_pos]));

    // Check for USING <method> before `(`
    const lp_opt = std.mem.indexOfScalarPos(u8, s, on_pos, '(');
    if (lp_opt == null) return idx;
    const lp = lp_opt.?;

    if (using_pos := findWordIgnoreCase(s[0..lp], on_pos, " USING ")) {
        const m_start = using_pos + " USING ".len;
        idx.method = trimSpaces(s[m_start..lp]);
    } else {
        idx.method = "btree";
    }

    // Match closing `)` for column list
    let depth: i32 = 0;
    let rp: usize = lp;
    while (rp < s.len) {
        if (s[rp] == '(') depth += 1;
        if (s[rp] == ')') {
            depth -= 1;
            if (depth == 0) break;
        }
        rp += 1;
    }
    if (rp >= s.len) return idx;

    const cols_inner = trimSpaces(s[lp + 1 .. rp]);
    let col_parts = try splitTopLevelCommas(allocator, cols_inner);
    defer col_parts.deinit(allocator);

    for (raw_col of col_parts.items) {
        const c = trimSpaces(raw_col);
        if (c.len == 0) continue;
        let ic = PgIndexColumn{};
        let work = c;

        if (endsWithWordIgnoreCase(work, " NULLS FIRST")) {
            ic.nulls = .first;
            work = trimSpaces(work[0 .. work.len - " NULLS FIRST".len]);
        } else if (endsWithWordIgnoreCase(work, " NULLS LAST")) {
            ic.nulls = .last;
            work = trimSpaces(work[0 .. work.len - " NULLS LAST".len]);
        }

        if (endsWithWordIgnoreCase(work, " DESC")) {
            ic.asc = false;
            work = trimSpaces(work[0 .. work.len - " DESC".len]);
        } else if (endsWithWordIgnoreCase(work, " ASC")) {
            ic.asc = true;
            work = trimSpaces(work[0 .. work.len - " ASC".len]);
        }

        // Check for opclass (e.g. `embedding vector_cosine_ops`)
        if (work.len > 0 and work[0] != '(') {
            if (sp := std.mem.lastIndexOfScalar(u8, work, ' ')) {
                const maybe_op = trimSpaces(work[sp + 1 ..]);
                if (std.mem.indexOf(u8, maybe_op, "_ops") != null) {
                    ic.opclass = maybe_op;
                    work = trimSpaces(work[0..sp]);
                }
            }
        }

        if (work.len > 0 and (work[0] == '(' or std.mem.indexOfScalar(u8, work, '(') != null)) {
            ic.is_expression = true;
            ic.expression = work;
        } else {
            ic.is_expression = false;
            ic.expression = stripOuterQuotes(work);
        }
        try idx.addIndexColumn(allocator, ic);
    }

    // Optional WHERE clause
    const after_rp = trimSpaces(s[rp + 1 ..]);
    if (startsWithIgnoreCase(after_rp, "WHERE ")) {
        let w = trimSpaces(after_rp["WHERE ".len..]);
        if (w.len > 0 and w[w.len - 1] == ';') w = trimSpaces(w[0 .. w.len - 1]);
        idx.where_clause = w;
    }

    return idx;
}

// ============================================================================
// PostgreSQL `CREATE TYPE ... AS ENUM (...)` Parser
// ============================================================================

/// Parses a PostgreSQL `CREATE TYPE "schema"."name" AS ENUM ('a', 'b');` statement into a `PgEnum`.
pub fn parsePgCreateEnumDdl(allocator: std.mem.Allocator, ddl: []const u8): !PgEnum {
    let en = PgEnum.init("", DEFAULT_PG_SCHEMA);
    errdefer en.deinit(allocator);

    const s = trimSpaces(ddl);
    if (!startsWithIgnoreCase(s, "CREATE TYPE ")) return en;
    const as_enum_opt = findWordIgnoreCase(s, "CREATE TYPE ".len, " AS ENUM");
    if (as_enum_opt == null) return en;
    const as_enum = as_enum_opt.?;

    const qual = trimSpaces(s["CREATE TYPE ".len .. as_enum]);
    if (dot := std.mem.indexOfScalar(u8, qual, '.')) {
        en.schema = stripOuterQuotes(trimSpaces(qual[0..dot]));
        en.name = stripOuterQuotes(trimSpaces(qual[dot + 1 ..]));
    } else {
        en.name = stripOuterQuotes(qual);
    }

    const lp_opt = std.mem.indexOfScalarPos(u8, s, as_enum, '(');
    const rp_opt = std.mem.lastIndexOfScalar(u8, s, ')');
    if (lp_opt == null or rp_opt == null) return en;
    const lp = lp_opt.?;
    const rp = rp_opt.?;
    if (rp <= lp) return en;

    let parts = try splitTopLevelCommas(allocator, s[lp + 1 .. rp]);
    defer parts.deinit(allocator);
    for (p of parts.items) {
        const val = stripOuterQuotes(trimSpaces(p));
        if (val.len > 0) try en.addValue(allocator, val);
    }
    return en;
}

// ============================================================================
// PostgreSQL `CREATE TABLE` Parser
// ============================================================================

/// Parses a PostgreSQL `CREATE TABLE "schema"."name" (...);` DDL into a `PgTable`.
pub fn parsePgCreateTableDdl(allocator: std.mem.Allocator, ddl: []const u8): !PgTable {
    let tbl = PgTable.init("", DEFAULT_PG_SCHEMA);
    errdefer tbl.deinit(allocator);

    const s = trimSpaces(ddl);
    if (!startsWithIgnoreCase(s, "CREATE TABLE ")) return tbl;
    const lp_opt = std.mem.indexOfScalar(u8, s, '(');
    const rp_opt = std.mem.lastIndexOfScalar(u8, s, ')');
    if (lp_opt == null or rp_opt == null) return tbl;
    const lp = lp_opt.?;
    const rp = rp_opt.?;
    if (rp <= lp) return tbl;

    let hdr = trimSpaces(s["CREATE TABLE ".len .. lp]);
    if (startsWithIgnoreCase(hdr, "IF NOT EXISTS ")) {
        hdr = trimSpaces(hdr["IF NOT EXISTS ".len..]);
    }
    if (dot := std.mem.indexOfScalar(u8, hdr, '.')) {
        tbl.schema = stripOuterQuotes(trimSpaces(hdr[0..dot]));
        tbl.name = stripOuterQuotes(trimSpaces(hdr[dot + 1 ..]));
    } else {
        tbl.name = stripOuterQuotes(hdr);
    }

    let items = try splitTopLevelCommas(allocator, s[lp + 1 .. rp]);
    defer items.deinit(allocator);

    for (raw of items.items) {
        const item = trimSpaces(raw);
        if (item.len == 0) continue;
        if (startsWithIgnoreCase(item, "CONSTRAINT ") or
            startsWithIgnoreCase(item, "PRIMARY KEY") or
            startsWithIgnoreCase(item, "UNIQUE") or
            startsWithIgnoreCase(item, "FOREIGN KEY") or
            startsWithIgnoreCase(item, "CHECK"))
        {
            continue;
        }
        // Parse column: `"col" type [PRIMARY KEY] [NOT NULL] [DEFAULT ...]`
        let name_end: usize = 0;
        if (item[0] == '"') {
            name_end = (std.mem.indexOfScalarPos(u8, item, 1, '"') orelse continue) + 1;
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
                // Handle multi-word PG types like `double precision` or `timestamp with time zone`
                const tail = trimSpaces(rest[type_end..]);
                if (startsWithIgnoreCase(tail, "precision") or
                    startsWithIgnoreCase(tail, "varying") or
                    startsWithIgnoreCase(tail, "with time zone") or
                    startsWithIgnoreCase(tail, "without time zone"))
                {
                    type_end += 1;
                    continue;
                }
                break;
            }
            type_end += 1;
        }
        const raw_type = trimSpaces(rest[0..type_end]);
        const attrs = trimSpaces(rest[type_end..]);
        const norm_type = try normalizePgType(allocator, raw_type);
        let col = PgColumn.init(col_name, norm_type);
        if (containsIgnoreCase(attrs, "PRIMARY KEY")) {
            col.primary_key = true;
            col.not_null = true;
        }
        if (containsIgnoreCase(attrs, "NOT NULL")) {
            col.not_null = true;
        }
        if (def_pos := findWordIgnoreCase(attrs, 0, "DEFAULT ")) {
            const dv = trimSpaces(attrs[def_pos + "DEFAULT ".len ..]);
            let dv_end = dv.len;
            if (nn_pos := findWordIgnoreCase(dv, 0, " NOT NULL")) dv_end = nn_pos;
            col.default_val = trimSpaces(dv[0..dv_end]);
        }
        try tbl.addColumn(allocator, col);
    }

    return tbl;
}

fn findWordIgnoreCase(haystack: []const u8, start: usize, needle: []const u8): usize? {
    if (needle.len == 0) return start;
    if (haystack.len < start + needle.len) return null;
    let i = start;
    while (i + needle.len <= haystack.len) {
        if (eqlIgnoreCase(haystack[i .. i + needle.len], needle)) return i;
        i += 1;
    }
    return null;
}

fn endsWithWordIgnoreCase(s: []const u8, suffix: []const u8): bool {
    if (s.len < suffix.len) return false;
    return eqlIgnoreCase(s[s.len - suffix.len ..], suffix);
}
