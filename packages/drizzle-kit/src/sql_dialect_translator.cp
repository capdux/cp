// Cross-Dialect Schema & Column Type Translator.
// Converts schema snapshots between PostgreSQL, MySQL, SQLite/Turso, and SingleStore,
// translating column types, defaults, autoincrement/serial semantics, indexes, FKs,
// composite primary keys, unique/check constraints, and views.
const std = @import("std");
import {
    DEFAULT_PG_SCHEMA,
    Dialect,
    eqlIgnoreCase,
    startsWithIgnoreCase,
} from "./types.cp";
import {
    PgColumn,
    PgIndex,
    PgForeignKey,
    PgPrimaryKey,
    PgUniqueConstraint,
    PgCheckConstraint,
    PgTable,
    PgView,
    PgSchema,
} from "./pg_schema.cp";
import {
    MysqlColumn,
    MysqlIndex,
    MysqlForeignKey,
    MysqlPrimaryKey,
    MysqlUniqueConstraint,
    MysqlCheckConstraint,
    MysqlTable,
    MysqlView,
    MysqlSchema,
} from "./mysql_schema.cp";
import {
    SqliteColumn,
    SqliteIndex,
    SqliteForeignKey,
    SqlitePrimaryKey,
    SqliteUniqueConstraint,
    SqliteCheckConstraint,
    SqliteTable,
    SqliteView,
    SqliteSchema,
} from "./sqlite_schema.cp";
import {
    SingleStoreColumn,
    SingleStoreIndex,
    SingleStorePrimaryKey,
    SingleStoreUniqueConstraint,
    SingleStoreTable,
    SingleStoreSchema,
} from "./singlestore_schema.cp";
import { parsePgType } from "./pg_serializer.cp";
import { parseMysqlType } from "./mysql_serializer.cp";
import { resolveSqliteAffinity } from "./sqlite_serializer.cp";

// ============================================================================
// Column Type Translation Matrix
// ============================================================================

/// Translates a PostgreSQL column type to an equivalent SQLite type.
pub fn translatePgTypeToSqlite(pg_type: []const u8): []const u8 {
    const p = parsePgType(pg_type);
    const b = p.base_type;
    if (eqlIgnoreCase(b, "serial") or eqlIgnoreCase(b, "bigserial") or eqlIgnoreCase(b, "smallserial") or
        eqlIgnoreCase(b, "integer") or eqlIgnoreCase(b, "bigint") or eqlIgnoreCase(b, "smallint") or
        eqlIgnoreCase(b, "boolean") or eqlIgnoreCase(b, "bool"))
    {
        return "integer";
    }
    if (eqlIgnoreCase(b, "real") or eqlIgnoreCase(b, "double precision")) return "real";
    if (eqlIgnoreCase(b, "numeric") or eqlIgnoreCase(b, "decimal")) return "numeric";
    if (eqlIgnoreCase(b, "bytea")) return "blob";
    return "text";
}

/// Translates a PostgreSQL column type to an equivalent MySQL type.
pub fn translatePgTypeToMysql(pg_type: []const u8): []const u8 {
    const p = parsePgType(pg_type);
    const b = p.base_type;
    if (eqlIgnoreCase(b, "serial") or eqlIgnoreCase(b, "integer")) return "int";
    if (eqlIgnoreCase(b, "bigserial") or eqlIgnoreCase(b, "bigint")) return "bigint";
    if (eqlIgnoreCase(b, "smallserial") or eqlIgnoreCase(b, "smallint")) return "smallint";
    if (eqlIgnoreCase(b, "boolean") or eqlIgnoreCase(b, "bool")) return "boolean";
    if (eqlIgnoreCase(b, "real")) return "float";
    if (eqlIgnoreCase(b, "double precision")) return "double";
    if (eqlIgnoreCase(b, "numeric") or eqlIgnoreCase(b, "decimal")) return "decimal(10,2)";
    if (eqlIgnoreCase(b, "uuid")) return "varchar(36)";
    if (eqlIgnoreCase(b, "json") or eqlIgnoreCase(b, "jsonb")) return "json";
    if (eqlIgnoreCase(b, "timestamp") or eqlIgnoreCase(b, "timestamptz")) return "timestamp";
    if (eqlIgnoreCase(b, "date")) return "date";
    if (eqlIgnoreCase(b, "time")) return "time";
    if (eqlIgnoreCase(b, "bytea")) return "blob";
    if (eqlIgnoreCase(b, "varchar")) return "varchar(255)";
    return "text";
}

/// Translates a SQLite column type to an equivalent PostgreSQL type.
pub fn translateSqliteTypeToPg(sqlite_type: []const u8, is_auto_inc: bool): []const u8 {
    if (is_auto_inc) return "serial";
    return switch (resolveSqliteAffinity(sqlite_type)) {
        .integer => "integer",
        .real => "double precision",
        .numeric => "numeric",
        .blob => "bytea",
        .text => "text",
    };
}

/// Translates a MySQL column type to an equivalent PostgreSQL type.
pub fn translateMysqlTypeToPg(mysql_type: []const u8, is_auto_inc: bool): []const u8 {
    const p = parseMysqlType(mysql_type);
    const b = p.base_type;
    if (is_auto_inc) {
        if (eqlIgnoreCase(b, "bigint")) return "bigserial";
        return "serial";
    }
    if (eqlIgnoreCase(b, "serial")) return "bigserial";
    if (eqlIgnoreCase(b, "int") or eqlIgnoreCase(b, "integer") or eqlIgnoreCase(b, "mediumint")) return "integer";
    if (eqlIgnoreCase(b, "bigint")) return "bigint";
    if (eqlIgnoreCase(b, "smallint") or eqlIgnoreCase(b, "tinyint")) return "smallint";
    if (eqlIgnoreCase(b, "boolean") or eqlIgnoreCase(b, "bool")) return "boolean";
    if (eqlIgnoreCase(b, "float")) return "real";
    if (eqlIgnoreCase(b, "double")) return "double precision";
    if (eqlIgnoreCase(b, "decimal") or eqlIgnoreCase(b, "numeric")) return "numeric";
    if (eqlIgnoreCase(b, "json")) return "jsonb";
    if (eqlIgnoreCase(b, "datetime") or eqlIgnoreCase(b, "timestamp")) return "timestamp";
    if (eqlIgnoreCase(b, "date")) return "date";
    if (eqlIgnoreCase(b, "time")) return "time";
    if (eqlIgnoreCase(b, "blob") or eqlIgnoreCase(b, "binary") or eqlIgnoreCase(b, "varbinary")) return "bytea";
    if (eqlIgnoreCase(b, "varchar")) return "varchar";
    if (eqlIgnoreCase(b, "char")) return "char";
    return "text";
}

// ============================================================================
// Full Schema Translation Functions
// ============================================================================

/// Translates an entire `PgSchema` into an equivalent `SqliteSchema`.
pub fn translatePgSchemaToSqlite(allocator: std.mem.Allocator, pg: PgSchema): !SqliteSchema {
    let dst = SqliteSchema.init();
    errdefer dst.deinit(allocator);
    dst.id = pg.id;
    dst.prev_id = pg.prev_id;

    for (t of pg.tables.items) {
        let st = SqliteTable.init(t.name);
        for (col of t.columns.items) {
            let sc = SqliteColumn.init(col.name, translatePgTypeToSqlite(col.col_type));
            sc.primary_key = col.primary_key;
            sc.not_null = col.not_null;
            sc.autoincrement = col.primary_key and col.isSerial();
            if (dv := col.default_val) {
                sc.default_val = if (eqlIgnoreCase(dv, "now()")) "CURRENT_TIMESTAMP" else dv;
            }
            try st.addColumn(allocator, sc);
        }
        for (idx of t.indexes.items) {
            let sidx = SqliteIndex.init(idx.name);
            sidx.is_unique = idx.is_unique;
            sidx.where_clause = idx.where_clause;
            for (ic of idx.columns.items) try sidx.addColumn(allocator, ic.expression);
            try st.addIndex(allocator, sidx);
        }
        for (fk of t.foreign_keys.items) {
            let sfk = SqliteForeignKey.init(fk.name, fk.table_from, fk.table_to);
            sfk.on_delete = fk.on_delete;
            sfk.on_update = fk.on_update;
            let k: usize = 0;
            while (k < fk.columns_from.items.len and k < fk.columns_to.items.len) {
                try sfk.addMapping(allocator, fk.columns_from.items[k], fk.columns_to.items[k]);
                k += 1;
            }
            try st.addForeignKey(allocator, sfk);
        }
        for (pk of t.composite_primary_keys.items) {
            let spk = SqlitePrimaryKey.init(pk.name);
            for (c of pk.columns.items) try spk.addColumn(allocator, c);
            try st.addCompositePrimaryKey(allocator, spk);
        }
        for (chk of t.check_constraints.items) {
            try st.addCheckConstraint(allocator, SqliteCheckConstraint.init(chk.name, chk.value));
        }
        try dst.addTable(allocator, st);
    }

    for (v of pg.views.items) {
        let sv = SqliteView.init(v.name, v.definition);
        sv.is_existing = v.is_existing;
        try dst.addView(allocator, sv);
    }
    return dst;
}

/// Translates an entire `PgSchema` into an equivalent `MysqlSchema`.
pub fn translatePgSchemaToMysql(allocator: std.mem.Allocator, pg: PgSchema): !MysqlSchema {
    let dst = MysqlSchema.init();
    errdefer dst.deinit(allocator);
    dst.id = pg.id;
    dst.prev_id = pg.prev_id;

    for (t of pg.tables.items) {
        let mt = MysqlTable.init(t.name);
        for (col of t.columns.items) {
            let mc = MysqlColumn.init(col.name, translatePgTypeToMysql(col.col_type));
            mc.primary_key = col.primary_key;
            mc.not_null = col.not_null;
            mc.autoincrement = col.isSerial();
            if (dv := col.default_val) {
                mc.default_val = if (eqlIgnoreCase(dv, "now()")) "CURRENT_TIMESTAMP" else dv;
            }
            try mt.addColumn(allocator, mc);
        }
        for (idx of t.indexes.items) {
            let midx = MysqlIndex.init(idx.name);
            midx.is_unique = idx.is_unique;
            for (ic of idx.columns.items) try midx.addColumn(allocator, ic.expression);
            try mt.addIndex(allocator, midx);
        }
        for (fk of t.foreign_keys.items) {
            let mfk = MysqlForeignKey.init(fk.name, fk.table_from, fk.table_to);
            mfk.on_delete = fk.on_delete;
            mfk.on_update = fk.on_update;
            let k: usize = 0;
            while (k < fk.columns_from.items.len and k < fk.columns_to.items.len) {
                try mfk.addMapping(allocator, fk.columns_from.items[k], fk.columns_to.items[k]);
                k += 1;
            }
            try mt.addForeignKey(allocator, mfk);
        }
        for (pk of t.composite_primary_keys.items) {
            let mpk = MysqlPrimaryKey.init(pk.name);
            for (c of pk.columns.items) try mpk.addColumn(allocator, c);
            try mt.addCompositePrimaryKey(allocator, mpk);
        }
        for (uq of t.unique_constraints.items) {
            let muq = MysqlUniqueConstraint.init(uq.name);
            for (c of uq.columns.items) try muq.addColumn(allocator, c);
            try mt.addUniqueConstraint(allocator, muq);
        }
        for (chk of t.check_constraints.items) {
            try mt.addCheckConstraint(allocator, MysqlCheckConstraint.init(chk.name, chk.value));
        }
        try dst.addTable(allocator, mt);
    }

    for (v of pg.views.items) {
        let mv = MysqlView.init(v.name, v.definition);
        mv.is_existing = v.is_existing;
        try dst.addView(allocator, mv);
    }
    return dst;
}

/// Translates an entire `SqliteSchema` into an equivalent `PgSchema`.
pub fn translateSqliteSchemaToPg(allocator: std.mem.Allocator, sq: SqliteSchema): !PgSchema {
    let dst = PgSchema.init();
    errdefer dst.deinit(allocator);
    dst.id = sq.id;
    dst.prev_id = sq.prev_id;

    for (t of sq.tables.items) {
        let pt = PgTable.init(t.name, DEFAULT_PG_SCHEMA);
        for (col of t.columns.items) {
            let pc = PgColumn.init(col.name, translateSqliteTypeToPg(col.col_type, col.autoincrement));
            pc.primary_key = col.primary_key;
            pc.not_null = col.not_null;
            if (dv := col.default_val) {
                pc.default_val = if (eqlIgnoreCase(dv, "CURRENT_TIMESTAMP")) "now()" else dv;
            }
            try pt.addColumn(allocator, pc);
        }
        for (idx of t.indexes.items) {
            let pidx = PgIndex.init(idx.name);
            pidx.is_unique = idx.is_unique;
            pidx.where_clause = idx.where_clause;
            for (c of idx.columns.items) try pidx.addColumn(allocator, c);
            try pt.addIndex(allocator, pidx);
        }
        for (fk of t.foreign_keys.items) {
            let pfk = PgForeignKey.init(fk.name, fk.table_from, fk.table_to);
            pfk.on_delete = fk.on_delete;
            pfk.on_update = fk.on_update;
            let k: usize = 0;
            while (k < fk.columns_from.items.len and k < fk.columns_to.items.len) {
                try pfk.addMapping(allocator, fk.columns_from.items[k], fk.columns_to.items[k]);
                k += 1;
            }
            try pt.addForeignKey(allocator, pfk);
        }
        for (pk of t.composite_primary_keys.items) {
            let ppk = PgPrimaryKey.init(pk.name);
            for (c of pk.columns.items) try ppk.addColumn(allocator, c);
            try pt.addCompositePrimaryKey(allocator, ppk);
        }
        for (chk of t.check_constraints.items) {
            try pt.addCheckConstraint(allocator, PgCheckConstraint.init(chk.name, chk.value));
        }
        try dst.addTable(allocator, pt);
    }

    for (v of sq.views.items) {
        let pv = PgView.init(v.name, DEFAULT_PG_SCHEMA, v.definition);
        pv.is_existing = v.is_existing;
        try dst.addView(allocator, pv);
    }
    return dst;
}

/// Translates an entire `MysqlSchema` into an equivalent `PgSchema`.
pub fn translateMysqlSchemaToPg(allocator: std.mem.Allocator, my: MysqlSchema): !PgSchema {
    let dst = PgSchema.init();
    errdefer dst.deinit(allocator);
    dst.id = my.id;
    dst.prev_id = my.prev_id;

    for (t of my.tables.items) {
        let pt = PgTable.init(t.name, DEFAULT_PG_SCHEMA);
        for (col of t.columns.items) {
            let pc = PgColumn.init(col.name, translateMysqlTypeToPg(col.col_type, col.autoincrement));
            pc.primary_key = col.primary_key;
            pc.not_null = col.not_null;
            if (dv := col.default_val) {
                pc.default_val = if (eqlIgnoreCase(dv, "CURRENT_TIMESTAMP")) "now()" else dv;
            }
            try pt.addColumn(allocator, pc);
        }
        for (idx of t.indexes.items) {
            let pidx = PgIndex.init(idx.name);
            pidx.is_unique = idx.is_unique;
            for (c of idx.columns.items) try pidx.addColumn(allocator, c);
            try pt.addIndex(allocator, pidx);
        }
        for (fk of t.foreign_keys.items) {
            let pfk = PgForeignKey.init(fk.name, fk.table_from, fk.table_to);
            pfk.on_delete = fk.on_delete;
            pfk.on_update = fk.on_update;
            let k: usize = 0;
            while (k < fk.columns_from.items.len and k < fk.columns_to.items.len) {
                try pfk.addMapping(allocator, fk.columns_from.items[k], fk.columns_to.items[k]);
                k += 1;
            }
            try pt.addForeignKey(allocator, pfk);
        }
        for (pk of t.composite_primary_keys.items) {
            let ppk = PgPrimaryKey.init(pk.name);
            for (c of pk.columns.items) try ppk.addColumn(allocator, c);
            try pt.addCompositePrimaryKey(allocator, ppk);
        }
        for (uq of t.unique_constraints.items) {
            let puq = PgUniqueConstraint.init(uq.name);
            for (c of uq.columns.items) try puq.addColumn(allocator, c);
            try pt.addUniqueConstraint(allocator, puq);
        }
        for (chk of t.check_constraints.items) {
            try pt.addCheckConstraint(allocator, PgCheckConstraint.init(chk.name, chk.value));
        }
        try dst.addTable(allocator, pt);
    }

    for (v of my.views.items) {
        let pv = PgView.init(v.name, DEFAULT_PG_SCHEMA, v.definition);
        pv.is_existing = v.is_existing;
        try dst.addView(allocator, pv);
    }
    return dst;
}

/// Translates a `MysqlSchema` into a `SingleStoreSchema`.
pub fn translateMysqlSchemaToSingleStore(allocator: std.mem.Allocator, my: MysqlSchema): !SingleStoreSchema {
    let dst = SingleStoreSchema.init();
    errdefer dst.deinit(allocator);
    dst.id = my.id;
    dst.prev_id = my.prev_id;

    for (t of my.tables.items) {
        let st = SingleStoreTable.init(t.name);
        for (col of t.columns.items) {
            let sc = SingleStoreColumn.init(col.name, col.col_type);
            sc.primary_key = col.primary_key;
            sc.not_null = col.not_null;
            sc.autoincrement = col.autoincrement;
            sc.default_val = col.default_val;
            sc.on_update = col.on_update;
            try st.addColumn(allocator, sc);
        }
        for (idx of t.indexes.items) {
            let sidx = SingleStoreIndex.init(idx.name);
            sidx.is_unique = idx.is_unique;
            sidx.using_method = idx.using_method;
            for (c of idx.columns.items) try sidx.addColumn(allocator, c);
            try st.addIndex(allocator, sidx);
        }
        for (pk of t.composite_primary_keys.items) {
            let spk = SingleStorePrimaryKey.init(pk.name);
            for (c of pk.columns.items) try spk.addColumn(allocator, c);
            try st.addCompositePrimaryKey(allocator, spk);
        }
        for (uq of t.unique_constraints.items) {
            let suq = SingleStoreUniqueConstraint.init(uq.name);
            for (c of uq.columns.items) try suq.addColumn(allocator, c);
            try st.addUniqueConstraint(allocator, suq);
        }
        try dst.addTable(allocator, st);
    }
    return dst;
}
