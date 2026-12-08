// Full snapshot differ for PostgreSQL, MySQL, SQLite/Turso, and SingleStore.
// Detects created/deleted/renamed/moved schemas, enums, sequences, roles, tables,
// columns, indexes, foreign keys, primary keys, unique/check constraints, RLS policies,
// and views, emitting ordered `JsonStatement` lists.
// Ported from drizzle-kit@0.31.11 (src/snapshotsDiffer.ts).
const std = @import("std");
import {
    DEFAULT_PG_SCHEMA,
    Dialect,
    StringPair,
    eqlIgnoreCase,
} from "./types.cp";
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
import { sqliteRequiresTableRecreation } from "./sqlite_serializer.cp";
import { pgTypeChangeNeedsUsing } from "./pg_serializer.cp";
import { diffOrderedList } from "./json_differ.cp";
import {
    JsonStatement,
    JsonStatementKind,
    StmtColumnDef,
    StmtIndexCol,
    StmtForeignKeyDef,
    StmtUniqueDef,
    StmtCheckDef,
    StmtPkDef,
    makeCreateSchemaStmt,
    makeDropSchemaStmt,
    makeRenameSchemaStmt,
    makeDropTableStmt,
    makeRenameTableStmt,
    makeAddColumnStmt,
    makeDropColumnStmt,
    makeRenameColumnStmt,
    makeDropIndexStmt,
    makeDropFkStmt,
    makeDropUniqueStmt,
    makeDropCheckStmt,
    makeDropPkStmt,
    makeCreateCheckStmt,
    makeRlsStmt,
    makeDropViewStmt,
    makeDropEnumStmt,
    makeDropSequenceStmt,
    makeDropRoleStmt,
} from "./json_statements.cp";

// ============================================================================
// Rename Hints (interactive or programmatic rename resolution)
// ============================================================================

pub struct TableRenameHint {
    pub schema: []const u8 = DEFAULT_PG_SCHEMA,
    pub from_name: []const u8 = "",
    pub to_name: []const u8 = "",
}

pub struct ColumnRenameHint {
    pub schema: []const u8 = DEFAULT_PG_SCHEMA,
    pub table_name: []const u8 = "",
    pub from_name: []const u8 = "",
    pub to_name: []const u8 = "",
}

pub struct DiffOptions {
    pub schema_renames: []const StringPair = &.{},
    pub table_renames: []const TableRenameHint = &.{},
    pub column_renames: []const ColumnRenameHint = &.{},
    pub enum_renames: []const TableRenameHint = &.{},
    pub sequence_renames: []const TableRenameHint = &.{},
    pub view_renames: []const TableRenameHint = &.{},
    pub manage_roles: bool = false,
}

// ============================================================================
// PostgreSQL Snapshot Differ
// ============================================================================

/// Diffs two `PgSchema` snapshots (`prev` -> `cur`) and returns the list of `JsonStatement` operations.
pub fn diffPgSnapshots(
    allocator: std.mem.Allocator,
    prev: PgSchema,
    cur: PgSchema,
    opts: DiffOptions,
): !std.ArrayListUnmanaged(JsonStatement) {
    let stmts = std.ArrayListUnmanaged(JsonStatement).empty;
    errdefer {
        for (*st of stmts.items) st.deinit(allocator);
        stmts.deinit(allocator);
    }

    // 1. Schemas (create / rename / drop)
    try diffPgSchemas(allocator, &stmts, prev, cur, opts);

    // 2. Enums (create / rename / add value / drop value / drop)
    try diffPgEnums(allocator, &stmts, prev, cur, opts);

    // 3. Sequences (create / rename / alter / drop)
    try diffPgSequences(allocator, &stmts, prev, cur, opts);

    // 4. Roles (create / alter / drop)
    if (opts.manage_roles or prev.roles.items.len > 0 or cur.roles.items.len > 0) {
        try diffPgRoles(allocator, &stmts, prev, cur);
    }

    // 5. Tables (create / rename / alter / drop)
    try diffPgTables(allocator, &stmts, prev, cur, opts);

    // 6. Views (create / rename / alter definition / drop)
    try diffPgViews(allocator, &stmts, prev, cur, opts);

    return stmts;
}

fn diffPgSchemas(
    allocator: std.mem.Allocator,
    stmts: *std.ArrayListUnmanaged(JsonStatement),
    prev: PgSchema,
    cur: PgSchema,
    opts: DiffOptions,
): !void {
    // Emit renames
    for (rn of opts.schema_renames) {
        if (prev.hasSchema(rn.key) and cur.hasSchema(rn.value)) {
            try stmts.append(allocator, makeRenameSchemaStmt(rn.key, rn.value));
        }
    }
    // Created schemas
    for (s of cur.schemas.items) {
        if (std.mem.eql(u8, s, DEFAULT_PG_SCHEMA)) continue;
        if (!prev.hasSchema(s) and !isSchemaRenameTarget(opts.schema_renames, s)) {
            try stmts.append(allocator, makeCreateSchemaStmt(s));
        }
    }
    // Dropped schemas
    for (s of prev.schemas.items) {
        if (std.mem.eql(u8, s, DEFAULT_PG_SCHEMA)) continue;
        if (!cur.hasSchema(s) and !isSchemaRenameSource(opts.schema_renames, s)) {
            try stmts.append(allocator, makeDropSchemaStmt(s));
        }
    }
}

fn diffPgEnums(
    allocator: std.mem.Allocator,
    stmts: *std.ArrayListUnmanaged(JsonStatement),
    prev: PgSchema,
    cur: PgSchema,
    opts: DiffOptions,
): !void {
    for (en of cur.enums.items) {
        if (renamed_from := findTableRenameSource(opts.enum_renames, en.schema, en.name)) {
            if (prev_en := prev.findEnum(en.schema, renamed_from)) {
                let rstmt = JsonStatement.init(.rename_type_enum, .postgresql);
                rstmt.schema = en.schema;
                rstmt.old_name = renamed_from;
                rstmt.new_name = en.name;
                try stmts.append(allocator, rstmt);
                try diffPgEnumValues(allocator, stmts, prev_en, en);
                continue;
            }
        }
        if (prev_en := prev.findEnum(en.schema, en.name)) {
            try diffPgEnumValues(allocator, stmts, prev_en, en);
        } else {
            let st = JsonStatement.init(.create_type_enum, .postgresql);
            st.schema = en.schema;
            st.name = en.name;
            for (v of en.values.items) {
                try st.values.append(allocator, v);
            }
            try stmts.append(allocator, st);
        }
    }

    for (pen of prev.enums.items) {
        if (findTableRenameTarget(opts.enum_renames, pen.schema, pen.name) != null) continue;
        if (cur.findEnum(pen.schema, pen.name) == null) {
            try stmts.append(allocator, makeDropEnumStmt(pen.schema, pen.name));
        }
    }
}

fn diffPgEnumValues(
    allocator: std.mem.Allocator,
    stmts: *std.ArrayListUnmanaged(JsonStatement),
    prev_en: PgEnum,
    cur_en: PgEnum,
): !void {
    let vdiff = try diffOrderedList(allocator, prev_en.values.items, cur_en.values.items);
    defer vdiff.deinit(allocator);

    for (added of vdiff.added.items) {
        let st = JsonStatement.init(.alter_type_add_value, .postgresql);
        st.schema = cur_en.schema;
        st.name = cur_en.name;
        st.new_name = added.value;
        st.before_value = added.before_value;
        try stmts.append(allocator, st);
    }
    for (del_val of vdiff.deleted.items) {
        let st = JsonStatement.init(.alter_type_drop_value, .postgresql);
        st.schema = cur_en.schema;
        st.name = cur_en.name;
        st.old_name = del_val;
        for (v of cur_en.values.items) {
            try st.values.append(allocator, v);
        }
        try stmts.append(allocator, st);
    }
}

fn diffPgSequences(
    allocator: std.mem.Allocator,
    stmts: *std.ArrayListUnmanaged(JsonStatement),
    prev: PgSchema,
    cur: PgSchema,
    opts: DiffOptions,
): !void {
    for (seq of cur.sequences.items) {
        if (renamed_from := findTableRenameSource(opts.sequence_renames, seq.schema, seq.name)) {
            if (prev_seq := prev.findSequence(seq.schema, renamed_from)) {
                let rstmt = JsonStatement.init(.rename_sequence, .postgresql);
                rstmt.schema = seq.schema;
                rstmt.old_name = renamed_from;
                rstmt.new_name = seq.name;
                try stmts.append(allocator, rstmt);
                if (!seqPropsEqual(prev_seq, seq)) {
                    try stmts.append(allocator, makeSequenceStmt(.alter_sequence, seq));
                }
                continue;
            }
        }
        if (prev_seq := prev.findSequence(seq.schema, seq.name)) {
            if (!seqPropsEqual(prev_seq, seq)) {
                try stmts.append(allocator, makeSequenceStmt(.alter_sequence, seq));
            }
        } else {
            try stmts.append(allocator, makeSequenceStmt(.create_sequence, seq));
        }
    }
    for (pseq of prev.sequences.items) {
        if (findTableRenameTarget(opts.sequence_renames, pseq.schema, pseq.name) != null) continue;
        if (cur.findSequence(pseq.schema, pseq.name) == null) {
            try stmts.append(allocator, makeDropSequenceStmt(pseq.schema, pseq.name));
        }
    }
}

fn seqPropsEqual(a: PgSequence, b: PgSequence): bool {
    return std.mem.eql(u8, a.increment, b.increment) and
        std.mem.eql(u8, a.min_value, b.min_value) and
        std.mem.eql(u8, a.max_value, b.max_value) and
        std.mem.eql(u8, a.start_with, b.start_with) and
        std.mem.eql(u8, a.cache, b.cache) and
        a.cycle == b.cycle;
}

fn makeSequenceStmt(kind: JsonStatementKind, seq: PgSequence): JsonStatement {
    let st = JsonStatement.init(kind, .postgresql);
    st.schema = seq.schema;
    st.name = seq.name;
    st.increment = seq.increment;
    st.min_value = seq.min_value;
    st.max_value = seq.max_value;
    st.start_with = seq.start_with;
    st.cache = seq.cache;
    st.cycle = seq.cycle;
    return st;
}

fn diffPgRoles(
    allocator: std.mem.Allocator,
    stmts: *std.ArrayListUnmanaged(JsonStatement),
    prev: PgSchema,
    cur: PgSchema,
): !void {
    for (r of cur.roles.items) {
        if (pr := prev.findRole(r.name)) {
            if (!pr.eql(r)) {
                let st = JsonStatement.init(.alter_role, .postgresql);
                st.name = r.name;
                st.create_db = r.create_db;
                st.create_role = r.create_role;
                st.inherit = r.inherit;
                try stmts.append(allocator, st);
            }
        } else {
            let st = JsonStatement.init(.create_role, .postgresql);
            st.name = r.name;
            st.create_db = r.create_db;
            st.create_role = r.create_role;
            st.inherit = r.inherit;
            try stmts.append(allocator, st);
        }
    }
    for (pr of prev.roles.items) {
        if (cur.findRole(pr.name) == null) {
            try stmts.append(allocator, makeDropRoleStmt(pr.name));
        }
    }
}

fn diffPgTables(
    allocator: std.mem.Allocator,
    stmts: *std.ArrayListUnmanaged(JsonStatement),
    prev: PgSchema,
    cur: PgSchema,
    opts: DiffOptions,
): !void {
    for (t of cur.tables.items) {
        // Check if this table was renamed from an existing table in `prev`
        if (renamed_from := findTableRenameSource(opts.table_renames, t.schema, t.name)) {
            if (prev_t := prev.findTable(t.schema, renamed_from)) {
                try stmts.append(allocator, makeRenameTableStmt(.postgresql, t.schema, renamed_from, t.name));
                try diffPgTableBody(allocator, stmts, prev_t, t, opts);
                continue;
            }
        }

        if (prev_t := prev.findTable(t.schema, t.name)) {
            try diffPgTableBody(allocator, stmts, prev_t, t, opts);
        } else {
            // New table -> emit create_table + indexes + fks + rls + policies
            try emitCreatePgTable(allocator, stmts, t);
        }
    }

    // Dropped tables
    for (pt of prev.tables.items) {
        if (findTableRenameTarget(opts.table_renames, pt.schema, pt.name) != null) continue;
        if (cur.findTable(pt.schema, pt.name) == null) {
            try stmts.append(allocator, makeDropTableStmt(.postgresql, pt.schema, pt.name));
        }
    }
}

fn emitCreatePgTable(
    allocator: std.mem.Allocator,
    stmts: *std.ArrayListUnmanaged(JsonStatement),
    t: PgTable,
): !void {
    let st = JsonStatement.init(.create_table, .postgresql);
    st.schema = t.schema;
    st.table_name = t.name;
    for (col of t.columns.items) {
        try st.columns.append(allocator, pgColToStmtDef(col));
    }
    for (pk of t.composite_primary_keys.items) {
        let pkd = StmtPkDef{ .name = pk.name };
        for (c of pk.columns.items) try pkd.columns.append(allocator, c);
        try st.composite_pks.append(allocator, pkd);
    }
    for (uq of t.unique_constraints.items) {
        let uqd = StmtUniqueDef{ .name = uq.name, .nulls_not_distinct = uq.nulls_not_distinct };
        for (c of uq.columns.items) try uqd.columns.append(allocator, c);
        try st.uniques.append(allocator, uqd);
    }
    for (chk of t.check_constraints.items) {
        try st.checks.append(allocator, StmtCheckDef{ .name = chk.name, .value = chk.value });
    }
    try stmts.append(allocator, st);

    // Emit FKs as separate ALTER TABLE ADD CONSTRAINT (matches Drizzle-Kit PG behavior)
    for (fk of t.foreign_keys.items) {
        try stmts.append(allocator, try pgFkToStmt(allocator, fk));
    }
    // Emit indexes
    for (idx of t.indexes.items) {
        try stmts.append(allocator, try pgIndexToStmt(allocator, t.schema, t.name, idx));
    }
    // Emit RLS & Policies
    if (t.is_rls_enabled) {
        try stmts.append(allocator, makeRlsStmt(true, t.schema, t.name));
    }
    for (pol of t.policies.items) {
        try stmts.append(allocator, try pgPolicyToStmt(allocator, .create_policy, t.schema, t.name, pol));
    }
}

fn diffPgTableBody(
    allocator: std.mem.Allocator,
    stmts: *std.ArrayListUnmanaged(JsonStatement),
    prev_t: PgTable,
    cur_t: PgTable,
    opts: DiffOptions,
): !void {
    // 1. Columns (add / rename / alter / drop)
    for (col of cur_t.columns.items) {
        let prev_col_opt: PgColumn? = null;
        if (rn_from := findColRenameSource(opts.column_renames, cur_t.schema, cur_t.name, col.name)) {
            if (pc := prev_t.findColumn(rn_from)) {
                try stmts.append(allocator, makeRenameColumnStmt(.postgresql, cur_t.schema, cur_t.name, rn_from, col.name));
                prev_col_opt = pc;
            }
        }
        if (prev_col_opt == null) {
            prev_col_opt = prev_t.findColumn(col.name);
        }

        if (prev_col := prev_col_opt) {
            try diffPgColumn(allocator, stmts, cur_t.schema, cur_t.name, prev_col, col);
        } else {
            try stmts.append(allocator, makeAddColumnStmt(.postgresql, cur_t.schema, cur_t.name, pgColToStmtDef(col)));
        }
    }

    for (pcol of prev_t.columns.items) {
        if (findColRenameTarget(opts.column_renames, cur_t.schema, cur_t.name, pcol.name) != null) continue;
        if (cur_t.findColumn(pcol.name) == null) {
            try stmts.append(allocator, makeDropColumnStmt(.postgresql, cur_t.schema, cur_t.name, pcol.name));
        }
    }

    // 2. Composite primary keys
    for (pk of cur_t.composite_primary_keys.items) {
        if (ppk := prev_t.findCompositePk(pk.name)) {
            if (!ppk.eql(pk)) {
                try stmts.append(allocator, makeDropPkStmt(.postgresql, cur_t.schema, cur_t.name, ppk.name));
                try stmts.append(allocator, try pgPkToStmt(allocator, cur_t.schema, cur_t.name, pk));
            }
        } else {
            try stmts.append(allocator, try pgPkToStmt(allocator, cur_t.schema, cur_t.name, pk));
        }
    }
    for (ppk of prev_t.composite_primary_keys.items) {
        if (cur_t.findCompositePk(ppk.name) == null) {
            try stmts.append(allocator, makeDropPkStmt(.postgresql, cur_t.schema, cur_t.name, ppk.name));
        }
    }

    // 3. Unique constraints
    for (uq of cur_t.unique_constraints.items) {
        if (puq := prev_t.findUnique(uq.name)) {
            if (!puq.eql(uq)) {
                try stmts.append(allocator, makeDropUniqueStmt(.postgresql, cur_t.schema, cur_t.name, puq.name));
                try stmts.append(allocator, try pgUniqueToStmt(allocator, cur_t.schema, cur_t.name, uq));
            }
        } else {
            try stmts.append(allocator, try pgUniqueToStmt(allocator, cur_t.schema, cur_t.name, uq));
        }
    }
    for (puq of prev_t.unique_constraints.items) {
        if (cur_t.findUnique(puq.name) == null) {
            try stmts.append(allocator, makeDropUniqueStmt(.postgresql, cur_t.schema, cur_t.name, puq.name));
        }
    }

    // 4. Check constraints
    for (chk of cur_t.check_constraints.items) {
        if (pchk := prev_t.findCheck(chk.name)) {
            if (!pchk.eql(chk)) {
                try stmts.append(allocator, makeDropCheckStmt(.postgresql, cur_t.schema, cur_t.name, pchk.name));
                try stmts.append(allocator, makeCreateCheckStmt(.postgresql, cur_t.schema, cur_t.name, chk.name, chk.value));
            }
        } else {
            try stmts.append(allocator, makeCreateCheckStmt(.postgresql, cur_t.schema, cur_t.name, chk.name, chk.value));
        }
    }
    for (pchk of prev_t.check_constraints.items) {
        if (cur_t.findCheck(pchk.name) == null) {
            try stmts.append(allocator, makeDropCheckStmt(.postgresql, cur_t.schema, cur_t.name, pchk.name));
        }
    }

    // 5. Foreign keys
    for (fk of cur_t.foreign_keys.items) {
        if (pfk := prev_t.findForeignKey(fk.name)) {
            if (!pfk.eql(fk)) {
                try stmts.append(allocator, makeDropFkStmt(.postgresql, cur_t.schema, cur_t.name, pfk.name));
                try stmts.append(allocator, try pgFkToStmt(allocator, fk));
            }
        } else {
            try stmts.append(allocator, try pgFkToStmt(allocator, fk));
        }
    }
    for (pfk of prev_t.foreign_keys.items) {
        if (cur_t.findForeignKey(pfk.name) == null) {
            try stmts.append(allocator, makeDropFkStmt(.postgresql, cur_t.schema, cur_t.name, pfk.name));
        }
    }

    // 6. Indexes
    for (idx of cur_t.indexes.items) {
        if (pidx := prev_t.findIndex(idx.name)) {
            if (!pidx.eql(idx)) {
                try stmts.append(allocator, makeDropIndexStmt(.postgresql, cur_t.schema, cur_t.name, pidx.name));
                try stmts.append(allocator, try pgIndexToStmt(allocator, cur_t.schema, cur_t.name, idx));
            }
        } else {
            try stmts.append(allocator, try pgIndexToStmt(allocator, cur_t.schema, cur_t.name, idx));
        }
    }
    for (pidx of prev_t.indexes.items) {
        if (cur_t.findIndex(pidx.name) == null) {
            try stmts.append(allocator, makeDropIndexStmt(.postgresql, cur_t.schema, cur_t.name, pidx.name));
        }
    }

    // 7. RLS toggle & Policies
    if (prev_t.is_rls_enabled != cur_t.is_rls_enabled) {
        try stmts.append(allocator, makeRlsStmt(cur_t.is_rls_enabled, cur_t.schema, cur_t.name));
    }
    for (pol of cur_t.policies.items) {
        if (ppol := prev_t.findPolicy(pol.name)) {
            if (!ppol.eql(pol)) {
                try stmts.append(allocator, try pgPolicyToStmt(allocator, .alter_policy, cur_t.schema, cur_t.name, pol));
            }
        } else {
            try stmts.append(allocator, try pgPolicyToStmt(allocator, .create_policy, cur_t.schema, cur_t.name, pol));
        }
    }
    for (ppol of prev_t.policies.items) {
        if (cur_t.findPolicy(ppol.name) == null) {
            let dp = JsonStatement.init(.drop_policy, .postgresql);
            dp.schema = cur_t.schema;
            dp.table_name = cur_t.name;
            dp.name = ppol.name;
            try stmts.append(allocator, dp);
        }
    }
}

fn diffPgColumn(
    allocator: std.mem.Allocator,
    stmts: *std.ArrayListUnmanaged(JsonStatement),
    schema: []const u8,
    table_name: []const u8,
    prev: PgColumn,
    cur: PgColumn,
): !void {
    // Type change
    if (!std.mem.eql(u8, prev.col_type, cur.col_type) or !optStrEql(prev.type_schema, cur.type_schema)) {
        let st = JsonStatement.init(.alter_table_alter_column_set_type, .postgresql);
        st.schema = schema;
        st.table_name = table_name;
        st.column = pgColToStmtDef(cur);
        st.old_type = prev.col_type;
        st.new_type = cur.col_type;
        if (pgTypeChangeNeedsUsing(prev.col_type, cur.col_type)) {
            st.using_expr = cur.name;
        }
        try stmts.append(allocator, st);
    }

    // Default change
    if (!optStrEql(prev.default_val, cur.default_val)) {
        if (cur.default_val != null) {
            let st = JsonStatement.init(.alter_table_alter_column_set_default, .postgresql);
            st.schema = schema;
            st.table_name = table_name;
            st.column = pgColToStmtDef(cur);
            try stmts.append(allocator, st);
        } else {
            let st = JsonStatement.init(.alter_table_alter_column_drop_default, .postgresql);
            st.schema = schema;
            st.table_name = table_name;
            st.column = pgColToStmtDef(cur);
            try stmts.append(allocator, st);
        }
    }

    // NOT NULL change
    if (prev.not_null != cur.not_null) {
        const kind: JsonStatementKind = if (cur.not_null)
            .alter_table_alter_column_set_notnull
        else
            .alter_table_alter_column_drop_notnull;
        let st = JsonStatement.init(kind, .postgresql);
        st.schema = schema;
        st.table_name = table_name;
        st.column = pgColToStmtDef(cur);
        try stmts.append(allocator, st);
    }

    // Identity change
    if (prev.identity == null and cur.identity != null) {
        let st = JsonStatement.init(.alter_table_alter_column_set_identity, .postgresql);
        st.schema = schema;
        st.table_name = table_name;
        st.column = pgColToStmtDef(cur);
        try stmts.append(allocator, st);
    } else if (prev.identity != null and cur.identity == null) {
        let st = JsonStatement.init(.alter_table_alter_column_drop_identity, .postgresql);
        st.schema = schema;
        st.table_name = table_name;
        st.column = pgColToStmtDef(cur);
        try stmts.append(allocator, st);
    }

    // Generated expression change
    if (prev.generated != null and cur.generated == null) {
        let st = JsonStatement.init(.alter_table_alter_column_drop_generated, .postgresql);
        st.schema = schema;
        st.table_name = table_name;
        st.column = pgColToStmtDef(cur);
        try stmts.append(allocator, st);
    } else if (prev.generated == null and cur.generated != null) {
        let st = JsonStatement.init(.alter_table_alter_column_set_generated, .postgresql);
        st.schema = schema;
        st.table_name = table_name;
        st.column = pgColToStmtDef(cur);
        try stmts.append(allocator, st);
    }
}

fn diffPgViews(
    allocator: std.mem.Allocator,
    stmts: *std.ArrayListUnmanaged(JsonStatement),
    prev: PgSchema,
    cur: PgSchema,
    opts: DiffOptions,
): !void {
    for (v of cur.views.items) {
        if (v.is_existing) continue;
        if (rn_from := findTableRenameSource(opts.view_renames, v.schema, v.name)) {
            if (pv := prev.findView(v.schema, rn_from)) {
                let rst = JsonStatement.init(.rename_view, .postgresql);
                rst.schema = v.schema;
                rst.old_name = rn_from;
                rst.new_name = v.name;
                rst.materialized = v.materialized;
                try stmts.append(allocator, rst);
                if (!std.mem.eql(u8, pv.definition, v.definition)) {
                    try stmts.append(allocator, makeDropViewStmt(.postgresql, v.schema, v.name, v.materialized));
                    try stmts.append(allocator, pgViewToCreateStmt(v));
                }
                continue;
            }
        }
        if (pv := prev.findView(v.schema, v.name)) {
            if (!pv.eql(v)) {
                try stmts.append(allocator, makeDropViewStmt(.postgresql, pv.schema, pv.name, pv.materialized));
                try stmts.append(allocator, pgViewToCreateStmt(v));
            }
        } else {
            try stmts.append(allocator, pgViewToCreateStmt(v));
        }
    }
    for (pv of prev.views.items) {
        if (pv.is_existing) continue;
        if (findTableRenameTarget(opts.view_renames, pv.schema, pv.name) != null) continue;
        if (cur.findView(pv.schema, pv.name) == null) {
            try stmts.append(allocator, makeDropViewStmt(.postgresql, pv.schema, pv.name, pv.materialized));
        }
    }
}

fn pgViewToCreateStmt(v: PgView): JsonStatement {
    let st = JsonStatement.init(.create_view, .postgresql);
    st.schema = v.schema;
    st.name = v.name;
    st.definition = v.definition;
    st.materialized = v.materialized;
    st.with_no_data = v.with_no_data;
    st.tablespace = v.tablespace;
    return st;
}

// ============================================================================
// MySQL Snapshot Differ
// ============================================================================

/// Diffs two `MysqlSchema` snapshots (`prev` -> `cur`).
pub fn diffMysqlSnapshots(
    allocator: std.mem.Allocator,
    prev: MysqlSchema,
    cur: MysqlSchema,
    opts: DiffOptions,
): !std.ArrayListUnmanaged(JsonStatement) {
    let stmts = std.ArrayListUnmanaged(JsonStatement).empty;
    errdefer {
        for (*st of stmts.items) st.deinit(allocator);
        stmts.deinit(allocator);
    }

    for (t of cur.tables.items) {
        if (rn_from := findTableRenameSource(opts.table_renames, "", t.name)) {
            if (prev_t := prev.findTable(rn_from)) {
                try stmts.append(allocator, makeRenameTableStmt(.mysql, "", rn_from, t.name));
                try diffMysqlTableBody(allocator, &stmts, prev_t, t, opts);
                continue;
            }
        }
        if (prev_t := prev.findTable(t.name)) {
            try diffMysqlTableBody(allocator, &stmts, prev_t, t, opts);
        } else {
            try emitCreateMysqlTable(allocator, &stmts, t);
        }
    }

    for (pt of prev.tables.items) {
        if (findTableRenameTarget(opts.table_renames, "", pt.name) != null) continue;
        if (cur.findTable(pt.name) == null) {
            try stmts.append(allocator, makeDropTableStmt(.mysql, "", pt.name));
        }
    }

    // Views
    for (v of cur.views.items) {
        if (v.is_existing) continue;
        if (pv := prev.findView(v.name)) {
            if (!pv.eql(v)) {
                try stmts.append(allocator, makeDropViewStmt(.mysql, "", pv.name, false));
                try stmts.append(allocator, mysqlViewToCreateStmt(v));
            }
        } else {
            try stmts.append(allocator, mysqlViewToCreateStmt(v));
        }
    }
    for (pv of prev.views.items) {
        if (pv.is_existing) continue;
        if (cur.findView(pv.name) == null) {
            try stmts.append(allocator, makeDropViewStmt(.mysql, "", pv.name, false));
        }
    }

    return stmts;
}

fn emitCreateMysqlTable(
    allocator: std.mem.Allocator,
    stmts: *std.ArrayListUnmanaged(JsonStatement),
    t: MysqlTable,
): !void {
    let st = JsonStatement.init(.create_table, .mysql);
    st.table_name = t.name;
    for (col of t.columns.items) {
        try st.columns.append(allocator, mysqlColToStmtDef(col));
    }
    for (pk of t.composite_primary_keys.items) {
        let pkd = StmtPkDef{ .name = pk.name };
        for (c of pk.columns.items) try pkd.columns.append(allocator, c);
        try st.composite_pks.append(allocator, pkd);
    }
    for (uq of t.unique_constraints.items) {
        let uqd = StmtUniqueDef{ .name = uq.name };
        for (c of uq.columns.items) try uqd.columns.append(allocator, c);
        try st.uniques.append(allocator, uqd);
    }
    for (chk of t.check_constraints.items) {
        try st.checks.append(allocator, StmtCheckDef{ .name = chk.name, .value = chk.value });
    }
    try stmts.append(allocator, st);

    for (fk of t.foreign_keys.items) {
        let fst = JsonStatement.init(.create_fk, .mysql);
        fst.table_name = fk.table_from;
        fst.name = fk.name;
        fst.ref_table = fk.table_to;
        fst.on_delete = fk.on_delete;
        fst.on_update = fk.on_update;
        for (c of fk.columns_from.items) try fst.col_names.append(allocator, c);
        for (c of fk.columns_to.items) try fst.ref_col_names.append(allocator, c);
        try stmts.append(allocator, fst);
    }
    for (idx of t.indexes.items) {
        let ist = JsonStatement.init(.create_index, .mysql);
        ist.table_name = t.name;
        ist.name = idx.name;
        ist.is_unique = idx.is_unique;
        ist.algorithm = idx.algorithm;
        ist.lock = idx.lock;
        if (u := idx.using_method) ist.method = u;
        for (c of idx.columns.items) try ist.col_names.append(allocator, c);
        try stmts.append(allocator, ist);
    }
}

fn diffMysqlTableBody(
    allocator: std.mem.Allocator,
    stmts: *std.ArrayListUnmanaged(JsonStatement),
    prev_t: MysqlTable,
    cur_t: MysqlTable,
    opts: DiffOptions,
): !void {
    for (col of cur_t.columns.items) {
        let prev_col_opt: MysqlColumn? = null;
        if (rn_from := findColRenameSource(opts.column_renames, "", cur_t.name, col.name)) {
            if (pc := prev_t.findColumn(rn_from)) {
                try stmts.append(allocator, makeRenameColumnStmt(.mysql, "", cur_t.name, rn_from, col.name));
                prev_col_opt = pc;
            }
        }
        if (prev_col_opt == null) prev_col_opt = prev_t.findColumn(col.name);

        if (prev_col := prev_col_opt) {
            if (!prev_col.eql(col)) {
                let mst = JsonStatement.init(.alter_table_modify_column, .mysql);
                mst.table_name = cur_t.name;
                mst.column = mysqlColToStmtDef(col);
                try stmts.append(allocator, mst);
            }
        } else {
            try stmts.append(allocator, makeAddColumnStmt(.mysql, "", cur_t.name, mysqlColToStmtDef(col)));
        }
    }
    for (pcol of prev_t.columns.items) {
        if (findColRenameTarget(opts.column_renames, "", cur_t.name, pcol.name) != null) continue;
        if (cur_t.findColumn(pcol.name) == null) {
            try stmts.append(allocator, makeDropColumnStmt(.mysql, "", cur_t.name, pcol.name));
        }
    }

    // Foreign keys
    for (fk of cur_t.foreign_keys.items) {
        if (pfk := prev_t.findForeignKey(fk.name)) {
            if (!pfk.eql(fk)) {
                try stmts.append(allocator, makeDropFkStmt(.mysql, "", cur_t.name, pfk.name));
                let fst = JsonStatement.init(.create_fk, .mysql);
                fst.table_name = fk.table_from;
                fst.name = fk.name;
                fst.ref_table = fk.table_to;
                fst.on_delete = fk.on_delete;
                fst.on_update = fk.on_update;
                for (c of fk.columns_from.items) try fst.col_names.append(allocator, c);
                for (c of fk.columns_to.items) try fst.ref_col_names.append(allocator, c);
                try stmts.append(allocator, fst);
            }
        } else {
            let fst = JsonStatement.init(.create_fk, .mysql);
            fst.table_name = fk.table_from;
            fst.name = fk.name;
            fst.ref_table = fk.table_to;
            fst.on_delete = fk.on_delete;
            fst.on_update = fk.on_update;
            for (c of fk.columns_from.items) try fst.col_names.append(allocator, c);
            for (c of fk.columns_to.items) try fst.ref_col_names.append(allocator, c);
            try stmts.append(allocator, fst);
        }
    }
    for (pfk of prev_t.foreign_keys.items) {
        if (cur_t.findForeignKey(pfk.name) == null) {
            try stmts.append(allocator, makeDropFkStmt(.mysql, "", cur_t.name, pfk.name));
        }
    }

    // Indexes
    for (idx of cur_t.indexes.items) {
        if (pidx := prev_t.findIndex(idx.name)) {
            if (!pidx.eql(idx)) {
                try stmts.append(allocator, makeDropIndexStmt(.mysql, "", cur_t.name, pidx.name));
                let ist = JsonStatement.init(.create_index, .mysql);
                ist.table_name = cur_t.name;
                ist.name = idx.name;
                ist.is_unique = idx.is_unique;
                for (c of idx.columns.items) try ist.col_names.append(allocator, c);
                try stmts.append(allocator, ist);
            }
        } else {
            let ist = JsonStatement.init(.create_index, .mysql);
            ist.table_name = cur_t.name;
            ist.name = idx.name;
            ist.is_unique = idx.is_unique;
            for (c of idx.columns.items) try ist.col_names.append(allocator, c);
            try stmts.append(allocator, ist);
        }
    }
    for (pidx of prev_t.indexes.items) {
        if (cur_t.findIndex(pidx.name) == null) {
            try stmts.append(allocator, makeDropIndexStmt(.mysql, "", cur_t.name, pidx.name));
        }
    }
}

fn mysqlViewToCreateStmt(v: MysqlView): JsonStatement {
    let st = JsonStatement.init(.create_view, .mysql);
    st.name = v.name;
    st.definition = v.definition;
    st.algorithm = v.algorithm.sqlKeyword();
    st.sql_security = v.sql_security.sqlKeyword();
    st.with_check_option = v.with_check_option;
    st.view_replace = v.replace;
    return st;
}

// ============================================================================
// SQLite / Turso Snapshot Differ (with 12-Step Table Recreation)
// ============================================================================

/// Diffs two `SqliteSchema` snapshots (`prev` -> `cur`).
pub fn diffSqliteSnapshots(
    allocator: std.mem.Allocator,
    prev: SqliteSchema,
    cur: SqliteSchema,
    opts: DiffOptions,
): !std.ArrayListUnmanaged(JsonStatement) {
    let stmts = std.ArrayListUnmanaged(JsonStatement).empty;
    errdefer {
        for (*st of stmts.items) st.deinit(allocator);
        stmts.deinit(allocator);
    }

    for (t of cur.tables.items) {
        if (rn_from := findTableRenameSource(opts.table_renames, "", t.name)) {
            if (prev_t := prev.findTable(rn_from)) {
                try stmts.append(allocator, makeRenameTableStmt(.sqlite, "", rn_from, t.name));
                try diffSqliteTableBody(allocator, &stmts, prev_t, t, opts);
                continue;
            }
        }
        if (prev_t := prev.findTable(t.name)) {
            try diffSqliteTableBody(allocator, &stmts, prev_t, t, opts);
        } else {
            try emitCreateSqliteTable(allocator, &stmts, t);
        }
    }

    for (pt of prev.tables.items) {
        if (findTableRenameTarget(opts.table_renames, "", pt.name) != null) continue;
        if (cur.findTable(pt.name) == null) {
            try stmts.append(allocator, makeDropTableStmt(.sqlite, "", pt.name));
        }
    }

    // Views
    for (v of cur.views.items) {
        if (v.is_existing) continue;
        if (pv := prev.findView(v.name)) {
            if (!pv.eql(v)) {
                try stmts.append(allocator, makeDropViewStmt(.sqlite, "", pv.name, false));
                let vst = JsonStatement.init(.create_view, .sqlite);
                vst.name = v.name;
                vst.definition = v.definition;
                try stmts.append(allocator, vst);
            }
        } else {
            let vst = JsonStatement.init(.create_view, .sqlite);
            vst.name = v.name;
            vst.definition = v.definition;
            try stmts.append(allocator, vst);
        }
    }
    for (pv of prev.views.items) {
        if (pv.is_existing) continue;
        if (cur.findView(pv.name) == null) {
            try stmts.append(allocator, makeDropViewStmt(.sqlite, "", pv.name, false));
        }
    }

    return stmts;
}

fn emitCreateSqliteTable(
    allocator: std.mem.Allocator,
    stmts: *std.ArrayListUnmanaged(JsonStatement),
    t: SqliteTable,
): !void {
    let st = JsonStatement.init(.create_table, .sqlite);
    st.table_name = t.name;
    for (col of t.columns.items) {
        try st.columns.append(allocator, sqliteColToStmtDef(col));
    }
    for (pk of t.composite_primary_keys.items) {
        let pkd = StmtPkDef{ .name = pk.name };
        for (c of pk.columns.items) try pkd.columns.append(allocator, c);
        try st.composite_pks.append(allocator, pkd);
    }
    for (fk of t.foreign_keys.items) {
        let fkd = StmtForeignKeyDef{
            .name = fk.name,
            .table_from = fk.table_from,
            .table_to = fk.table_to,
            .on_delete = fk.on_delete,
            .on_update = fk.on_update,
        };
        for (c of fk.columns_from.items) try fkd.columns_from.append(allocator, c);
        for (c of fk.columns_to.items) try fkd.columns_to.append(allocator, c);
        try st.foreign_keys.append(allocator, fkd);
    }
    for (chk of t.check_constraints.items) {
        try st.checks.append(allocator, StmtCheckDef{ .name = chk.name, .value = chk.value });
    }
    try stmts.append(allocator, st);

    for (idx of t.indexes.items) {
        let ist = JsonStatement.init(.create_index, .sqlite);
        ist.table_name = t.name;
        ist.name = idx.name;
        ist.is_unique = idx.is_unique;
        ist.where_clause = idx.where_clause;
        for (c of idx.columns.items) try ist.col_names.append(allocator, c);
        try stmts.append(allocator, ist);
    }
}

fn diffSqliteTableBody(
    allocator: std.mem.Allocator,
    stmts: *std.ArrayListUnmanaged(JsonStatement),
    prev_t: SqliteTable,
    cur_t: SqliteTable,
    opts: DiffOptions,
): !void {
    if (sqliteRequiresTableRecreation(prev_t, cur_t)) {
        // Emit sqlite_recreate_table containing new columns, FKs, PKs, checks, and shared columns to copy
        let st = JsonStatement.init(.sqlite_recreate_table, .sqlite);
        st.table_name = cur_t.name;
        for (col of cur_t.columns.items) {
            try st.columns.append(allocator, sqliteColToStmtDef(col));
            if (prev_t.findColumn(col.name) != null) {
                try st.col_names.append(allocator, col.name);
            }
        }
        for (pk of cur_t.composite_primary_keys.items) {
            let pkd = StmtPkDef{ .name = pk.name };
            for (c of pk.columns.items) try pkd.columns.append(allocator, c);
            try st.composite_pks.append(allocator, pkd);
        }
        for (fk of cur_t.foreign_keys.items) {
            let fkd = StmtForeignKeyDef{
                .name = fk.name,
                .table_from = fk.table_from,
                .table_to = fk.table_to,
                .on_delete = fk.on_delete,
                .on_update = fk.on_update,
            };
            for (c of fk.columns_from.items) try fkd.columns_from.append(allocator, c);
            for (c of fk.columns_to.items) try fkd.columns_to.append(allocator, c);
            try st.foreign_keys.append(allocator, fkd);
        }
        for (chk of cur_t.check_constraints.items) {
            try st.checks.append(allocator, StmtCheckDef{ .name = chk.name, .value = chk.value });
        }
        try stmts.append(allocator, st);

        // Re-create all indexes on the recreated table
        for (idx of cur_t.indexes.items) {
            let ist = JsonStatement.init(.create_index, .sqlite);
            ist.table_name = cur_t.name;
            ist.name = idx.name;
            ist.is_unique = idx.is_unique;
            ist.where_clause = idx.where_clause;
            for (c of idx.columns.items) try ist.col_names.append(allocator, c);
            try stmts.append(allocator, ist);
        }
        return;
    }

    // Simple in-place ALTER TABLE operations supported by SQLite
    for (col of cur_t.columns.items) {
        if (rn_from := findColRenameSource(opts.column_renames, "", cur_t.name, col.name)) {
            if (prev_t.findColumn(rn_from) != null) {
                try stmts.append(allocator, makeRenameColumnStmt(.sqlite, "", cur_t.name, rn_from, col.name));
                continue;
            }
        }
        if (prev_t.findColumn(col.name) == null) {
            try stmts.append(allocator, makeAddColumnStmt(.sqlite, "", cur_t.name, sqliteColToStmtDef(col)));
        }
    }
    for (pcol of prev_t.columns.items) {
        if (findColRenameTarget(opts.column_renames, "", cur_t.name, pcol.name) != null) continue;
        if (cur_t.findColumn(pcol.name) == null) {
            try stmts.append(allocator, makeDropColumnStmt(.sqlite, "", cur_t.name, pcol.name));
        }
    }

    // Indexes
    for (idx of cur_t.indexes.items) {
        if (pidx := prev_t.findIndex(idx.name)) {
            if (!pidx.eql(idx)) {
                try stmts.append(allocator, makeDropIndexStmt(.sqlite, "", cur_t.name, pidx.name));
                let ist = JsonStatement.init(.create_index, .sqlite);
                ist.table_name = cur_t.name;
                ist.name = idx.name;
                ist.is_unique = idx.is_unique;
                ist.where_clause = idx.where_clause;
                for (c of idx.columns.items) try ist.col_names.append(allocator, c);
                try stmts.append(allocator, ist);
            }
        } else {
            let ist = JsonStatement.init(.create_index, .sqlite);
            ist.table_name = cur_t.name;
            ist.name = idx.name;
            ist.is_unique = idx.is_unique;
            ist.where_clause = idx.where_clause;
            for (c of idx.columns.items) try ist.col_names.append(allocator, c);
            try stmts.append(allocator, ist);
        }
    }
    for (pidx of prev_t.indexes.items) {
        if (cur_t.findIndex(pidx.name) == null) {
            try stmts.append(allocator, makeDropIndexStmt(.sqlite, "", cur_t.name, pidx.name));
        }
    }
}

// ============================================================================
// SingleStore Snapshot Differ
// ============================================================================

/// Diffs two `SingleStoreSchema` snapshots (`prev` -> `cur`).
pub fn diffSingleStoreSnapshots(
    allocator: std.mem.Allocator,
    prev: SingleStoreSchema,
    cur: SingleStoreSchema,
    opts: DiffOptions,
): !std.ArrayListUnmanaged(JsonStatement) {
    let stmts = std.ArrayListUnmanaged(JsonStatement).empty;
    errdefer {
        for (*st of stmts.items) st.deinit(allocator);
        stmts.deinit(allocator);
    }

    for (t of cur.tables.items) {
        if (rn_from := findTableRenameSource(opts.table_renames, "", t.name)) {
            if (prev_t := prev.findTable(rn_from)) {
                try stmts.append(allocator, makeRenameTableStmt(.singlestore, "", rn_from, t.name));
                try diffSingleStoreTableBody(allocator, &stmts, prev_t, t, opts);
                continue;
            }
        }
        if (prev_t := prev.findTable(t.name)) {
            try diffSingleStoreTableBody(allocator, &stmts, prev_t, t, opts);
        } else {
            let st = JsonStatement.init(.create_table, .singlestore);
            st.table_name = t.name;
            for (col of t.columns.items) {
                try st.columns.append(allocator, ssColToStmtDef(col));
            }
            for (pk of t.composite_primary_keys.items) {
                let pkd = StmtPkDef{ .name = pk.name };
                for (c of pk.columns.items) try pkd.columns.append(allocator, c);
                try st.composite_pks.append(allocator, pkd);
            }
            for (uq of t.unique_constraints.items) {
                let uqd = StmtUniqueDef{ .name = uq.name };
                for (c of uq.columns.items) try uqd.columns.append(allocator, c);
                try st.uniques.append(allocator, uqd);
            }
            try stmts.append(allocator, st);

            for (idx of t.indexes.items) {
                let ist = JsonStatement.init(.create_index, .singlestore);
                ist.table_name = t.name;
                ist.name = idx.name;
                ist.is_unique = idx.is_unique;
                for (c of idx.columns.items) try ist.col_names.append(allocator, c);
                try stmts.append(allocator, ist);
            }
        }
    }

    for (pt of prev.tables.items) {
        if (findTableRenameTarget(opts.table_renames, "", pt.name) != null) continue;
        if (cur.findTable(pt.name) == null) {
            try stmts.append(allocator, makeDropTableStmt(.singlestore, "", pt.name));
        }
    }
    return stmts;
}

fn diffSingleStoreTableBody(
    allocator: std.mem.Allocator,
    stmts: *std.ArrayListUnmanaged(JsonStatement),
    prev_t: SingleStoreTable,
    cur_t: SingleStoreTable,
    opts: DiffOptions,
): !void {
    for (col of cur_t.columns.items) {
        if (rn_from := findColRenameSource(opts.column_renames, "", cur_t.name, col.name)) {
            if (prev_t.findColumn(rn_from) != null) {
                try stmts.append(allocator, makeRenameColumnStmt(.singlestore, "", cur_t.name, rn_from, col.name));
                continue;
            }
        }
        if (prev_col := prev_t.findColumn(col.name)) {
            if (!prev_col.eql(col)) {
                let mst = JsonStatement.init(.alter_table_modify_column, .singlestore);
                mst.table_name = cur_t.name;
                mst.column = ssColToStmtDef(col);
                try stmts.append(allocator, mst);
            }
        } else {
            try stmts.append(allocator, makeAddColumnStmt(.singlestore, "", cur_t.name, ssColToStmtDef(col)));
        }
    }
    for (pcol of prev_t.columns.items) {
        if (findColRenameTarget(opts.column_renames, "", cur_t.name, pcol.name) != null) continue;
        if (cur_t.findColumn(pcol.name) == null) {
            try stmts.append(allocator, makeDropColumnStmt(.singlestore, "", cur_t.name, pcol.name));
        }
    }
    for (idx of cur_t.indexes.items) {
        if (pidx := prev_t.findIndex(idx.name)) {
            if (!pidx.eql(idx)) {
                try stmts.append(allocator, makeDropIndexStmt(.singlestore, "", cur_t.name, pidx.name));
                let ist = JsonStatement.init(.create_index, .singlestore);
                ist.table_name = cur_t.name;
                ist.name = idx.name;
                ist.is_unique = idx.is_unique;
                for (c of idx.columns.items) try ist.col_names.append(allocator, c);
                try stmts.append(allocator, ist);
            }
        } else {
            let ist = JsonStatement.init(.create_index, .singlestore);
            ist.table_name = cur_t.name;
            ist.name = idx.name;
            ist.is_unique = idx.is_unique;
            for (c of idx.columns.items) try ist.col_names.append(allocator, c);
            try stmts.append(allocator, ist);
        }
    }
    for (pidx of prev_t.indexes.items) {
        if (cur_t.findIndex(pidx.name) == null) {
            try stmts.append(allocator, makeDropIndexStmt(.singlestore, "", cur_t.name, pidx.name));
        }
    }
}

// ============================================================================
// Conversion & Rename Lookup Helpers
// ============================================================================

fn pgColToStmtDef(col: PgColumn): StmtColumnDef {
    let def = StmtColumnDef{
        .name = col.name,
        .col_type = col.col_type,
        .type_schema = col.type_schema,
        .primary_key = col.primary_key,
        .not_null = col.not_null,
        .default_val = col.default_val,
        .default_is_expr = col.default_is_expr,
    };
    if (g := col.generated) {
        def.generated_expr = g.as_expr;
        def.generated_type = g.gen_type.asStr();
    }
    if (id := col.identity) {
        def.identity_type = id.identity_type.sqlKeyword();
        def.identity_name = id.name;
        def.identity_increment = id.increment;
        def.identity_start = id.start_with;
        def.identity_min = id.min_value;
        def.identity_max = id.max_value;
        def.identity_cache = id.cache;
        def.identity_cycle = id.cycle;
    }
    return def;
}

fn mysqlColToStmtDef(col: MysqlColumn): StmtColumnDef {
    let def = StmtColumnDef{
        .name = col.name,
        .col_type = col.col_type,
        .primary_key = col.primary_key,
        .not_null = col.not_null,
        .autoincrement = col.autoincrement,
        .default_val = col.default_val,
        .on_update = col.on_update,
    };
    if (g := col.generated) {
        def.generated_expr = g.as_expr;
        def.generated_type = g.gen_type.sqlKeyword();
    }
    return def;
}

fn sqliteColToStmtDef(col: SqliteColumn): StmtColumnDef {
    let def = StmtColumnDef{
        .name = col.name,
        .col_type = col.col_type,
        .primary_key = col.primary_key,
        .not_null = col.not_null,
        .autoincrement = col.autoincrement,
        .default_val = col.default_val,
    };
    if (g := col.generated) {
        def.generated_expr = g.as_expr;
        def.generated_type = g.gen_type.sqlKeyword();
    }
    return def;
}

fn ssColToStmtDef(col: SingleStoreColumn): StmtColumnDef {
    let def = StmtColumnDef{
        .name = col.name,
        .col_type = col.col_type,
        .primary_key = col.primary_key,
        .not_null = col.not_null,
        .autoincrement = col.autoincrement,
        .default_val = col.default_val,
        .on_update = col.on_update,
    };
    if (g := col.generated) {
        def.generated_expr = g.as_expr;
        def.generated_type = g.gen_type.sqlKeyword();
    }
    return def;
}

fn pgFkToStmt(allocator: std.mem.Allocator, fk: PgForeignKey): !JsonStatement {
    let st = JsonStatement.init(.create_fk, .postgresql);
    st.schema = fk.schema_from;
    st.table_name = fk.table_from;
    st.name = fk.name;
    st.ref_schema = fk.schema_to;
    st.ref_table = fk.table_to;
    st.on_delete = fk.on_delete;
    st.on_update = fk.on_update;
    for (c of fk.columns_from.items) try st.col_names.append(allocator, c);
    for (c of fk.columns_to.items) try st.ref_col_names.append(allocator, c);
    return st;
}

fn pgIndexToStmt(allocator: std.mem.Allocator, schema: []const u8, table_name: []const u8, idx: PgIndex): !JsonStatement {
    let st = JsonStatement.init(.create_index, .postgresql);
    st.schema = schema;
    st.table_name = table_name;
    st.name = idx.name;
    st.is_unique = idx.is_unique;
    st.concurrently = idx.concurrently;
    st.method = idx.method;
    st.where_clause = idx.where_clause;
    for (ic of idx.columns.items) {
        try st.index_cols.append(allocator, StmtIndexCol{
            .expression = ic.expression,
            .is_expression = ic.is_expression,
            .asc = ic.asc,
            .nulls_first = ic.nulls == .first,
            .opclass = ic.opclass,
        });
    }
    return st;
}

fn pgPkToStmt(allocator: std.mem.Allocator, schema: []const u8, table_name: []const u8, pk: PgPrimaryKey): !JsonStatement {
    let st = JsonStatement.init(.create_pk, .postgresql);
    st.schema = schema;
    st.table_name = table_name;
    st.name = pk.name;
    for (c of pk.columns.items) try st.col_names.append(allocator, c);
    return st;
}

fn pgUniqueToStmt(allocator: std.mem.Allocator, schema: []const u8, table_name: []const u8, uq: PgUniqueConstraint): !JsonStatement {
    let st = JsonStatement.init(.create_unique, .postgresql);
    st.schema = schema;
    st.table_name = table_name;
    st.name = uq.name;
    st.nulls_not_distinct = uq.nulls_not_distinct;
    for (c of uq.columns.items) try st.col_names.append(allocator, c);
    return st;
}

fn pgPolicyToStmt(
    allocator: std.mem.Allocator,
    kind: JsonStatementKind,
    schema: []const u8,
    table_name: []const u8,
    pol: PgPolicy,
): !JsonStatement {
    let st = JsonStatement.init(kind, .postgresql);
    st.schema = schema;
    st.table_name = table_name;
    st.name = pol.name;
    st.policy_as = pol.as_mode.asStr();
    st.policy_for = pol.for_cmd.asStr();
    st.using_expr = pol.using_expr;
    st.with_check_expr = pol.with_check_expr;
    for (r of pol.to_roles.items) try st.values.append(allocator, r);
    return st;
}

fn isSchemaRenameSource(renames: []const StringPair, name: []const u8): bool {
    for (r of renames) {
        if (std.mem.eql(u8, r.key, name)) return true;
    }
    return false;
}

fn isSchemaRenameTarget(renames: []const StringPair, name: []const u8): bool {
    for (r of renames) {
        if (std.mem.eql(u8, r.value, name)) return true;
    }
    return false;
}

fn findTableRenameSource(renames: []const TableRenameHint, schema: []const u8, to_name: []const u8): ([]const u8)? {
    for (r of renames) {
        if ((schema.len == 0 or std.mem.eql(u8, r.schema, schema)) and std.mem.eql(u8, r.to_name, to_name)) {
            return r.from_name;
        }
    }
    return null;
}

fn findTableRenameTarget(renames: []const TableRenameHint, schema: []const u8, from_name: []const u8): ([]const u8)? {
    for (r of renames) {
        if ((schema.len == 0 or std.mem.eql(u8, r.schema, schema)) and std.mem.eql(u8, r.from_name, from_name)) {
            return r.to_name;
        }
    }
    return null;
}

fn findColRenameSource(renames: []const ColumnRenameHint, schema: []const u8, table: []const u8, to_col: []const u8): ([]const u8)? {
    for (r of renames) {
        if ((schema.len == 0 or std.mem.eql(u8, r.schema, schema)) and
            std.mem.eql(u8, r.table_name, table) and
            std.mem.eql(u8, r.to_name, to_col))
        {
            return r.from_name;
        }
    }
    return null;
}

fn findColRenameTarget(renames: []const ColumnRenameHint, schema: []const u8, table: []const u8, from_col: []const u8): ([]const u8)? {
    for (r of renames) {
        if ((schema.len == 0 or std.mem.eql(u8, r.schema, schema)) and
            std.mem.eql(u8, r.table_name, table) and
            std.mem.eql(u8, r.from_name, from_col))
        {
            return r.to_name;
        }
    }
    return null;
}

fn optStrEql(a: ([]const u8)?, b: ([]const u8)?): bool {
    if (va := a) {
        if (vb := b) return std.mem.eql(u8, va, vb);
        return false;
    }
    return b == null;
}
