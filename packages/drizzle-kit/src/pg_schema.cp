// PostgreSQL v7 schema snapshot model: tables, columns, identities, generated columns,
// indexes, foreign keys, composite primary keys, unique constraints, check constraints,
// enums, sequences, views (regular & materialized), RLS policies, roles, and schemas.
// Ported from drizzle-kit@0.31.11 (src/serializer/pgSchema.ts).
const std = @import("std");
import { ManagedVec } from "cap:col";
import {
    PG_SNAPSHOT_VERSION,
    ORIGIN_UUID,
    DEFAULT_PG_SCHEMA,
    SqlBuilder,
    SnapshotMeta,
    StringPair,
    eqlIgnoreCase,
} from "./types.cp";

// ============================================================================
// PostgreSQL Column, Identity, and Generated Column Models
// ============================================================================

pub enum PgIdentityType {
    always,
    by_default,

    pub fn asStr(): []const u8 {
        return switch (_) {
            .always => "always",
            .by_default => "byDefault",
        };
    }

    pub fn sqlKeyword(): []const u8 {
        return switch (_) {
            .always => "ALWAYS",
            .by_default => "BY DEFAULT",
        };
    }

    pub static fn parse(s: []const u8): PgIdentityType {
        if (eqlIgnoreCase(s, "always")) return .always;
        return .by_default;
    }
}

pub struct PgIdentity {
    pub name: []const u8 = "",
    pub identity_type: PgIdentityType = .by_default,
    pub schema: []const u8 = DEFAULT_PG_SCHEMA,
    pub increment: ([]const u8)? = null,
    pub min_value: ([]const u8)? = null,
    pub max_value: ([]const u8)? = null,
    pub start_with: ([]const u8)? = null,
    pub cache: ([]const u8)? = null,
    pub cycle: bool = false,

    pub fn eql(other: PgIdentity): bool {
        return std.mem.eql(u8, _.name, other.name) and
            _.identity_type == other.identity_type and
            std.mem.eql(u8, _.schema, other.schema) and
            optStrEql(_.increment, other.increment) and
            optStrEql(_.min_value, other.min_value) and
            optStrEql(_.max_value, other.max_value) and
            optStrEql(_.start_with, other.start_with) and
            optStrEql(_.cache, other.cache) and
            _.cycle == other.cycle;
    }
}

pub enum PgGeneratedType {
    stored,

    pub fn asStr(): []const u8 {
        return "stored";
    }
}

pub struct PgGeneratedColumn {
    pub as_expr: []const u8 = "",
    pub gen_type: PgGeneratedType = .stored,

    pub fn eql(other: PgGeneratedColumn): bool {
        return std.mem.eql(u8, _.as_expr, other.as_expr) and _.gen_type == other.gen_type;
    }
}

pub struct PgColumn {
    pub name: []const u8 = "",
    pub col_type: []const u8 = "text",
    pub type_schema: ([]const u8)? = null,
    pub primary_key: bool = false,
    pub not_null: bool = false,
    pub default_val: ([]const u8)? = null,
    pub default_is_expr: bool = false,
    pub is_array: bool = false,
    pub dimensions: u8 = 0,
    pub generated: PgGeneratedColumn? = null,
    pub identity: PgIdentity? = null,

    pub static fn init(name: []const u8, col_type: []const u8): PgColumn {
        return PgColumn{
            .name = name,
            .col_type = col_type,
        };
    }

    pub fn withPrimaryKey(): PgColumn {
        let copy = _.*;
        copy.primary_key = true;
        copy.not_null = true;
        return copy;
    }

    pub fn withNotNull(): PgColumn {
        let copy = _.*;
        copy.not_null = true;
        return copy;
    }

    pub fn withDefault(val: []const u8): PgColumn {
        let copy = _.*;
        copy.default_val = val;
        return copy;
    }

    pub fn withDefaultExpr(expr: []const u8): PgColumn {
        let copy = _.*;
        copy.default_val = expr;
        copy.default_is_expr = true;
        return copy;
    }

    pub fn withTypeSchema(schema: []const u8): PgColumn {
        let copy = _.*;
        copy.type_schema = schema;
        return copy;
    }

    pub fn withGenerated(expr: []const u8): PgColumn {
        let copy = _.*;
        copy.generated = PgGeneratedColumn{ .as_expr = expr, .gen_type = .stored };
        return copy;
    }

    pub fn withIdentity(id: PgIdentity): PgColumn {
        let copy = _.*;
        copy.identity = id;
        return copy;
    }

    pub fn eql(other: PgColumn): bool {
        if (!std.mem.eql(u8, _.name, other.name)) return false;
        if (!std.mem.eql(u8, _.col_type, other.col_type)) return false;
        if (!optStrEql(_.type_schema, other.type_schema)) return false;
        if (_.primary_key != other.primary_key) return false;
        if (_.not_null != other.not_null) return false;
        if (!optStrEql(_.default_val, other.default_val)) return false;
        if (_.is_array != other.is_array or _.dimensions != other.dimensions) return false;
        if (!optPgGenEql(_.generated, other.generated)) return false;
        if (!optPgIdEql(_.identity, other.identity)) return false;
        return true;
    }

    pub fn isSerial(): bool {
        return eqlIgnoreCase(_.col_type, "serial") or
            eqlIgnoreCase(_.col_type, "bigserial") or
            eqlIgnoreCase(_.col_type, "smallserial");
    }
}

// ============================================================================
// PostgreSQL Index, Foreign Key, Primary Key, Unique, Check, Policy Models
// ============================================================================

pub enum PgNullsOrder {
    first,
    last,

    pub fn asStr(): []const u8 {
        return switch (_) {
            .first => "first",
            .last => "last",
        };
    }

    pub fn sqlKeyword(): []const u8 {
        return switch (_) {
            .first => "NULLS FIRST",
            .last => "NULLS LAST",
        };
    }
}

pub struct PgIndexColumn {
    pub expression: []const u8 = "",
    pub is_expression: bool = false,
    pub asc: bool = true,
    pub nulls: PgNullsOrder = .last,
    pub opclass: ([]const u8)? = null,

    pub static fn col(name: []const u8): PgIndexColumn {
        return PgIndexColumn{ .expression = name, .is_expression = false };
    }

    pub static fn expr(e: []const u8): PgIndexColumn {
        return PgIndexColumn{ .expression = e, .is_expression = true };
    }

    pub fn eql(other: PgIndexColumn): bool {
        return std.mem.eql(u8, _.expression, other.expression) and
            _.is_expression == other.is_expression and
            _.asc == other.asc and
            _.nulls == other.nulls and
            optStrEql(_.opclass, other.opclass);
    }
}

pub struct PgIndex {
    pub name: []const u8 = "",
    pub columns: ManagedVec<PgIndexColumn> = ManagedVec<PgIndexColumn>.init(std.heap.smp_allocator),
    pub is_unique: bool = false,
    pub concurrently: bool = false,
    pub method: []const u8 = "btree",
    pub where_clause: ([]const u8)? = null,
    pub with_params: ManagedVec<StringPair> = ManagedVec<StringPair>.init(std.heap.smp_allocator),

    pub static fn init(name: []const u8): PgIndex {
        return PgIndex{ .name = name };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        * = allocator;
        _.columns.deinit();
        _.with_params.deinit();
    }

    pub fn addColumn(*_, allocator: std.mem.Allocator, col_name: []const u8): !void {
        if (_.columns.buf.len == 0) _.columns.alloc = allocator;
        try _.columns.push(PgIndexColumn.col(col_name));
    }

    pub fn addExpr(*_, allocator: std.mem.Allocator, expression: []const u8): !void {
        if (_.columns.buf.len == 0) _.columns.alloc = allocator;
        try _.columns.push(PgIndexColumn.expr(expression));
    }

    pub fn addIndexColumn(*_, allocator: std.mem.Allocator, ic: PgIndexColumn): !void {
        if (_.columns.buf.len == 0) _.columns.alloc = allocator;
        try _.columns.push(ic);
    }

    pub fn addWithParam(*_, allocator: std.mem.Allocator, k: []const u8, v: []const u8): !void {
        if (_.with_params.buf.len == 0) _.with_params.alloc = allocator;
        try _.with_params.push(StringPair{ .key = k, .value = v });
    }

    pub fn eql(other: PgIndex): bool {
        if (!std.mem.eql(u8, _.name, other.name)) return false;
        if (_.is_unique != other.is_unique) return false;
        if (_.concurrently != other.concurrently) return false;
        if (!std.mem.eql(u8, _.method, other.method)) return false;
        if (!optStrEql(_.where_clause, other.where_clause)) return false;
        if (_.columns.items.len != other.columns.items.len) return false;
        let i: usize = 0;
        while (i < _.columns.items.len) {
            if (!_.columns.items[i].eql(other.columns.items[i])) return false;
            i += 1;
        }
        return true;
    }
}

pub struct PgForeignKey {
    pub name: []const u8 = "",
    pub table_from: []const u8 = "",
    pub schema_from: []const u8 = DEFAULT_PG_SCHEMA,
    pub table_to: []const u8 = "",
    pub schema_to: []const u8 = DEFAULT_PG_SCHEMA,
    pub columns_from: ManagedVec<[]const u8> = ManagedVec<[]const u8>.init(std.heap.smp_allocator),
    pub columns_to: ManagedVec<[]const u8> = ManagedVec<[]const u8>.init(std.heap.smp_allocator),
    pub on_update: ([]const u8)? = null,
    pub on_delete: ([]const u8)? = null,

    pub static fn init(
        name: []const u8,
        table_from: []const u8,
        table_to: []const u8,
    ): PgForeignKey {
        return PgForeignKey{
            .name = name,
            .table_from = table_from,
            .table_to = table_to,
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        * = allocator;
        _.columns_from.deinit();
        _.columns_to.deinit();
    }

    pub fn addMapping(*_, allocator: std.mem.Allocator, col_from: []const u8, col_to: []const u8): !void {
        if (_.columns_from.buf.len == 0) _.columns_from.alloc = allocator;
        if (_.columns_to.buf.len == 0) _.columns_to.alloc = allocator;
        try _.columns_from.push(col_from);
        try _.columns_to.push(col_to);
    }

    pub fn eql(other: PgForeignKey): bool {
        if (!std.mem.eql(u8, _.name, other.name)) return false;
        if (!std.mem.eql(u8, _.table_from, other.table_from)) return false;
        if (!std.mem.eql(u8, _.schema_from, other.schema_from)) return false;
        if (!std.mem.eql(u8, _.table_to, other.table_to)) return false;
        if (!std.mem.eql(u8, _.schema_to, other.schema_to)) return false;
        if (!optStrEql(_.on_update, other.on_update)) return false;
        if (!optStrEql(_.on_delete, other.on_delete)) return false;
        if (!strSliceEql(_.columns_from.items, other.columns_from.items)) return false;
        if (!strSliceEql(_.columns_to.items, other.columns_to.items)) return false;
        return true;
    }
}

pub struct PgPrimaryKey {
    pub name: []const u8 = "",
    pub columns: ManagedVec<[]const u8> = ManagedVec<[]const u8>.init(std.heap.smp_allocator),

    pub static fn init(name: []const u8): PgPrimaryKey {
        return PgPrimaryKey{ .name = name };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        * = allocator;
        _.columns.deinit();
    }

    pub fn addColumn(*_, allocator: std.mem.Allocator, col: []const u8): !void {
        if (_.columns.buf.len == 0) _.columns.alloc = allocator;
        try _.columns.push(col);
    }

    pub fn eql(other: PgPrimaryKey): bool {
        return std.mem.eql(u8, _.name, other.name) and
            strSliceEql(_.columns.items, other.columns.items);
    }
}

pub struct PgUniqueConstraint {
    pub name: []const u8 = "",
    pub columns: ManagedVec<[]const u8> = ManagedVec<[]const u8>.init(std.heap.smp_allocator),
    pub nulls_not_distinct: bool = false,

    pub static fn init(name: []const u8): PgUniqueConstraint {
        return PgUniqueConstraint{ .name = name };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        * = allocator;
        _.columns.deinit();
    }

    pub fn addColumn(*_, allocator: std.mem.Allocator, col: []const u8): !void {
        if (_.columns.buf.len == 0) _.columns.alloc = allocator;
        try _.columns.push(col);
    }

    pub fn eql(other: PgUniqueConstraint): bool {
        return std.mem.eql(u8, _.name, other.name) and
            _.nulls_not_distinct == other.nulls_not_distinct and
            strSliceEql(_.columns.items, other.columns.items);
    }
}

pub struct PgCheckConstraint {
    pub name: []const u8 = "",
    pub value: []const u8 = "",

    pub static fn init(name: []const u8, value: []const u8): PgCheckConstraint {
        return PgCheckConstraint{ .name = name, .value = value };
    }

    pub fn eql(other: PgCheckConstraint): bool {
        return std.mem.eql(u8, _.name, other.name) and std.mem.eql(u8, _.value, other.value);
    }
}

pub enum PgPolicyAs {
    permissive,
    restrictive,

    pub fn asStr(): []const u8 {
        return switch (_) {
            .permissive => "PERMISSIVE",
            .restrictive => "RESTRICTIVE",
        };
    }

    pub static fn parse(s: []const u8): PgPolicyAs {
        if (eqlIgnoreCase(s, "restrictive")) return .restrictive;
        return .permissive;
    }
}

pub enum PgPolicyFor {
    all,
    select,
    insert,
    update,
    delete,

    pub fn asStr(): []const u8 {
        return switch (_) {
            .all => "ALL",
            .select => "SELECT",
            .insert => "INSERT",
            .update => "UPDATE",
            .delete => "DELETE",
        };
    }

    pub static fn parse(s: []const u8): PgPolicyFor {
        if (eqlIgnoreCase(s, "select")) return .select;
        if (eqlIgnoreCase(s, "insert")) return .insert;
        if (eqlIgnoreCase(s, "update")) return .update;
        if (eqlIgnoreCase(s, "delete")) return .delete;
        return .all;
    }
}

pub struct PgPolicy {
    pub name: []const u8 = "",
    pub as_mode: PgPolicyAs = .permissive,
    pub for_cmd: PgPolicyFor = .all,
    pub to_roles: ManagedVec<[]const u8> = ManagedVec<[]const u8>.init(std.heap.smp_allocator),
    pub using_expr: ([]const u8)? = null,
    pub with_check_expr: ([]const u8)? = null,
    pub schema: []const u8 = DEFAULT_PG_SCHEMA,
    pub on_table: []const u8 = "",

    pub static fn init(name: []const u8): PgPolicy {
        return PgPolicy{ .name = name };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        * = allocator;
        _.to_roles.deinit();
    }

    pub fn addRole(*_, allocator: std.mem.Allocator, role: []const u8): !void {
        if (_.to_roles.buf.len == 0) _.to_roles.alloc = allocator;
        try _.to_roles.push(role);
    }

    pub fn eql(other: PgPolicy): bool {
        return std.mem.eql(u8, _.name, other.name) and
            _.as_mode == other.as_mode and
            _.for_cmd == other.for_cmd and
            optStrEql(_.using_expr, other.using_expr) and
            optStrEql(_.with_check_expr, other.with_check_expr) and
            strSliceEql(_.to_roles.items, other.to_roles.items);
    }
}

// ============================================================================
// PostgreSQL Table Model
// ============================================================================

pub struct PgTable {
    pub name: []const u8 = "",
    pub schema: []const u8 = DEFAULT_PG_SCHEMA,
    pub columns: ManagedVec<PgColumn> = ManagedVec<PgColumn>.init(std.heap.smp_allocator),
    pub indexes: ManagedVec<PgIndex> = ManagedVec<PgIndex>.init(std.heap.smp_allocator),
    pub foreign_keys: ManagedVec<PgForeignKey> = ManagedVec<PgForeignKey>.init(std.heap.smp_allocator),
    pub composite_primary_keys: ManagedVec<PgPrimaryKey> = ManagedVec<PgPrimaryKey>.init(std.heap.smp_allocator),
    pub unique_constraints: ManagedVec<PgUniqueConstraint> = ManagedVec<PgUniqueConstraint>.init(std.heap.smp_allocator),
    pub check_constraints: ManagedVec<PgCheckConstraint> = ManagedVec<PgCheckConstraint>.init(std.heap.smp_allocator),
    pub policies: ManagedVec<PgPolicy> = ManagedVec<PgPolicy>.init(std.heap.smp_allocator),
    pub is_rls_enabled: bool = false,

    pub static fn init(name: []const u8, schema: []const u8): PgTable {
        return PgTable{
            .name = name,
            .schema = if (schema.len == 0) DEFAULT_PG_SCHEMA else schema,
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.columns.deinit();
        for (*idx of _.indexes.items) {
            idx.deinit(allocator);
        }
        _.indexes.deinit();
        for (*fk of _.foreign_keys.items) {
            fk.deinit(allocator);
        }
        _.foreign_keys.deinit();
        for (*pk of _.composite_primary_keys.items) {
            pk.deinit(allocator);
        }
        _.composite_primary_keys.deinit();
        for (*uq of _.unique_constraints.items) {
            uq.deinit(allocator);
        }
        _.unique_constraints.deinit();
        _.check_constraints.deinit();
        for (*pol of _.policies.items) {
            pol.deinit(allocator);
        }
        _.policies.deinit();
    }

    pub fn addColumn(*_, allocator: std.mem.Allocator, col: PgColumn): !void {
        if (_.columns.buf.len == 0) _.columns.alloc = allocator;
        try _.columns.push(col);
    }

    pub fn addIndex(*_, allocator: std.mem.Allocator, idx: PgIndex): !void {
        if (_.indexes.buf.len == 0) _.indexes.alloc = allocator;
        try _.indexes.push(idx);
    }

    pub fn addForeignKey(*_, allocator: std.mem.Allocator, fk: PgForeignKey): !void {
        if (_.foreign_keys.buf.len == 0) _.foreign_keys.alloc = allocator;
        try _.foreign_keys.push(fk);
    }

    pub fn addCompositePrimaryKey(*_, allocator: std.mem.Allocator, pk: PgPrimaryKey): !void {
        if (_.composite_primary_keys.buf.len == 0) _.composite_primary_keys.alloc = allocator;
        try _.composite_primary_keys.push(pk);
    }

    pub fn addUniqueConstraint(*_, allocator: std.mem.Allocator, uq: PgUniqueConstraint): !void {
        if (_.unique_constraints.buf.len == 0) _.unique_constraints.alloc = allocator;
        try _.unique_constraints.push(uq);
    }

    pub fn addCheckConstraint(*_, allocator: std.mem.Allocator, chk: PgCheckConstraint): !void {
        if (_.check_constraints.buf.len == 0) _.check_constraints.alloc = allocator;
        try _.check_constraints.push(chk);
    }

    pub fn addPolicy(*_, allocator: std.mem.Allocator, pol: PgPolicy): !void {
        if (_.policies.buf.len == 0) _.policies.alloc = allocator;
        try _.policies.push(pol);
    }

    pub fn findColumn(name: []const u8): PgColumn? {
        for (c of _.columns.items) {
            if (std.mem.eql(u8, c.name, name)) return c;
        }
        return null;
    }

    pub fn findIndex(name: []const u8): PgIndex? {
        for (idx of _.indexes.items) {
            if (std.mem.eql(u8, idx.name, name)) return idx;
        }
        return null;
    }

    pub fn findForeignKey(name: []const u8): PgForeignKey? {
        for (fk of _.foreign_keys.items) {
            if (std.mem.eql(u8, fk.name, name)) return fk;
        }
        return null;
    }

    pub fn findUnique(name: []const u8): PgUniqueConstraint? {
        for (uq of _.unique_constraints.items) {
            if (std.mem.eql(u8, uq.name, name)) return uq;
        }
        return null;
    }

    pub fn findCheck(name: []const u8): PgCheckConstraint? {
        for (chk of _.check_constraints.items) {
            if (std.mem.eql(u8, chk.name, name)) return chk;
        }
        return null;
    }

    pub fn findPolicy(name: []const u8): PgPolicy? {
        for (pol of _.policies.items) {
            if (std.mem.eql(u8, pol.name, name)) return pol;
        }
        return null;
    }

    pub fn findCompositePk(name: []const u8): PgPrimaryKey? {
        for (pk of _.composite_primary_keys.items) {
            if (std.mem.eql(u8, pk.name, name)) return pk;
        }
        return null;
    }

    pub fn qualifiedKey(allocator: std.mem.Allocator): ![]u8 {
        return try std.fmt.allocPrint(allocator, "{s}.{s}", .{ _.schema, _.name });
    }
}

// ============================================================================
// PostgreSQL Enum, Sequence, Role, and View Models
// ============================================================================

pub struct PgEnum {
    pub name: []const u8 = "",
    pub schema: []const u8 = DEFAULT_PG_SCHEMA,
    pub values: ManagedVec<[]const u8> = ManagedVec<[]const u8>.init(std.heap.smp_allocator),

    pub static fn init(name: []const u8, schema: []const u8): PgEnum {
        return PgEnum{
            .name = name,
            .schema = if (schema.len == 0) DEFAULT_PG_SCHEMA else schema,
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        * = allocator;
        _.values.deinit();
    }

    pub fn addValue(*_, allocator: std.mem.Allocator, val: []const u8): !void {
        if (_.values.buf.len == 0) _.values.alloc = allocator;
        try _.values.push(val);
    }

    pub fn hasValue(val: []const u8): bool {
        for (v of _.values.items) {
            if (std.mem.eql(u8, v, val)) return true;
        }
        return false;
    }

    pub fn eql(other: PgEnum): bool {
        return std.mem.eql(u8, _.name, other.name) and
            std.mem.eql(u8, _.schema, other.schema) and
            strSliceEql(_.values.items, other.values.items);
    }
}

pub struct PgSequence {
    pub name: []const u8 = "",
    pub schema: []const u8 = DEFAULT_PG_SCHEMA,
    pub increment: []const u8 = "1",
    pub min_value: []const u8 = "1",
    pub max_value: []const u8 = "9223372036854775807",
    pub start_with: []const u8 = "1",
    pub cache: []const u8 = "1",
    pub cycle: bool = false,

    pub static fn init(name: []const u8, schema: []const u8): PgSequence {
        return PgSequence{
            .name = name,
            .schema = if (schema.len == 0) DEFAULT_PG_SCHEMA else schema,
        };
    }

    pub fn eql(other: PgSequence): bool {
        return std.mem.eql(u8, _.name, other.name) and
            std.mem.eql(u8, _.schema, other.schema) and
            std.mem.eql(u8, _.increment, other.increment) and
            std.mem.eql(u8, _.min_value, other.min_value) and
            std.mem.eql(u8, _.max_value, other.max_value) and
            std.mem.eql(u8, _.start_with, other.start_with) and
            std.mem.eql(u8, _.cache, other.cache) and
            _.cycle == other.cycle;
    }
}

pub struct PgRole {
    pub name: []const u8 = "",
    pub create_db: bool = false,
    pub create_role: bool = false,
    pub inherit: bool = true,

    pub static fn init(name: []const u8): PgRole {
        return PgRole{ .name = name };
    }

    pub fn eql(other: PgRole): bool {
        return std.mem.eql(u8, _.name, other.name) and
            _.create_db == other.create_db and
            _.create_role == other.create_role and
            _.inherit == other.inherit;
    }
}

pub struct PgViewWithOptions {
    pub check_option: ([]const u8)? = null,
    pub security_barrier: bool? = null,
    pub security_invoker: bool? = null,
    pub fillfactor: i32? = null,
    pub parallel_workers: i32? = null,
    pub autovacuum_enabled: bool? = null,

    pub fn eql(other: PgViewWithOptions): bool {
        return optStrEql(_.check_option, other.check_option) and
            optBoolEql(_.security_barrier, other.security_barrier) and
            optBoolEql(_.security_invoker, other.security_invoker) and
            optI32Eql(_.fillfactor, other.fillfactor) and
            optI32Eql(_.parallel_workers, other.parallel_workers) and
            optBoolEql(_.autovacuum_enabled, other.autovacuum_enabled);
    }

    pub fn hasAny(): bool {
        return _.check_option != null or
            _.security_barrier != null or
            _.security_invoker != null or
            _.fillfactor != null or
            _.parallel_workers != null or
            _.autovacuum_enabled != null;
    }
}

pub struct PgView {
    pub name: []const u8 = "",
    pub schema: []const u8 = DEFAULT_PG_SCHEMA,
    pub definition: []const u8 = "",
    pub materialized: bool = false,
    pub is_existing: bool = false,
    pub with_no_data: bool = false,
    pub tablespace: ([]const u8)? = null,
    pub using_method: ([]const u8)? = null,
    pub with_options: PgViewWithOptions = PgViewWithOptions{},
    pub columns: ManagedVec<PgColumn> = ManagedVec<PgColumn>.init(std.heap.smp_allocator),

    pub static fn init(name: []const u8, schema: []const u8, definition: []const u8): PgView {
        return PgView{
            .name = name,
            .schema = if (schema.len == 0) DEFAULT_PG_SCHEMA else schema,
            .definition = definition,
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        * = allocator;
        _.columns.deinit();
    }

    pub fn eql(other: PgView): bool {
        return std.mem.eql(u8, _.name, other.name) and
            std.mem.eql(u8, _.schema, other.schema) and
            std.mem.eql(u8, _.definition, other.definition) and
            _.materialized == other.materialized and
            _.is_existing == other.is_existing and
            _.with_no_data == other.with_no_data and
            optStrEql(_.tablespace, other.tablespace) and
            optStrEql(_.using_method, other.using_method) and
            _.with_options.eql(other.with_options);
    }
}

// ============================================================================
// PostgreSQL Full Snapshot Container (v7)
// ============================================================================

pub struct PgSchema {
    pub version: []const u8 = PG_SNAPSHOT_VERSION,
    pub dialect: []const u8 = "postgresql",
    pub id: []const u8 = ORIGIN_UUID,
    pub prev_id: []const u8 = ORIGIN_UUID,
    pub tables: ManagedVec<PgTable> = ManagedVec<PgTable>.init(std.heap.smp_allocator),
    pub enums: ManagedVec<PgEnum> = ManagedVec<PgEnum>.init(std.heap.smp_allocator),
    pub schemas: ManagedVec<[]const u8> = ManagedVec<[]const u8>.init(std.heap.smp_allocator),
    pub sequences: ManagedVec<PgSequence> = ManagedVec<PgSequence>.init(std.heap.smp_allocator),
    pub roles: ManagedVec<PgRole> = ManagedVec<PgRole>.init(std.heap.smp_allocator),
    pub policies: ManagedVec<PgPolicy> = ManagedVec<PgPolicy>.init(std.heap.smp_allocator),
    pub views: ManagedVec<PgView> = ManagedVec<PgView>.init(std.heap.smp_allocator),
    pub meta: SnapshotMeta = SnapshotMeta.init(),

    pub static fn init(): PgSchema {
        return PgSchema{};
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        for (*t of _.tables.items) {
            t.deinit(allocator);
        }
        _.tables.deinit();
        for (*e of _.enums.items) {
            e.deinit(allocator);
        }
        _.enums.deinit();
        _.schemas.deinit();
        _.sequences.deinit();
        _.roles.deinit();
        for (*p of _.policies.items) {
            p.deinit(allocator);
        }
        _.policies.deinit();
        for (*v of _.views.items) {
            v.deinit(allocator);
        }
        _.views.deinit();
        _.meta.deinit(allocator);
    }

    pub fn addTable(*_, allocator: std.mem.Allocator, table: PgTable): !void {
        if (_.tables.buf.len == 0) _.tables.alloc = allocator;
        try _.tables.push(table);
    }

    pub fn addEnum(*_, allocator: std.mem.Allocator, en: PgEnum): !void {
        if (_.enums.buf.len == 0) _.enums.alloc = allocator;
        try _.enums.push(en);
    }

    pub fn addSchema(*_, allocator: std.mem.Allocator, schema_name: []const u8): !void {
        if (!_.hasSchema(schema_name)) {
            if (_.schemas.buf.len == 0) _.schemas.alloc = allocator;
            try _.schemas.push(schema_name);
        }
    }

    pub fn addSequence(*_, allocator: std.mem.Allocator, seq: PgSequence): !void {
        if (_.sequences.buf.len == 0) _.sequences.alloc = allocator;
        try _.sequences.push(seq);
    }

    pub fn addRole(*_, allocator: std.mem.Allocator, role: PgRole): !void {
        if (_.roles.buf.len == 0) _.roles.alloc = allocator;
        try _.roles.push(role);
    }

    pub fn addPolicy(*_, allocator: std.mem.Allocator, pol: PgPolicy): !void {
        if (_.policies.buf.len == 0) _.policies.alloc = allocator;
        try _.policies.push(pol);
    }

    pub fn addView(*_, allocator: std.mem.Allocator, view: PgView): !void {
        if (_.views.buf.len == 0) _.views.alloc = allocator;
        try _.views.push(view);
    }

    pub fn hasSchema(schema_name: []const u8): bool {
        for (s of _.schemas.items) {
            if (std.mem.eql(u8, s, schema_name)) return true;
        }
        return false;
    }

    pub fn findTable(schema: []const u8, name: []const u8): PgTable? {
        const eff = if (schema.len == 0) DEFAULT_PG_SCHEMA else schema;
        for (t of _.tables.items) {
            if (std.mem.eql(u8, t.schema, eff) and std.mem.eql(u8, t.name, name)) return t;
        }
        return null;
    }

    pub fn findTableByName(name: []const u8): PgTable? {
        for (t of _.tables.items) {
            if (std.mem.eql(u8, t.name, name)) return t;
        }
        return null;
    }

    pub fn findEnum(schema: []const u8, name: []const u8): PgEnum? {
        const eff = if (schema.len == 0) DEFAULT_PG_SCHEMA else schema;
        for (e of _.enums.items) {
            if (std.mem.eql(u8, e.schema, eff) and std.mem.eql(u8, e.name, name)) return e;
        }
        return null;
    }

    pub fn findSequence(schema: []const u8, name: []const u8): PgSequence? {
        const eff = if (schema.len == 0) DEFAULT_PG_SCHEMA else schema;
        for (s of _.sequences.items) {
            if (std.mem.eql(u8, s.schema, eff) and std.mem.eql(u8, s.name, name)) return s;
        }
        return null;
    }

    pub fn findRole(name: []const u8): PgRole? {
        for (r of _.roles.items) {
            if (std.mem.eql(u8, r.name, name)) return r;
        }
        return null;
    }

    pub fn findView(schema: []const u8, name: []const u8): PgView? {
        const eff = if (schema.len == 0) DEFAULT_PG_SCHEMA else schema;
        for (v of _.views.items) {
            if (std.mem.eql(u8, v.schema, eff) and std.mem.eql(u8, v.name, name)) return v;
        }
        return null;
    }

    /// Serializes the entire `PgSchema` snapshot to Drizzle v7 JSON.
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

        // tables
        try sb.append(allocator, ",\n  \"tables\": {");
        let ti: usize = 0;
        while (ti < _.tables.items.len) {
            const t = _.tables.items[ti];
            if (ti > 0) try sb.appendByte(allocator, ',');
            try sb.append(allocator, "\n    ");
            const qkey = try t.qualifiedKey(allocator);
            defer { unsafe { allocator.free(qkey); } }
            try sb.appendJsonString(allocator, qkey);
            try sb.append(allocator, ": {\n      \"name\": ");
            try sb.appendJsonString(allocator, t.name);
            try sb.append(allocator, ",\n      \"schema\": ");
            try sb.appendJsonString(allocator, t.schema);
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
                if (dv := col.default_val) {
                    try sb.append(allocator, ", \"default\": ");
                    try sb.appendJsonString(allocator, dv);
                }
                if (ts := col.type_schema) {
                    try sb.append(allocator, ", \"typeSchema\": ");
                    try sb.appendJsonString(allocator, ts);
                }
                try sb.append(allocator, " }");
                ci += 1;
            }
            try sb.append(allocator, "\n      },\n      \"isRLSEnabled\": ");
            try sb.appendBool(allocator, t.is_rls_enabled);
            try sb.append(allocator, "\n    }");
            ti += 1;
        }
        try sb.append(allocator, "\n  }");

        // enums
        try sb.append(allocator, ",\n  \"enums\": {");
        let ei: usize = 0;
        while (ei < _.enums.items.len) {
            const en = _.enums.items[ei];
            if (ei > 0) try sb.appendByte(allocator, ',');
            try sb.append(allocator, "\n    ");
            const ekey = try std.fmt.allocPrint(allocator, "{s}.{s}", .{ en.schema, en.name });
            defer { unsafe { allocator.free(ekey); } }
            try sb.appendJsonString(allocator, ekey);
            try sb.append(allocator, ": { \"name\": ");
            try sb.appendJsonString(allocator, en.name);
            try sb.append(allocator, ", \"schema\": ");
            try sb.appendJsonString(allocator, en.schema);
            try sb.append(allocator, ", \"values\": [");
            let vi: usize = 0;
            while (vi < en.values.items.len) {
                if (vi > 0) try sb.append(allocator, ", ");
                try sb.appendJsonString(allocator, en.values.items[vi]);
                vi += 1;
            }
            try sb.append(allocator, "] }");
            ei += 1;
        }
        try sb.append(allocator, "\n  }");

        // schemas
        try sb.append(allocator, ",\n  \"schemas\": {");
        let si: usize = 0;
        while (si < _.schemas.items.len) {
            if (si > 0) try sb.appendByte(allocator, ',');
            try sb.append(allocator, "\n    ");
            try sb.appendJsonString(allocator, _.schemas.items[si]);
            try sb.append(allocator, ": ");
            try sb.appendJsonString(allocator, _.schemas.items[si]);
            si += 1;
        }
        try sb.append(allocator, "\n  }");

        // sequences
        try sb.append(allocator, ",\n  \"sequences\": {");
        let qi: usize = 0;
        while (qi < _.sequences.items.len) {
            const seq = _.sequences.items[qi];
            if (qi > 0) try sb.appendByte(allocator, ',');
            try sb.append(allocator, "\n    ");
            const skey = try std.fmt.allocPrint(allocator, "{s}.{s}", .{ seq.schema, seq.name });
            defer { unsafe { allocator.free(skey); } }
            try sb.appendJsonString(allocator, skey);
            try sb.append(allocator, ": { \"name\": ");
            try sb.appendJsonString(allocator, seq.name);
            try sb.append(allocator, ", \"schema\": ");
            try sb.appendJsonString(allocator, seq.schema);
            try sb.append(allocator, ", \"increment\": ");
            try sb.appendJsonString(allocator, seq.increment);
            try sb.append(allocator, ", \"startWith\": ");
            try sb.appendJsonString(allocator, seq.start_with);
            try sb.append(allocator, ", \"cycle\": ");
            try sb.appendBool(allocator, seq.cycle);
            try sb.append(allocator, " }");
            qi += 1;
        }
        try sb.append(allocator, "\n  }");

        // roles
        try sb.append(allocator, ",\n  \"roles\": {");
        let ri: usize = 0;
        while (ri < _.roles.items.len) {
            const r = _.roles.items[ri];
            if (ri > 0) try sb.appendByte(allocator, ',');
            try sb.append(allocator, "\n    ");
            try sb.appendJsonString(allocator, r.name);
            try sb.append(allocator, ": { \"name\": ");
            try sb.appendJsonString(allocator, r.name);
            try sb.append(allocator, ", \"createDb\": ");
            try sb.appendBool(allocator, r.create_db);
            try sb.append(allocator, ", \"createRole\": ");
            try sb.appendBool(allocator, r.create_role);
            try sb.append(allocator, ", \"inherit\": ");
            try sb.appendBool(allocator, r.inherit);
            try sb.append(allocator, " }");
            ri += 1;
        }
        try sb.append(allocator, "\n  }");

        // views
        try sb.append(allocator, ",\n  \"views\": {");
        let vwi: usize = 0;
        while (vwi < _.views.items.len) {
            const v = _.views.items[vwi];
            if (vwi > 0) try sb.appendByte(allocator, ',');
            try sb.append(allocator, "\n    ");
            const vkey = try std.fmt.allocPrint(allocator, "{s}.{s}", .{ v.schema, v.name });
            defer { unsafe { allocator.free(vkey); } }
            try sb.appendJsonString(allocator, vkey);
            try sb.append(allocator, ": { \"name\": ");
            try sb.appendJsonString(allocator, v.name);
            try sb.append(allocator, ", \"schema\": ");
            try sb.appendJsonString(allocator, v.schema);
            try sb.append(allocator, ", \"definition\": ");
            try sb.appendJsonString(allocator, v.definition);
            try sb.append(allocator, ", \"materialized\": ");
            try sb.appendBool(allocator, v.materialized);
            try sb.append(allocator, " }");
            vwi += 1;
        }
        try sb.append(allocator, "\n  }\n}");
        return try sb.toOwnedSlice(allocator);
    }
}

// ============================================================================
// Internal Equality Helpers
// ============================================================================

fn optStrEql(a: ([]const u8)?, b: ([]const u8)?): bool {
    if (va := a) {
        if (vb := b) return std.mem.eql(u8, va, vb);
        return false;
    }
    return b == null;
}

fn optBoolEql(a: bool?, b: bool?): bool {
    if (va := a) {
        if (vb := b) return va == vb;
        return false;
    }
    return b == null;
}

fn optI32Eql(a: i32?, b: i32?): bool {
    if (va := a) {
        if (vb := b) return va == vb;
        return false;
    }
    return b == null;
}

fn optPgGenEql(a: PgGeneratedColumn?, b: PgGeneratedColumn?): bool {
    if (va := a) {
        if (vb := b) return va.eql(vb);
        return false;
    }
    return b == null;
}

fn optPgIdEql(a: PgIdentity?, b: PgIdentity?): bool {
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
