// SingleStore v1 schema snapshot model: tables, columns, generated columns,
// indexes (btree/hash), composite primary keys, unique constraints, and vector types.
// Ported from drizzle-kit@0.31.11 (src/serializer/singlestoreSchema.ts).
const std = @import("std");
import { ManagedVec } from "cap:col";
import {
    SINGLESTORE_SNAPSHOT_VERSION,
    ORIGIN_UUID,
    SqlBuilder,
    SnapshotMeta,
    eqlIgnoreCase,
} from "./types.cp";

pub enum SingleStoreGeneratedType {
    stored,
    virtual,

    pub fn asStr(): []const u8 {
        return switch (_) {
            .stored => "stored",
            .virtual => "virtual",
        };
    }

    pub fn sqlKeyword(): []const u8 {
        return switch (_) {
            .stored => "PERSISTED",
            .virtual => "VIRTUAL",
        };
    }

    pub static fn parse(s: []const u8): SingleStoreGeneratedType {
        if (eqlIgnoreCase(s, "virtual")) return .virtual;
        return .stored;
    }
}

pub struct SingleStoreGeneratedColumn {
    pub as_expr: []const u8 = "",
    pub gen_type: SingleStoreGeneratedType = .stored,

    pub fn eql(other: SingleStoreGeneratedColumn): bool {
        return std.mem.eql(u8, _.as_expr, other.as_expr) and _.gen_type == other.gen_type;
    }
}

pub struct SingleStoreColumn {
    pub name: []const u8 = "",
    pub col_type: []const u8 = "varchar(255)",
    pub primary_key: bool = false,
    pub not_null: bool = false,
    pub autoincrement: bool = false,
    pub default_val: ([]const u8)? = null,
    pub on_update: bool = false,
    pub generated: SingleStoreGeneratedColumn? = null,

    pub static fn init(name: []const u8, col_type: []const u8): SingleStoreColumn {
        return SingleStoreColumn{
            .name = name,
            .col_type = col_type,
        };
    }

    pub fn withPrimaryKey(): SingleStoreColumn {
        let copy = _.*;
        copy.primary_key = true;
        copy.not_null = true;
        return copy;
    }

    pub fn withAutoIncrement(): SingleStoreColumn {
        let copy = _.*;
        copy.autoincrement = true;
        return copy;
    }

    pub fn withNotNull(): SingleStoreColumn {
        let copy = _.*;
        copy.not_null = true;
        return copy;
    }

    pub fn withDefault(val: []const u8): SingleStoreColumn {
        let copy = _.*;
        copy.default_val = val;
        return copy;
    }

    pub fn withOnUpdate(): SingleStoreColumn {
        let copy = _.*;
        copy.on_update = true;
        return copy;
    }

    pub fn eql(other: SingleStoreColumn): bool {
        if (!std.mem.eql(u8, _.name, other.name)) return false;
        if (!std.mem.eql(u8, _.col_type, other.col_type)) return false;
        if (_.primary_key != other.primary_key) return false;
        if (_.not_null != other.not_null) return false;
        if (_.autoincrement != other.autoincrement) return false;
        if (_.on_update != other.on_update) return false;
        if (!optStrEql(_.default_val, other.default_val)) return false;
        if (!optSsGenEql(_.generated, other.generated)) return false;
        return true;
    }
}

pub struct SingleStoreIndex {
    pub name: []const u8 = "",
    pub columns: ManagedVec<[]const u8> = ManagedVec<[]const u8>.init(std.heap.smp_allocator),
    pub is_unique: bool = false,
    pub algorithm: ([]const u8)? = null,
    pub lock: ([]const u8)? = null,
    pub using_method: ([]const u8)? = null,

    pub static fn init(name: []const u8): SingleStoreIndex {
        return SingleStoreIndex{ .name = name };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        * = allocator;
        _.columns.deinit();
    }

    pub fn addColumn(*_, allocator: std.mem.Allocator, col: []const u8): !void {
        if (_.columns.buf.len == 0) _.columns.alloc = allocator;
        try _.columns.push(col);
    }

    pub fn eql(other: SingleStoreIndex): bool {
        return std.mem.eql(u8, _.name, other.name) and
            _.is_unique == other.is_unique and
            optStrEql(_.algorithm, other.algorithm) and
            optStrEql(_.lock, other.lock) and
            optStrEql(_.using_method, other.using_method) and
            strSliceEql(_.columns.items, other.columns.items);
    }
}

pub struct SingleStorePrimaryKey {
    pub name: []const u8 = "",
    pub columns: ManagedVec<[]const u8> = ManagedVec<[]const u8>.init(std.heap.smp_allocator),

    pub static fn init(name: []const u8): SingleStorePrimaryKey {
        return SingleStorePrimaryKey{ .name = name };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        * = allocator;
        _.columns.deinit();
    }

    pub fn addColumn(*_, allocator: std.mem.Allocator, col: []const u8): !void {
        if (_.columns.buf.len == 0) _.columns.alloc = allocator;
        try _.columns.push(col);
    }

    pub fn eql(other: SingleStorePrimaryKey): bool {
        return std.mem.eql(u8, _.name, other.name) and
            strSliceEql(_.columns.items, other.columns.items);
    }
}

pub struct SingleStoreUniqueConstraint {
    pub name: []const u8 = "",
    pub columns: ManagedVec<[]const u8> = ManagedVec<[]const u8>.init(std.heap.smp_allocator),

    pub static fn init(name: []const u8): SingleStoreUniqueConstraint {
        return SingleStoreUniqueConstraint{ .name = name };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        * = allocator;
        _.columns.deinit();
    }

    pub fn addColumn(*_, allocator: std.mem.Allocator, col: []const u8): !void {
        if (_.columns.buf.len == 0) _.columns.alloc = allocator;
        try _.columns.push(col);
    }

    pub fn eql(other: SingleStoreUniqueConstraint): bool {
        return std.mem.eql(u8, _.name, other.name) and
            strSliceEql(_.columns.items, other.columns.items);
    }
}

pub struct SingleStoreTable {
    pub name: []const u8 = "",
    pub columns: ManagedVec<SingleStoreColumn> = ManagedVec<SingleStoreColumn>.init(std.heap.smp_allocator),
    pub indexes: ManagedVec<SingleStoreIndex> = ManagedVec<SingleStoreIndex>.init(std.heap.smp_allocator),
    pub composite_primary_keys: ManagedVec<SingleStorePrimaryKey> = ManagedVec<SingleStorePrimaryKey>.init(std.heap.smp_allocator),
    pub unique_constraints: ManagedVec<SingleStoreUniqueConstraint> = ManagedVec<SingleStoreUniqueConstraint>.init(std.heap.smp_allocator),

    pub static fn init(name: []const u8): SingleStoreTable {
        return SingleStoreTable{ .name = name };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.columns.deinit();
        for (*idx of _.indexes.items) {
            idx.deinit(allocator);
        }
        _.indexes.deinit();
        for (*pk of _.composite_primary_keys.items) {
            pk.deinit(allocator);
        }
        _.composite_primary_keys.deinit();
        for (*uq of _.unique_constraints.items) {
            uq.deinit(allocator);
        }
        _.unique_constraints.deinit();
    }

    pub fn addColumn(*_, allocator: std.mem.Allocator, col: SingleStoreColumn): !void {
        if (_.columns.buf.len == 0) _.columns.alloc = allocator;
        try _.columns.push(col);
    }

    pub fn addIndex(*_, allocator: std.mem.Allocator, idx: SingleStoreIndex): !void {
        if (_.indexes.buf.len == 0) _.indexes.alloc = allocator;
        try _.indexes.push(idx);
    }

    pub fn addCompositePrimaryKey(*_, allocator: std.mem.Allocator, pk: SingleStorePrimaryKey): !void {
        if (_.composite_primary_keys.buf.len == 0) _.composite_primary_keys.alloc = allocator;
        try _.composite_primary_keys.push(pk);
    }

    pub fn addUniqueConstraint(*_, allocator: std.mem.Allocator, uq: SingleStoreUniqueConstraint): !void {
        if (_.unique_constraints.buf.len == 0) _.unique_constraints.alloc = allocator;
        try _.unique_constraints.push(uq);
    }

    pub fn findColumn(name: []const u8): SingleStoreColumn? {
        for (c of _.columns.items) {
            if (std.mem.eql(u8, c.name, name)) return c;
        }
        return null;
    }

    pub fn findIndex(name: []const u8): SingleStoreIndex? {
        for (idx of _.indexes.items) {
            if (std.mem.eql(u8, idx.name, name)) return idx;
        }
        return null;
    }

    pub fn findUnique(name: []const u8): SingleStoreUniqueConstraint? {
        for (uq of _.unique_constraints.items) {
            if (std.mem.eql(u8, uq.name, name)) return uq;
        }
        return null;
    }

    pub fn findCompositePk(name: []const u8): SingleStorePrimaryKey? {
        for (pk of _.composite_primary_keys.items) {
            if (std.mem.eql(u8, pk.name, name)) return pk;
        }
        return null;
    }
}

pub struct SingleStoreSchema {
    pub version: []const u8 = SINGLESTORE_SNAPSHOT_VERSION,
    pub dialect: []const u8 = "singlestore",
    pub id: []const u8 = ORIGIN_UUID,
    pub prev_id: []const u8 = ORIGIN_UUID,
    pub tables: ManagedVec<SingleStoreTable> = ManagedVec<SingleStoreTable>.init(std.heap.smp_allocator),
    pub meta: SnapshotMeta = SnapshotMeta.init(),

    pub static fn init(): SingleStoreSchema {
        return SingleStoreSchema{};
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        for (*t of _.tables.items) {
            t.deinit(allocator);
        }
        _.tables.deinit();
        _.meta.deinit(allocator);
    }

    pub fn addTable(*_, allocator: std.mem.Allocator, table: SingleStoreTable): !void {
        if (_.tables.buf.len == 0) _.tables.alloc = allocator;
        try _.tables.push(table);
    }

    pub fn findTable(name: []const u8): SingleStoreTable? {
        for (t of _.tables.items) {
            if (std.mem.eql(u8, t.name, name)) return t;
        }
        return null;
    }

    /// Serializes the SingleStore v1 snapshot to JSON.
    pub fn toJson(allocator: std.mem.Allocator): ![]u8 {
        let sb = SqlBuilder.init();
        errdefer sb.deinit(allocator);
        try sb.append(allocator, "{\n  \"id\": ");
        try sb.appendJsonString(allocator, _.id);
        try sb.append(allocator, ",\n  \"prevId\": ");
        try sb.appendJsonString(allocator, _.prev_id);
        try sb.append(allocator, ",\n  \"version\": ");
        try sb.appendJsonString(allocator, _.version);
        try sb.append(allocator, ",\n  \"dialect\": ");
        try sb.appendJsonString(allocator, _.dialect);
        try sb.append(allocator, ",\n  \"tables\": {");

        let ti: usize = 0;
        while (ti < _.tables.items.len) {
            const t = _.tables.items[ti];
            if (ti > 0) try sb.appendByte(allocator, ',');
            try sb.append(allocator, "\n    ");
            try sb.appendJsonString(allocator, t.name);
            try sb.append(allocator, ": {\n      \"name\": ");
            try sb.appendJsonString(allocator, t.name);
            try sb.append(allocator, ",\n      \"columns\": {");
            let ci: usize = 0;
            while (ci < t.columns.items.len) {
                const col = t.columns.items[ci];
                if (ci > 0) try sb.appendByte(allocator, ',');
                try sb.append(allocator, "\n        ");
                try sb.appendJsonString(allocator, col.name);
                try sb.append(allocator, ": { \"name\": ");
                try sb.appendJsonString(allocator, col.name);
                try sb.append(allocator, ", \"type\": ");
                try sb.appendJsonString(allocator, col.col_type);
                try sb.append(allocator, ", \"primaryKey\": ");
                try sb.appendBool(allocator, col.primary_key);
                try sb.append(allocator, ", \"notNull\": ");
                try sb.appendBool(allocator, col.not_null);
                try sb.append(allocator, ", \"autoincrement\": ");
                try sb.appendBool(allocator, col.autoincrement);
                if (dv := col.default_val) {
                    try sb.append(allocator, ", \"default\": ");
                    try sb.appendJsonString(allocator, dv);
                }
                try sb.append(allocator, " }");
                ci += 1;
            }
            try sb.append(allocator, "\n      }\n    }");
            ti += 1;
        }
        try sb.append(allocator, "\n  }\n}");
        return try sb.toOwnedSlice(allocator);
    }
}

/// Validates a SingleStore VECTOR(dims, elemType) specification.
pub fn isSingleStoreVectorType(col_type: []const u8): bool {
    return col_type.len >= 6 and
        (col_type[0] == 'v' or col_type[0] == 'V') and
        (col_type[1] == 'e' or col_type[1] == 'E') and
        (col_type[2] == 'c' or col_type[2] == 'C') and
        (col_type[3] == 't' or col_type[3] == 'T') and
        (col_type[4] == 'o' or col_type[4] == 'O') and
        (col_type[5] == 'r' or col_type[5] == 'R');
}

fn optStrEql(a: ([]const u8)?, b: ([]const u8)?): bool {
    if (va := a) {
        if (vb := b) return std.mem.eql(u8, va, vb);
        return false;
    }
    return b == null;
}

fn optSsGenEql(a: SingleStoreGeneratedColumn?, b: SingleStoreGeneratedColumn?): bool {
    if (va := a) {
        if (vb := b) return va.eql(vb);
        return false;
    }
    return b == null;
}

fn strSliceEql(a: []const []const u8, b: []const []const u8): bool {
    if (a.len != b.len) return false;
    let i: usize = 0;
    while (i < a.len) {
        if (!std.mem.eql(u8, a[i], b[i])) return false;
        i += 1;
    }
    return true;
}
