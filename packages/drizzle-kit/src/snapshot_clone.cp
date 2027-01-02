// Deep-clone and full structural equality utilities for PostgreSQL, MySQL,
// SQLite/Turso, SingleStore, and Gel schema snapshots.
const std = @import("std");
import { StringPair } from "./types.cp";
import {
    PgColumn,
    PgIndex,
    PgForeignKey,
    PgPrimaryKey,
    PgUniqueConstraint,
    PgCheckConstraint,
    PgPolicy,
    PgTable,
    PgEnum,
    PgSequence,
    PgRole,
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
    MysqlView,
    MysqlTable,
    MysqlSchema,
} from "./mysql_schema.cp";
import {
    SqliteColumn,
    SqliteIndex,
    SqliteForeignKey,
    SqlitePrimaryKey,
    SqliteUniqueConstraint,
    SqliteCheckConstraint,
    SqliteView,
    SqliteTable,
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
import {
    GelColumn,
    GelIndex,
    GelPolicy,
    GelTable,
    GelSchema,
} from "./gel_schema.cp";

// ============================================================================
// PostgreSQL Deep Clone & Structural Equality
// ============================================================================

pub fn clonePgTable(allocator: std.mem.Allocator, src: PgTable): !PgTable {
    let dst = PgTable.init(src.name, src.schema);
    errdefer dst.deinit(allocator);
    dst.is_rls_enabled = src.is_rls_enabled;

    for (col of src.columns.items) {
        try dst.addColumn(allocator, col);
    }
    for (idx of src.indexes.items) {
        let idx2 = PgIndex.init(idx.name);
        idx2.is_unique = idx.is_unique;
        idx2.concurrently = idx.concurrently;
        idx2.method = idx.method;
        idx2.where_clause = idx.where_clause;
        for (ic of idx.columns.items) try idx2.addIndexColumn(allocator, ic);
        for (wp of idx.with_params.items) try idx2.addWithParam(allocator, wp.key, wp.value);
        try dst.addIndex(allocator, idx2);
    }
    for (fk of src.foreign_keys.items) {
        let fk2 = PgForeignKey.init(fk.name, fk.table_from, fk.table_to);
        fk2.schema_from = fk.schema_from;
        fk2.schema_to = fk.schema_to;
        fk2.on_delete = fk.on_delete;
        fk2.on_update = fk.on_update;
        let k: usize = 0;
        while (k < fk.columns_from.items.len and k < fk.columns_to.items.len) {
            try fk2.addMapping(allocator, fk.columns_from.items[k], fk.columns_to.items[k]);
            k += 1;
        }
        try dst.addForeignKey(allocator, fk2);
    }
    for (pk of src.composite_primary_keys.items) {
        let pk2 = PgPrimaryKey.init(pk.name);
        for (c of pk.columns.items) try pk2.addColumn(allocator, c);
        try dst.addCompositePrimaryKey(allocator, pk2);
    }
    for (uq of src.unique_constraints.items) {
        let uq2 = PgUniqueConstraint.init(uq.name);
        uq2.nulls_not_distinct = uq.nulls_not_distinct;
        for (c of uq.columns.items) try uq2.addColumn(allocator, c);
        try dst.addUniqueConstraint(allocator, uq2);
    }
    for (chk of src.check_constraints.items) {
        try dst.addCheckConstraint(allocator, chk);
    }
    for (pol of src.policies.items) {
        let p2 = PgPolicy.init(pol.name);
        p2.as_mode = pol.as_mode;
        p2.for_cmd = pol.for_cmd;
        p2.using_expr = pol.using_expr;
        p2.with_check_expr = pol.with_check_expr;
        p2.schema = pol.schema;
        p2.on_table = pol.on_table;
        for (r of pol.to_roles.items) try p2.addRole(allocator, r);
        try dst.addPolicy(allocator, p2);
    }
    return dst;
}

pub fn clonePgSchema(allocator: std.mem.Allocator, src: PgSchema): !PgSchema {
    let dst = PgSchema.init();
    errdefer dst.deinit(allocator);
    dst.version = src.version;
    dst.dialect = src.dialect;
    dst.id = src.id;
    dst.prev_id = src.prev_id;

    for (s of src.schemas.items) try dst.addSchema(allocator, s);
    for (en of src.enums.items) {
        let e2 = PgEnum.init(en.name, en.schema);
        for (v of en.values.items) try e2.addValue(allocator, v);
        try dst.addEnum(allocator, e2);
    }
    for (seq of src.sequences.items) try dst.addSequence(allocator, seq);
    for (r of src.roles.items) try dst.addRole(allocator, r);
    for (t of src.tables.items) try dst.addTable(allocator, try clonePgTable(allocator, t));
    for (v of src.views.items) {
        let v2 = PgView.init(v.name, v.schema, v.definition);
        v2.materialized = v.materialized;
        v2.is_existing = v.is_existing;
        v2.with_no_data = v.with_no_data;
        v2.tablespace = v.tablespace;
        v2.using_method = v.using_method;
        v2.with_options = v.with_options;
        for (c of v.columns.items) {
            if (v2.columns.buf.len == 0) v2.columns.alloc = allocator;
            try v2.columns.push(c);
        }
        try dst.addView(allocator, v2);
    }
    for (pair of src.meta.tables.items) try dst.meta.putTable(allocator, pair.key, pair.value);
    for (pair of src.meta.columns.items) try dst.meta.putColumn(allocator, pair.key, pair.value);
    for (pair of src.meta.schemas.items) try dst.meta.putSchema(allocator, pair.key, pair.value);
    return dst;
}

pub fn pgTableEquals(a: PgTable, b: PgTable): bool {
    if (!std.mem.eql(u8, a.name, b.name)) return false;
    if (!std.mem.eql(u8, a.schema, b.schema)) return false;
    if (a.is_rls_enabled != b.is_rls_enabled) return false;
    if (a.columns.items.len != b.columns.items.len) return false;
    for (c of a.columns.items) {
        const bc = b.findColumn(c.name) orelse return false;
        if (!c.eql(bc)) return false;
    }
    if (a.indexes.items.len != b.indexes.items.len) return false;
    for (idx of a.indexes.items) {
        const bidx = b.findIndex(idx.name) orelse return false;
        if (!idx.eql(bidx)) return false;
    }
    if (a.foreign_keys.items.len != b.foreign_keys.items.len) return false;
    for (fk of a.foreign_keys.items) {
        const bfk = b.findForeignKey(fk.name) orelse return false;
        if (!fk.eql(bfk)) return false;
    }
    if (a.unique_constraints.items.len != b.unique_constraints.items.len) return false;
    for (uq of a.unique_constraints.items) {
        const buq = b.findUnique(uq.name) orelse return false;
        if (!uq.eql(buq)) return false;
    }
    if (a.check_constraints.items.len != b.check_constraints.items.len) return false;
    for (chk of a.check_constraints.items) {
        const bchk = b.findCheck(chk.name) orelse return false;
        if (!chk.eql(bchk)) return false;
    }
    if (a.policies.items.len != b.policies.items.len) return false;
    for (pol of a.policies.items) {
        const bpol = b.findPolicy(pol.name) orelse return false;
        if (!pol.eql(bpol)) return false;
    }
    return true;
}

pub fn pgSchemaEquals(a: PgSchema, b: PgSchema): bool {
    if (a.tables.items.len != b.tables.items.len) return false;
    if (a.enums.items.len != b.enums.items.len) return false;
    if (a.sequences.items.len != b.sequences.items.len) return false;
    if (a.roles.items.len != b.roles.items.len) return false;
    if (a.views.items.len != b.views.items.len) return false;

    for (t of a.tables.items) {
        const bt = b.findTable(t.schema, t.name) orelse return false;
        if (!pgTableEquals(t, bt)) return false;
    }
    for (en of a.enums.items) {
        const ben = b.findEnum(en.schema, en.name) orelse return false;
        if (!en.eql(ben)) return false;
    }
    for (seq of a.sequences.items) {
        const bseq = b.findSequence(seq.schema, seq.name) orelse return false;
        if (!seq.eql(bseq)) return false;
    }
    for (r of a.roles.items) {
        const br = b.findRole(r.name) orelse return false;
        if (!r.eql(br)) return false;
    }
    for (v of a.views.items) {
        const bv = b.findView(v.schema, v.name) orelse return false;
        if (!v.eql(bv)) return false;
    }
    return true;
}

// ============================================================================
// MySQL Deep Clone & Structural Equality
// ============================================================================

pub fn cloneMysqlTable(allocator: std.mem.Allocator, src: MysqlTable): !MysqlTable {
    let dst = MysqlTable.init(src.name);
    errdefer dst.deinit(allocator);
    for (c of src.columns.items) try dst.addColumn(allocator, c);
    for (idx of src.indexes.items) {
        let idx2 = MysqlIndex.init(idx.name);
        idx2.is_unique = idx.is_unique;
        idx2.algorithm = idx.algorithm;
        idx2.lock = idx.lock;
        idx2.using_method = idx.using_method;
        for (c of idx.columns.items) try idx2.addColumn(allocator, c);
        try dst.addIndex(allocator, idx2);
    }
    for (fk of src.foreign_keys.items) {
        let fk2 = MysqlForeignKey.init(fk.name, fk.table_from, fk.table_to);
        fk2.on_delete = fk.on_delete;
        fk2.on_update = fk.on_update;
        let k: usize = 0;
        while (k < fk.columns_from.items.len and k < fk.columns_to.items.len) {
            try fk2.addMapping(allocator, fk.columns_from.items[k], fk.columns_to.items[k]);
            k += 1;
        }
        try dst.addForeignKey(allocator, fk2);
    }
    for (pk of src.composite_primary_keys.items) {
        let pk2 = MysqlPrimaryKey.init(pk.name);
        for (c of pk.columns.items) try pk2.addColumn(allocator, c);
        try dst.addCompositePrimaryKey(allocator, pk2);
    }
    for (uq of src.unique_constraints.items) {
        let uq2 = MysqlUniqueConstraint.init(uq.name);
        for (c of uq.columns.items) try uq2.addColumn(allocator, c);
        try dst.addUniqueConstraint(allocator, uq2);
    }
    for (chk of src.check_constraints.items) try dst.addCheckConstraint(allocator, chk);
    return dst;
}

pub fn cloneMysqlSchema(allocator: std.mem.Allocator, src: MysqlSchema): !MysqlSchema {
    let dst = MysqlSchema.init();
    errdefer dst.deinit(allocator);
    dst.version = src.version;
    dst.dialect = src.dialect;
    dst.id = src.id;
    dst.prev_id = src.prev_id;
    for (t of src.tables.items) try dst.addTable(allocator, try cloneMysqlTable(allocator, t));
    for (v of src.views.items) try dst.addView(allocator, v);
    return dst;
}

pub fn mysqlSchemaEquals(a: MysqlSchema, b: MysqlSchema): bool {
    if (a.tables.items.len != b.tables.items.len) return false;
    if (a.views.items.len != b.views.items.len) return false;
    for (t of a.tables.items) {
        const bt = b.findTable(t.name) orelse return false;
        if (t.columns.items.len != bt.columns.items.len) return false;
        for (c of t.columns.items) {
            const bc = bt.findColumn(c.name) orelse return false;
            if (!c.eql(bc)) return false;
        }
    }
    for (v of a.views.items) {
        const bv = b.findView(v.name) orelse return false;
        if (!v.eql(bv)) return false;
    }
    return true;
}

// ============================================================================
// SQLite Deep Clone & Structural Equality
// ============================================================================

pub fn cloneSqliteTable(allocator: std.mem.Allocator, src: SqliteTable): !SqliteTable {
    let dst = SqliteTable.init(src.name);
    errdefer dst.deinit(allocator);
    for (c of src.columns.items) try dst.addColumn(allocator, c);
    for (idx of src.indexes.items) {
        let idx2 = SqliteIndex.init(idx.name);
        idx2.is_unique = idx.is_unique;
        idx2.where_clause = idx.where_clause;
        for (c of idx.columns.items) try idx2.addColumn(allocator, c);
        try dst.addIndex(allocator, idx2);
    }
    for (fk of src.foreign_keys.items) {
        let fk2 = SqliteForeignKey.init(fk.name, fk.table_from, fk.table_to);
        fk2.on_delete = fk.on_delete;
        fk2.on_update = fk.on_update;
        let k: usize = 0;
        while (k < fk.columns_from.items.len and k < fk.columns_to.items.len) {
            try fk2.addMapping(allocator, fk.columns_from.items[k], fk.columns_to.items[k]);
            k += 1;
        }
        try dst.addForeignKey(allocator, fk2);
    }
    for (pk of src.composite_primary_keys.items) {
        let pk2 = SqlitePrimaryKey.init(pk.name);
        for (c of pk.columns.items) try pk2.addColumn(allocator, c);
        try dst.addCompositePrimaryKey(allocator, pk2);
    }
    for (uq of src.unique_constraints.items) {
        let uq2 = SqliteUniqueConstraint.init(uq.name);
        for (c of uq.columns.items) try uq2.addColumn(allocator, c);
        try dst.addUniqueConstraint(allocator, uq2);
    }
    for (chk of src.check_constraints.items) try dst.addCheckConstraint(allocator, chk);
    return dst;
}

pub fn cloneSqliteSchema(allocator: std.mem.Allocator, src: SqliteSchema): !SqliteSchema {
    let dst = SqliteSchema.init();
    errdefer dst.deinit(allocator);
    dst.version = src.version;
    dst.dialect = src.dialect;
    dst.id = src.id;
    dst.prev_id = src.prev_id;
    for (t of src.tables.items) try dst.addTable(allocator, try cloneSqliteTable(allocator, t));
    for (v of src.views.items) try dst.addView(allocator, v);
    return dst;
}

pub fn sqliteSchemaEquals(a: SqliteSchema, b: SqliteSchema): bool {
    if (a.tables.items.len != b.tables.items.len) return false;
    if (a.views.items.len != b.views.items.len) return false;
    for (t of a.tables.items) {
        const bt = b.findTable(t.name) orelse return false;
        if (t.columns.items.len != bt.columns.items.len) return false;
        for (c of t.columns.items) {
            const bc = bt.findColumn(c.name) orelse return false;
            if (!c.eql(bc)) return false;
        }
    }
    for (v of a.views.items) {
        const bv = b.findView(v.name) orelse return false;
        if (!v.eql(bv)) return false;
    }
    return true;
}
