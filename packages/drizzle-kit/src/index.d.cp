// Type definitions for CP

export class PushResult {
    has_data_loss: bool,
    warnings: std.ArrayListUnmanaged([]u8),
    statements_to_execute: std.ArrayListUnmanaged([]u8),
    fn init(): PushResult;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn statementCount(): usize;
    fn warningCount(): usize;
}

export fn generateDrizzleJson(allocator: std.mem.Allocator, schema: PgSchema, prev_id: (&[]u8)?, casing: CasingType): ![]u8;
export fn generateMigration(allocator: std.mem.Allocator, prev: PgSchema, cur: PgSchema): !std.ArrayListUnmanaged([]u8);
export fn generateSQL(allocator: std.mem.Allocator, prev: PgSchema, cur: PgSchema, breakpoints: bool): ![]u8;
export fn pushSchema(allocator: std.mem.Allocator, remote_db_schema: PgSchema, local_schema: PgSchema): !PushResult;
export fn generateMySQLDrizzleJson(allocator: std.mem.Allocator, schema: MysqlSchema, prev_id: (&[]u8)?, casing: CasingType): ![]u8;
export fn generateMySQLMigration(allocator: std.mem.Allocator, prev: MysqlSchema, cur: MysqlSchema): !std.ArrayListUnmanaged([]u8);
export fn pushMySQLSchema(allocator: std.mem.Allocator, remote_db_schema: MysqlSchema, local_schema: MysqlSchema): !PushResult;
export fn generateSQLiteDrizzleJson(allocator: std.mem.Allocator, schema: SqliteSchema, prev_id: (&[]u8)?, casing: CasingType): ![]u8;
export fn generateSQLiteMigration(allocator: std.mem.Allocator, prev: SqliteSchema, cur: SqliteSchema): !std.ArrayListUnmanaged([]u8);
export fn pushSQLiteSchema(allocator: std.mem.Allocator, remote_db_schema: SqliteSchema, local_schema: SqliteSchema): !PushResult;
export fn generateSingleStoreDrizzleJson(allocator: std.mem.Allocator, schema: SingleStoreSchema, prev_id: (&[]u8)?): ![]u8;
export fn generateSingleStoreMigration(allocator: std.mem.Allocator, prev: SingleStoreSchema, cur: SingleStoreSchema): !std.ArrayListUnmanaged([]u8);
export fn pushSingleStoreSchema(allocator: std.mem.Allocator, remote_db_schema: SingleStoreSchema, local_schema: SingleStoreSchema): !PushResult;
export fn startStudioPostgresServer(host: &[]u8, port: u16): StudioServerConfig;
export fn startStudioMySQLServer(host: &[]u8, port: u16): StudioServerConfig;
export fn startStudioSQLiteServer(host: &[]u8, port: u16): StudioServerConfig;
export fn startStudioSingleStoreServer(host: &[]u8, port: u16): StudioServerConfig;
export enum CliCommand {
    generate,
    migrate,
    push,
    pull,
    introspect,
    check,
    up,
    drop,
    export_sql,
    studio,
    version,
    help,
    unknown
}

export class ParsedCliArgs {
    command: CliCommand,
    config_path: &[]u8,
    dialect: Dialect?,
    out: (&[]u8)?,
    schema: (&[]u8)?,
    name: (&[]u8)?,
    custom: bool,
    breakpoints: bool?,
    verbose: bool,
    strict: bool,
    force: bool,
    sql_only: bool,
    host: &[]u8,
    port: u16,
    prefix: Prefix?,
    casing: CasingType?,
}

export fn parseCliArgs(args: &[]&[]u8): ParsedCliArgs;
export fn applyCliOverrides(base: Config, cli: ParsedCliArgs): Config;
export class GenerateCommandResult {
    has_changes: bool,
    tag: []u8,
    sql_path: []u8,
    snapshot_path: []u8,
    sql: []u8,
    statement_count: usize,
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export fn runGeneratePg(allocator: std.mem.Allocator, cfg: Config, journal: &mut Journal, prev: PgSchema, cur: PgSchema, custom_name: (&[]u8)?, epoch_secs: i64, seed: u64): !GenerateCommandResult;
export fn runExportPg(allocator: std.mem.Allocator, cur: PgSchema, breakpoints: bool): ![]u8;
export fn runExportMysql(allocator: std.mem.Allocator, cur: MysqlSchema, breakpoints: bool): ![]u8;
export fn runExportSqlite(allocator: std.mem.Allocator, cur: SqliteSchema, breakpoints: bool): ![]u8;
export fn runCheckJournal(allocator: std.mem.Allocator, journal: Journal): !bool;
export fn formatCliHelp(): &[]u8;
export fn formatCliVersion(): &[]u8;
export class ParsedConnectionUrl {
    scheme: &[]u8,
    user: &[]u8,
    password: &[]u8,
    host: &[]u8,
    port: u16,
    database: &[]u8,
    query: &[]u8,
    ssl_mode: SslMode,
    is_file_or_memory: bool,
    valid: bool,
}

export fn parseConnectionUrl(url: &[]u8): ParsedConnectionUrl;
export fn defineConfig(cfg: Config): Config;
export fn validateConfig(allocator: std.mem.Allocator, cfg: Config, requires_db: bool): !std.ArrayListUnmanaged(Diagnostic);
export fn validateDbCredentials(allocator: std.mem.Allocator, diags: &mut std.ArrayListUnmanaged(Diagnostic), dialect: Dialect, driver: Driver, creds: DbCredentials): !void;
export fn parseConfigJson(json: &[]u8): Config;
export fn configToJson(allocator: std.mem.Allocator, cfg: Config): ![]u8;
export fn styleText(allocator: std.mem.Allocator, text: &[]u8, ansi_code: &[]u8, use_color: bool): ![]u8;
export enum SelectorChoiceKind {
    create_new,
    rename_existing
}

export class SelectorOption {
    kind: SelectorChoiceKind,
    old_name: &[]u8,
    new_name: &[]u8,
    label: &[]u8,
}

export class RenameSelectorPrompt {
    entity_type: &[]u8,
    target_name: &[]u8,
    selected_index: usize,
    options: std.ArrayListUnmanaged(SelectorOption),
    fn init(entity_type: &[]u8, target_name: &[]u8): RenameSelectorPrompt;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn addCreateOption(_: auto, allocator: std.mem.Allocator): !void;
    fn addRenameOption(_: auto, allocator: std.mem.Allocator, old_name: &[]u8): !void;
    fn moveUp(_: auto);
    fn moveDown(_: auto);
    fn currentChoice(): SelectorOption?;
    fn render(allocator: std.mem.Allocator): ![]u8;
}

export fn renderBoxBanner(allocator: std.mem.Allocator, title: &[]u8, subtitle: &[]u8): ![]u8;
export fn renderJournalTable(allocator: std.mem.Allocator, journal: Journal): ![]u8;
export fn renderStatementsTree(allocator: std.mem.Allocator, stmts: &[]JsonStatement): ![]u8;
export fn renderDiagnostics(allocator: std.mem.Allocator, diags: &[]Diagnostic, use_color: bool): ![]u8;
export enum ResolvedDriver {
    pg,
    postgres_js,
    neon_http,
    vercel_postgres,
    pglite,
    aws_data_api_pg,
    mysql2,
    planetscale,
    tidb,
    better_sqlite3,
    libsql,
    d1_http,
    expo_sqlite,
    durable_sqlite,
    singlestore,
    gel
}

export class ConnectionDescriptor {
    dialect: Dialect,
    driver: ResolvedDriver,
    host: &[]u8,
    port: u16,
    user: &[]u8,
    database: &[]u8,
    ssl_mode: SslMode,
    is_local_file: bool,
    file_path: &[]u8,
}

export fn resolveDriver(dialect: Dialect, driver: Driver, creds: DbCredentials): ResolvedDriver;
export fn resolveConnectionDescriptor(dialect: Dialect, driver: Driver, creds: DbCredentials): ConnectionDescriptor;
export fn redactConnectionUrl(allocator: std.mem.Allocator, url: &[]u8): ![]u8;
export fn buildConnectionUrl(allocator: std.mem.Allocator, dialect: Dialect, creds: DbCredentials): ![]u8;
export class DrizzleTypeMapping {
    dialect: Dialect,
    drizzle_builder: &[]u8,
    sql_type: &[]u8,
    ts_type: &[]u8,
    cp_type: &[]u8,
    supports_autoincrement: bool,
    supports_length: bool,
    supports_precision: bool,
}

export fn lookupDrizzleType(dialect: Dialect, builder_name: &[]u8): DrizzleTypeMapping?;
export fn generateDrizzleConfigTs(allocator: std.mem.Allocator, dialect: Dialect, schema_path: &[]u8, out_dir: &[]u8, driver: Driver): ![]u8;
export enum CloudProvider {
    supabase,
    neon,
    vercel_postgres,
    planetscale,
    tidb,
    turso,
    cloudflare_d1,
    pglite,
    aws_data_api,
    singlestore_cloud,
    gel_cloud,
    local_generic
}

export fn detectCloudProviderFromUrl(url: &[]u8): CloudProvider;
export fn supabaseConfig(url: &[]u8, out_dir: &[]u8): Config;
export fn neonConfig(url: &[]u8, out_dir: &[]u8): Config;
export fn vercelPostgresConfig(url: &[]u8, out_dir: &[]u8): Config;
export fn planetscaleConfig(url: &[]u8, out_dir: &[]u8): Config;
export fn tidbConfig(url: &[]u8, out_dir: &[]u8): Config;
export fn tursoConfig(url: &[]u8, auth_token: &[]u8, out_dir: &[]u8): Config;
export fn cloudflareD1Config(account_id: &[]u8, database_id: &[]u8, token: &[]u8, out_dir: &[]u8): Config;
export fn pgliteConfig(data_dir: &[]u8, out_dir: &[]u8): Config;
export fn awsDataApiConfig(database: &[]u8, secret_arn: &[]u8, resource_arn: &[]u8, out_dir: &[]u8): Config;
export fn localSqliteConfig(file_path: &[]u8, out_dir: &[]u8): Config;
export fn singleStoreCloudConfig(url: &[]u8, out_dir: &[]u8): Config;
export fn gelConfig(out_dir: &[]u8): Config;
export class PgExtensionInfo {
    name: &[]u8,
    description: &[]u8,
    system_tables: &[]&[]u8,
    provides_types: &[]&[]u8,
}

export fn lookupPgExtension(name: &[]u8): PgExtensionInfo?;
export fn buildCreateExtensionSql(allocator: std.mem.Allocator, ext_name: &[]u8, schema: (&[]u8)?): ![]u8;
export fn buildDropExtensionSql(allocator: std.mem.Allocator, ext_name: &[]u8, cascade: bool): ![]u8;
export enum VectorDistanceMetric {
    l2,
    inner_product,
    cosine,
    l1,
    hamming,
    jaccard
}

export class ParsedVectorType {
    kind: &[]u8,
    dimensions: u32,
    valid: bool,
}

export fn parsePgVectorType(raw: &[]u8): ParsedVectorType;
export fn buildPgVectorHnswIndexSql(allocator: std.mem.Allocator, schema: &[]u8, table: &[]u8, index_name: &[]u8, column: &[]u8, metric: VectorDistanceMetric, m: u16, ef_construction: u16): ![]u8;
export fn buildPgVectorIvfflatIndexSql(allocator: std.mem.Allocator, schema: &[]u8, table: &[]u8, index_name: &[]u8, column: &[]u8, metric: VectorDistanceMetric, lists: u32): ![]u8;
export class ParsedPostgisType {
    is_geography: bool,
    geom_type: &[]u8,
    srid: i32,
    valid: bool,
}

export fn parsePostgisType(raw: &[]u8): ParsedPostgisType;
export class GelColumn {
    name: &[]u8,
    col_type: &[]u8,
    type_schema: (&[]u8)?,
    primary_key: bool,
    not_null: bool,
    default_val: (&[]u8)?,
    is_array: bool,
    dimensions: u8,
    fn init(name: &[]u8, col_type: &[]u8): GelColumn;
    fn withPrimaryKey(): GelColumn;
    fn withNotNull(): GelColumn;
    fn withDefault(val: &[]u8): GelColumn;
    fn eql(other: GelColumn): bool;
}

export class GelIndex {
    name: &[]u8,
    columns: std.ArrayListUnmanaged([]const u8),
    is_unique: bool,
    method: &[]u8,
    where_clause: (&[]u8)?,
    fn init(name: &[]u8): GelIndex;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn addColumn(_: auto, allocator: std.mem.Allocator, col: &[]u8): !void;
}

export class GelPolicy {
    name: &[]u8,
    as_mode: &[]u8,
    for_cmd: &[]u8,
    using_expr: (&[]u8)?,
    with_check_expr: (&[]u8)?,
}

export class GelTable {
    name: &[]u8,
    schema: &[]u8,
    columns: std.ArrayListUnmanaged(GelColumn),
    indexes: std.ArrayListUnmanaged(GelIndex),
    policies: std.ArrayListUnmanaged(GelPolicy),
    is_rls_enabled: bool,
    fn init(name: &[]u8, schema: &[]u8): GelTable;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn addColumn(_: auto, allocator: std.mem.Allocator, col: GelColumn): !void;
    fn addIndex(_: auto, allocator: std.mem.Allocator, idx: GelIndex): !void;
    fn addPolicy(_: auto, allocator: std.mem.Allocator, pol: GelPolicy): !void;
    fn findColumn(name: &[]u8): GelColumn?;
}

export class GelSequence {
    name: &[]u8,
    schema: &[]u8,
    increment: &[]u8,
    start_with: &[]u8,
    cycle: bool,
}

export class GelRole {
    name: &[]u8,
    create_db: bool,
    create_role: bool,
    inherit: bool,
}

export class GelView {
    name: &[]u8,
    schema: &[]u8,
    definition: &[]u8,
    materialized: bool,
}

export class GelSchema {
    version: &[]u8,
    dialect: &[]u8,
    id: &[]u8,
    prev_id: &[]u8,
    tables: std.ArrayListUnmanaged(GelTable),
    schemas: std.ArrayListUnmanaged([]const u8),
    sequences: std.ArrayListUnmanaged(GelSequence),
    roles: std.ArrayListUnmanaged(GelRole),
    views: std.ArrayListUnmanaged(GelView),
    meta: SnapshotMeta,
    fn init(): GelSchema;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn addTable(_: auto, allocator: std.mem.Allocator, table: GelTable): !void;
    fn findTable(schema: &[]u8, name: &[]u8): GelTable?;
    fn toJson(allocator: std.mem.Allocator): ![]u8;
}

export fn gelTypeToDrizzleBuilder(gel_type: &[]u8): &[]u8;
export fn gelTypeToPgSqlType(gel_type: &[]u8): &[]u8;
export fn buildGelTablesQuery(allocator: std.mem.Allocator, module_name: &[]u8): ![]u8;
export fn buildGelColumnsQuery(allocator: std.mem.Allocator, module_name: &[]u8): ![]u8;
export class GelIntrospectColumnRow {
    schema: &[]u8,
    table: &[]u8,
    column: &[]u8,
    gel_type: &[]u8,
    is_nullable: bool,
    is_primary_key: bool,
    default_val: (&[]u8)?,
}

export fn buildGelSchemaFromRows(allocator: std.mem.Allocator, rows: &[]GelIntrospectColumnRow): !GelSchema;
export fn gelSchemaToTypeScript(allocator: std.mem.Allocator, schema: GelSchema, casing: IntrospectCasing): ![]u8;
export fn buildMysqlTablesQuery(allocator: std.mem.Allocator, db_name: &[]u8): ![]u8;
export fn buildMysqlColumnsQuery(allocator: std.mem.Allocator, db_name: &[]u8): ![]u8;
export fn buildMysqlIndexesQuery(allocator: std.mem.Allocator, db_name: &[]u8): ![]u8;
export fn buildMysqlForeignKeysQuery(allocator: std.mem.Allocator, db_name: &[]u8): ![]u8;
export fn buildMysqlViewsQuery(allocator: std.mem.Allocator, db_name: &[]u8): ![]u8;
export class MysqlIntrospectColumnRow {
    table: &[]u8,
    column: &[]u8,
    column_type: &[]u8,
    is_nullable: bool,
    is_primary_key: bool,
    is_autoincrement: bool,
    default_val: (&[]u8)?,
    on_update: bool,
}

export class MysqlIntrospectFkRow {
    name: &[]u8,
    table_from: &[]u8,
    col_from: &[]u8,
    table_to: &[]u8,
    col_to: &[]u8,
    on_delete: (&[]u8)?,
    on_update: (&[]u8)?,
}

export fn buildMysqlSchemaFromRows(allocator: std.mem.Allocator, col_rows: &[]MysqlIntrospectColumnRow, fk_rows: &[]MysqlIntrospectFkRow): !MysqlSchema;
export fn mysqlTypeToDrizzleBuilder(col_type: &[]u8): &[]u8;
export fn mysqlSchemaToTypeScript(allocator: std.mem.Allocator, schema: MysqlSchema, casing: IntrospectCasing): ![]u8;
export fn buildPgTablesQuery(allocator: std.mem.Allocator, schemas: &[]&[]u8): ![]u8;
export fn buildPgColumnsQuery(allocator: std.mem.Allocator, schemas: &[]&[]u8): ![]u8;
export fn buildPgIndexesQuery(allocator: std.mem.Allocator, schemas: &[]&[]u8): ![]u8;
export fn buildPgForeignKeysQuery(allocator: std.mem.Allocator, schemas: &[]&[]u8): ![]u8;
export fn buildPgEnumsQuery(allocator: std.mem.Allocator, schemas: &[]&[]u8): ![]u8;
export fn buildPgSequencesQuery(allocator: std.mem.Allocator, schemas: &[]&[]u8): ![]u8;
export fn buildPgViewsQuery(allocator: std.mem.Allocator, schemas: &[]&[]u8): ![]u8;
export fn buildPgPoliciesQuery(allocator: std.mem.Allocator, schemas: &[]&[]u8): ![]u8;
export class PgIntrospectColumnRow {
    schema: &[]u8,
    table: &[]u8,
    column: &[]u8,
    data_type: &[]u8,
    is_nullable: bool,
    is_primary_key: bool,
    default_val: (&[]u8)?,
}

export class PgIntrospectEnumRow {
    schema: &[]u8,
    name: &[]u8,
    value: &[]u8,
}

export class PgIntrospectFkRow {
    name: &[]u8,
    schema_from: &[]u8,
    table_from: &[]u8,
    col_from: &[]u8,
    schema_to: &[]u8,
    table_to: &[]u8,
    col_to: &[]u8,
    on_delete: (&[]u8)?,
    on_update: (&[]u8)?,
}

export fn buildPgSchemaFromRows(allocator: std.mem.Allocator, col_rows: &[]PgIntrospectColumnRow, enum_rows: &[]PgIntrospectEnumRow, fk_rows: &[]PgIntrospectFkRow): !PgSchema;
export fn pgTypeToDrizzleBuilder(col_type: &[]u8): &[]u8;
export fn pgSchemaToTypeScript(allocator: std.mem.Allocator, schema: PgSchema, casing: IntrospectCasing): ![]u8;
export fn pgRelationsToTypeScript(allocator: std.mem.Allocator, schema: PgSchema, casing: IntrospectCasing): ![]u8;
export fn buildSingleStoreTablesQuery(allocator: std.mem.Allocator, db_name: &[]u8): ![]u8;
export fn buildSingleStoreColumnsQuery(allocator: std.mem.Allocator, db_name: &[]u8): ![]u8;
export fn buildSingleStoreIndexesQuery(allocator: std.mem.Allocator, db_name: &[]u8): ![]u8;
export fn normalizeSingleStoreType(allocator: std.mem.Allocator, raw: &[]u8): ![]u8;
export fn normalizeSingleStoreSchema(allocator: std.mem.Allocator, src: SingleStoreSchema, casing: CasingType, tables_filter: &[]&[]u8): !SingleStoreSchema;
export class SingleStoreIntrospectColumnRow {
    table: &[]u8,
    column: &[]u8,
    column_type: &[]u8,
    is_nullable: bool,
    is_primary_key: bool,
    is_autoincrement: bool,
    default_val: (&[]u8)?,
}

export fn buildSingleStoreSchemaFromRows(allocator: std.mem.Allocator, col_rows: &[]SingleStoreIntrospectColumnRow): !SingleStoreSchema;
export fn singleStoreTypeToDrizzleBuilder(col_type: &[]u8): &[]u8;
export fn singleStoreSchemaToTypeScript(allocator: std.mem.Allocator, schema: SingleStoreSchema, casing: IntrospectCasing): ![]u8;
export fn buildSqliteTableInfoQuery(allocator: std.mem.Allocator, table_name: &[]u8): ![]u8;
export fn buildSqliteIndexListQuery(allocator: std.mem.Allocator, table_name: &[]u8): ![]u8;
export fn buildSqliteForeignKeyListQuery(allocator: std.mem.Allocator, table_name: &[]u8): ![]u8;
export fn sqliteDdlHasAutoincrement(create_sql: &[]u8): bool;
export class SqliteIntrospectColumnRow {
    table: &[]u8,
    column: &[]u8,
    col_type: &[]u8,
    not_null: bool,
    is_primary_key: bool,
    is_autoincrement: bool,
    default_val: (&[]u8)?,
}

export class SqliteIntrospectFkRow {
    name: &[]u8,
    table_from: &[]u8,
    col_from: &[]u8,
    table_to: &[]u8,
    col_to: &[]u8,
    on_delete: (&[]u8)?,
    on_update: (&[]u8)?,
}

export fn buildSqliteSchemaFromRows(allocator: std.mem.Allocator, col_rows: &[]SqliteIntrospectColumnRow, fk_rows: &[]SqliteIntrospectFkRow): !SqliteSchema;
export fn sqliteTypeToDrizzleBuilder(col_type: &[]u8): &[]u8;
export fn sqliteSchemaToTypeScript(allocator: std.mem.Allocator, schema: SqliteSchema, casing: IntrospectCasing): ![]u8;
export enum DiffKind {
    added,
    deleted,
    updated,
    renamed
}

export class DiffEntry {
    kind: DiffKind,
    key: &[]u8,
    old_key: &[]u8,
    new_key: &[]u8,
    old_value: &[]u8,
    new_value: &[]u8,
}

export class RenameCandidate {
    from_name: &[]u8,
    to_name: &[]u8,
    similarity: f64,
}

export class SetDiffResult {
    added: std.ArrayListUnmanaged([]const u8),
    deleted: std.ArrayListUnmanaged([]const u8),
    kept: std.ArrayListUnmanaged([]const u8),
    fn init(): SetDiffResult;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn hasChanges(): bool;
}

export class MapDiffResult {
    added: std.ArrayListUnmanaged(StringPair),
    deleted: std.ArrayListUnmanaged(StringPair),
    updated: std.ArrayListUnmanaged(DiffEntry),
    unchanged: std.ArrayListUnmanaged(StringPair),
    fn init(): MapDiffResult;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn hasChanges(): bool;
    fn totalChanges(): usize;
}

export fn diffStringSets(allocator: std.mem.Allocator, prev: &[]&[]u8, cur: &[]&[]u8): !SetDiffResult;
export fn diffKeyValueMaps(allocator: std.mem.Allocator, prev: &[]StringPair, cur: &[]StringPair): !MapDiffResult;
export class OrderedDiffItem {
    value: &[]u8,
    before_value: (&[]u8)?,
}

export class OrderedListDiff {
    added: std.ArrayListUnmanaged(OrderedDiffItem),
    deleted: std.ArrayListUnmanaged([]const u8),
    fn init(): OrderedListDiff;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn hasChanges(): bool;
}

export fn diffOrderedList(allocator: std.mem.Allocator, prev: &[]&[]u8, cur: &[]&[]u8): !OrderedListDiff;
export fn computeLevenshtein(allocator: std.mem.Allocator, a: &[]u8, b: &[]u8): !usize;
export fn computeSimilarity(allocator: std.mem.Allocator, a: &[]u8, b: &[]u8): !f64;
export fn detectRenameCandidates(allocator: std.mem.Allocator, deleted: &[]&[]u8, added: &[]&[]u8, min_similarity: f64): !std.ArrayListUnmanaged(RenameCandidate);
export fn parseFlatJsonObject(allocator: std.mem.Allocator, json: &[]u8): !std.ArrayListUnmanaged(StringPair);
export fn diffFlatJsonObjects(allocator: std.mem.Allocator, prev_json: &[]u8, cur_json: &[]u8): !MapDiffResult;
export fn formatMapDiffSummary(allocator: std.mem.Allocator, diff: MapDiffResult): ![]u8;
export fn sliceContainsStr(list: &[]&[]u8, target: &[]u8): bool;
export fn findPairValue(list: &[]StringPair, key: &[]u8): (&[]u8)?;
export enum JsonStatementKind {
    create_schema,
    drop_schema,
    rename_schema,
    create_type_enum,
    drop_type_enum,
    rename_type_enum,
    move_type_enum,
    alter_type_add_value,
    alter_type_rename_value,
    alter_type_drop_value,
    create_sequence,
    drop_sequence,
    rename_sequence,
    move_sequence,
    alter_sequence,
    create_role,
    drop_role,
    alter_role,
    create_table,
    drop_table,
    rename_table,
    alter_table_set_schema,
    sqlite_recreate_table,
    alter_table_add_column,
    alter_table_drop_column,
    alter_table_rename_column,
    alter_table_alter_column_set_type,
    alter_table_alter_column_set_notnull,
    alter_table_alter_column_drop_notnull,
    alter_table_alter_column_set_default,
    alter_table_alter_column_drop_default,
    alter_table_alter_column_set_generated,
    alter_table_alter_column_drop_generated,
    alter_table_alter_column_set_identity,
    alter_table_alter_column_drop_identity,
    alter_table_modify_column,
    alter_table_set_autoincrement,
    alter_table_drop_autoincrement,
    alter_table_set_on_update,
    alter_table_drop_on_update,
    create_index,
    drop_index,
    create_pk,
    drop_pk,
    create_fk,
    drop_fk,
    alter_fk,
    create_unique,
    drop_unique,
    create_check,
    drop_check,
    enable_rls,
    disable_rls,
    create_policy,
    drop_policy,
    alter_policy,
    rename_policy,
    create_view,
    drop_view,
    rename_view,
    alter_view_schema,
    alter_view_alter_definition,
    alter_view_with_options,
    alter_view_tablespace
}

export class StmtColumnDef {
    name: &[]u8,
    col_type: &[]u8,
    type_schema: (&[]u8)?,
    primary_key: bool,
    not_null: bool,
    autoincrement: bool,
    default_val: (&[]u8)?,
    default_is_expr: bool,
    on_update: bool,
    generated_expr: (&[]u8)?,
    generated_type: &[]u8,
    identity_type: (&[]u8)?,
    identity_name: (&[]u8)?,
    identity_increment: (&[]u8)?,
    identity_start: (&[]u8)?,
    identity_min: (&[]u8)?,
    identity_max: (&[]u8)?,
    identity_cache: (&[]u8)?,
    identity_cycle: bool,
}

export class StmtIndexCol {
    expression: &[]u8,
    is_expression: bool,
    asc: bool,
    nulls_first: bool,
    opclass: (&[]u8)?,
}

export class StmtForeignKeyDef {
    name: &[]u8,
    table_from: &[]u8,
    schema_from: &[]u8,
    table_to: &[]u8,
    schema_to: &[]u8,
    columns_from: std.ArrayListUnmanaged([]const u8),
    columns_to: std.ArrayListUnmanaged([]const u8),
    on_delete: (&[]u8)?,
    on_update: (&[]u8)?,
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export class StmtUniqueDef {
    name: &[]u8,
    columns: std.ArrayListUnmanaged([]const u8),
    nulls_not_distinct: bool,
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export class StmtCheckDef {
    name: &[]u8,
    value: &[]u8,
}

export class StmtPkDef {
    name: &[]u8,
    columns: std.ArrayListUnmanaged([]const u8),
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export class JsonStatement {
    kind: JsonStatementKind,
    dialect: Dialect,
    schema: &[]u8,
    schema_from: &[]u8,
    schema_to: &[]u8,
    table_name: &[]u8,
    table_name_from: &[]u8,
    table_name_to: &[]u8,
    name: &[]u8,
    old_name: &[]u8,
    new_name: &[]u8,
    column: StmtColumnDef,
    old_type: &[]u8,
    new_type: &[]u8,
    using_expr: (&[]u8)?,
    columns: std.ArrayListUnmanaged(StmtColumnDef),
    col_names: std.ArrayListUnmanaged([]const u8),
    ref_col_names: std.ArrayListUnmanaged([]const u8),
    values: std.ArrayListUnmanaged([]const u8),
    index_cols: std.ArrayListUnmanaged(StmtIndexCol),
    foreign_keys: std.ArrayListUnmanaged(StmtForeignKeyDef),
    composite_pks: std.ArrayListUnmanaged(StmtPkDef),
    uniques: std.ArrayListUnmanaged(StmtUniqueDef),
    checks: std.ArrayListUnmanaged(StmtCheckDef),
    is_unique: bool,
    concurrently: bool,
    nulls_not_distinct: bool,
    method: &[]u8,
    where_clause: (&[]u8)?,
    algorithm: (&[]u8)?,
    lock: (&[]u8)?,
    on_delete: (&[]u8)?,
    on_update: (&[]u8)?,
    ref_table: &[]u8,
    ref_schema: &[]u8,
    check_value: &[]u8,
    before_value: (&[]u8)?,
    increment: &[]u8,
    min_value: &[]u8,
    max_value: &[]u8,
    start_with: &[]u8,
    cache: &[]u8,
    cycle: bool,
    create_db: bool,
    create_role: bool,
    inherit: bool,
    policy_as: &[]u8,
    policy_for: &[]u8,
    with_check_expr: (&[]u8)?,
    definition: &[]u8,
    materialized: bool,
    with_no_data: bool,
    tablespace: (&[]u8)?,
    sql_security: &[]u8,
    with_check_option: (&[]u8)?,
    view_replace: bool,
    fn init(kind: JsonStatementKind, dialect: Dialect): JsonStatement;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn isDestructive(): bool;
    fn toJson(allocator: std.mem.Allocator): ![]u8;
}

export fn makeCreateSchemaStmt(schema_name: &[]u8): JsonStatement;
export fn makeDropSchemaStmt(schema_name: &[]u8): JsonStatement;
export fn makeRenameSchemaStmt(from_name: &[]u8, to_name: &[]u8): JsonStatement;
export fn makeDropTableStmt(dialect: Dialect, schema: &[]u8, table_name: &[]u8): JsonStatement;
export fn makeRenameTableStmt(dialect: Dialect, schema: &[]u8, from_table: &[]u8, to_table: &[]u8): JsonStatement;
export fn makeAddColumnStmt(dialect: Dialect, schema: &[]u8, table_name: &[]u8, col: StmtColumnDef): JsonStatement;
export fn makeDropColumnStmt(dialect: Dialect, schema: &[]u8, table_name: &[]u8, col_name: &[]u8): JsonStatement;
export fn makeRenameColumnStmt(dialect: Dialect, schema: &[]u8, table_name: &[]u8, old_col: &[]u8, new_col: &[]u8): JsonStatement;
export fn makeDropIndexStmt(dialect: Dialect, schema: &[]u8, table_name: &[]u8, index_name: &[]u8): JsonStatement;
export fn makeDropFkStmt(dialect: Dialect, schema: &[]u8, table_name: &[]u8, fk_name: &[]u8): JsonStatement;
export fn makeDropUniqueStmt(dialect: Dialect, schema: &[]u8, table_name: &[]u8, uq_name: &[]u8): JsonStatement;
export fn makeDropCheckStmt(dialect: Dialect, schema: &[]u8, table_name: &[]u8, chk_name: &[]u8): JsonStatement;
export fn makeDropPkStmt(dialect: Dialect, schema: &[]u8, table_name: &[]u8, pk_name: &[]u8): JsonStatement;
export fn makeCreateCheckStmt(dialect: Dialect, schema: &[]u8, table_name: &[]u8, chk_name: &[]u8, value: &[]u8): JsonStatement;
export fn makeRlsStmt(enable: bool, schema: &[]u8, table_name: &[]u8): JsonStatement;
export fn makeDropViewStmt(dialect: Dialect, schema: &[]u8, view_name: &[]u8, materialized: bool): JsonStatement;
export fn makeDropEnumStmt(schema: &[]u8, enum_name: &[]u8): JsonStatement;
export fn makeDropSequenceStmt(schema: &[]u8, seq_name: &[]u8): JsonStatement;
export fn makeDropRoleStmt(role_name: &[]u8): JsonStatement;
export fn deinitStatementList(allocator: std.mem.Allocator, list: &mut std.ArrayListUnmanaged(JsonStatement));
export class HistoryRecord {
    idx: usize,
    tag: []u8,
    when_ms: i64,
    up_sql: []u8,
    down_sql: []u8,
    hash: [64]u8,
    applied: bool,
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export class MigrationHistory {
    dialect: Dialect,
    journal: Journal,
    records: std.ArrayListUnmanaged(HistoryRecord),
    fn init(dialect: Dialect): MigrationHistory;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn recordMigration(_: auto, allocator: std.mem.Allocator, tag: &[]u8, when_ms: i64, up_sql: &[]u8, down_sql: &[]u8, breakpoints: bool): !usize;
    fn applyNext(_: auto): usize?;
    fn applyAll(_: auto): usize;
    fn rollbackLast(_: auto): usize?;
    fn appliedCount(): usize;
    fn pendingCount(): usize;
    fn findByTag(tag: &[]u8): HistoryRecord?;
    fn findByHash(hash_hex: &[]u8): HistoryRecord?;
    fn exportJson(allocator: std.mem.Allocator): ![]u8;
}

export class LintOptions {
    require_concurrent_indexes: bool,
    forbid_drop_table: bool,
    forbid_drop_column: bool,
    warn_not_null_without_default: bool,
    warn_cascade_drops: bool,
    warn_type_narrowing: bool,
}

export class LintReport {
    passed: bool,
    error_count: usize,
    warning_count: usize,
    issues: std.ArrayListUnmanaged(Diagnostic),
    fn init(): LintReport;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn addIssue(_: auto, allocator: std.mem.Allocator, level: DiagnosticLevel, code: &[]u8, msg: &[]u8): !void;
}

export fn lintMigrationStatements(allocator: std.mem.Allocator, statements: &[]JsonStatement, opts: LintOptions): !LintReport;
export fn lintRawMigrationSql(allocator: std.mem.Allocator, sql: &[]u8, opts: LintOptions): !LintReport;
export class PreparedMigrationBundle {
    has_changes: bool,
    is_custom: bool,
    dialect: Dialect,
    idx: usize,
    when_ms: i64,
    tag: []u8,
    snapshot_id: []u8,
    prev_snapshot_id: &[]u8,
    sql_path: []u8,
    snapshot_path: []u8,
    journal_path: []u8,
    sql_content: []u8,
    snapshot_json: []u8,
    journal_json: []u8,
    sql_hash: [64]u8,
    statement_count: usize,
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn formatSummary(allocator: std.mem.Allocator): ![]u8;
}

export class PrepareOptions {
    out_dir: &[]u8,
    prefix: Prefix,
    custom_name: (&[]u8)?,
    breakpoints: bool,
    epoch_secs: i64,
    seed: u64,
    diff_opts: DiffOptions,
}

export fn preparePgMigrationBundle(allocator: std.mem.Allocator, journal: &mut Journal, prev: PgSchema, cur: PgSchema, opts: PrepareOptions): !PreparedMigrationBundle;
export fn prepareMysqlMigrationBundle(allocator: std.mem.Allocator, journal: &mut Journal, prev: MysqlSchema, cur: MysqlSchema, opts: PrepareOptions): !PreparedMigrationBundle;
export fn prepareSqliteMigrationBundle(allocator: std.mem.Allocator, journal: &mut Journal, prev: SqliteSchema, cur: SqliteSchema, opts: PrepareOptions): !PreparedMigrationBundle;
export fn prepareSingleStoreMigrationBundle(allocator: std.mem.Allocator, journal: &mut Journal, prev: SingleStoreSchema, cur: SingleStoreSchema, opts: PrepareOptions): !PreparedMigrationBundle;
export fn prepareCustomEmptyMigration(allocator: std.mem.Allocator, journal: &mut Journal, dialect: Dialect, opts: PrepareOptions): !PreparedMigrationBundle;
export fn buildAcquireMigrationLockSql(allocator: std.mem.Allocator, dialect: Dialect): ![]u8;
export fn buildReleaseMigrationLockSql(allocator: std.mem.Allocator, dialect: Dialect): ![]u8;
export class MigrationExecutionStep {
    tag: &[]u8,
    hash: [64]u8,
    when: i64,
    statements: std.ArrayListUnmanaged([]const u8),
    record_insert_sql: []u8,
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export class MigrationExecutionPlan {
    dialect: Dialect,
    init_table_sql: []u8,
    steps: std.ArrayListUnmanaged(MigrationExecutionStep),
    skipped_count: usize,
    fn init(dialect: Dialect): MigrationExecutionPlan;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn totalStatementsToRun(): usize;
    fn renderTransactionalScript(allocator: std.mem.Allocator): ![]u8;
}

export fn buildMigrationExecutionPlan(allocator: std.mem.Allocator, dialect: Dialect, cfg: MigrationsConfig, files: &[]MigrationFile, applied: &[]AppliedMigration): !MigrationExecutionPlan;
export fn serializeJournalJson(allocator: std.mem.Allocator, journal: Journal): ![]u8;
export fn parseJournalJson(allocator: std.mem.Allocator, json: &[]u8): !Journal;
export fn validateJournal(allocator: std.mem.Allocator, journal: Journal): !std.ArrayListUnmanaged(Diagnostic);
export fn computeMigrationHash(sql: &[]u8): [64]u8;
export class AppliedMigration {
    id: i64,
    hash: &[]u8,
    created_at: i64,
}

export class MigrationFile {
    tag: &[]u8,
    idx: usize,
    when: i64,
    sql: &[]u8,
    hash: [64]u8,
    breakpoints: bool,
    fn init(tag: &[]u8, idx: usize, when: i64, sql: &[]u8, breakpoints: bool): MigrationFile;
}

export class MigrationPlan {
    pending: std.ArrayListUnmanaged(MigrationFile),
    already_applied_count: usize,
    latest_applied_when: i64,
    fn init(): MigrationPlan;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn pendingCount(): usize;
}

export fn planPendingMigrations(allocator: std.mem.Allocator, files: &[]MigrationFile, applied: &[]AppliedMigration): !MigrationPlan;
export fn buildCreateMigrationsTableSql(allocator: std.mem.Allocator, dialect: Dialect, cfg: MigrationsConfig): ![]u8;
export fn buildInsertMigrationRecordSql(allocator: std.mem.Allocator, dialect: Dialect, cfg: MigrationsConfig, hash: &[]u8, created_at: i64): ![]u8;
export fn buildSelectLatestMigrationSql(allocator: std.mem.Allocator, dialect: Dialect, cfg: MigrationsConfig): ![]u8;
export class UpgradeResult {
    upgraded: bool,
    from_version: &[]u8,
    to_version: &[]u8,
    notes: &[]u8,
}

export fn upPgSnapshot(schema: &mut PgSchema): UpgradeResult;
export fn upMysqlSnapshot(schema: &mut MysqlSchema): UpgradeResult;
export fn upSqliteSnapshot(schema: &mut SqliteSchema): UpgradeResult;
export fn formatMigrationSqlPath(allocator: std.mem.Allocator, out_dir: &[]u8, tag: &[]u8): ![]u8;
export fn formatSnapshotJsonPath(allocator: std.mem.Allocator, out_dir: &[]u8, idx: usize): ![]u8;
export fn formatJournalPath(allocator: std.mem.Allocator, out_dir: &[]u8): ![]u8;
export fn dropLatestFromJournal(journal: &mut Journal): JournalEntry?;
export class MysqlTableOptions {
    engine: &[]u8,
    charset: &[]u8,
    collate: &[]u8,
}

export class ParsedMysqlCreateTable {
    table: MysqlTable,
    options: MysqlTableOptions,
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export fn parseMysqlCreateTableDdl(allocator: std.mem.Allocator, ddl: &[]u8): !ParsedMysqlCreateTable;
export fn isMysqlCoreImport(symbol: &[]u8): bool;
export fn formatMysqlColumnTs(allocator: std.mem.Allocator, col: MysqlColumn): ![]u8;
export fn mysqlRelationsToTypeScript(allocator: std.mem.Allocator, schema: MysqlSchema, casing: IntrospectCasing): ![]u8;
export fn mysqlSchemaToCpCode(allocator: std.mem.Allocator, schema: MysqlSchema): ![]u8;
export enum MysqlGeneratedType {
    stored,
    virtual
}

export class MysqlGeneratedColumn {
    as_expr: &[]u8,
    gen_type: MysqlGeneratedType,
    fn eql(other: MysqlGeneratedColumn): bool;
}

export class MysqlColumn {
    name: &[]u8,
    col_type: &[]u8,
    primary_key: bool,
    not_null: bool,
    autoincrement: bool,
    default_val: (&[]u8)?,
    on_update: bool,
    generated: MysqlGeneratedColumn?,
    fn init(name: &[]u8, col_type: &[]u8): MysqlColumn;
    fn withPrimaryKey(): MysqlColumn;
    fn withAutoIncrement(): MysqlColumn;
    fn withNotNull(): MysqlColumn;
    fn withDefault(val: &[]u8): MysqlColumn;
    fn withOnUpdate(): MysqlColumn;
    fn withGenerated(expr: &[]u8, gen_type: MysqlGeneratedType): MysqlColumn;
    fn eql(other: MysqlColumn): bool;
}

export class MysqlIndex {
    name: &[]u8,
    columns: std.ArrayListUnmanaged([]const u8),
    is_unique: bool,
    algorithm: (&[]u8)?,
    lock: (&[]u8)?,
    using_method: (&[]u8)?,
    fn init(name: &[]u8): MysqlIndex;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn addColumn(_: auto, allocator: std.mem.Allocator, col: &[]u8): !void;
    fn eql(other: MysqlIndex): bool;
}

export class MysqlForeignKey {
    name: &[]u8,
    table_from: &[]u8,
    table_to: &[]u8,
    columns_from: std.ArrayListUnmanaged([]const u8),
    columns_to: std.ArrayListUnmanaged([]const u8),
    on_update: (&[]u8)?,
    on_delete: (&[]u8)?,
    fn init(name: &[]u8, table_from: &[]u8, table_to: &[]u8): MysqlForeignKey;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn addMapping(_: auto, allocator: std.mem.Allocator, col_from: &[]u8, col_to: &[]u8): !void;
    fn eql(other: MysqlForeignKey): bool;
}

export class MysqlPrimaryKey {
    name: &[]u8,
    columns: std.ArrayListUnmanaged([]const u8),
    fn init(name: &[]u8): MysqlPrimaryKey;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn addColumn(_: auto, allocator: std.mem.Allocator, col: &[]u8): !void;
    fn eql(other: MysqlPrimaryKey): bool;
}

export class MysqlUniqueConstraint {
    name: &[]u8,
    columns: std.ArrayListUnmanaged([]const u8),
    fn init(name: &[]u8): MysqlUniqueConstraint;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn addColumn(_: auto, allocator: std.mem.Allocator, col: &[]u8): !void;
    fn eql(other: MysqlUniqueConstraint): bool;
}

export class MysqlCheckConstraint {
    name: &[]u8,
    value: &[]u8,
    fn init(name: &[]u8, value: &[]u8): MysqlCheckConstraint;
    fn eql(other: MysqlCheckConstraint): bool;
}

export enum MysqlViewAlgorithm {
    undefined_alg,
    merge,
    temptable
}

export enum MysqlSqlSecurity {
    definer,
    invoker
}

export class MysqlView {
    name: &[]u8,
    definition: &[]u8,
    algorithm: MysqlViewAlgorithm,
    sql_security: MysqlSqlSecurity,
    with_check_option: (&[]u8)?,
    is_existing: bool,
    replace: bool,
    fn init(name: &[]u8, definition: &[]u8): MysqlView;
    fn eql(other: MysqlView): bool;
}

export class MysqlTable {
    name: &[]u8,
    columns: std.ArrayListUnmanaged(MysqlColumn),
    indexes: std.ArrayListUnmanaged(MysqlIndex),
    foreign_keys: std.ArrayListUnmanaged(MysqlForeignKey),
    composite_primary_keys: std.ArrayListUnmanaged(MysqlPrimaryKey),
    unique_constraints: std.ArrayListUnmanaged(MysqlUniqueConstraint),
    check_constraints: std.ArrayListUnmanaged(MysqlCheckConstraint),
    fn init(name: &[]u8): MysqlTable;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn addColumn(_: auto, allocator: std.mem.Allocator, col: MysqlColumn): !void;
    fn addIndex(_: auto, allocator: std.mem.Allocator, idx: MysqlIndex): !void;
    fn addForeignKey(_: auto, allocator: std.mem.Allocator, fk: MysqlForeignKey): !void;
    fn addCompositePrimaryKey(_: auto, allocator: std.mem.Allocator, pk: MysqlPrimaryKey): !void;
    fn addUniqueConstraint(_: auto, allocator: std.mem.Allocator, uq: MysqlUniqueConstraint): !void;
    fn addCheckConstraint(_: auto, allocator: std.mem.Allocator, chk: MysqlCheckConstraint): !void;
    fn findColumn(name: &[]u8): MysqlColumn?;
    fn findIndex(name: &[]u8): MysqlIndex?;
    fn findForeignKey(name: &[]u8): MysqlForeignKey?;
    fn findUnique(name: &[]u8): MysqlUniqueConstraint?;
    fn findCheck(name: &[]u8): MysqlCheckConstraint?;
    fn findCompositePk(name: &[]u8): MysqlPrimaryKey?;
}

export class MysqlSchema {
    version: &[]u8,
    dialect: &[]u8,
    id: &[]u8,
    prev_id: &[]u8,
    tables: std.ArrayListUnmanaged(MysqlTable),
    views: std.ArrayListUnmanaged(MysqlView),
    meta: SnapshotMeta,
    fn init(): MysqlSchema;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn addTable(_: auto, allocator: std.mem.Allocator, table: MysqlTable): !void;
    fn addView(_: auto, allocator: std.mem.Allocator, view: MysqlView): !void;
    fn findTable(name: &[]u8): MysqlTable?;
    fn findView(name: &[]u8): MysqlView?;
    fn toJson(allocator: std.mem.Allocator): ![]u8;
}

export enum MysqlTypeCategory {
    integer,
    floating,
    decimal,
    boolean,
    string,
    binary,
    temporal,
    json,
    enum_or_set,
    spatial,
    other
}

export class ParsedMysqlType {
    base_type: &[]u8,
    params: &[]u8,
    is_unsigned: bool,
    is_zerofill: bool,
}

export fn parseMysqlType(raw: &[]u8): ParsedMysqlType;
export fn normalizeMysqlType(allocator: std.mem.Allocator, raw: &[]u8): ![]u8;
export fn classifyMysqlType(raw: &[]u8): MysqlTypeCategory;
export fn formatMysqlDefaultValue(allocator: std.mem.Allocator, col: MysqlColumn): ![]u8;
export fn mysqlUniqueName(allocator: std.mem.Allocator, table: &[]u8, cols: &[]&[]u8): ![]u8;
export fn mysqlFkName(allocator: std.mem.Allocator, table_from: &[]u8, cols_from: &[]&[]u8, table_to: &[]u8, cols_to: &[]&[]u8): ![]u8;
export fn squashMysqlIndex(allocator: std.mem.Allocator, idx: MysqlIndex): ![]u8;
export fn squashMysqlForeignKey(allocator: std.mem.Allocator, fk: MysqlForeignKey): ![]u8;
export fn normalizeMysqlSchema(allocator: std.mem.Allocator, src: MysqlSchema, casing: CasingType, tables_filter: &[]&[]u8): !MysqlSchema;
export fn validateMysqlSchema(allocator: std.mem.Allocator, schema: MysqlSchema): !std.ArrayListUnmanaged(Diagnostic);
export fn buildPgSchemasQuery(): &[]u8;
export fn buildPgRolesQuery(): &[]u8;
export fn buildPgExtensionsQuery(): &[]u8;
export fn buildPgPrimaryKeysQuery(allocator: std.mem.Allocator, schemas: &[]&[]u8): ![]u8;
export fn buildPgUniqueConstraintsQuery(allocator: std.mem.Allocator, schemas: &[]&[]u8): ![]u8;
export fn buildPgCheckConstraintsQuery(allocator: std.mem.Allocator, schemas: &[]&[]u8): ![]u8;
export fn buildPgMaterializedViewsQuery(allocator: std.mem.Allocator, schemas: &[]&[]u8): ![]u8;
export fn buildPgRlsStatusQuery(allocator: std.mem.Allocator, schemas: &[]&[]u8): ![]u8;
export fn buildPgIdentityColumnsQuery(allocator: std.mem.Allocator, schemas: &[]&[]u8): ![]u8;
export fn buildPgGeneratedColumnsQuery(allocator: std.mem.Allocator, schemas: &[]&[]u8): ![]u8;
export fn buildPgTriggersQuery(allocator: std.mem.Allocator, schemas: &[]&[]u8): ![]u8;
export fn parsePgIndexDef(allocator: std.mem.Allocator, indexdef: &[]u8): !PgIndex;
export fn parsePgCreateEnumDdl(allocator: std.mem.Allocator, ddl: &[]u8): !PgEnum;
export fn parsePgCreateTableDdl(allocator: std.mem.Allocator, ddl: &[]u8): !PgTable;
export fn isPgCoreImport(symbol: &[]u8): bool;
export fn formatPgColumnTs(allocator: std.mem.Allocator, col: PgColumn, enum_names: &[]&[]u8): ![]u8;
export fn pgSchemaToCpCode(allocator: std.mem.Allocator, schema: PgSchema): ![]u8;
export class PgPushFilterOptions {
    schema_filter: &[]&[]u8,
    tables_filter: &[]&[]u8,
    exclude_postgis: bool,
    roles: RolesConfig,
    include_views: bool,
    include_sequences: bool,
    include_enums: bool,
    include_policies: bool,
}

export fn isPgInternalSchema(schema_name: &[]u8): bool;
export fn shouldIncludePgTable(table: PgTable, opts: PgPushFilterOptions): bool;
export fn shouldIncludePgRole(role: PgRole, opts: PgPushFilterOptions): bool;
export fn filterPgPushStatements(allocator: std.mem.Allocator, statements: &[]JsonStatement, opts: PgPushFilterOptions): !std.ArrayListUnmanaged(usize);
export fn countFilteredPgPushStatements(allocator: std.mem.Allocator, statements: &[]JsonStatement, opts: PgPushFilterOptions): !usize;
export enum PgIdentityType {
    always,
    by_default
}

export class PgIdentity {
    name: &[]u8,
    identity_type: PgIdentityType,
    schema: &[]u8,
    increment: (&[]u8)?,
    min_value: (&[]u8)?,
    max_value: (&[]u8)?,
    start_with: (&[]u8)?,
    cache: (&[]u8)?,
    cycle: bool,
    fn eql(other: PgIdentity): bool;
}

export enum PgGeneratedType {
    stored
}

export class PgGeneratedColumn {
    as_expr: &[]u8,
    gen_type: PgGeneratedType,
    fn eql(other: PgGeneratedColumn): bool;
}

export class PgColumn {
    name: &[]u8,
    col_type: &[]u8,
    type_schema: (&[]u8)?,
    primary_key: bool,
    not_null: bool,
    default_val: (&[]u8)?,
    default_is_expr: bool,
    is_array: bool,
    dimensions: u8,
    generated: PgGeneratedColumn?,
    identity: PgIdentity?,
    fn init(name: &[]u8, col_type: &[]u8): PgColumn;
    fn withPrimaryKey(): PgColumn;
    fn withNotNull(): PgColumn;
    fn withDefault(val: &[]u8): PgColumn;
    fn withDefaultExpr(expr: &[]u8): PgColumn;
    fn withTypeSchema(schema: &[]u8): PgColumn;
    fn withGenerated(expr: &[]u8): PgColumn;
    fn withIdentity(id: PgIdentity): PgColumn;
    fn eql(other: PgColumn): bool;
    fn isSerial(): bool;
}

export enum PgNullsOrder {
    first,
    last
}

export class PgIndexColumn {
    expression: &[]u8,
    is_expression: bool,
    asc: bool,
    nulls: PgNullsOrder,
    opclass: (&[]u8)?,
    fn col(name: &[]u8): PgIndexColumn;
    fn expr(e: &[]u8): PgIndexColumn;
    fn eql(other: PgIndexColumn): bool;
}

export class PgIndex {
    name: &[]u8,
    columns: std.ArrayListUnmanaged(PgIndexColumn),
    is_unique: bool,
    concurrently: bool,
    method: &[]u8,
    where_clause: (&[]u8)?,
    with_params: std.ArrayListUnmanaged(StringPair),
    fn init(name: &[]u8): PgIndex;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn addColumn(_: auto, allocator: std.mem.Allocator, col_name: &[]u8): !void;
    fn addExpr(_: auto, allocator: std.mem.Allocator, expression: &[]u8): !void;
    fn addIndexColumn(_: auto, allocator: std.mem.Allocator, ic: PgIndexColumn): !void;
    fn addWithParam(_: auto, allocator: std.mem.Allocator, k: &[]u8, v: &[]u8): !void;
    fn eql(other: PgIndex): bool;
}

export class PgForeignKey {
    name: &[]u8,
    table_from: &[]u8,
    schema_from: &[]u8,
    table_to: &[]u8,
    schema_to: &[]u8,
    columns_from: std.ArrayListUnmanaged([]const u8),
    columns_to: std.ArrayListUnmanaged([]const u8),
    on_update: (&[]u8)?,
    on_delete: (&[]u8)?,
    fn init(name: &[]u8, table_from: &[]u8, table_to: &[]u8): PgForeignKey;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn addMapping(_: auto, allocator: std.mem.Allocator, col_from: &[]u8, col_to: &[]u8): !void;
    fn eql(other: PgForeignKey): bool;
}

export class PgPrimaryKey {
    name: &[]u8,
    columns: std.ArrayListUnmanaged([]const u8),
    fn init(name: &[]u8): PgPrimaryKey;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn addColumn(_: auto, allocator: std.mem.Allocator, col: &[]u8): !void;
    fn eql(other: PgPrimaryKey): bool;
}

export class PgUniqueConstraint {
    name: &[]u8,
    columns: std.ArrayListUnmanaged([]const u8),
    nulls_not_distinct: bool,
    fn init(name: &[]u8): PgUniqueConstraint;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn addColumn(_: auto, allocator: std.mem.Allocator, col: &[]u8): !void;
    fn eql(other: PgUniqueConstraint): bool;
}

export class PgCheckConstraint {
    name: &[]u8,
    value: &[]u8,
    fn init(name: &[]u8, value: &[]u8): PgCheckConstraint;
    fn eql(other: PgCheckConstraint): bool;
}

export enum PgPolicyAs {
    permissive,
    restrictive
}

export enum PgPolicyFor {
    all,
    select,
    insert,
    update,
    delete
}

export class PgPolicy {
    name: &[]u8,
    as_mode: PgPolicyAs,
    for_cmd: PgPolicyFor,
    to_roles: std.ArrayListUnmanaged([]const u8),
    using_expr: (&[]u8)?,
    with_check_expr: (&[]u8)?,
    schema: &[]u8,
    on_table: &[]u8,
    fn init(name: &[]u8): PgPolicy;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn addRole(_: auto, allocator: std.mem.Allocator, role: &[]u8): !void;
    fn eql(other: PgPolicy): bool;
}

export class PgTable {
    name: &[]u8,
    schema: &[]u8,
    columns: std.ArrayListUnmanaged(PgColumn),
    indexes: std.ArrayListUnmanaged(PgIndex),
    foreign_keys: std.ArrayListUnmanaged(PgForeignKey),
    composite_primary_keys: std.ArrayListUnmanaged(PgPrimaryKey),
    unique_constraints: std.ArrayListUnmanaged(PgUniqueConstraint),
    check_constraints: std.ArrayListUnmanaged(PgCheckConstraint),
    policies: std.ArrayListUnmanaged(PgPolicy),
    is_rls_enabled: bool,
    fn init(name: &[]u8, schema: &[]u8): PgTable;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn addColumn(_: auto, allocator: std.mem.Allocator, col: PgColumn): !void;
    fn addIndex(_: auto, allocator: std.mem.Allocator, idx: PgIndex): !void;
    fn addForeignKey(_: auto, allocator: std.mem.Allocator, fk: PgForeignKey): !void;
    fn addCompositePrimaryKey(_: auto, allocator: std.mem.Allocator, pk: PgPrimaryKey): !void;
    fn addUniqueConstraint(_: auto, allocator: std.mem.Allocator, uq: PgUniqueConstraint): !void;
    fn addCheckConstraint(_: auto, allocator: std.mem.Allocator, chk: PgCheckConstraint): !void;
    fn addPolicy(_: auto, allocator: std.mem.Allocator, pol: PgPolicy): !void;
    fn findColumn(name: &[]u8): PgColumn?;
    fn findIndex(name: &[]u8): PgIndex?;
    fn findForeignKey(name: &[]u8): PgForeignKey?;
    fn findUnique(name: &[]u8): PgUniqueConstraint?;
    fn findCheck(name: &[]u8): PgCheckConstraint?;
    fn findPolicy(name: &[]u8): PgPolicy?;
    fn findCompositePk(name: &[]u8): PgPrimaryKey?;
    fn qualifiedKey(allocator: std.mem.Allocator): ![]u8;
}

export class PgEnum {
    name: &[]u8,
    schema: &[]u8,
    values: std.ArrayListUnmanaged([]const u8),
    fn init(name: &[]u8, schema: &[]u8): PgEnum;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn addValue(_: auto, allocator: std.mem.Allocator, val: &[]u8): !void;
    fn hasValue(val: &[]u8): bool;
    fn eql(other: PgEnum): bool;
}

export class PgSequence {
    name: &[]u8,
    schema: &[]u8,
    increment: &[]u8,
    min_value: &[]u8,
    max_value: &[]u8,
    start_with: &[]u8,
    cache: &[]u8,
    cycle: bool,
    fn init(name: &[]u8, schema: &[]u8): PgSequence;
    fn eql(other: PgSequence): bool;
}

export class PgRole {
    name: &[]u8,
    create_db: bool,
    create_role: bool,
    inherit: bool,
    fn init(name: &[]u8): PgRole;
    fn eql(other: PgRole): bool;
}

export class PgViewWithOptions {
    check_option: (&[]u8)?,
    security_barrier: bool?,
    security_invoker: bool?,
    fillfactor: i32?,
    parallel_workers: i32?,
    autovacuum_enabled: bool?,
    fn eql(other: PgViewWithOptions): bool;
    fn hasAny(): bool;
}

export class PgView {
    name: &[]u8,
    schema: &[]u8,
    definition: &[]u8,
    materialized: bool,
    is_existing: bool,
    with_no_data: bool,
    tablespace: (&[]u8)?,
    using_method: (&[]u8)?,
    with_options: PgViewWithOptions,
    columns: std.ArrayListUnmanaged(PgColumn),
    fn init(name: &[]u8, schema: &[]u8, definition: &[]u8): PgView;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn eql(other: PgView): bool;
}

export class PgSchema {
    version: &[]u8,
    dialect: &[]u8,
    id: &[]u8,
    prev_id: &[]u8,
    tables: std.ArrayListUnmanaged(PgTable),
    enums: std.ArrayListUnmanaged(PgEnum),
    schemas: std.ArrayListUnmanaged([]const u8),
    sequences: std.ArrayListUnmanaged(PgSequence),
    roles: std.ArrayListUnmanaged(PgRole),
    policies: std.ArrayListUnmanaged(PgPolicy),
    views: std.ArrayListUnmanaged(PgView),
    meta: SnapshotMeta,
    fn init(): PgSchema;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn addTable(_: auto, allocator: std.mem.Allocator, table: PgTable): !void;
    fn addEnum(_: auto, allocator: std.mem.Allocator, en: PgEnum): !void;
    fn addSchema(_: auto, allocator: std.mem.Allocator, schema_name: &[]u8): !void;
    fn addSequence(_: auto, allocator: std.mem.Allocator, seq: PgSequence): !void;
    fn addRole(_: auto, allocator: std.mem.Allocator, role: PgRole): !void;
    fn addPolicy(_: auto, allocator: std.mem.Allocator, pol: PgPolicy): !void;
    fn addView(_: auto, allocator: std.mem.Allocator, view: PgView): !void;
    fn hasSchema(schema_name: &[]u8): bool;
    fn findTable(schema: &[]u8, name: &[]u8): PgTable?;
    fn findTableByName(name: &[]u8): PgTable?;
    fn findEnum(schema: &[]u8, name: &[]u8): PgEnum?;
    fn findSequence(schema: &[]u8, name: &[]u8): PgSequence?;
    fn findRole(name: &[]u8): PgRole?;
    fn findView(schema: &[]u8, name: &[]u8): PgView?;
    fn toJson(allocator: std.mem.Allocator): ![]u8;
}

export enum PgTypeCategory {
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
    enum_or_custom
}

export class ParsedPgType {
    base_type: &[]u8,
    params: &[]u8,
    array_dims: u8,
    with_time_zone: bool,
    without_time_zone: bool,
}

export fn parsePgType(raw: &[]u8): ParsedPgType;
export fn normalizePgType(allocator: std.mem.Allocator, raw: &[]u8): ![]u8;
export fn classifyPgType(raw: &[]u8): PgTypeCategory;
export fn isPgBuiltinType(raw: &[]u8): bool;
export fn isPgTypeChangeLossy(old_type: &[]u8, new_type: &[]u8): bool;
export fn pgTypeChangeNeedsUsing(old_type: &[]u8, new_type: &[]u8): bool;
export fn normalizePgDefault(raw: &[]u8): &[]u8;
export fn formatPgDefaultValue(allocator: std.mem.Allocator, col: PgColumn): ![]u8;
export fn pgUniqueName(allocator: std.mem.Allocator, table: &[]u8, cols: &[]&[]u8): ![]u8;
export fn pgPkName(allocator: std.mem.Allocator, table: &[]u8, cols: &[]&[]u8): ![]u8;
export fn pgFkName(allocator: std.mem.Allocator, table_from: &[]u8, cols_from: &[]&[]u8, table_to: &[]u8, cols_to: &[]&[]u8): ![]u8;
export fn pgIndexName(allocator: std.mem.Allocator, table: &[]u8, cols: &[]&[]u8): ![]u8;
export fn squashPgIndex(allocator: std.mem.Allocator, idx: PgIndex): ![]u8;
export fn squashPgForeignKey(allocator: std.mem.Allocator, fk: PgForeignKey): ![]u8;
export fn squashPgUnique(allocator: std.mem.Allocator, uq: PgUniqueConstraint): ![]u8;
export fn squashPgSequence(allocator: std.mem.Allocator, seq: PgSequence): ![]u8;
export fn squashPgPolicy(allocator: std.mem.Allocator, pol: PgPolicy): ![]u8;
export fn normalizePgSchema(allocator: std.mem.Allocator, src: PgSchema, casing: CasingType, schema_filter: &[]&[]u8, tables_filter: &[]&[]u8, exclude_postgis: bool): !PgSchema;
export fn validatePgSchema(allocator: std.mem.Allocator, schema: PgSchema): !std.ArrayListUnmanaged(Diagnostic);
export enum PushHintSeverity {
    info,
    warning,
    danger
}

export class PushHint {
    severity: PushHintSeverity,
    table: &[]u8,
    column: &[]u8,
    statement_sql: []u8,
    reason: []u8,
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export class PushPlan {
    dialect: Dialect,
    statements_to_execute: std.ArrayListUnmanaged([]u8),
    hints: std.ArrayListUnmanaged(PushHint),
    should_ask_for_approve: bool,
    has_data_loss: bool,
    tables_to_truncate: std.ArrayListUnmanaged([]const u8),
    fn init(dialect: Dialect): PushPlan;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn isEmpty(): bool;
    fn formatConfirmationPrompt(allocator: std.mem.Allocator, verbose: bool): ![]u8;
}

export class TableRowCount {
    schema: &[]u8,
    table: &[]u8,
    row_count: u64,
}

export fn buildPgPushPlan(allocator: std.mem.Allocator, statements: &[]JsonStatement, row_counts: &[]TableRowCount, strict: bool): !PushPlan;
export fn buildMysqlPushPlan(allocator: std.mem.Allocator, statements: &[]JsonStatement, row_counts: &[]TableRowCount, strict: bool): !PushPlan;
export fn buildSqlitePushPlan(allocator: std.mem.Allocator, statements: &[]JsonStatement, row_counts: &[]TableRowCount, strict: bool): !PushPlan;
export fn buildSingleStorePushPlan(allocator: std.mem.Allocator, statements: &[]JsonStatement, row_counts: &[]TableRowCount, strict: bool): !PushPlan;
export fn buildTableRowCountQuery(allocator: std.mem.Allocator, dialect: Dialect, schema: &[]u8, table: &[]u8): ![]u8;
export fn buildTruncateTableSql(allocator: std.mem.Allocator, dialect: Dialect, schema: &[]u8, table: &[]u8): ![]u8;
export class PgTableBuilder {
    table: PgTable,
    fn init(name: &[]u8): PgTableBuilder;
    fn initInSchema(schema: &[]u8, name: &[]u8): PgTableBuilder;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn serialPk(_: auto, allocator: std.mem.Allocator, name: &[]u8): !void;
    fn bigserialPk(_: auto, allocator: std.mem.Allocator, name: &[]u8): !void;
    fn uuidPk(_: auto, allocator: std.mem.Allocator, name: &[]u8): !void;
    fn integer(_: auto, allocator: std.mem.Allocator, name: &[]u8, not_null: bool): !void;
    fn bigint(_: auto, allocator: std.mem.Allocator, name: &[]u8, not_null: bool): !void;
    fn text(_: auto, allocator: std.mem.Allocator, name: &[]u8, not_null: bool): !void;
    fn varchar(_: auto, allocator: std.mem.Allocator, name: &[]u8, length: u32, not_null: bool): !void;
    fn boolean(_: auto, allocator: std.mem.Allocator, name: &[]u8, not_null: bool, default_val: (&[]u8)?): !void;
    fn timestamp(_: auto, allocator: std.mem.Allocator, name: &[]u8, with_tz: bool, default_now: bool): !void;
    fn jsonb(_: auto, allocator: std.mem.Allocator, name: &[]u8, not_null: bool): !void;
    fn numeric(_: auto, allocator: std.mem.Allocator, name: &[]u8, precision: u16, scale: u16, not_null: bool): !void;
    fn enumCol(_: auto, allocator: std.mem.Allocator, name: &[]u8, enum_schema: &[]u8, enum_name: &[]u8, not_null: bool): !void;
    fn index(_: auto, allocator: std.mem.Allocator, name: &[]u8, cols: &[]&[]u8, is_unique: bool): !void;
    fn unique(_: auto, allocator: std.mem.Allocator, name: &[]u8, cols: &[]&[]u8): !void;
    fn foreignKey(_: auto, allocator: std.mem.Allocator, name: &[]u8, col_from: &[]u8, ref_table: &[]u8, col_to: &[]u8, on_delete: (&[]u8)?): !void;
    fn check(_: auto, allocator: std.mem.Allocator, name: &[]u8, expr: &[]u8): !void;
    fn enableRls(_: auto);
    fn policy(_: auto, allocator: std.mem.Allocator, name: &[]u8, for_cmd: PgPolicyFor, role: &[]u8, using_expr: (&[]u8)?): !void;
    fn build(_: auto): PgTable;
}

export class MysqlTableBuilder {
    table: MysqlTable,
    fn init(name: &[]u8): MysqlTableBuilder;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn serialPk(_: auto, allocator: std.mem.Allocator, name: &[]u8): !void;
    fn intCol(_: auto, allocator: std.mem.Allocator, name: &[]u8, not_null: bool): !void;
    fn varchar(_: auto, allocator: std.mem.Allocator, name: &[]u8, length: u32, not_null: bool): !void;
    fn text(_: auto, allocator: std.mem.Allocator, name: &[]u8, not_null: bool): !void;
    fn boolean(_: auto, allocator: std.mem.Allocator, name: &[]u8, not_null: bool): !void;
    fn timestamp(_: auto, allocator: std.mem.Allocator, name: &[]u8, default_now: bool, on_update: bool): !void;
    fn index(_: auto, allocator: std.mem.Allocator, name: &[]u8, cols: &[]&[]u8, is_unique: bool): !void;
    fn foreignKey(_: auto, allocator: std.mem.Allocator, name: &[]u8, col_from: &[]u8, ref_table: &[]u8, col_to: &[]u8, on_delete: (&[]u8)?): !void;
    fn build(_: auto): MysqlTable;
}

export class SqliteTableBuilder {
    table: SqliteTable,
    fn init(name: &[]u8): SqliteTableBuilder;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn integerPk(_: auto, allocator: std.mem.Allocator, name: &[]u8, auto_inc: bool): !void;
    fn integer(_: auto, allocator: std.mem.Allocator, name: &[]u8, not_null: bool): !void;
    fn text(_: auto, allocator: std.mem.Allocator, name: &[]u8, not_null: bool): !void;
    fn real(_: auto, allocator: std.mem.Allocator, name: &[]u8, not_null: bool): !void;
    fn blob(_: auto, allocator: std.mem.Allocator, name: &[]u8, not_null: bool): !void;
    fn index(_: auto, allocator: std.mem.Allocator, name: &[]u8, cols: &[]&[]u8, is_unique: bool): !void;
    fn foreignKey(_: auto, allocator: std.mem.Allocator, name: &[]u8, col_from: &[]u8, ref_table: &[]u8, col_to: &[]u8, on_delete: (&[]u8)?): !void;
    fn build(_: auto): SqliteTable;
}

export enum ImpactLevel {
    none,
    low,
    medium,
    high,
    critical
}

export class DiffReportStats {
    total_statements: usize,
    tables_created: usize,
    tables_dropped: usize,
    tables_renamed: usize,
    columns_added: usize,
    columns_dropped: usize,
    columns_altered: usize,
    indexes_changed: usize,
    constraints_changed: usize,
    views_changed: usize,
    enums_changed: usize,
    destructive_count: usize,
    impact: ImpactLevel,
}

export fn computeDiffReportStats(stmts: &[]JsonStatement): DiffReportStats;
export fn renderDiffMarkdownReport(allocator: std.mem.Allocator, dialect: Dialect, stmts: &[]JsonStatement): ![]u8;
export fn topologicalSortPgTables(allocator: std.mem.Allocator, schema: PgSchema): !std.ArrayListUnmanaged([]const u8);
export class SchemaSummary {
    table_count: usize,
    column_count: usize,
    index_count: usize,
    foreign_key_count: usize,
    unique_constraint_count: usize,
    check_constraint_count: usize,
    view_count: usize,
    enum_count: usize,
    sequence_count: usize,
    policy_count: usize,
    rls_enabled_tables: usize,
}

export fn computePgSchemaSummary(schema: PgSchema): SchemaSummary;
export fn computeMysqlSchemaSummary(schema: MysqlSchema): SchemaSummary;
export fn computeSqliteSchemaSummary(schema: SqliteSchema): SchemaSummary;
export fn findPgTablesWithoutPrimaryKey(allocator: std.mem.Allocator, schema: PgSchema): !std.ArrayListUnmanaged([]const u8);
export fn findPgUnindexedForeignKeys(allocator: std.mem.Allocator, schema: PgSchema): !std.ArrayListUnmanaged([]const u8);
export fn pgSchemaToMermaidEr(allocator: std.mem.Allocator, schema: PgSchema): ![]u8;
export fn buildPgAuthSchemaTemplate(allocator: std.mem.Allocator): !PgSchema;
export fn buildPgVectorRagSchemaTemplate(allocator: std.mem.Allocator): !PgSchema;
export fn buildMysqlEcommerceSchemaTemplate(allocator: std.mem.Allocator): !MysqlSchema;
export fn buildSqliteNotesSchemaTemplate(allocator: std.mem.Allocator): !SqliteSchema;
export class CommonSnapshotHeader {
    id: &[]u8,
    prev_id: &[]u8,
    version: &[]u8,
    dialect: &[]u8,
    parsed_dialect: Dialect?,
    is_valid_json: bool,
}

export class SnapshotValidationResult {
    valid: bool,
    needs_upgrade: bool,
    header: CommonSnapshotHeader,
    diagnostics: std.ArrayListUnmanaged(Diagnostic),
    fn init(): SnapshotValidationResult;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn errorCount(): usize;
    fn warningCount(): usize;
}

export fn isSupportedSnapshotVersion(dialect: Dialect, version: &[]u8): bool;
export fn isOutdatedSnapshotVersion(dialect: Dialect, version: &[]u8): bool;
export fn latestSnapshotVersion(dialect: Dialect): &[]u8;
export fn isBalancedJson(json: &[]u8): bool;
export fn parseCommonSnapshotHeader(json: &[]u8): CommonSnapshotHeader;
export fn validateSnapshotJson(allocator: std.mem.Allocator, json: &[]u8): !SnapshotValidationResult;
export class ChainValidationReport {
    valid: bool,
    snapshot_count: usize,
    broken_links: usize,
    duplicate_ids: usize,
    branch_forks: usize,
    diagnostics: std.ArrayListUnmanaged(Diagnostic),
    fn init(): ChainValidationReport;
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export fn validateSnapshotChain(allocator: std.mem.Allocator, headers: &[]CommonSnapshotHeader): !ChainValidationReport;
export fn validatePgForeignKeyReferences(allocator: std.mem.Allocator, schema: PgSchema): !std.ArrayListUnmanaged(Diagnostic);
export fn validateMysqlForeignKeyReferences(allocator: std.mem.Allocator, schema: MysqlSchema): !std.ArrayListUnmanaged(Diagnostic);
export fn validateSqliteForeignKeyReferences(allocator: std.mem.Allocator, schema: SqliteSchema): !std.ArrayListUnmanaged(Diagnostic);
export fn validateSingleStoreSchema(allocator: std.mem.Allocator, schema: SingleStoreSchema): !std.ArrayListUnmanaged(Diagnostic);
export fn validateGelSchema(allocator: std.mem.Allocator, schema: GelSchema): !std.ArrayListUnmanaged(Diagnostic);
export enum SingleStoreGeneratedType {
    stored,
    virtual
}

export class SingleStoreGeneratedColumn {
    as_expr: &[]u8,
    gen_type: SingleStoreGeneratedType,
    fn eql(other: SingleStoreGeneratedColumn): bool;
}

export class SingleStoreColumn {
    name: &[]u8,
    col_type: &[]u8,
    primary_key: bool,
    not_null: bool,
    autoincrement: bool,
    default_val: (&[]u8)?,
    on_update: bool,
    generated: SingleStoreGeneratedColumn?,
    fn init(name: &[]u8, col_type: &[]u8): SingleStoreColumn;
    fn withPrimaryKey(): SingleStoreColumn;
    fn withAutoIncrement(): SingleStoreColumn;
    fn withNotNull(): SingleStoreColumn;
    fn withDefault(val: &[]u8): SingleStoreColumn;
    fn withOnUpdate(): SingleStoreColumn;
    fn eql(other: SingleStoreColumn): bool;
}

export class SingleStoreIndex {
    name: &[]u8,
    columns: std.ArrayListUnmanaged([]const u8),
    is_unique: bool,
    algorithm: (&[]u8)?,
    lock: (&[]u8)?,
    using_method: (&[]u8)?,
    fn init(name: &[]u8): SingleStoreIndex;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn addColumn(_: auto, allocator: std.mem.Allocator, col: &[]u8): !void;
    fn eql(other: SingleStoreIndex): bool;
}

export class SingleStorePrimaryKey {
    name: &[]u8,
    columns: std.ArrayListUnmanaged([]const u8),
    fn init(name: &[]u8): SingleStorePrimaryKey;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn addColumn(_: auto, allocator: std.mem.Allocator, col: &[]u8): !void;
    fn eql(other: SingleStorePrimaryKey): bool;
}

export class SingleStoreUniqueConstraint {
    name: &[]u8,
    columns: std.ArrayListUnmanaged([]const u8),
    fn init(name: &[]u8): SingleStoreUniqueConstraint;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn addColumn(_: auto, allocator: std.mem.Allocator, col: &[]u8): !void;
    fn eql(other: SingleStoreUniqueConstraint): bool;
}

export class SingleStoreTable {
    name: &[]u8,
    columns: std.ArrayListUnmanaged(SingleStoreColumn),
    indexes: std.ArrayListUnmanaged(SingleStoreIndex),
    composite_primary_keys: std.ArrayListUnmanaged(SingleStorePrimaryKey),
    unique_constraints: std.ArrayListUnmanaged(SingleStoreUniqueConstraint),
    fn init(name: &[]u8): SingleStoreTable;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn addColumn(_: auto, allocator: std.mem.Allocator, col: SingleStoreColumn): !void;
    fn addIndex(_: auto, allocator: std.mem.Allocator, idx: SingleStoreIndex): !void;
    fn addCompositePrimaryKey(_: auto, allocator: std.mem.Allocator, pk: SingleStorePrimaryKey): !void;
    fn addUniqueConstraint(_: auto, allocator: std.mem.Allocator, uq: SingleStoreUniqueConstraint): !void;
    fn findColumn(name: &[]u8): SingleStoreColumn?;
    fn findIndex(name: &[]u8): SingleStoreIndex?;
    fn findUnique(name: &[]u8): SingleStoreUniqueConstraint?;
    fn findCompositePk(name: &[]u8): SingleStorePrimaryKey?;
}

export class SingleStoreSchema {
    version: &[]u8,
    dialect: &[]u8,
    id: &[]u8,
    prev_id: &[]u8,
    tables: std.ArrayListUnmanaged(SingleStoreTable),
    meta: SnapshotMeta,
    fn init(): SingleStoreSchema;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn addTable(_: auto, allocator: std.mem.Allocator, table: SingleStoreTable): !void;
    fn findTable(name: &[]u8): SingleStoreTable?;
    fn toJson(allocator: std.mem.Allocator): ![]u8;
}

export fn isSingleStoreVectorType(col_type: &[]u8): bool;
export fn clonePgTable(allocator: std.mem.Allocator, src: PgTable): !PgTable;
export fn clonePgSchema(allocator: std.mem.Allocator, src: PgSchema): !PgSchema;
export fn pgTableEquals(a: PgTable, b: PgTable): bool;
export fn pgSchemaEquals(a: PgSchema, b: PgSchema): bool;
export fn cloneMysqlTable(allocator: std.mem.Allocator, src: MysqlTable): !MysqlTable;
export fn cloneMysqlSchema(allocator: std.mem.Allocator, src: MysqlSchema): !MysqlSchema;
export fn mysqlSchemaEquals(a: MysqlSchema, b: MysqlSchema): bool;
export fn cloneSqliteTable(allocator: std.mem.Allocator, src: SqliteTable): !SqliteTable;
export fn cloneSqliteSchema(allocator: std.mem.Allocator, src: SqliteSchema): !SqliteSchema;
export fn sqliteSchemaEquals(a: SqliteSchema, b: SqliteSchema): bool;
export fn parsePgSnapshotJson(allocator: std.mem.Allocator, json: &[]u8): !PgSchema;
export fn parseMysqlSnapshotJson(allocator: std.mem.Allocator, json: &[]u8): !MysqlSchema;
export fn parseSqliteSnapshotJson(allocator: std.mem.Allocator, json: &[]u8): !SqliteSchema;
export fn parseSingleStoreSnapshotJson(allocator: std.mem.Allocator, json: &[]u8): !SingleStoreSchema;
export class JsonUpgradeOutput {
    upgraded: bool,
    dialect: Dialect,
    from_version: &[]u8,
    to_version: &[]u8,
    upgraded_json: []u8,
    notes: &[]u8,
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export fn upgradeSnapshotJsonAuto(allocator: std.mem.Allocator, raw_json: &[]u8): !JsonUpgradeOutput;
export fn countOutdatedSnapshots(raw_jsons: &[]&[]u8): usize;
export class TableRenameHint {
    schema: &[]u8,
    from_name: &[]u8,
    to_name: &[]u8,
}

export class ColumnRenameHint {
    schema: &[]u8,
    table_name: &[]u8,
    from_name: &[]u8,
    to_name: &[]u8,
}

export class DiffOptions {
    schema_renames: &[]StringPair,
    table_renames: &[]TableRenameHint,
    column_renames: &[]ColumnRenameHint,
    enum_renames: &[]TableRenameHint,
    sequence_renames: &[]TableRenameHint,
    view_renames: &[]TableRenameHint,
    manage_roles: bool,
}

export fn diffPgSnapshots(allocator: std.mem.Allocator, prev: PgSchema, cur: PgSchema, opts: DiffOptions): !std.ArrayListUnmanaged(JsonStatement);
export fn diffMysqlSnapshots(allocator: std.mem.Allocator, prev: MysqlSchema, cur: MysqlSchema, opts: DiffOptions): !std.ArrayListUnmanaged(JsonStatement);
export fn diffSqliteSnapshots(allocator: std.mem.Allocator, prev: SqliteSchema, cur: SqliteSchema, opts: DiffOptions): !std.ArrayListUnmanaged(JsonStatement);
export fn diffSingleStoreSnapshots(allocator: std.mem.Allocator, prev: SingleStoreSchema, cur: SingleStoreSchema, opts: DiffOptions): !std.ArrayListUnmanaged(JsonStatement);
export fn translatePgTypeToSqlite(pg_type: &[]u8): &[]u8;
export fn translatePgTypeToMysql(pg_type: &[]u8): &[]u8;
export fn translateSqliteTypeToPg(sqlite_type: &[]u8, is_auto_inc: bool): &[]u8;
export fn translateMysqlTypeToPg(mysql_type: &[]u8, is_auto_inc: bool): &[]u8;
export fn translatePgSchemaToSqlite(allocator: std.mem.Allocator, pg: PgSchema): !SqliteSchema;
export fn translatePgSchemaToMysql(allocator: std.mem.Allocator, pg: PgSchema): !MysqlSchema;
export fn translateSqliteSchemaToPg(allocator: std.mem.Allocator, sq: SqliteSchema): !PgSchema;
export fn translateMysqlSchemaToPg(allocator: std.mem.Allocator, my: MysqlSchema): !PgSchema;
export fn translateMysqlSchemaToSingleStore(allocator: std.mem.Allocator, my: MysqlSchema): !SingleStoreSchema;
export fn stripSqlComments(allocator: std.mem.Allocator, sql: &[]u8): ![]u8;
export fn minifySql(allocator: std.mem.Allocator, sql: &[]u8): ![]u8;
export fn validateSqlSyntaxBalance(sql: &[]u8): bool;
export fn countSqlStatements(allocator: std.mem.Allocator, sql: &[]u8): !usize;
export fn indentSqlBlock(allocator: std.mem.Allocator, sql: &[]u8, spaces: usize): ![]u8;
export fn fromJson(allocator: std.mem.Allocator, statements: &[]JsonStatement): !std.ArrayListUnmanaged([]u8);
export fn generateMigrationSql(allocator: std.mem.Allocator, statements: &[]JsonStatement, breakpoints: bool): ![]u8;
export fn generateStatementSql(allocator: std.mem.Allocator, st: JsonStatement): ![]u8;
export fn generatePgSql(allocator: std.mem.Allocator, st: JsonStatement): ![]u8;
export fn generateMysqlSql(allocator: std.mem.Allocator, st: JsonStatement): ![]u8;
export fn generateSqliteSql(allocator: std.mem.Allocator, st: JsonStatement): ![]u8;
export fn generateSingleStoreSql(allocator: std.mem.Allocator, st: JsonStatement): ![]u8;
export enum SqlTokenKind {
    identifier,
    quoted_ident,
    string_literal,
    number,
    lparen,
    rparen,
    comma,
    semicolon,
    dot,
    operator,
    eof
}

export class SqlToken {
    kind: SqlTokenKind,
    text: &[]u8,
    offset: usize,
}

export fn tokenizeSql(allocator: std.mem.Allocator, sql: &[]u8): !std.ArrayListUnmanaged(SqlToken);
export fn normalizeSqlDefinition(allocator: std.mem.Allocator, sql: &[]u8): ![]u8;
export fn splitSqlStatements(allocator: std.mem.Allocator, sql: &[]u8): !std.ArrayListUnmanaged([]const u8);
export enum DdlCategory {
    create_table,
    alter_table,
    drop_table,
    create_index,
    drop_index,
    create_view,
    drop_view,
    create_type,
    alter_type,
    drop_type,
    create_schema,
    drop_schema,
    create_policy,
    drop_policy,
    pragma,
    dml,
    other
}

export fn classifySqlStatement(sql: &[]u8): DdlCategory;
export class RollbackPlan {
    fully_reversible: bool,
    down_statements: std.ArrayListUnmanaged([]u8),
    irreversible_notes: std.ArrayListUnmanaged([]u8),
    fn init(): RollbackPlan;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn toSql(allocator: std.mem.Allocator, breakpoints: bool): ![]u8;
}

export fn generateRollbackPlan(allocator: std.mem.Allocator, forward_stmts: &[]JsonStatement): !RollbackPlan;
export enum SqlValueKind {
    null_val,
    boolean_val,
    int_val,
    float_val,
    string_val,
    raw_expr,
    json_val
}

export class SqlValue {
    kind: SqlValueKind,
    bool_v: bool,
    int_v: i64,
    float_v: f64,
    str_v: &[]u8,
    fn nullVal(): SqlValue;
    fn boolVal(v: bool): SqlValue;
    fn intVal(v: i64): SqlValue;
    fn floatVal(v: f64): SqlValue;
    fn strVal(v: &[]u8): SqlValue;
    fn rawExpr(expr: &[]u8): SqlValue;
    fn jsonVal(json: &[]u8): SqlValue;
    fn appendSql(allocator: std.mem.Allocator, sb: &mut SqlBuilder, dialect: Dialect): !void;
}

export class SeedColumnEntry {
    column: &[]u8,
    value: SqlValue,
}

export class SeedRow {
    entries: std.ArrayListUnmanaged(SeedColumnEntry),
    fn init(): SeedRow;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn set(_: auto, allocator: std.mem.Allocator, col: &[]u8, val: SqlValue): !void;
}

export class SeedBatch {
    dialect: Dialect,
    schema: &[]u8,
    table: &[]u8,
    columns: std.ArrayListUnmanaged([]const u8),
    rows: std.ArrayListUnmanaged(SeedRow),
    fn init(dialect: Dialect, schema: &[]u8, table: &[]u8): SeedBatch;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn addColumn(_: auto, allocator: std.mem.Allocator, col: &[]u8): !void;
    fn addRow(_: auto, allocator: std.mem.Allocator, row: SeedRow): !void;
}

export fn generateInsertBatchSql(allocator: std.mem.Allocator, batch: SeedBatch): ![]u8;
export fn generateUpsertBatchSql(allocator: std.mem.Allocator, batch: SeedBatch, conflict_cols: &[]&[]u8, update_cols: &[]&[]u8): ![]u8;
export fn generateDeleteByIdsSql(allocator: std.mem.Allocator, dialect: Dialect, schema: &[]u8, table: &[]u8, pk_col: &[]u8, ids: &[]SqlValue): ![]u8;
export fn generatePgCopyFromStdinSql(allocator: std.mem.Allocator, schema: &[]u8, table: &[]u8, columns: &[]&[]u8): ![]u8;
export fn generateDeterministicPgSeedSql(allocator: std.mem.Allocator, table: PgTable, row_count: usize, seed: u64): ![]u8;
export fn parseSqliteCreateTableDdl(allocator: std.mem.Allocator, ddl: &[]u8): !SqliteTable;
export fn parseSqliteColumnClause(allocator: std.mem.Allocator, clause: &[]u8): !SqliteColumn;
export fn splitTopLevelCommas(allocator: std.mem.Allocator, s: &[]u8): !std.ArrayListUnmanaged([]const u8);
export fn isSqliteCoreImport(symbol: &[]u8): bool;
export fn formatSqliteColumnTs(allocator: std.mem.Allocator, col: SqliteColumn): ![]u8;
export fn sqliteRelationsToTypeScript(allocator: std.mem.Allocator, schema: SqliteSchema, casing: IntrospectCasing): ![]u8;
export fn sqliteSchemaToCpCode(allocator: std.mem.Allocator, schema: SqliteSchema): ![]u8;
export enum SqliteGeneratedType {
    stored,
    virtual
}

export class SqliteGeneratedColumn {
    as_expr: &[]u8,
    gen_type: SqliteGeneratedType,
    fn eql(other: SqliteGeneratedColumn): bool;
}

export class SqliteColumn {
    name: &[]u8,
    col_type: &[]u8,
    primary_key: bool,
    not_null: bool,
    autoincrement: bool,
    default_val: (&[]u8)?,
    generated: SqliteGeneratedColumn?,
    fn init(name: &[]u8, col_type: &[]u8): SqliteColumn;
    fn withPrimaryKey(): SqliteColumn;
    fn withAutoIncrement(): SqliteColumn;
    fn withNotNull(): SqliteColumn;
    fn withDefault(val: &[]u8): SqliteColumn;
    fn withGenerated(expr: &[]u8, gen_type: SqliteGeneratedType): SqliteColumn;
    fn eql(other: SqliteColumn): bool;
}

export class SqliteIndex {
    name: &[]u8,
    columns: std.ArrayListUnmanaged([]const u8),
    is_unique: bool,
    where_clause: (&[]u8)?,
    fn init(name: &[]u8): SqliteIndex;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn addColumn(_: auto, allocator: std.mem.Allocator, col: &[]u8): !void;
    fn eql(other: SqliteIndex): bool;
}

export class SqliteForeignKey {
    name: &[]u8,
    table_from: &[]u8,
    table_to: &[]u8,
    columns_from: std.ArrayListUnmanaged([]const u8),
    columns_to: std.ArrayListUnmanaged([]const u8),
    on_update: (&[]u8)?,
    on_delete: (&[]u8)?,
    fn init(name: &[]u8, table_from: &[]u8, table_to: &[]u8): SqliteForeignKey;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn addMapping(_: auto, allocator: std.mem.Allocator, col_from: &[]u8, col_to: &[]u8): !void;
    fn eql(other: SqliteForeignKey): bool;
}

export class SqlitePrimaryKey {
    name: &[]u8,
    columns: std.ArrayListUnmanaged([]const u8),
    fn init(name: &[]u8): SqlitePrimaryKey;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn addColumn(_: auto, allocator: std.mem.Allocator, col: &[]u8): !void;
    fn eql(other: SqlitePrimaryKey): bool;
}

export class SqliteUniqueConstraint {
    name: &[]u8,
    columns: std.ArrayListUnmanaged([]const u8),
    fn init(name: &[]u8): SqliteUniqueConstraint;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn addColumn(_: auto, allocator: std.mem.Allocator, col: &[]u8): !void;
    fn eql(other: SqliteUniqueConstraint): bool;
}

export class SqliteCheckConstraint {
    name: &[]u8,
    value: &[]u8,
    fn init(name: &[]u8, value: &[]u8): SqliteCheckConstraint;
    fn eql(other: SqliteCheckConstraint): bool;
}

export class SqliteView {
    name: &[]u8,
    definition: &[]u8,
    is_existing: bool,
    fn init(name: &[]u8, definition: &[]u8): SqliteView;
    fn eql(other: SqliteView): bool;
}

export class SqliteTable {
    name: &[]u8,
    columns: std.ArrayListUnmanaged(SqliteColumn),
    indexes: std.ArrayListUnmanaged(SqliteIndex),
    foreign_keys: std.ArrayListUnmanaged(SqliteForeignKey),
    composite_primary_keys: std.ArrayListUnmanaged(SqlitePrimaryKey),
    unique_constraints: std.ArrayListUnmanaged(SqliteUniqueConstraint),
    check_constraints: std.ArrayListUnmanaged(SqliteCheckConstraint),
    fn init(name: &[]u8): SqliteTable;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn addColumn(_: auto, allocator: std.mem.Allocator, col: SqliteColumn): !void;
    fn addIndex(_: auto, allocator: std.mem.Allocator, idx: SqliteIndex): !void;
    fn addForeignKey(_: auto, allocator: std.mem.Allocator, fk: SqliteForeignKey): !void;
    fn addCompositePrimaryKey(_: auto, allocator: std.mem.Allocator, pk: SqlitePrimaryKey): !void;
    fn addUniqueConstraint(_: auto, allocator: std.mem.Allocator, uq: SqliteUniqueConstraint): !void;
    fn addCheckConstraint(_: auto, allocator: std.mem.Allocator, chk: SqliteCheckConstraint): !void;
    fn findColumn(name: &[]u8): SqliteColumn?;
    fn findIndex(name: &[]u8): SqliteIndex?;
    fn findForeignKey(name: &[]u8): SqliteForeignKey?;
    fn findUnique(name: &[]u8): SqliteUniqueConstraint?;
    fn findCheck(name: &[]u8): SqliteCheckConstraint?;
    fn findCompositePk(name: &[]u8): SqlitePrimaryKey?;
}

export class SqliteSchema {
    version: &[]u8,
    dialect: &[]u8,
    id: &[]u8,
    prev_id: &[]u8,
    tables: std.ArrayListUnmanaged(SqliteTable),
    views: std.ArrayListUnmanaged(SqliteView),
    meta: SnapshotMeta,
    fn init(): SqliteSchema;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn addTable(_: auto, allocator: std.mem.Allocator, table: SqliteTable): !void;
    fn addView(_: auto, allocator: std.mem.Allocator, view: SqliteView): !void;
    fn findTable(name: &[]u8): SqliteTable?;
    fn findView(name: &[]u8): SqliteView?;
    fn toJson(allocator: std.mem.Allocator): ![]u8;
}

export enum SqliteAffinity {
    integer,
    text,
    blob,
    real,
    numeric
}

export fn resolveSqliteAffinity(raw_type: &[]u8): SqliteAffinity;
export fn normalizeSqliteType(allocator: std.mem.Allocator, raw: &[]u8): ![]u8;
export fn formatSqliteDefaultValue(allocator: std.mem.Allocator, col: SqliteColumn): ![]u8;
export fn sqliteRequiresTableRecreation(prev: SqliteTable, cur: SqliteTable): bool;
export fn sqliteUniqueName(allocator: std.mem.Allocator, table: &[]u8, cols: &[]&[]u8): ![]u8;
export fn sqliteFkName(allocator: std.mem.Allocator, table_from: &[]u8, cols_from: &[]&[]u8, table_to: &[]u8, cols_to: &[]&[]u8): ![]u8;
export fn squashSqliteIndex(allocator: std.mem.Allocator, idx: SqliteIndex): ![]u8;
export fn normalizeSqliteSchema(allocator: std.mem.Allocator, src: SqliteSchema, casing: CasingType, tables_filter: &[]&[]u8): !SqliteSchema;
export fn validateSqliteSchema(allocator: std.mem.Allocator, schema: SqliteSchema): !std.ArrayListUnmanaged(Diagnostic);
export enum WarningKind {
    drop_table,
    drop_column,
    drop_schema,
    drop_enum,
    drop_enum_value,
    drop_sequence,
    drop_view,
    type_narrowing,
    not_null_without_default,
    table_recreation,
    unique_constraint_added
}

export class DataLossWarning {
    kind: WarningKind,
    target: &[]u8,
    message: []u8,
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export class PushSafetyReport {
    has_data_loss: bool,
    warnings: std.ArrayListUnmanaged(DataLossWarning),
    fn init(): PushSafetyReport;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn warningCount(): usize;
}

export fn analyzePushSafety(allocator: std.mem.Allocator, statements: &[]JsonStatement): !PushSafetyReport;
export fn sortStatementIndicesByPhase(allocator: std.mem.Allocator, statements: &[]JsonStatement): ![]usize;
export fn combineAlterTableSql(allocator: std.mem.Allocator, dialect: Dialect, sql_statements: &[]&[]u8): !std.ArrayListUnmanaged([]u8);
export class ParsedAlterTable {
    target: &[]u8,
    clause: &[]u8,
}

export fn parseAlterTablePrefix(sql: &[]u8): ParsedAlterTable?;
export fn optimizeAndGenerateSql(allocator: std.mem.Allocator, dialect: Dialect, statements: &[]JsonStatement, combine_alters: bool): !std.ArrayListUnmanaged([]u8);
export class StudioTlsConfig {
    enabled: bool,
    key_pem: &[]u8,
    cert_pem: &[]u8,
    common_name: &[]u8,
}

export class StudioServerConfig {
    dialect: Dialect,
    host: &[]u8,
    port: u16,
    verbose: bool,
    tls: StudioTlsConfig,
    fn defaultFor(dialect: Dialect): StudioServerConfig;
    fn studioUrl(allocator: std.mem.Allocator): ![]u8;
    fn gatewayUrl(allocator: std.mem.Allocator): ![]u8;
}

export enum StudioAction {
    init,
    query,
    proxy,
    schemas,
    tables,
    columns,
    rows,
    insert_row,
    update_row,
    delete_row,
    unknown
}

export enum SortDirection {
    asc,
    desc
}

export class StudioFilter {
    column: &[]u8,
    op: &[]u8,
    value: &[]u8,
}

export class StudioRowsQuery {
    dialect: Dialect,
    schema: &[]u8,
    table: &[]u8,
    limit: usize,
    offset: usize,
    order_by: (&[]u8)?,
    order_dir: SortDirection,
    filters: &[]StudioFilter,
}

export fn buildStudioSelectQuery(allocator: std.mem.Allocator, q: StudioRowsQuery): ![]u8;
export fn buildStudioCountQuery(allocator: std.mem.Allocator, q: StudioRowsQuery): ![]u8;
export fn buildStudioInsertQuery(allocator: std.mem.Allocator, dialect: Dialect, schema: &[]u8, table: &[]u8, values: &[]StringPair): ![]u8;
export fn buildStudioUpdateQuery(allocator: std.mem.Allocator, dialect: Dialect, schema: &[]u8, table: &[]u8, sets: &[]StringPair, pk_where: &[]StringPair): ![]u8;
export fn buildStudioDeleteQuery(allocator: std.mem.Allocator, dialect: Dialect, schema: &[]u8, table: &[]u8, pk_where: &[]StringPair): ![]u8;
export fn buildStudioPgInitJson(allocator: std.mem.Allocator, schema: PgSchema): ![]u8;
export fn buildStudioCorsHeaders(allocator: std.mem.Allocator, origin: &[]u8): ![]u8;
export fn buildStudioErrorJson(allocator: std.mem.Allocator, code: &[]u8, message: &[]u8): ![]u8;
export fn buildStudioOkJson(allocator: std.mem.Allocator, data_json: &[]u8): ![]u8;
export class StudioDispatchRequest {
    action: StudioAction,
    dialect: Dialect,
    schema: &[]u8,
    table: &[]u8,
    raw_sql: &[]u8,
    limit: usize,
    offset: usize,
    values: &[]StringPair,
    pk_where: &[]StringPair,
}

export class StudioDispatchPlan {
    ok: bool,
    sql_to_run: []u8,
    response_json: []u8,
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export fn dispatchStudioRequest(allocator: std.mem.Allocator, req: StudioDispatchRequest, pg_schema: PgSchema?): !StudioDispatchPlan;
export fn exportRowsToCsv(allocator: std.mem.Allocator, headers: &[]&[]u8, rows: &[]&[]&[]u8): ![]u8;
export enum Dialect {
    postgresql,
    mysql,
    sqlite,
    turso,
    singlestore,
    gel
}

export enum Driver {
    none,
    d1_http,
    expo,
    aws_data_api,
    pglite,
    durable_sqlite
}

export enum Prefix {
    index,
    timestamp,
    supabase,
    unix,
    none
}

export enum CasingType {
    none,
    camel_case,
    snake_case
}

export enum IntrospectCasing {
    camel,
    preserve
}

export enum SslMode {
    unset,
    disable,
    allow,
    prefer,
    require,
    verify_ca,
    verify_full,
    custom
}

export class SslOptions {
    mode: SslMode,
    pfx: &[]u8,
    key: &[]u8,
    passphrase: &[]u8,
    cert: &[]u8,
    ca: &[]u8,
    crl: &[]u8,
    ciphers: &[]u8,
    reject_unauthorized: bool,
}

export class DbCredentials {
    url: &[]u8,
    host: &[]u8,
    port: u16,
    user: &[]u8,
    password: &[]u8,
    database: &[]u8,
    auth_token: &[]u8,
    account_id: &[]u8,
    database_id: &[]u8,
    token: &[]u8,
    secret_arn: &[]u8,
    resource_arn: &[]u8,
    ssl: SslOptions,
    fn hasUrl(): bool;
    fn hasHostAndDb(): bool;
    fn hasD1Credentials(): bool;
    fn hasAwsDataApiCredentials(): bool;
}

export class MigrationsConfig {
    table: &[]u8,
    schema: &[]u8,
    prefix: Prefix,
}

export class RolesConfig {
    enabled: bool,
    provider: &[]u8,
    exclude: &[]&[]u8,
    include: &[]&[]u8,
    fn isRoleIncluded(role_name: &[]u8): bool;
}

export class EntitiesConfig {
    roles: RolesConfig,
}

export class IntrospectConfig {
    casing: IntrospectCasing,
}

export class Config {
    dialect: Dialect,
    driver: Driver,
    out: &[]u8,
    schema: &[]&[]u8,
    breakpoints: bool,
    tables_filter: &[]&[]u8,
    extensions_filters: &[]&[]u8,
    schema_filter: &[]&[]u8,
    verbose: bool,
    strict: bool,
    casing: CasingType,
    migrations: MigrationsConfig,
    introspect: IntrospectConfig,
    entities: EntitiesConfig,
    db_credentials: DbCredentials,
    fn defaultFor(dialect: Dialect): Config;
    fn effectiveOut(): &[]u8;
    fn effectiveMigrationsTable(): &[]u8;
    fn effectiveMigrationsSchema(): &[]u8;
}

export class JournalEntry {
    idx: usize,
    version: &[]u8,
    when: i64,
    tag: &[]u8,
    breakpoints: bool,
}

export class Journal {
    version: &[]u8,
    dialect: &[]u8,
    entries: std.ArrayListUnmanaged(JournalEntry),
    fn init(dialect: Dialect): Journal;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn addEntry(_: auto, allocator: std.mem.Allocator, entry: JournalEntry): !void;
    fn lastEntry(): JournalEntry?;
    fn nextIndex(): usize;
    fn findByTag(tag: &[]u8): JournalEntry?;
    fn popLast(_: auto): JournalEntry?;
}

export class MigrationMeta {
    prefix: &[]u8,
    suffix: &[]u8,
    tag: &[]u8,
    idx: usize,
    when: i64,
    hash: &[]u8,
    sql: &[]u8,
    breakpoints: bool,
}

export class StringPair {
    key: &[]u8,
    value: &[]u8,
}

export class SnapshotMeta {
    tables: std.ArrayListUnmanaged(StringPair),
    columns: std.ArrayListUnmanaged(StringPair),
    schemas: std.ArrayListUnmanaged(StringPair),
    fn init(): SnapshotMeta;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn putTable(_: auto, allocator: std.mem.Allocator, key: &[]u8, val: &[]u8): !void;
    fn putColumn(_: auto, allocator: std.mem.Allocator, key: &[]u8, val: &[]u8): !void;
    fn putSchema(_: auto, allocator: std.mem.Allocator, key: &[]u8, val: &[]u8): !void;
    fn getTable(key: &[]u8): (&[]u8)?;
    fn getColumn(key: &[]u8): (&[]u8)?;
    fn getSchema(key: &[]u8): (&[]u8)?;
}

export class SqlBuilder {
    buf: std.ArrayListUnmanaged(u8),
    fn init(): SqlBuilder;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn clear(_: auto);
    fn len(): usize;
    fn items(): &[]u8;
    fn append(_: auto, allocator: std.mem.Allocator, s: &[]u8): !void;
    fn appendByte(_: auto, allocator: std.mem.Allocator, b: u8): !void;
    fn appendInt(_: auto, allocator: std.mem.Allocator, v: i64): !void;
    fn appendUsize(_: auto, allocator: std.mem.Allocator, v: usize): !void;
    fn appendBool(_: auto, allocator: std.mem.Allocator, v: bool): !void;
    fn appendPgIdent(_: auto, allocator: std.mem.Allocator, ident: &[]u8): !void;
    fn appendPgQualified(_: auto, allocator: std.mem.Allocator, schema: &[]u8, name: &[]u8): !void;
    fn appendBacktickIdent(_: auto, allocator: std.mem.Allocator, ident: &[]u8): !void;
    fn appendDialectIdent(_: auto, allocator: std.mem.Allocator, dialect: Dialect, ident: &[]u8): !void;
    fn appendSqlString(_: auto, allocator: std.mem.Allocator, val: &[]u8): !void;
    fn appendJsonString(_: auto, allocator: std.mem.Allocator, val: &[]u8): !void;
    fn toOwnedSlice(_: auto, allocator: std.mem.Allocator): ![]u8;
}

export fn joinStatementsWithBreakpoints(allocator: std.mem.Allocator, statements: &[]&[]u8, breakpoints: bool): ![]u8;
export fn splitStatementsByBreakpoint(allocator: std.mem.Allocator, sql: &[]u8): !std.ArrayListUnmanaged([]const u8);
export fn asciiLower(c: u8): u8;
export fn asciiUpper(c: u8): u8;
export fn isAsciiAlpha(c: u8): bool;
export fn isAsciiDigit(c: u8): bool;
export fn isAsciiAlnum(c: u8): bool;
export fn isAsciiSpace(c: u8): bool;
export fn trimSpaces(s: &[]u8): &[]u8;
export fn eqlIgnoreCase(a: &[]u8, b: &[]u8): bool;
export fn startsWithIgnoreCase(haystack: &[]u8, prefix: &[]u8): bool;
export fn endsWithIgnoreCase(haystack: &[]u8, suffix: &[]u8): bool;
export fn containsIgnoreCase(haystack: &[]u8, needle: &[]u8): bool;
export fn toLowerAlloc(allocator: std.mem.Allocator, s: &[]u8): ![]u8;
export fn toUpperAlloc(allocator: std.mem.Allocator, s: &[]u8): ![]u8;
export fn toSnakeCase(allocator: std.mem.Allocator, input: &[]u8): ![]u8;
export fn toCamelCase(allocator: std.mem.Allocator, input: &[]u8): ![]u8;
export fn applyCasing(allocator: std.mem.Allocator, input: &[]u8, casing: CasingType): ![]u8;
export fn stripOuterQuotes(s: &[]u8): &[]u8;
export fn isValidJsIdentifier(s: &[]u8): bool;
export fn isJsReservedWord(s: &[]u8): bool;
export fn globMatch(pattern: &[]u8, text: &[]u8): bool;
export fn matchesTablesFilter(table_name: &[]u8, filters: &[]&[]u8): bool;
export fn matchesSchemaFilter(schema_name: &[]u8, schema_filter: &[]&[]u8): bool;
export fn isPostgisSystemTable(table_name: &[]u8): bool;
export fn getTablesFilterByExtensions(extensions: &[]&[]u8): &[]&[]u8;
export fn isSupabaseSystemRole(role: &[]u8): bool;
export fn isNeonSystemRole(role: &[]u8): bool;
export fn fnv1a64(data: &[]u8): u64;
export fn sha256Hex(data: &[]u8): [64]u8;
export fn generateUuidV4FromSeed(seed: u64): [36]u8;
export fn generateUuidV4Alloc(allocator: std.mem.Allocator, seed: u64): ![]u8;
export fn isValidUuid(s: &[]u8): bool;
export fn parseI64Or(s: &[]u8, fallback: i64): i64;
export fn parseU16Or(s: &[]u8, fallback: u16): u16;
export fn parseBoolOr(s: &[]u8, fallback: bool): bool;
export fn formatUtcTimestamp14(epoch_secs: i64): [14]u8;
export enum DiagnosticLevel {
    info,
    warning,
    err
}

export class Diagnostic {
    level: DiagnosticLevel,
    code: &[]u8,
    message: &[]u8,
}

export class WordRng {
    state: u64,
    fn init(seed: u64): WordRng;
    fn nextU64(_: auto): u64;
    fn nextIndex(_: auto, bound: usize): usize;
    fn randomAdjective(_: auto): &[]u8;
    fn randomHero(_: auto): &[]u8;
}

export class PreparedMigrationTag {
    prefix: []u8,
    suffix: []u8,
    tag: []u8,
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export class ParsedMigrationTag {
    prefix: &[]u8,
    suffix: &[]u8,
    index: usize?,
    valid: bool,
}

export fn totalTagCombinations(): usize;
export fn adjectiveAt(index: usize): &[]u8;
export fn heroAt(index: usize): &[]u8;
export fn generateWordTag(allocator: std.mem.Allocator, seed: u64): ![]u8;
export fn generateRandomTag(allocator: std.mem.Allocator, rng: &mut WordRng): ![]u8;
export fn formatIndexPrefix(allocator: std.mem.Allocator, idx: usize): ![]u8;
export fn formatMigrationPrefix(allocator: std.mem.Allocator, idx: usize, prefix_mode: Prefix, epoch_secs: i64): ![]u8;
export fn sanitizeMigrationName(allocator: std.mem.Allocator, name: &[]u8): ![]u8;
export fn prepareMigrationMetadata(allocator: std.mem.Allocator, idx: usize, prefix_mode: Prefix, custom_name: (&[]u8)?, epoch_secs: i64, seed: u64): !PreparedMigrationTag;
export fn parseMigrationTag(tag: &[]u8): ParsedMigrationTag;
export fn validateMigrationTag(tag: &[]u8): bool;
export fn isKnownAdjective(word: &[]u8): bool;
export fn isKnownHero(word: &[]u8): bool;
