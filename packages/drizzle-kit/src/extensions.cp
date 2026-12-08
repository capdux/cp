// PostgreSQL extensions support: pgvector (vector, halfvec, sparsevec, bit),
// PostGIS (geometry, geography, SRID, system tables), uuid-ossp, pgcrypto, pg_trgm,
// citext, hstore, ltree, extension DDL, and vector index operator classes.
// Ported from drizzle-kit@0.31.11 (src/extensions/vector.ts, src/extensions/getTablesFilterByExtensions.ts).
const std = @import("std");
import {
    SqlBuilder,
    trimSpaces,
    eqlIgnoreCase,
    startsWithIgnoreCase,
    parseI64Or,
} from "./types.cp";

// ============================================================================
// Known PostgreSQL Extension Registry
// ============================================================================

pub struct PgExtensionInfo {
    pub name: []const u8,
    pub description: []const u8,
    pub system_tables: []const []const u8 = &.{},
    pub provides_types: []const []const u8 = &.{},
}

pub const KNOWN_PG_EXTENSIONS: []const PgExtensionInfo = &.{
    .{
        .name = "vector",
        .description = "pgvector similarity search for vector embeddings",
        .system_tables = &.{},
        .provides_types = &.{ "vector", "halfvec", "sparsevec", "bit" },
    },
    .{
        .name = "postgis",
        .description = "PostGIS spatial and geographic objects for PostgreSQL",
        .system_tables = &.{ "spatial_ref_sys", "geometry_columns", "geography_columns" },
        .provides_types = &.{ "geometry", "geography", "box2d", "box3d" },
    },
    .{
        .name = "uuid-ossp",
        .description = "Universally Unique Identifiers (UUIDs) generation functions",
        .system_tables = &.{},
        .provides_types = &.{},
    },
    .{
        .name = "pgcrypto",
        .description = "Cryptographic functions including gen_random_uuid()",
        .system_tables = &.{},
        .provides_types = &.{},
    },
    .{
        .name = "pg_trgm",
        .description = "Trigram text similarity measurement and index searching",
        .system_tables = &.{},
        .provides_types = &.{},
    },
    .{
        .name = "citext",
        .description = "Case-insensitive character string type",
        .system_tables = &.{},
        .provides_types = &.{"citext"},
    },
    .{
        .name = "hstore",
        .description = "Key/value pair storage within a single PostgreSQL value",
        .system_tables = &.{},
        .provides_types = &.{"hstore"},
    },
    .{
        .name = "ltree",
        .description = "Hierarchical tree-like label data type",
        .system_tables = &.{},
        .provides_types = &.{"ltree"},
    },
    .{
        .name = "btree_gin",
        .description = "GIN operator classes with B-tree behavior",
        .system_tables = &.{},
        .provides_types = &.{},
    },
    .{
        .name = "btree_gist",
        .description = "GiST operator classes with B-tree behavior",
        .system_tables = &.{},
        .provides_types = &.{},
    },
};

/// Looks up metadata for a known PostgreSQL extension by name.
pub fn lookupPgExtension(name: []const u8): PgExtensionInfo? {
    for (ext of KNOWN_PG_EXTENSIONS) {
        if (eqlIgnoreCase(ext.name, name)) return ext;
    }
    return null;
}

/// Generates `CREATE EXTENSION IF NOT EXISTS "<name>" [SCHEMA "<schema>"];`.
pub fn buildCreateExtensionSql(
    allocator: std.mem.Allocator,
    ext_name: []const u8,
    schema: ([]const u8)?,
): ![]u8 {
    let sb = SqlBuilder.init();
    errdefer sb.deinit(allocator);
    try sb.append(allocator, "CREATE EXTENSION IF NOT EXISTS ");
    try sb.appendPgIdent(allocator, ext_name);
    if (s := schema) {
        if (s.len > 0) {
            try sb.append(allocator, " SCHEMA ");
            try sb.appendPgIdent(allocator, s);
        }
    }
    try sb.appendByte(allocator, ';');
    return try sb.toOwnedSlice(allocator);
}

/// Generates `DROP EXTENSION IF EXISTS "<name>";`.
pub fn buildDropExtensionSql(allocator: std.mem.Allocator, ext_name: []const u8, cascade: bool): ![]u8 {
    let sb = SqlBuilder.init();
    errdefer sb.deinit(allocator);
    try sb.append(allocator, "DROP EXTENSION IF EXISTS ");
    try sb.appendPgIdent(allocator, ext_name);
    if (cascade) try sb.append(allocator, " CASCADE");
    try sb.appendByte(allocator, ';');
    return try sb.toOwnedSlice(allocator);
}

// ============================================================================
// pgvector Types, Operator Classes, and HNSW / IVFFlat Index Options
// ============================================================================

pub enum VectorDistanceMetric {
    l2,
    inner_product,
    cosine,
    l1,
    hamming,
    jaccard,

    pub fn vectorOpClass(): []const u8 {
        return switch (_) {
            .l2 => "vector_l2_ops",
            .inner_product => "vector_ip_ops",
            .cosine => "vector_cosine_ops",
            .l1 => "vector_l1_ops",
            .hamming => "bit_hamming_ops",
            .jaccard => "bit_jaccard_ops",
        };
    }

    pub fn halfvecOpClass(): []const u8 {
        return switch (_) {
            .l2 => "halfvec_l2_ops",
            .inner_product => "halfvec_ip_ops",
            .cosine => "halfvec_cosine_ops",
            .l1 => "halfvec_l1_ops",
            .hamming => "bit_hamming_ops",
            .jaccard => "bit_jaccard_ops",
        };
    }

    pub fn sparsevecOpClass(): []const u8 {
        return switch (_) {
            .l2 => "sparsevec_l2_ops",
            .inner_product => "sparsevec_ip_ops",
            .cosine => "sparsevec_cosine_ops",
            .l1 => "sparsevec_l1_ops",
            .hamming => "bit_hamming_ops",
            .jaccard => "bit_jaccard_ops",
        };
    }

    pub fn sqlOperator(): []const u8 {
        return switch (_) {
            .l2 => "<->",
            .inner_product => "<#>",
            .cosine => "<=>",
            .l1 => "<+>",
            .hamming => "<~>",
            .jaccard => "<%>",
        };
    }
}

pub struct ParsedVectorType {
    pub kind: []const u8 = "",
    pub dimensions: u32 = 0,
    pub valid: bool = false,
}

/// Parses a pgvector column type like `vector(1536)`, `halfvec(768)`, `sparsevec(1000)`, or `bit(256)`.
pub fn parsePgVectorType(raw: []const u8): ParsedVectorType {
    const s = trimSpaces(raw);
    const lp = std.mem.indexOfScalar(u8, s, '(') orelse return ParsedVectorType{};
    const rp = std.mem.lastIndexOfScalar(u8, s, ')') orelse return ParsedVectorType{};
    if (rp <= lp + 1) return ParsedVectorType{};

    const kind = trimSpaces(s[0..lp]);
    if (!eqlIgnoreCase(kind, "vector") and
        !eqlIgnoreCase(kind, "halfvec") and
        !eqlIgnoreCase(kind, "sparsevec") and
        !eqlIgnoreCase(kind, "bit"))
    {
        return ParsedVectorType{};
    }

    const dims_i = parseI64Or(s[lp + 1 .. rp], 0);
    if (dims_i <= 0) return ParsedVectorType{};
    return ParsedVectorType{
        .kind = kind,
        .dimensions = @intCast(dims_i),
        .valid = true,
    };
}

/// Formats a pgvector `CREATE INDEX ... USING hnsw (...) WITH (m = ..., ef_construction = ...);` DDL.
pub fn buildPgVectorHnswIndexSql(
    allocator: std.mem.Allocator,
    schema: []const u8,
    table: []const u8,
    index_name: []const u8,
    column: []const u8,
    metric: VectorDistanceMetric,
    m: u16,
    ef_construction: u16,
): ![]u8 {
    let sb = SqlBuilder.init();
    errdefer sb.deinit(allocator);
    try sb.append(allocator, "CREATE INDEX ");
    try sb.appendPgIdent(allocator, index_name);
    try sb.append(allocator, " ON ");
    try sb.appendPgQualified(allocator, schema, table);
    try sb.append(allocator, " USING hnsw (");
    try sb.appendPgIdent(allocator, column);
    try sb.appendByte(allocator, ' ');
    try sb.append(allocator, metric.vectorOpClass());
    try sb.append(allocator, ") WITH (m = ");
    try sb.appendUsize(allocator, m);
    try sb.append(allocator, ", ef_construction = ");
    try sb.appendUsize(allocator, ef_construction);
    try sb.append(allocator, ");");
    return try sb.toOwnedSlice(allocator);
}

/// Formats a pgvector `CREATE INDEX ... USING ivfflat (...) WITH (lists = ...);` DDL.
pub fn buildPgVectorIvfflatIndexSql(
    allocator: std.mem.Allocator,
    schema: []const u8,
    table: []const u8,
    index_name: []const u8,
    column: []const u8,
    metric: VectorDistanceMetric,
    lists: u32,
): ![]u8 {
    let sb = SqlBuilder.init();
    errdefer sb.deinit(allocator);
    try sb.append(allocator, "CREATE INDEX ");
    try sb.appendPgIdent(allocator, index_name);
    try sb.append(allocator, " ON ");
    try sb.appendPgQualified(allocator, schema, table);
    try sb.append(allocator, " USING ivfflat (");
    try sb.appendPgIdent(allocator, column);
    try sb.appendByte(allocator, ' ');
    try sb.append(allocator, metric.vectorOpClass());
    try sb.append(allocator, ") WITH (lists = ");
    try sb.appendUsize(allocator, lists);
    try sb.append(allocator, ");");
    return try sb.toOwnedSlice(allocator);
}

// ============================================================================
// PostGIS Geometry / Geography Type Parser
// ============================================================================

pub struct ParsedPostgisType {
    pub is_geography: bool = false,
    pub geom_type: []const u8 = "point",
    pub srid: i32 = 4326,
    pub valid: bool = false,
}

/// Parses a PostGIS type like `geometry(Point,4326)` or `geography(Polygon, 4326)`.
pub fn parsePostgisType(raw: []const u8): ParsedPostgisType {
    const s = trimSpaces(raw);
    const is_geo = startsWithIgnoreCase(s, "geography");
    const is_geom = startsWithIgnoreCase(s, "geometry");
    if (!is_geo and !is_geom) return ParsedPostgisType{};

    const lp_opt = std.mem.indexOfScalar(u8, s, '(');
    if (lp_opt == null) {
        return ParsedPostgisType{
            .is_geography = is_geo,
            .geom_type = "geometry",
            .srid = 4326,
            .valid = true,
        };
    }
    const lp = lp_opt.?;
    const rp_opt = std.mem.lastIndexOfScalar(u8, s, ')');
    if (rp_opt == null) return ParsedPostgisType{};
    const rp = rp_opt.?;
    if (rp <= lp + 1) return ParsedPostgisType{};

    const inner = trimSpaces(s[lp + 1 .. rp]);
    if (comma := std.mem.indexOfScalar(u8, inner, ',')) {
        const gtype = trimSpaces(inner[0..comma]);
        const srid_i = parseI64Or(inner[comma + 1 ..], 4326);
        return ParsedPostgisType{
            .is_geography = is_geo,
            .geom_type = gtype,
            .srid = @intCast(srid_i),
            .valid = true,
        };
    }
    return ParsedPostgisType{
        .is_geography = is_geo,
        .geom_type = inner,
        .srid = 4326,
        .valid = true,
    };
}
