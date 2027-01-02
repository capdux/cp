// Gel (formerly EdgeDB) schema snapshot model & scalar type mapping.
// Ported from drizzle-kit@0.31.11 (src/serializer/gelSchema.ts).
const std = @import("std");
import { ManagedVec } from "cap:col";
import {
    GEL_SNAPSHOT_VERSION,
    ORIGIN_UUID,
    SqlBuilder,
    SnapshotMeta,
    eqlIgnoreCase,
} from "./types.cp";

pub const DEFAULT_GEL_SCHEMA: []const u8 = "default";

pub struct GelColumn {
    pub name: []const u8 = "",
    pub col_type: []const u8 = "text",
    pub type_schema: ([]const u8)? = null,
    pub primary_key: bool = false,
    pub not_null: bool = false,
    pub default_val: ([]const u8)? = null,
    pub is_array: bool = false,
    pub dimensions: u8 = 0,

    pub static fn init(name: []const u8, col_type: []const u8): GelColumn {
        return GelColumn{
            .name = name,
            .col_type = col_type,
        };
    }

    pub fn withPrimaryKey(): GelColumn {
        let copy = _.*;
        copy.primary_key = true;
        copy.not_null = true;
        return copy;
    }

    pub fn withNotNull(): GelColumn {
        let copy = _.*;
        copy.not_null = true;
        return copy;
    }

    pub fn withDefault(val: []const u8): GelColumn {
        let copy = _.*;
        copy.default_val = val;
        return copy;
    }

    pub fn eql(other: GelColumn): bool {
        return std.mem.eql(u8, _.name, other.name) and
            std.mem.eql(u8, _.col_type, other.col_type) and
            optStrEql(_.type_schema, other.type_schema) and
            _.primary_key == other.primary_key and
            _.not_null == other.not_null and
            optStrEql(_.default_val, other.default_val) and
            _.is_array == other.is_array and
            _.dimensions == other.dimensions;
    }
}

pub struct GelIndex {
    pub name: []const u8 = "",
    pub columns: ManagedVec<[]const u8> = ManagedVec<[]const u8>.init(std.heap.smp_allocator),
    pub is_unique: bool = false,
    pub method: []const u8 = "btree",
    pub where_clause: ([]const u8)? = null,

    pub static fn init(name: []const u8): GelIndex {
        return GelIndex{ .name = name };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        * = allocator;
        _.columns.deinit();
    }

    pub fn addColumn(*_, allocator: std.mem.Allocator, col: []const u8): !void {
        if (_.columns.buf.len == 0) _.columns.alloc = allocator;
        try _.columns.push(col);
    }
}

pub struct GelPolicy {
    pub name: []const u8 = "",
    pub as_mode: []const u8 = "PERMISSIVE",
    pub for_cmd: []const u8 = "ALL",
    pub using_expr: ([]const u8)? = null,
    pub with_check_expr: ([]const u8)? = null,
}

pub struct GelTable {
    pub name: []const u8 = "",
    pub schema: []const u8 = DEFAULT_GEL_SCHEMA,
    pub columns: ManagedVec<GelColumn> = ManagedVec<GelColumn>.init(std.heap.smp_allocator),
    pub indexes: ManagedVec<GelIndex> = ManagedVec<GelIndex>.init(std.heap.smp_allocator),
    pub policies: ManagedVec<GelPolicy> = ManagedVec<GelPolicy>.init(std.heap.smp_allocator),
    pub is_rls_enabled: bool = false,

    pub static fn init(name: []const u8, schema: []const u8): GelTable {
        return GelTable{
            .name = name,
            .schema = if (schema.len == 0) DEFAULT_GEL_SCHEMA else schema,
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.columns.deinit();
        for (*idx of _.indexes.items) {
            idx.deinit(allocator);
        }
        _.indexes.deinit();
        _.policies.deinit();
    }

    pub fn addColumn(*_, allocator: std.mem.Allocator, col: GelColumn): !void {
        if (_.columns.buf.len == 0) _.columns.alloc = allocator;
        try _.columns.push(col);
    }

    pub fn addIndex(*_, allocator: std.mem.Allocator, idx: GelIndex): !void {
        if (_.indexes.buf.len == 0) _.indexes.alloc = allocator;
        try _.indexes.push(idx);
    }

    pub fn addPolicy(*_, allocator: std.mem.Allocator, pol: GelPolicy): !void {
        if (_.policies.buf.len == 0) _.policies.alloc = allocator;
        try _.policies.push(pol);
    }

    pub fn findColumn(name: []const u8): GelColumn? {
        for (c of _.columns.items) {
            if (std.mem.eql(u8, c.name, name)) return c;
        }
        return null;
    }
}

pub struct GelSequence {
    pub name: []const u8 = "",
    pub schema: []const u8 = DEFAULT_GEL_SCHEMA,
    pub increment: []const u8 = "1",
    pub start_with: []const u8 = "1",
    pub cycle: bool = false,
}

pub struct GelRole {
    pub name: []const u8 = "",
    pub create_db: bool = false,
    pub create_role: bool = false,
    pub inherit: bool = true,
}

pub struct GelView {
    pub name: []const u8 = "",
    pub schema: []const u8 = DEFAULT_GEL_SCHEMA,
    pub definition: []const u8 = "",
    pub materialized: bool = false,
}

pub struct GelSchema {
    pub version: []const u8 = GEL_SNAPSHOT_VERSION,
    pub dialect: []const u8 = "gel",
    pub id: []const u8 = ORIGIN_UUID,
    pub prev_id: []const u8 = ORIGIN_UUID,
    pub tables: ManagedVec<GelTable> = ManagedVec<GelTable>.init(std.heap.smp_allocator),
    pub schemas: ManagedVec<[]const u8> = ManagedVec<[]const u8>.init(std.heap.smp_allocator),
    pub sequences: ManagedVec<GelSequence> = ManagedVec<GelSequence>.init(std.heap.smp_allocator),
    pub roles: ManagedVec<GelRole> = ManagedVec<GelRole>.init(std.heap.smp_allocator),
    pub views: ManagedVec<GelView> = ManagedVec<GelView>.init(std.heap.smp_allocator),
    pub meta: SnapshotMeta = SnapshotMeta.init(),

    pub static fn init(): GelSchema {
        return GelSchema{};
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        for (*t of _.tables.items) {
            t.deinit(allocator);
        }
        _.tables.deinit();
        _.schemas.deinit();
        _.sequences.deinit();
        _.roles.deinit();
        _.views.deinit();
        _.meta.deinit(allocator);
    }

    pub fn addTable(*_, allocator: std.mem.Allocator, table: GelTable): !void {
        if (_.tables.buf.len == 0) _.tables.alloc = allocator;
        try _.tables.push(table);
    }

    pub fn findTable(schema: []const u8, name: []const u8): GelTable? {
        const eff = if (schema.len == 0) DEFAULT_GEL_SCHEMA else schema;
        for (t of _.tables.items) {
            if (std.mem.eql(u8, t.schema, eff) and std.mem.eql(u8, t.name, name)) return t;
        }
        return null;
    }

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
            const key = try std.fmt.allocPrint(allocator, "{s}.{s}", .{ t.schema, t.name });
            defer { unsafe { allocator.free(key); } }
            try sb.appendJsonString(allocator, key);
            try sb.append(allocator, ": { \"name\": ");
            try sb.appendJsonString(allocator, t.name);
            try sb.append(allocator, ", \"schema\": ");
            try sb.appendJsonString(allocator, t.schema);
            try sb.append(allocator, ", \"columns\": {");
            let ci: usize = 0;
            while (ci < t.columns.items.len) {
                const col = t.columns.items[ci];
                if (ci > 0) try sb.appendByte(allocator, ',');
                try sb.appendJsonString(allocator, col.name);
                try sb.append(allocator, ": { \"name\": ");
                try sb.appendJsonString(allocator, col.name);
                try sb.append(allocator, ", \"type\": ");
                try sb.appendJsonString(allocator, col.col_type);
                try sb.append(allocator, ", \"notNull\": ");
                try sb.appendBool(allocator, col.not_null);
                try sb.append(allocator, " }");
                ci += 1;
            }
            try sb.append(allocator, "} }");
            ti += 1;
        }
        try sb.append(allocator, "\n  }\n}");
        return try sb.toOwnedSlice(allocator);
    }
}

/// Maps a Gel/EdgeDB scalar type name to its Drizzle `gel-core` column builder function.
pub fn gelTypeToDrizzleBuilder(gel_type: []const u8): []const u8 {
    if (eqlIgnoreCase(gel_type, "std::str") or eqlIgnoreCase(gel_type, "text")) return "text";
    if (eqlIgnoreCase(gel_type, "std::int16") or eqlIgnoreCase(gel_type, "smallint")) return "smallint";
    if (eqlIgnoreCase(gel_type, "std::int32") or eqlIgnoreCase(gel_type, "integer")) return "integer";
    if (eqlIgnoreCase(gel_type, "std::int64") or eqlIgnoreCase(gel_type, "bigint")) return "bigint";
    if (eqlIgnoreCase(gel_type, "std::float32") or eqlIgnoreCase(gel_type, "real")) return "real";
    if (eqlIgnoreCase(gel_type, "std::float64") or eqlIgnoreCase(gel_type, "double precision")) return "doublePrecision";
    if (eqlIgnoreCase(gel_type, "std::bool") or eqlIgnoreCase(gel_type, "boolean")) return "boolean";
    if (eqlIgnoreCase(gel_type, "std::uuid") or eqlIgnoreCase(gel_type, "uuid")) return "uuid";
    if (eqlIgnoreCase(gel_type, "std::json") or eqlIgnoreCase(gel_type, "json")) return "json";
    if (eqlIgnoreCase(gel_type, "std::bytes") or eqlIgnoreCase(gel_type, "bytea")) return "bytes";
    if (eqlIgnoreCase(gel_type, "std::decimal") or eqlIgnoreCase(gel_type, "numeric")) return "decimal";
    if (eqlIgnoreCase(gel_type, "std::datetime") or eqlIgnoreCase(gel_type, "timestamptz")) return "timestamptz";
    if (eqlIgnoreCase(gel_type, "cal::local_datetime") or eqlIgnoreCase(gel_type, "timestamp")) return "timestamp";
    if (eqlIgnoreCase(gel_type, "cal::local_date") or eqlIgnoreCase(gel_type, "date")) return "date";
    if (eqlIgnoreCase(gel_type, "cal::local_time") or eqlIgnoreCase(gel_type, "time")) return "time";
    if (eqlIgnoreCase(gel_type, "std::duration") or eqlIgnoreCase(gel_type, "interval")) return "relDuration";
    if (eqlIgnoreCase(gel_type, "cal::relative_duration")) return "relDuration";
    if (eqlIgnoreCase(gel_type, "cal::date_duration")) return "dateDuration";
    return "text";
}

/// Maps a Gel/EdgeDB scalar type to its underlying PostgreSQL SQL type.
pub fn gelTypeToPgSqlType(gel_type: []const u8): []const u8 {
    if (eqlIgnoreCase(gel_type, "std::str")) return "text";
    if (eqlIgnoreCase(gel_type, "std::int16")) return "smallint";
    if (eqlIgnoreCase(gel_type, "std::int32")) return "integer";
    if (eqlIgnoreCase(gel_type, "std::int64")) return "bigint";
    if (eqlIgnoreCase(gel_type, "std::float32")) return "real";
    if (eqlIgnoreCase(gel_type, "std::float64")) return "double precision";
    if (eqlIgnoreCase(gel_type, "std::bool")) return "boolean";
    if (eqlIgnoreCase(gel_type, "std::uuid")) return "uuid";
    if (eqlIgnoreCase(gel_type, "std::json")) return "jsonb";
    if (eqlIgnoreCase(gel_type, "std::bytes")) return "bytea";
    if (eqlIgnoreCase(gel_type, "std::decimal")) return "numeric";
    if (eqlIgnoreCase(gel_type, "std::datetime")) return "timestamp with time zone";
    if (eqlIgnoreCase(gel_type, "cal::local_datetime")) return "timestamp";
    if (eqlIgnoreCase(gel_type, "cal::local_date")) return "date";
    if (eqlIgnoreCase(gel_type, "cal::local_time")) return "time";
    if (eqlIgnoreCase(gel_type, "std::duration")) return "interval";
    return gel_type;
}

fn optStrEql(a: ([]const u8)?, b: ([]const u8)?): bool {
    if (va := a) {
        if (vb := b) return std.mem.eql(u8, va, vb);
        return false;
    }
    return b == null;
}
