// Round-trip JSON Snapshot Deserializer for PostgreSQL, MySQL, SQLite, and SingleStore.
// Parses serialized Drizzle JSON snapshots back into live `PgSchema`, `MysqlSchema`,
// `SqliteSchema`, and `SingleStoreSchema` structs.
const std = @import("std");
import { ManagedVec } from "cap:col";
import {
    DEFAULT_PG_SCHEMA,
    ORIGIN_UUID,
    PG_SNAPSHOT_VERSION,
    MYSQL_SNAPSHOT_VERSION,
    SQLITE_SNAPSHOT_VERSION,
    SINGLESTORE_SNAPSHOT_VERSION,
    trimSpaces,
    parseBoolOr,
} from "./types.cp";
import { PgSchema, PgTable, PgColumn, PgEnum, PgSequence, PgRole, PgView } from "./pg_schema.cp";
import { MysqlSchema, MysqlTable, MysqlColumn, MysqlView } from "./mysql_schema.cp";
import { SqliteSchema, SqliteTable, SqliteColumn, SqliteView } from "./sqlite_schema.cp";
import { SingleStoreSchema, SingleStoreTable, SingleStoreColumn } from "./singlestore_schema.cp";

// ============================================================================
// PostgreSQL Snapshot JSON Deserializer
// ============================================================================

/// Parses a Drizzle PostgreSQL snapshot JSON string into a `PgSchema`.
pub fn parsePgSnapshotJson(allocator: std.mem.Allocator, json: []const u8): !PgSchema {
    let schema = PgSchema.init();
    errdefer schema.deinit(allocator);

    if (id := findStringField(json, "id")) schema.id = id;
    if (pid := findStringField(json, "prevId")) schema.prev_id = pid;
    if (ver := findStringField(json, "version")) schema.version = ver;
    if (dial := findStringField(json, "dialect")) schema.dialect = dial;

    // Parse "tables": { ... }
    if (tables_obj := findObjectSection(json, "tables")) {
        let pos: usize = 1;
        while (pos < tables_obj.len) {
            const entry = nextObjectEntry(tables_obj, &pos) orelse break;
            const t_name = findStringField(entry.value_slice, "name") orelse entry.key;
            const t_schema = findStringField(entry.value_slice, "schema") orelse DEFAULT_PG_SCHEMA;
            let tbl = PgTable.init(t_name, t_schema);
            if (rls_s := findRawField(entry.value_slice, "isRLSEnabled")) {
                tbl.is_rls_enabled = parseBoolOr(rls_s, false);
            }
            if (cols_obj := findObjectSection(entry.value_slice, "columns")) {
                let cpos: usize = 1;
                while (cpos < cols_obj.len) {
                    const centry = nextObjectEntry(cols_obj, &cpos) orelse break;
                    const cname = findStringField(centry.value_slice, "name") orelse centry.key;
                    const ctype = findStringField(centry.value_slice, "type") orelse "text";
                    let col = PgColumn.init(cname, ctype);
                    if (pk_s := findRawField(centry.value_slice, "primaryKey")) {
                        col.primary_key = parseBoolOr(pk_s, false);
                    }
                    if (nn_s := findRawField(centry.value_slice, "notNull")) {
                        col.not_null = parseBoolOr(nn_s, false);
                    }
                    if (dv := findStringField(centry.value_slice, "default")) {
                        col.default_val = dv;
                    }
                    if (ts := findStringField(centry.value_slice, "typeSchema")) {
                        col.type_schema = ts;
                    }
                    try tbl.addColumn(allocator, col);
                }
            }
            try schema.addTable(allocator, tbl);
        }
    }

    // Parse "enums": { ... }
    if (enums_obj := findObjectSection(json, "enums")) {
        let pos: usize = 1;
        while (pos < enums_obj.len) {
            const entry = nextObjectEntry(enums_obj, &pos) orelse break;
            const ename = findStringField(entry.value_slice, "name") orelse entry.key;
            const eschema = findStringField(entry.value_slice, "schema") orelse DEFAULT_PG_SCHEMA;
            let en = PgEnum.init(ename, eschema);
            if (vals_arr := findArraySection(entry.value_slice, "values")) {
                try parseStringArrayInto(allocator, vals_arr, &en.values);
            }
            try schema.addEnum(allocator, en);
        }
    }

    // Parse "schemas": { ... }
    if (schemas_obj := findObjectSection(json, "schemas")) {
        let pos: usize = 1;
        while (pos < schemas_obj.len) {
            const entry = nextStringEntry(schemas_obj, &pos) orelse break;
            try schema.addSchema(allocator, entry.value_slice);
        }
    }

    // Parse "views": { ... }
    if (views_obj := findObjectSection(json, "views")) {
        let pos: usize = 1;
        while (pos < views_obj.len) {
            const entry = nextObjectEntry(views_obj, &pos) orelse break;
            const vname = findStringField(entry.value_slice, "name") orelse entry.key;
            const vschema = findStringField(entry.value_slice, "schema") orelse DEFAULT_PG_SCHEMA;
            const vdef = findStringField(entry.value_slice, "definition") orelse "";
            let v = PgView.init(vname, vschema, vdef);
            if (mat_s := findRawField(entry.value_slice, "materialized")) {
                v.materialized = parseBoolOr(mat_s, false);
            }
            try schema.addView(allocator, v);
        }
    }

    return schema;
}

// ============================================================================
// MySQL Snapshot JSON Deserializer
// ============================================================================

/// Parses a Drizzle MySQL snapshot JSON string into a `MysqlSchema`.
pub fn parseMysqlSnapshotJson(allocator: std.mem.Allocator, json: []const u8): !MysqlSchema {
    let schema = MysqlSchema.init();
    errdefer schema.deinit(allocator);

    if (id := findStringField(json, "id")) schema.id = id;
    if (pid := findStringField(json, "prevId")) schema.prev_id = pid;
    if (ver := findStringField(json, "version")) schema.version = ver;
    if (dial := findStringField(json, "dialect")) schema.dialect = dial;

    if (tables_obj := findObjectSection(json, "tables")) {
        let pos: usize = 1;
        while (pos < tables_obj.len) {
            const entry = nextObjectEntry(tables_obj, &pos) orelse break;
            const t_name = findStringField(entry.value_slice, "name") orelse entry.key;
            let tbl = MysqlTable.init(t_name);
            if (cols_obj := findObjectSection(entry.value_slice, "columns")) {
                let cpos: usize = 1;
                while (cpos < cols_obj.len) {
                    const centry = nextObjectEntry(cols_obj, &cpos) orelse break;
                    const cname = findStringField(centry.value_slice, "name") orelse centry.key;
                    const ctype = findStringField(centry.value_slice, "type") orelse "varchar(255)";
                    let col = MysqlColumn.init(cname, ctype);
                    if (pk_s := findRawField(centry.value_slice, "primaryKey")) col.primary_key = parseBoolOr(pk_s, false);
                    if (nn_s := findRawField(centry.value_slice, "notNull")) col.not_null = parseBoolOr(nn_s, false);
                    if (ai_s := findRawField(centry.value_slice, "autoincrement")) col.autoincrement = parseBoolOr(ai_s, false);
                    if (dv := findStringField(centry.value_slice, "default")) col.default_val = dv;
                    try tbl.addColumn(allocator, col);
                }
            }
            try schema.addTable(allocator, tbl);
        }
    }

    return schema;
}

// ============================================================================
// SQLite Snapshot JSON Deserializer
// ============================================================================

/// Parses a Drizzle SQLite snapshot JSON string into a `SqliteSchema`.
pub fn parseSqliteSnapshotJson(allocator: std.mem.Allocator, json: []const u8): !SqliteSchema {
    let schema = SqliteSchema.init();
    errdefer schema.deinit(allocator);

    if (id := findStringField(json, "id")) schema.id = id;
    if (pid := findStringField(json, "prevId")) schema.prev_id = pid;
    if (ver := findStringField(json, "version")) schema.version = ver;
    if (dial := findStringField(json, "dialect")) schema.dialect = dial;

    if (tables_obj := findObjectSection(json, "tables")) {
        let pos: usize = 1;
        while (pos < tables_obj.len) {
            const entry = nextObjectEntry(tables_obj, &pos) orelse break;
            const t_name = findStringField(entry.value_slice, "name") orelse entry.key;
            let tbl = SqliteTable.init(t_name);
            if (cols_obj := findObjectSection(entry.value_slice, "columns")) {
                let cpos: usize = 1;
                while (cpos < cols_obj.len) {
                    const centry = nextObjectEntry(cols_obj, &cpos) orelse break;
                    const cname = findStringField(centry.value_slice, "name") orelse centry.key;
                    const ctype = findStringField(centry.value_slice, "type") orelse "text";
                    let col = SqliteColumn.init(cname, ctype);
                    if (pk_s := findRawField(centry.value_slice, "primaryKey")) col.primary_key = parseBoolOr(pk_s, false);
                    if (nn_s := findRawField(centry.value_slice, "notNull")) col.not_null = parseBoolOr(nn_s, false);
                    if (ai_s := findRawField(centry.value_slice, "autoincrement")) col.autoincrement = parseBoolOr(ai_s, false);
                    if (dv := findStringField(centry.value_slice, "default")) col.default_val = dv;
                    try tbl.addColumn(allocator, col);
                }
            }
            try schema.addTable(allocator, tbl);
        }
    }

    return schema;
}

// ============================================================================
// SingleStore Snapshot JSON Deserializer
// ============================================================================

pub fn parseSingleStoreSnapshotJson(allocator: std.mem.Allocator, json: []const u8): !SingleStoreSchema {
    let schema = SingleStoreSchema.init();
    errdefer schema.deinit(allocator);

    if (id := findStringField(json, "id")) schema.id = id;
    if (pid := findStringField(json, "prevId")) schema.prev_id = pid;
    if (ver := findStringField(json, "version")) schema.version = ver;
    if (dial := findStringField(json, "dialect")) schema.dialect = dial;

    if (tables_obj := findObjectSection(json, "tables")) {
        let pos: usize = 1;
        while (pos < tables_obj.len) {
            const entry = nextObjectEntry(tables_obj, &pos) orelse break;
            const t_name = findStringField(entry.value_slice, "name") orelse entry.key;
            let tbl = SingleStoreTable.init(t_name);
            if (cols_obj := findObjectSection(entry.value_slice, "columns")) {
                let cpos: usize = 1;
                while (cpos < cols_obj.len) {
                    const centry = nextObjectEntry(cols_obj, &cpos) orelse break;
                    const cname = findStringField(centry.value_slice, "name") orelse centry.key;
                    const ctype = findStringField(centry.value_slice, "type") orelse "varchar(255)";
                    let col = SingleStoreColumn.init(cname, ctype);
                    if (pk_s := findRawField(centry.value_slice, "primaryKey")) col.primary_key = parseBoolOr(pk_s, false);
                    if (nn_s := findRawField(centry.value_slice, "notNull")) col.not_null = parseBoolOr(nn_s, false);
                    if (ai_s := findRawField(centry.value_slice, "autoincrement")) col.autoincrement = parseBoolOr(ai_s, false);
                    if (dv := findStringField(centry.value_slice, "default")) col.default_val = dv;
                    try tbl.addColumn(allocator, col);
                }
            }
            try schema.addTable(allocator, tbl);
        }
    }

    return schema;
}

// ============================================================================
// Balanced JSON Section Scanners
// ============================================================================

struct JsonEntrySlice {
    key: []const u8,
    value_slice: []const u8,
}

fn findObjectSection(json: []const u8, field: []const u8): ([]const u8)? {
    const key_pat = findKeyColonPos(json, field) orelse return null;
    let p = key_pat;
    while (p < json.len and (json[p] == ' ' or json[p] == '\t' or json[p] == '\n' or json[p] == '\r')) p += 1;
    if (p >= json.len or json[p] != '{') return null;
    const end = findMatchingDelim(json, p, '{', '}') orelse return null;
    return json[p .. end + 1];
}

fn findArraySection(json: []const u8, field: []const u8): ([]const u8)? {
    const key_pat = findKeyColonPos(json, field) orelse return null;
    let p = key_pat;
    while (p < json.len and (json[p] == ' ' or json[p] == '\t' or json[p] == '\n' or json[p] == '\r')) p += 1;
    if (p >= json.len or json[p] != '[') return null;
    const end = findMatchingDelim(json, p, '[', ']') orelse return null;
    return json[p .. end + 1];
}

fn findStringField(json: []const u8, field: []const u8): ([]const u8)? {
    const key_pat = findKeyColonPos(json, field) orelse return null;
    let p = key_pat;
    while (p < json.len and (json[p] == ' ' or json[p] == '\t' or json[p] == '\n' or json[p] == '\r')) p += 1;
    if (p >= json.len or json[p] != '"') return null;
    const end = findStringEnd(json, p + 1) orelse return null;
    return json[p + 1 .. end];
}

fn findRawField(json: []const u8, field: []const u8): ([]const u8)? {
    const key_pat = findKeyColonPos(json, field) orelse return null;
    let p = key_pat;
    while (p < json.len and (json[p] == ' ' or json[p] == '\t' or json[p] == '\n' or json[p] == '\r')) p += 1;
    const start = p;
    while (p < json.len and json[p] != ',' and json[p] != '}' and json[p] != '\n') p += 1;
    return trimSpaces(json[start..p]);
}

fn findKeyColonPos(json: []const u8, field: []const u8): usize? {
    let depth: i32 = 0;
    let in_str = false;
    let i: usize = 0;
    while (i < json.len) {
        const c = json[i];
        if (in_str) {
            if (c == '\\') {
                i += 2;
                continue;
            }
            if (c == '"') in_str = false;
            i += 1;
            continue;
        }
        if (c == '{') {
            depth += 1;
            i += 1;
            continue;
        }
        if (c == '}') {
            depth -= 1;
            i += 1;
            continue;
        }
        if (c == '"' and depth == 1) {
            const end = findStringEnd(json, i + 1) orelse return null;
            const k = json[i + 1 .. end];
            let p = end + 1;
            while (p < json.len and (json[p] == ' ' or json[p] == '\t' or json[p] == '\n' or json[p] == '\r')) p += 1;
            if (p < json.len and json[p] == ':' and std.mem.eql(u8, k, field)) {
                return p + 1;
            }
            i = end + 1;
            continue;
        }
        if (c == '"') in_str = true;
        i += 1;
    }
    return null;
}

fn nextObjectEntry(obj: []const u8, pos: *usize): JsonEntrySlice? {
    let i = pos.*;
    while (i < obj.len) {
        if (obj[i] == '"') {
            const k_end = findStringEnd(obj, i + 1) orelse return null;
            const key = obj[i + 1 .. k_end];
            let p = k_end + 1;
            while (p < obj.len and (obj[p] == ' ' or obj[p] == '\t' or obj[p] == '\n' or obj[p] == '\r' or obj[p] == ':')) p += 1;
            if (p < obj.len and obj[p] == '{') {
                const v_end = findMatchingDelim(obj, p, '{', '}') orelse return null;
                pos.* = v_end + 1;
                return JsonEntrySlice{
                    .key = key,
                    .value_slice = obj[p .. v_end + 1],
                };
            }
            i = p;
            continue;
        }
        i += 1;
    }
    pos.* = obj.len;
    return null;
}

fn nextStringEntry(obj: []const u8, pos: *usize): JsonEntrySlice? {
    let i = pos.*;
    while (i < obj.len) {
        if (obj[i] == '"') {
            const k_end = findStringEnd(obj, i + 1) orelse return null;
            const key = obj[i + 1 .. k_end];
            let p = k_end + 1;
            while (p < obj.len and (obj[p] == ' ' or obj[p] == '\t' or obj[p] == '\n' or obj[p] == '\r' or obj[p] == ':')) p += 1;
            if (p < obj.len and obj[p] == '"') {
                const v_end = findStringEnd(obj, p + 1) orelse return null;
                pos.* = v_end + 1;
                return JsonEntrySlice{
                    .key = key,
                    .value_slice = obj[p + 1 .. v_end],
                };
            }
            i = p;
            continue;
        }
        i += 1;
    }
    pos.* = obj.len;
    return null;
}

fn parseStringArrayInto(
    allocator: std.mem.Allocator,
    arr: []const u8,
    out: *ManagedVec<[]const u8>,
): !void {
    if (out.buf.len == 0) out.alloc = allocator;
    let i: usize = 1;
    while (i < arr.len) {
        if (arr[i] == '"') {
            const end = findStringEnd(arr, i + 1) orelse break;
            try out.push(arr[i + 1 .. end]);
            i = end + 1;
            continue;
        }
        i += 1;
    }
}

fn findStringEnd(s: []const u8, start: usize): usize? {
    let i = start;
    while (i < s.len) {
        if (s[i] == '\\') {
            i += 2;
            continue;
        }
        if (s[i] == '"') return i;
        i += 1;
    }
    return null;
}

fn findMatchingDelim(s: []const u8, start: usize, open_ch: u8, close_ch: u8): usize? {
    let depth: i32 = 0;
    let in_str = false;
    let i = start;
    while (i < s.len) {
        const c = s[i];
        if (in_str) {
            if (c == '\\') {
                i += 2;
                continue;
            }
            if (c == '"') in_str = false;
        } else {
            if (c == '"') {
                in_str = true;
            } else if (c == open_ch) {
                depth += 1;
            } else if (c == close_ch) {
                depth -= 1;
                if (depth == 0) return i;
            }
        }
        i += 1;
    }
    return null;
}
