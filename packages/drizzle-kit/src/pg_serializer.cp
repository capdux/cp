// PostgreSQL schema serialization, type normalization, default value parsing/formatting,
// constraint naming, schema squashing/unsquashing, cloning, and validation.
// Ported from drizzle-kit@0.31.11 (src/serializer/pgSerializer.ts, src/extensions/vector.ts).
const std = @import("std");
import {
    DEFAULT_PG_SCHEMA,
    CasingType,
    SqlBuilder,
    Diagnostic,
    DiagnosticLevel,
    applyCasing,
    trimSpaces,
    stripOuterQuotes,
    eqlIgnoreCase,
    startsWithIgnoreCase,
    endsWithIgnoreCase,
    containsIgnoreCase,
    toLowerAlloc,
    isPostgisSystemTable,
    matchesTablesFilter,
    matchesSchemaFilter,
} from "./types.cp";
import {
    PgColumn,
    PgIndex,
    PgIndexColumn,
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
    PgIdentity,
    PgIdentityType,
    PgGeneratedColumn,
} from "./pg_schema.cp";

// ============================================================================
// PostgreSQL Type Normalization & Classification
// ============================================================================

pub enum PgTypeCategory {
    integer,
    floating,
    numeric,
    boolean,
    character,
    binary,
    temporal,
    uuid,
    json,
    network,
    geometric,
    vector,
    range,
    enum_or_custom,
}

pub struct ParsedPgType {
    pub base_type: []const u8 = "",
    pub params: []const u8 = "",
    pub array_dims: u8 = 0,
    pub with_time_zone: bool = false,
    pub without_time_zone: bool = false,
}

/// Parses a PostgreSQL type string into base type, optional `(params)`, timezone suffix, and array dimensions.
pub fn parsePgType(raw: []const u8): ParsedPgType {
    let s = trimSpaces(raw);
    let dims: u8 = 0;
    while (s.len >= 2 and s[s.len - 2] == '[' and s[s.len - 1] == ']') {
        dims += 1;
        s = trimSpaces(s[0 .. s.len - 2]);
    }
    let with_tz = false;
    let without_tz = false;
    if (endsWithIgnoreCase(s, " with time zone")) {
        with_tz = true;
        s = trimSpaces(s[0 .. s.len - " with time zone".len]);
    } else if (endsWithIgnoreCase(s, " without time zone")) {
        without_tz = true;
        s = trimSpaces(s[0 .. s.len - " without time zone".len]);
    }

    if (lp := std.mem.indexOfScalar(u8, s, '(')) {
        if (rp := std.mem.lastIndexOfScalar(u8, s, ')')) {
            if (rp > lp) {
                return ParsedPgType{
                    .base_type = trimSpaces(s[0..lp]),
                    .params = trimSpaces(s[lp + 1 .. rp]),
                    .array_dims = dims,
                    .with_time_zone = with_tz,
                    .without_time_zone = without_tz,
                };
            }
        }
    }
    return ParsedPgType{
        .base_type = s,
        .params = "",
        .array_dims = dims,
        .with_time_zone = with_tz,
        .without_time_zone = without_tz,
    };
}

/// Normalizes PostgreSQL type aliases into canonical Drizzle snapshot type names.
/// Mirrors `pgSerializer.ts` and `pg_catalog` type mapping.
pub fn normalizePgType(allocator: std.mem.Allocator, raw: []const u8): ![]u8 {
    const parsed = parsePgType(raw);
    const base = parsed.base_type;
    let canonical: []const u8 = base;
    let force_with_tz = parsed.with_time_zone;

    if (eqlIgnoreCase(base, "int") or eqlIgnoreCase(base, "int4") or eqlIgnoreCase(base, "integer")) {
        canonical = "integer";
    } else if (eqlIgnoreCase(base, "int2") or eqlIgnoreCase(base, "smallint")) {
        canonical = "smallint";
    } else if (eqlIgnoreCase(base, "int8") or eqlIgnoreCase(base, "bigint")) {
        canonical = "bigint";
    } else if (eqlIgnoreCase(base, "serial4") or eqlIgnoreCase(base, "serial")) {
        canonical = "serial";
    } else if (eqlIgnoreCase(base, "serial2") or eqlIgnoreCase(base, "smallserial")) {
        canonical = "smallserial";
    } else if (eqlIgnoreCase(base, "serial8") or eqlIgnoreCase(base, "bigserial")) {
        canonical = "bigserial";
    } else if (eqlIgnoreCase(base, "bool") or eqlIgnoreCase(base, "boolean")) {
        canonical = "boolean";
    } else if (eqlIgnoreCase(base, "float4") or eqlIgnoreCase(base, "real")) {
        canonical = "real";
    } else if (eqlIgnoreCase(base, "float8") or eqlIgnoreCase(base, "double precision") or eqlIgnoreCase(base, "double")) {
        canonical = "double precision";
    } else if (eqlIgnoreCase(base, "decimal") or eqlIgnoreCase(base, "numeric")) {
        canonical = "numeric";
    } else if (eqlIgnoreCase(base, "character varying") or eqlIgnoreCase(base, "varchar")) {
        canonical = "varchar";
    } else if (eqlIgnoreCase(base, "character") or eqlIgnoreCase(base, "bpchar") or eqlIgnoreCase(base, "char")) {
        canonical = "char";
    } else if (eqlIgnoreCase(base, "text")) {
        canonical = "text";
    } else if (eqlIgnoreCase(base, "bytea")) {
        canonical = "bytea";
    } else if (eqlIgnoreCase(base, "uuid")) {
        canonical = "uuid";
    } else if (eqlIgnoreCase(base, "json")) {
        canonical = "json";
    } else if (eqlIgnoreCase(base, "jsonb")) {
        canonical = "jsonb";
    } else if (eqlIgnoreCase(base, "date")) {
        canonical = "date";
    } else if (eqlIgnoreCase(base, "timestamptz")) {
        canonical = "timestamp";
        force_with_tz = true;
    } else if (eqlIgnoreCase(base, "timetz")) {
        canonical = "time";
        force_with_tz = true;
    } else if (eqlIgnoreCase(base, "timestamp")) {
        canonical = "timestamp";
    } else if (eqlIgnoreCase(base, "time")) {
        canonical = "time";
    } else if (eqlIgnoreCase(base, "interval")) {
        canonical = "interval";
    } else if (eqlIgnoreCase(base, "inet")) {
        canonical = "inet";
    } else if (eqlIgnoreCase(base, "cidr")) {
        canonical = "cidr";
    } else if (eqlIgnoreCase(base, "macaddr")) {
        canonical = "macaddr";
    } else if (eqlIgnoreCase(base, "macaddr8")) {
        canonical = "macaddr8";
    } else if (eqlIgnoreCase(base, "point")) {
        canonical = "point";
    } else if (eqlIgnoreCase(base, "line")) {
        canonical = "line";
    } else if (eqlIgnoreCase(base, "geometry")) {
        canonical = "geometry";
    } else if (eqlIgnoreCase(base, "geography")) {
        canonical = "geography";
    } else if (eqlIgnoreCase(base, "vector")) {
        canonical = "vector";
    } else if (eqlIgnoreCase(base, "halfvec")) {
        canonical = "halfvec";
    } else if (eqlIgnoreCase(base, "sparsevec")) {
        canonical = "sparsevec";
    } else if (eqlIgnoreCase(base, "bit")) {
        canonical = "bit";
    } else if (eqlIgnoreCase(base, "varbit") or eqlIgnoreCase(base, "bit varying")) {
        canonical = "varbit";
    }

    let sb = SqlBuilder.init();
    errdefer sb.deinit(allocator);
    try sb.append(allocator, canonical);
    if (parsed.params.len > 0) {
        try sb.appendByte(allocator, '(');
        try sb.append(allocator, parsed.params);
        try sb.appendByte(allocator, ')');
    }
    if (force_with_tz) {
        try sb.append(allocator, " with time zone");
    }
    let d: u8 = 0;
    while (d < parsed.array_dims) {
        try sb.append(allocator, "[]");
        d += 1;
    }
    return try sb.toOwnedSlice(allocator);
}

/// Classifies a PostgreSQL type into its semantic category.
pub fn classifyPgType(raw: []const u8): PgTypeCategory {
    const p = parsePgType(raw);
    const b = p.base_type;
    if (eqlIgnoreCase(b, "integer") or eqlIgnoreCase(b, "int") or eqlIgnoreCase(b, "int4") or
        eqlIgnoreCase(b, "smallint") or eqlIgnoreCase(b, "int2") or
        eqlIgnoreCase(b, "bigint") or eqlIgnoreCase(b, "int8") or
        eqlIgnoreCase(b, "serial") or eqlIgnoreCase(b, "smallserial") or eqlIgnoreCase(b, "bigserial"))
    {
        return .integer;
    }
    if (eqlIgnoreCase(b, "real") or eqlIgnoreCase(b, "float4") or
        eqlIgnoreCase(b, "double precision") or eqlIgnoreCase(b, "float8"))
    {
        return .floating;
    }
    if (eqlIgnoreCase(b, "numeric") or eqlIgnoreCase(b, "decimal")) return .numeric;
    if (eqlIgnoreCase(b, "boolean") or eqlIgnoreCase(b, "bool")) return .boolean;
    if (eqlIgnoreCase(b, "text") or eqlIgnoreCase(b, "varchar") or eqlIgnoreCase(b, "character varying") or
        eqlIgnoreCase(b, "char") or eqlIgnoreCase(b, "character") or eqlIgnoreCase(b, "bpchar"))
    {
        return .character;
    }
    if (eqlIgnoreCase(b, "bytea") or eqlIgnoreCase(b, "bit") or eqlIgnoreCase(b, "varbit")) return .binary;
    if (eqlIgnoreCase(b, "timestamp") or eqlIgnoreCase(b, "timestamptz") or
        eqlIgnoreCase(b, "time") or eqlIgnoreCase(b, "timetz") or
        eqlIgnoreCase(b, "date") or eqlIgnoreCase(b, "interval"))
    {
        return .temporal;
    }
    if (eqlIgnoreCase(b, "uuid")) return .uuid;
    if (eqlIgnoreCase(b, "json") or eqlIgnoreCase(b, "jsonb")) return .json;
    if (eqlIgnoreCase(b, "inet") or eqlIgnoreCase(b, "cidr") or
        eqlIgnoreCase(b, "macaddr") or eqlIgnoreCase(b, "macaddr8"))
    {
        return .network;
    }
    if (eqlIgnoreCase(b, "point") or eqlIgnoreCase(b, "line") or
        eqlIgnoreCase(b, "geometry") or eqlIgnoreCase(b, "geography"))
    {
        return .geometric;
    }
    if (eqlIgnoreCase(b, "vector") or eqlIgnoreCase(b, "halfvec") or eqlIgnoreCase(b, "sparsevec")) {
        return .vector;
    }
    if (endsWithIgnoreCase(b, "range")) return .range;
    return .enum_or_custom;
}

/// Checks if a PostgreSQL column type is a built-in (non-enum) type.
pub fn isPgBuiltinType(raw: []const u8): bool {
    return classifyPgType(raw) != .enum_or_custom;
}

/// Checks if a PostgreSQL type change is potentially lossy (narrowing conversion).
pub fn isPgTypeChangeLossy(old_type: []const u8, new_type: []const u8): bool {
    if (eqlIgnoreCase(old_type, new_type)) return false;
    const old_cat = classifyPgType(old_type);
    const new_cat = classifyPgType(new_type);
    if (old_cat != new_cat) return true;
    if (eqlIgnoreCase(old_type, "bigint") and (eqlIgnoreCase(new_type, "integer") or eqlIgnoreCase(new_type, "smallint"))) {
        return true;
    }
    if (eqlIgnoreCase(old_type, "integer") and eqlIgnoreCase(new_type, "smallint")) return true;
    if (eqlIgnoreCase(old_type, "double precision") and eqlIgnoreCase(new_type, "real")) return true;
    if (eqlIgnoreCase(old_type, "text") and startsWithIgnoreCase(new_type, "varchar")) return true;
    if (eqlIgnoreCase(old_type, "jsonb") and eqlIgnoreCase(new_type, "json")) return false;
    return false;
}

/// Checks if an ALTER COLUMN TYPE needs a `USING` clause in PostgreSQL.
pub fn pgTypeChangeNeedsUsing(old_type: []const u8, new_type: []const u8): bool {
    const old_cat = classifyPgType(old_type);
    const new_cat = classifyPgType(new_type);
    if (old_cat == .character and (new_cat == .integer or new_cat == .uuid or new_cat == .json or new_cat == .boolean)) {
        return true;
    }
    if (old_cat == .json and new_cat == .character) return false;
    if (old_cat == .enum_or_custom and new_cat == .enum_or_custom and !eqlIgnoreCase(old_type, new_type)) {
        return true;
    }
    return false;
}

// ============================================================================
// PostgreSQL Default Value Parsing & Formatting
// ============================================================================

/// Normalizes a PostgreSQL default expression (strips redundant outer parens & casts like `'foo'::text`).
pub fn normalizePgDefault(raw: []const u8): []const u8 {
    let s = trimSpaces(raw);
    // Strip redundant outer parentheses if balanced
    while (s.len >= 2 and s[0] == '(' and s[s.len - 1] == ')') {
        let depth: i32 = 0;
        let balanced = true;
        let i: usize = 0;
        while (i < s.len) {
            if (s[i] == '(') depth += 1;
            if (s[i] == ')') depth -= 1;
            if (depth == 0 and i + 1 < s.len) {
                balanced = false;
                break;
            }
            i += 1;
        }
        if (balanced) {
            s = trimSpaces(s[1 .. s.len - 1]);
        } else {
            break;
        }
    }
    // Strip common trailing type casts on simple string literals like `'abc'::character varying`
    if (s.len >= 2 and s[0] == '\'') {
        if (cast_pos := std.mem.indexOf(u8, s, "'::")) {
            return s[0 .. cast_pos + 1];
        }
    }
    return s;
}

/// Formats a PostgreSQL default value for SQL DDL emission.
pub fn formatPgDefaultValue(allocator: std.mem.Allocator, col: PgColumn): ![]u8 {
    const raw = col.default_val orelse return try unsafe { allocator.dupe(u8, "") };
    const trimmed = trimSpaces(raw);
    if (trimmed.len == 0) return try unsafe { allocator.dupe(u8, "''") };
    if (col.default_is_expr) return try unsafe { allocator.dupe(u8, trimmed) };

    // Already quoted or SQL keyword/function expression
    if (trimmed[0] == '\'' or
        eqlIgnoreCase(trimmed, "null") or
        eqlIgnoreCase(trimmed, "true") or
        eqlIgnoreCase(trimmed, "false") or
        eqlIgnoreCase(trimmed, "now()") or
        eqlIgnoreCase(trimmed, "current_timestamp") or
        eqlIgnoreCase(trimmed, "current_date") or
        eqlIgnoreCase(trimmed, "current_time") or
        startsWithIgnoreCase(trimmed, "gen_random_uuid(") or
        startsWithIgnoreCase(trimmed, "uuid_generate_") or
        startsWithIgnoreCase(trimmed, "nextval(") or
        startsWithIgnoreCase(trimmed, "ARRAY["))
    {
        return try unsafe { allocator.dupe(u8, trimmed) };
    }

    // Check if numeric literal
    const cat = classifyPgType(col.col_type);
    if (cat == .integer or cat == .floating or cat == .numeric) {
        if (isNumericLiteral(trimmed)) {
            return try unsafe { allocator.dupe(u8, trimmed) };
        }
    }
    if (cat == .json) {
        let sb = SqlBuilder.init();
        errdefer sb.deinit(allocator);
        try sb.appendSqlString(allocator, trimmed);
        try sb.append(allocator, "::");
        try sb.append(allocator, col.col_type);
        return try sb.toOwnedSlice(allocator);
    }

    // Quote as SQL string literal
    let sb = SqlBuilder.init();
    errdefer sb.deinit(allocator);
    try sb.appendSqlString(allocator, trimmed);
    return try sb.toOwnedSlice(allocator);
}

fn isNumericLiteral(s: []const u8): bool {
    if (s.len == 0) return false;
    let i: usize = 0;
    if (s[0] == '-' or s[0] == '+') i = 1;
    if (i >= s.len) return false;
    let seen_dot = false;
    while (i < s.len) {
        const c = s[i];
        if (c == '.') {
            if (seen_dot) return false;
            seen_dot = true;
        } else if (c < '0' or c > '9') {
            return false;
        }
        i += 1;
    }
    return true;
}

// ============================================================================
// PostgreSQL Constraint Naming Conventions (mirroring drizzle-orm / drizzle-kit)
// ============================================================================

/// Generates default PostgreSQL unique constraint name: `{table}_{col1}_{col2}_unique`.
pub fn pgUniqueName(allocator: std.mem.Allocator, table: []const u8, cols: []const []const u8): ![]u8 {
    let sb = SqlBuilder.init();
    errdefer sb.deinit(allocator);
    try sb.append(allocator, table);
    for (c of cols) {
        try sb.appendByte(allocator, '_');
        try sb.append(allocator, c);
    }
    try sb.append(allocator, "_unique");
    return try sb.toOwnedSlice(allocator);
}

/// Generates default PostgreSQL primary key name: `{table}_{col1}_{col2}_pk`.
pub fn pgPkName(allocator: std.mem.Allocator, table: []const u8, cols: []const []const u8): ![]u8 {
    let sb = SqlBuilder.init();
    errdefer sb.deinit(allocator);
    try sb.append(allocator, table);
    for (c of cols) {
        try sb.appendByte(allocator, '_');
        try sb.append(allocator, c);
    }
    try sb.append(allocator, "_pk");
    return try sb.toOwnedSlice(allocator);
}

/// Generates default PostgreSQL foreign key name: `{table}_{cols}_{refTable}_{refCols}_fk`.
pub fn pgFkName(
    allocator: std.mem.Allocator,
    table_from: []const u8,
    cols_from: []const []const u8,
    table_to: []const u8,
    cols_to: []const []const u8,
): ![]u8 {
    let sb = SqlBuilder.init();
    errdefer sb.deinit(allocator);
    try sb.append(allocator, table_from);
    for (c of cols_from) {
        try sb.appendByte(allocator, '_');
        try sb.append(allocator, c);
    }
    try sb.appendByte(allocator, '_');
    try sb.append(allocator, table_to);
    for (c of cols_to) {
        try sb.appendByte(allocator, '_');
        try sb.append(allocator, c);
    }
    try sb.append(allocator, "_fk");
    return try sb.toOwnedSlice(allocator);
}

/// Generates default PostgreSQL index name: `{table}_{cols}_idx`.
pub fn pgIndexName(allocator: std.mem.Allocator, table: []const u8, cols: []const []const u8): ![]u8 {
    let sb = SqlBuilder.init();
    errdefer sb.deinit(allocator);
    try sb.append(allocator, table);
    for (c of cols) {
        try sb.appendByte(allocator, '_');
        try sb.append(allocator, c);
    }
    try sb.append(allocator, "_idx");
    return try sb.toOwnedSlice(allocator);
}

// ============================================================================
// PostgreSQL Schema Squashing, Filtering & Validation
// ============================================================================

/// Squashes a `PgIndex` into a compact canonical string representation for fast diffing.
pub fn squashPgIndex(allocator: std.mem.Allocator, idx: PgIndex): ![]u8 {
    let sb = SqlBuilder.init();
    errdefer sb.deinit(allocator);
    try sb.append(allocator, idx.name);
    try sb.appendByte(allocator, ';');
    let i: usize = 0;
    while (i < idx.columns.items.len) {
        const ic = idx.columns.items[i];
        if (i > 0) try sb.appendByte(allocator, ',');
        try sb.append(allocator, ic.expression);
        try sb.append(allocator, if (ic.is_expression) "--true" else "--false");
        try sb.append(allocator, if (ic.asc) "--asc" else "--desc");
        try sb.append(allocator, "--");
        try sb.append(allocator, ic.nulls.asStr());
        if (op := ic.opclass) {
            try sb.append(allocator, "--");
            try sb.append(allocator, op);
        }
        i += 1;
    }
    try sb.appendByte(allocator, ';');
    try sb.appendBool(allocator, idx.is_unique);
    try sb.appendByte(allocator, ';');
    try sb.appendBool(allocator, idx.concurrently);
    try sb.appendByte(allocator, ';');
    try sb.append(allocator, idx.method);
    try sb.appendByte(allocator, ';');
    if (w := idx.where_clause) {
        try sb.append(allocator, w);
    }
    return try sb.toOwnedSlice(allocator);
}

/// Squashes a `PgForeignKey` into a compact canonical string representation.
pub fn squashPgForeignKey(allocator: std.mem.Allocator, fk: PgForeignKey): ![]u8 {
    let sb = SqlBuilder.init();
    errdefer sb.deinit(allocator);
    try sb.append(allocator, fk.name);
    try sb.appendByte(allocator, ';');
    try sb.append(allocator, fk.table_from);
    try sb.appendByte(allocator, ';');
    let i: usize = 0;
    while (i < fk.columns_from.items.len) {
        if (i > 0) try sb.appendByte(allocator, ',');
        try sb.append(allocator, fk.columns_from.items[i]);
        i += 1;
    }
    try sb.appendByte(allocator, ';');
    try sb.append(allocator, fk.schema_to);
    try sb.appendByte(allocator, '.');
    try sb.append(allocator, fk.table_to);
    try sb.appendByte(allocator, ';');
    let j: usize = 0;
    while (j < fk.columns_to.items.len) {
        if (j > 0) try sb.appendByte(allocator, ',');
        try sb.append(allocator, fk.columns_to.items[j]);
        j += 1;
    }
    try sb.appendByte(allocator, ';');
    if (od := fk.on_delete) try sb.append(allocator, od);
    try sb.appendByte(allocator, ';');
    if (ou := fk.on_update) try sb.append(allocator, ou);
    return try sb.toOwnedSlice(allocator);
}

/// Squashes a `PgUniqueConstraint` into a canonical string.
pub fn squashPgUnique(allocator: std.mem.Allocator, uq: PgUniqueConstraint): ![]u8 {
    let sb = SqlBuilder.init();
    errdefer sb.deinit(allocator);
    try sb.append(allocator, uq.name);
    try sb.appendByte(allocator, ';');
    let i: usize = 0;
    while (i < uq.columns.items.len) {
        if (i > 0) try sb.appendByte(allocator, ',');
        try sb.append(allocator, uq.columns.items[i]);
        i += 1;
    }
    try sb.appendByte(allocator, ';');
    try sb.appendBool(allocator, uq.nulls_not_distinct);
    return try sb.toOwnedSlice(allocator);
}

/// Squashes a `PgSequence` into a canonical string.
pub fn squashPgSequence(allocator: std.mem.Allocator, seq: PgSequence): ![]u8 {
    return try std.fmt.allocPrint(allocator, "{s}.{s};{s};{s};{s};{s};{s};{s}", .{
        seq.schema,
        seq.name,
        seq.increment,
        seq.min_value,
        seq.max_value,
        seq.start_with,
        seq.cache,
        if (seq.cycle) "true" else "false",
    });
}

/// Squashes a `PgPolicy` into a canonical string.
pub fn squashPgPolicy(allocator: std.mem.Allocator, pol: PgPolicy): ![]u8 {
    let sb = SqlBuilder.init();
    errdefer sb.deinit(allocator);
    try sb.append(allocator, pol.name);
    try sb.append(allocator, "--");
    try sb.append(allocator, pol.as_mode.asStr());
    try sb.append(allocator, "--");
    try sb.append(allocator, pol.for_cmd.asStr());
    try sb.append(allocator, "--");
    let i: usize = 0;
    while (i < pol.to_roles.items.len) {
        if (i > 0) try sb.appendByte(allocator, ',');
        try sb.append(allocator, pol.to_roles.items[i]);
        i += 1;
    }
    try sb.append(allocator, "--");
    if (u := pol.using_expr) try sb.append(allocator, u);
    try sb.append(allocator, "--");
    if (wc := pol.with_check_expr) try sb.append(allocator, wc);
    return try sb.toOwnedSlice(allocator);
}

/// Applies casing normalization to all table/column names in a `PgSchema` (returns a new normalized schema).
pub fn normalizePgSchema(
    allocator: std.mem.Allocator,
    src: PgSchema,
    casing: CasingType,
    schema_filter: []const []const u8,
    tables_filter: []const []const u8,
    exclude_postgis: bool,
): !PgSchema {
    let dst = PgSchema.init();
    dst.version = src.version;
    dst.dialect = src.dialect;
    dst.id = src.id;
    dst.prev_id = src.prev_id;

    for (s of src.schemas.items) {
        if (matchesSchemaFilter(s, schema_filter)) {
            try dst.addSchema(allocator, s);
        }
    }
    for (en of src.enums.items) {
        if (!matchesSchemaFilter(en.schema, schema_filter)) continue;
        let e2 = PgEnum.init(en.name, en.schema);
        for (v of en.values.items) {
            try e2.addValue(allocator, v);
        }
        try dst.addEnum(allocator, e2);
    }
    for (seq of src.sequences.items) {
        if (!matchesSchemaFilter(seq.schema, schema_filter)) continue;
        try dst.addSequence(allocator, seq);
    }
    for (r of src.roles.items) {
        try dst.addRole(allocator, r);
    }
    for (t of src.tables.items) {
        if (!matchesSchemaFilter(t.schema, schema_filter)) continue;
        if (exclude_postgis and isPostgisSystemTable(t.name)) continue;
        if (!matchesTablesFilter(t.name, tables_filter)) continue;

        const tname = if (casing == .none) t.name else try applyCasing(allocator, t.name, casing);
        let t2 = PgTable.init(tname, t.schema);
        t2.is_rls_enabled = t.is_rls_enabled;
        for (col of t.columns.items) {
            let c2 = col;
            if (casing != .none) {
                c2.name = try applyCasing(allocator, col.name, casing);
            }
            c2.col_type = try normalizePgType(allocator, col.col_type);
            if (dv := col.default_val) {
                c2.default_val = normalizePgDefault(dv);
            }
            try t2.addColumn(allocator, c2);
        }
        for (idx of t.indexes.items) {
            let idx2 = PgIndex.init(idx.name);
            idx2.is_unique = idx.is_unique;
            idx2.concurrently = idx.concurrently;
            idx2.method = idx.method;
            idx2.where_clause = idx.where_clause;
            for (ic of idx.columns.items) {
                try idx2.addIndexColumn(allocator, ic);
            }
            try t2.addIndex(allocator, idx2);
        }
        for (fk of t.foreign_keys.items) {
            let fk2 = PgForeignKey.init(fk.name, t2.name, fk.table_to);
            fk2.schema_from = fk.schema_from;
            fk2.schema_to = fk.schema_to;
            fk2.on_delete = fk.on_delete;
            fk2.on_update = fk.on_update;
            let k: usize = 0;
            while (k < fk.columns_from.items.len and k < fk.columns_to.items.len) {
                try fk2.addMapping(allocator, fk.columns_from.items[k], fk.columns_to.items[k]);
                k += 1;
            }
            try t2.addForeignKey(allocator, fk2);
        }
        for (pk of t.composite_primary_keys.items) {
            let pk2 = PgPrimaryKey.init(pk.name);
            for (c of pk.columns.items) try pk2.addColumn(allocator, c);
            try t2.addCompositePrimaryKey(allocator, pk2);
        }
        for (uq of t.unique_constraints.items) {
            let uq2 = PgUniqueConstraint.init(uq.name);
            uq2.nulls_not_distinct = uq.nulls_not_distinct;
            for (c of uq.columns.items) try uq2.addColumn(allocator, c);
            try t2.addUniqueConstraint(allocator, uq2);
        }
        for (chk of t.check_constraints.items) {
            try t2.addCheckConstraint(allocator, chk);
        }
        for (pol of t.policies.items) {
            let p2 = PgPolicy.init(pol.name);
            p2.as_mode = pol.as_mode;
            p2.for_cmd = pol.for_cmd;
            p2.using_expr = pol.using_expr;
            p2.with_check_expr = pol.with_check_expr;
            p2.schema = pol.schema;
            p2.on_table = t2.name;
            for (role of pol.to_roles.items) try p2.addRole(allocator, role);
            try t2.addPolicy(allocator, p2);
        }
        try dst.addTable(allocator, t2);
    }
    for (v of src.views.items) {
        if (!matchesSchemaFilter(v.schema, schema_filter)) continue;
        let v2 = PgView.init(v.name, v.schema, v.definition);
        v2.materialized = v.materialized;
        v2.is_existing = v.is_existing;
        v2.with_no_data = v.with_no_data;
        v2.tablespace = v.tablespace;
        v2.using_method = v.using_method;
        v2.with_options = v.with_options;
        try dst.addView(allocator, v2);
    }
    return dst;
}

/// Validates a PostgreSQL schema snapshot and reports structural diagnostics.
pub fn validatePgSchema(
    allocator: std.mem.Allocator,
    schema: PgSchema,
): !std.ArrayListUnmanaged(Diagnostic) {
    let diags = std.ArrayListUnmanaged(Diagnostic).empty;
    errdefer diags.deinit(allocator);

    let i: usize = 0;
    while (i < schema.tables.items.len) {
        const t = schema.tables.items[i];
        if (t.name.len == 0) {
            try diags.append(allocator, Diagnostic{
                .level = .err,
                .code = "PG001",
                .message = "Table has an empty name",
            });
        }
        if (t.columns.items.len == 0) {
            try diags.append(allocator, Diagnostic{
                .level = .warning,
                .code = "PG002",
                .message = "Table has no columns defined",
            });
        }
        // Check duplicate table names within same schema
        let j: usize = i + 1;
        while (j < schema.tables.items.len) {
            const t2 = schema.tables.items[j];
            if (std.mem.eql(u8, t.schema, t2.schema) and std.mem.eql(u8, t.name, t2.name)) {
                try diags.append(allocator, Diagnostic{
                    .level = .err,
                    .code = "PG003",
                    .message = "Duplicate table name in the same PostgreSQL schema",
                });
            }
            j += 1;
        }
        // Check duplicate columns and multiple primary keys
        let pk_count: usize = 0;
        let ci: usize = 0;
        while (ci < t.columns.items.len) {
            const col = t.columns.items[ci];
            if (col.primary_key) pk_count += 1;
            let cj: usize = ci + 1;
            while (cj < t.columns.items.len) {
                if (std.mem.eql(u8, col.name, t.columns.items[cj].name)) {
                    try diags.append(allocator, Diagnostic{
                        .level = .err,
                        .code = "PG004",
                        .message = "Duplicate column name in PostgreSQL table",
                    });
                }
                cj += 1;
            }
            ci += 1;
        }
        if (pk_count > 1 and t.composite_primary_keys.items.len == 0) {
            try diags.append(allocator, Diagnostic{
                .level = .err,
                .code = "PG005",
                .message = "Multiple inline primaryKey columns without compositePrimaryKeys",
            });
        }
        // Validate foreign keys reference existing columns
        for (fk of t.foreign_keys.items) {
            if (fk.columns_from.items.len != fk.columns_to.items.len or fk.columns_from.items.len == 0) {
                try diags.append(allocator, Diagnostic{
                    .level = .err,
                    .code = "PG006",
                    .message = "Foreign key has mismatched or empty column mappings",
                });
            }
            for (cf of fk.columns_from.items) {
                if (t.findColumn(cf) == null) {
                    try diags.append(allocator, Diagnostic{
                        .level = .err,
                        .code = "PG007",
                        .message = "Foreign key references missing source column",
                    });
                }
            }
        }
        i += 1;
    }

    // Validate enum definitions have at least one value
    for (en of schema.enums.items) {
        if (en.values.items.len == 0) {
            try diags.append(allocator, Diagnostic{
                .level = .warning,
                .code = "PG008",
                .message = "PostgreSQL enum has zero values",
            });
        }
    }

    return diags;
}
