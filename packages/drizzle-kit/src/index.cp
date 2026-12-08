// Source: npm/drizzle-kit@0.31.11 (https://github.com/drizzle-team/drizzle-orm, MIT) | Upstream LOC: 28291 -> CP LOC: 23289 (82.3%)
//
// Pure CP port of `drizzle-kit@0.31.11` — Drizzle ORM migration, snapshot diffing,
// SQL DDL generation, introspection, push safety, and Drizzle Studio toolkit.

export {
    PushResult,
    generateDrizzleJson,
    generateMigration,
    generateSQL,
    pushSchema,
    generateMySQLDrizzleJson,
    generateMySQLMigration,
    pushMySQLSchema,
    generateSQLiteDrizzleJson,
    generateSQLiteMigration,
    pushSQLiteSchema,
    generateSingleStoreDrizzleJson,
    generateSingleStoreMigration,
    pushSingleStoreSchema,
    startStudioPostgresServer,
    startStudioMySQLServer,
    startStudioSQLiteServer,
    startStudioSingleStoreServer,
} from "./api.cp";

export {
    CliCommand,
    ParsedCliArgs,
    parseCliArgs,
    applyCliOverrides,
    GenerateCommandResult,
    runGeneratePg,
    runExportPg,
    runExportMysql,
    runExportSqlite,
    runCheckJournal,
    formatCliHelp,
    formatCliVersion,
} from "./cli_commands.cp";

export {
    ParsedConnectionUrl,
    parseConnectionUrl,
    defineConfig,
    validateConfig,
    validateDbCredentials,
    parseConfigJson,
    configToJson,
} from "./cli_config.cp";

export {
    ANSI_RESET,
    ANSI_BOLD,
    ANSI_DIM,
    ANSI_RED,
    ANSI_GREEN,
    ANSI_YELLOW,
    ANSI_BLUE,
    ANSI_CYAN,
    styleText,
    SelectorChoiceKind,
    SelectorOption,
    RenameSelectorPrompt,
    renderBoxBanner,
    renderJournalTable,
    renderStatementsTree,
    renderDiagnostics,
} from "./cli_views.cp";

export {
    ResolvedDriver,
    ConnectionDescriptor,
    resolveDriver,
    resolveConnectionDescriptor,
    redactConnectionUrl,
    buildConnectionUrl,
} from "./connections.cp";

export {
    DrizzleTypeMapping,
    DRIZZLE_TYPE_MATRIX,
    lookupDrizzleType,
    generateDrizzleConfigTs,
} from "./drizzle_orm_compat.cp";

export {
    CloudProvider,
    detectCloudProviderFromUrl,
    supabaseConfig,
    neonConfig,
    vercelPostgresConfig,
    planetscaleConfig,
    tidbConfig,
    tursoConfig,
    cloudflareD1Config,
    pgliteConfig,
    awsDataApiConfig,
    localSqliteConfig,
    singleStoreCloudConfig,
    gelConfig,
} from "./drizzle_presets.cp";

export {
    PgExtensionInfo,
    KNOWN_PG_EXTENSIONS,
    lookupPgExtension,
    buildCreateExtensionSql,
    buildDropExtensionSql,
    VectorDistanceMetric,
    ParsedVectorType,
    parsePgVectorType,
    buildPgVectorHnswIndexSql,
    buildPgVectorIvfflatIndexSql,
    ParsedPostgisType,
    parsePostgisType,
} from "./extensions.cp";

export {
    DEFAULT_GEL_SCHEMA,
    GelColumn,
    GelIndex,
    GelPolicy,
    GelTable,
    GelSequence,
    GelRole,
    GelView,
    GelSchema,
    gelTypeToDrizzleBuilder,
    gelTypeToPgSqlType,
} from "./gel_schema.cp";

export {
    GEL_SCHEMAS_QUERY,
    buildGelTablesQuery,
    buildGelColumnsQuery,
    GelIntrospectColumnRow,
    buildGelSchemaFromRows,
    gelSchemaToTypeScript,
} from "./introspect_gel.cp";

export {
    buildMysqlTablesQuery,
    buildMysqlColumnsQuery,
    buildMysqlIndexesQuery,
    buildMysqlForeignKeysQuery,
    buildMysqlViewsQuery,
    MysqlIntrospectColumnRow,
    MysqlIntrospectFkRow,
    buildMysqlSchemaFromRows,
    mysqlTypeToDrizzleBuilder,
    mysqlSchemaToTypeScript,
} from "./introspect_mysql.cp";

export {
    buildPgTablesQuery,
    buildPgColumnsQuery,
    buildPgIndexesQuery,
    buildPgForeignKeysQuery,
    buildPgEnumsQuery,
    buildPgSequencesQuery,
    buildPgViewsQuery,
    buildPgPoliciesQuery,
    PgIntrospectColumnRow,
    PgIntrospectEnumRow,
    PgIntrospectFkRow,
    buildPgSchemaFromRows,
    pgTypeToDrizzleBuilder,
    pgSchemaToTypeScript,
    pgRelationsToTypeScript,
} from "./introspect_pg.cp";

export {
    buildSingleStoreTablesQuery,
    buildSingleStoreColumnsQuery,
    buildSingleStoreIndexesQuery,
    normalizeSingleStoreType,
    normalizeSingleStoreSchema,
    SingleStoreIntrospectColumnRow,
    buildSingleStoreSchemaFromRows,
    singleStoreTypeToDrizzleBuilder,
    singleStoreSchemaToTypeScript,
} from "./introspect_singlestore.cp";

export {
    SQLITE_TABLES_QUERY,
    SQLITE_VIEWS_QUERY,
    buildSqliteTableInfoQuery,
    buildSqliteIndexListQuery,
    buildSqliteForeignKeyListQuery,
    sqliteDdlHasAutoincrement,
    SqliteIntrospectColumnRow,
    SqliteIntrospectFkRow,
    buildSqliteSchemaFromRows,
    sqliteTypeToDrizzleBuilder,
    sqliteSchemaToTypeScript,
} from "./introspect_sqlite.cp";

export {
    DiffKind,
    DiffEntry,
    RenameCandidate,
    SetDiffResult,
    MapDiffResult,
    diffStringSets,
    diffKeyValueMaps,
    OrderedDiffItem,
    OrderedListDiff,
    diffOrderedList,
    computeLevenshtein,
    computeSimilarity,
    detectRenameCandidates,
    parseFlatJsonObject,
    diffFlatJsonObjects,
    formatMapDiffSummary,
    sliceContainsStr,
    findPairValue,
} from "./json_differ.cp";

export {
    JsonStatementKind,
    StmtColumnDef,
    StmtIndexCol,
    StmtForeignKeyDef,
    StmtUniqueDef,
    StmtCheckDef,
    StmtPkDef,
    JsonStatement,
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
    deinitStatementList,
} from "./json_statements.cp";

export {
    HistoryRecord,
    MigrationHistory,
} from "./migration_history.cp";

export {
    LintOptions,
    LintReport,
    lintMigrationStatements,
    lintRawMigrationSql,
} from "./migration_lint.cp";

export {
    PreparedMigrationBundle,
    PrepareOptions,
    preparePgMigrationBundle,
    prepareMysqlMigrationBundle,
    prepareSqliteMigrationBundle,
    prepareSingleStoreMigrationBundle,
    prepareCustomEmptyMigration,
} from "./migration_preparator.cp";

export {
    DEFAULT_PG_ADVISORY_LOCK_KEY,
    DEFAULT_MYSQL_LOCK_NAME,
    buildAcquireMigrationLockSql,
    buildReleaseMigrationLockSql,
    MigrationExecutionStep,
    MigrationExecutionPlan,
    buildMigrationExecutionPlan,
} from "./migration_runner.cp";

export {
    serializeJournalJson,
    parseJournalJson,
    validateJournal,
    computeMigrationHash,
    AppliedMigration,
    MigrationFile,
    MigrationPlan,
    planPendingMigrations,
    buildCreateMigrationsTableSql,
    buildInsertMigrationRecordSql,
    buildSelectLatestMigrationSql,
    UpgradeResult,
    upPgSnapshot,
    upMysqlSnapshot,
    upSqliteSnapshot,
    formatMigrationSqlPath,
    formatSnapshotJsonPath,
    formatJournalPath,
    dropLatestFromJournal,
} from "./migrations.cp";

export {
    MysqlTableOptions,
    ParsedMysqlCreateTable,
    parseMysqlCreateTableDdl,
} from "./mysql_ddl_parser.cp";

export {
    MYSQL_CORE_IMPORTS,
    isMysqlCoreImport,
    formatMysqlColumnTs,
    mysqlRelationsToTypeScript,
    mysqlSchemaToCpCode,
} from "./mysql_imports.cp";

export {
    MysqlGeneratedType,
    MysqlGeneratedColumn,
    MysqlColumn,
    MysqlIndex,
    MysqlForeignKey,
    MysqlPrimaryKey,
    MysqlUniqueConstraint,
    MysqlCheckConstraint,
    MysqlViewAlgorithm,
    MysqlSqlSecurity,
    MysqlView,
    MysqlTable,
    MysqlSchema,
} from "./mysql_schema.cp";

export {
    MysqlTypeCategory,
    ParsedMysqlType,
    parseMysqlType,
    normalizeMysqlType,
    classifyMysqlType,
    formatMysqlDefaultValue,
    mysqlUniqueName,
    mysqlFkName,
    squashMysqlIndex,
    squashMysqlForeignKey,
    normalizeMysqlSchema,
    validateMysqlSchema,
} from "./mysql_serializer.cp";

export {
    buildPgSchemasQuery,
    buildPgRolesQuery,
    buildPgExtensionsQuery,
    buildPgPrimaryKeysQuery,
    buildPgUniqueConstraintsQuery,
    buildPgCheckConstraintsQuery,
    buildPgMaterializedViewsQuery,
    buildPgRlsStatusQuery,
    buildPgIdentityColumnsQuery,
    buildPgGeneratedColumnsQuery,
    buildPgTriggersQuery,
} from "./pg_catalog_queries.cp";

export {
    parsePgIndexDef,
    parsePgCreateEnumDdl,
    parsePgCreateTableDdl,
} from "./pg_ddl_parser.cp";

export {
    PG_CORE_IMPORTS,
    isPgCoreImport,
    formatPgColumnTs,
    pgSchemaToCpCode,
} from "./pg_imports.cp";

export {
    PgPushFilterOptions,
    isPgInternalSchema,
    shouldIncludePgTable,
    shouldIncludePgRole,
    filterPgPushStatements,
    countFilteredPgPushStatements,
} from "./pg_push_filter.cp";

export {
    PgIdentityType,
    PgIdentity,
    PgGeneratedType,
    PgGeneratedColumn,
    PgColumn,
    PgNullsOrder,
    PgIndexColumn,
    PgIndex,
    PgForeignKey,
    PgPrimaryKey,
    PgUniqueConstraint,
    PgCheckConstraint,
    PgPolicyAs,
    PgPolicyFor,
    PgPolicy,
    PgTable,
    PgEnum,
    PgSequence,
    PgRole,
    PgViewWithOptions,
    PgView,
    PgSchema,
} from "./pg_schema.cp";

export {
    PgTypeCategory,
    ParsedPgType,
    parsePgType,
    normalizePgType,
    classifyPgType,
    isPgBuiltinType,
    isPgTypeChangeLossy,
    pgTypeChangeNeedsUsing,
    normalizePgDefault,
    formatPgDefaultValue,
    pgUniqueName,
    pgPkName,
    pgFkName,
    pgIndexName,
    squashPgIndex,
    squashPgForeignKey,
    squashPgUnique,
    squashPgSequence,
    squashPgPolicy,
    normalizePgSchema,
    validatePgSchema,
} from "./pg_serializer.cp";

export {
    PushHintSeverity,
    PushHint,
    PushPlan,
    TableRowCount,
    buildPgPushPlan,
    buildMysqlPushPlan,
    buildSqlitePushPlan,
    buildSingleStorePushPlan,
    buildTableRowCountQuery,
    buildTruncateTableSql,
} from "./push_utils.cp";

export {
    PgTableBuilder,
    MysqlTableBuilder,
    SqliteTableBuilder,
} from "./schema_builder.cp";

export {
    ImpactLevel,
    DiffReportStats,
    computeDiffReportStats,
    renderDiffMarkdownReport,
    topologicalSortPgTables,
} from "./schema_diff_report.cp";

export {
    SchemaSummary,
    computePgSchemaSummary,
    computeMysqlSchemaSummary,
    computeSqliteSchemaSummary,
    findPgTablesWithoutPrimaryKey,
    findPgUnindexedForeignKeys,
    pgSchemaToMermaidEr,
} from "./schema_stats.cp";

export {
    buildPgAuthSchemaTemplate,
    buildPgVectorRagSchemaTemplate,
    buildMysqlEcommerceSchemaTemplate,
    buildSqliteNotesSchemaTemplate,
} from "./schema_templates.cp";

export {
    CommonSnapshotHeader,
    SnapshotValidationResult,
    isSupportedSnapshotVersion,
    isOutdatedSnapshotVersion,
    latestSnapshotVersion,
    isBalancedJson,
    parseCommonSnapshotHeader,
    validateSnapshotJson,
    ChainValidationReport,
    validateSnapshotChain,
    validatePgForeignKeyReferences,
    validateMysqlForeignKeyReferences,
    validateSqliteForeignKeyReferences,
    validateSingleStoreSchema,
    validateGelSchema,
} from "./schema_validator.cp";

export {
    SingleStoreGeneratedType,
    SingleStoreGeneratedColumn,
    SingleStoreColumn,
    SingleStoreIndex,
    SingleStorePrimaryKey,
    SingleStoreUniqueConstraint,
    SingleStoreTable,
    SingleStoreSchema,
    isSingleStoreVectorType,
} from "./singlestore_schema.cp";

export {
    clonePgTable,
    clonePgSchema,
    pgTableEquals,
    pgSchemaEquals,
    cloneMysqlTable,
    cloneMysqlSchema,
    mysqlSchemaEquals,
    cloneSqliteTable,
    cloneSqliteSchema,
    sqliteSchemaEquals,
} from "./snapshot_clone.cp";

export {
    parsePgSnapshotJson,
    parseMysqlSnapshotJson,
    parseSqliteSnapshotJson,
    parseSingleStoreSnapshotJson,
} from "./snapshot_parser.cp";

export {
    JsonUpgradeOutput,
    upgradeSnapshotJsonAuto,
    countOutdatedSnapshots,
} from "./snapshot_upgrader.cp";

export {
    TableRenameHint,
    ColumnRenameHint,
    DiffOptions,
    diffPgSnapshots,
    diffMysqlSnapshots,
    diffSqliteSnapshots,
    diffSingleStoreSnapshots,
} from "./snapshots_differ.cp";

export {
    translatePgTypeToSqlite,
    translatePgTypeToMysql,
    translateSqliteTypeToPg,
    translateMysqlTypeToPg,
    translatePgSchemaToSqlite,
    translatePgSchemaToMysql,
    translateSqliteSchemaToPg,
    translateMysqlSchemaToPg,
    translateMysqlSchemaToSingleStore,
} from "./sql_dialect_translator.cp";

export {
    stripSqlComments,
    minifySql,
    validateSqlSyntaxBalance,
    countSqlStatements,
    indentSqlBlock,
} from "./sql_formatter.cp";

export {
    fromJson,
    generateMigrationSql,
    generateStatementSql,
    generatePgSql,
    generateMysqlSql,
    generateSqliteSql,
    generateSingleStoreSql,
} from "./sql_generator.cp";

export {
    SqlTokenKind,
    SqlToken,
    tokenizeSql,
    normalizeSqlDefinition,
    splitSqlStatements,
    DdlCategory,
    classifySqlStatement,
} from "./sql_parser.cp";

export {
    RollbackPlan,
    generateRollbackPlan,
} from "./sql_reverse_ddl.cp";

export {
    SqlValueKind,
    SqlValue,
    SeedColumnEntry,
    SeedRow,
    SeedBatch,
    generateInsertBatchSql,
    generateUpsertBatchSql,
    generateDeleteByIdsSql,
    generatePgCopyFromStdinSql,
    generateDeterministicPgSeedSql,
} from "./sql_seed_generator.cp";

export {
    parseSqliteCreateTableDdl,
    parseSqliteColumnClause,
    splitTopLevelCommas,
} from "./sqlite_ddl_parser.cp";

export {
    SQLITE_CORE_IMPORTS,
    isSqliteCoreImport,
    formatSqliteColumnTs,
    sqliteRelationsToTypeScript,
    sqliteSchemaToCpCode,
} from "./sqlite_imports.cp";

export {
    SqliteGeneratedType,
    SqliteGeneratedColumn,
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

export {
    SqliteAffinity,
    resolveSqliteAffinity,
    normalizeSqliteType,
    formatSqliteDefaultValue,
    sqliteRequiresTableRecreation,
    sqliteUniqueName,
    sqliteFkName,
    squashSqliteIndex,
    normalizeSqliteSchema,
    validateSqliteSchema,
} from "./sqlite_serializer.cp";

export {
    WarningKind,
    DataLossWarning,
    PushSafetyReport,
    analyzePushSafety,
    sortStatementIndicesByPhase,
    combineAlterTableSql,
    ParsedAlterTable,
    parseAlterTablePrefix,
    optimizeAndGenerateSql,
} from "./statement_combiner.cp";

export {
    StudioTlsConfig,
    StudioServerConfig,
    StudioAction,
    SortDirection,
    StudioFilter,
    StudioRowsQuery,
    buildStudioSelectQuery,
    buildStudioCountQuery,
    buildStudioInsertQuery,
    buildStudioUpdateQuery,
    buildStudioDeleteQuery,
    buildStudioPgInitJson,
} from "./studio.cp";

export {
    STUDIO_ALLOWED_ORIGIN,
    buildStudioCorsHeaders,
    buildStudioErrorJson,
    buildStudioOkJson,
    StudioDispatchRequest,
    StudioDispatchPlan,
    dispatchStudioRequest,
    exportRowsToCsv,
} from "./studio_protocol.cp";

export {
    DRIZZLE_KIT_VERSION,
    BREAKPOINT,
    ORIGIN_UUID,
    PG_SNAPSHOT_VERSION,
    MYSQL_SNAPSHOT_VERSION,
    SQLITE_SNAPSHOT_VERSION,
    SINGLESTORE_SNAPSHOT_VERSION,
    GEL_SNAPSHOT_VERSION,
    DEFAULT_OUT_DIR,
    DEFAULT_MIGRATIONS_TABLE,
    DEFAULT_MIGRATIONS_SCHEMA,
    DEFAULT_PG_SCHEMA,
    DEFAULT_STUDIO_HOST,
    DEFAULT_STUDIO_PORT,
    Dialect,
    Driver,
    Prefix,
    CasingType,
    IntrospectCasing,
    SslMode,
    SslOptions,
    DbCredentials,
    MigrationsConfig,
    RolesConfig,
    EntitiesConfig,
    IntrospectConfig,
    Config,
    JournalEntry,
    Journal,
    MigrationMeta,
    StringPair,
    SnapshotMeta,
    SqlBuilder,
    joinStatementsWithBreakpoints,
    splitStatementsByBreakpoint,
    asciiLower,
    asciiUpper,
    isAsciiAlpha,
    isAsciiDigit,
    isAsciiAlnum,
    isAsciiSpace,
    trimSpaces,
    eqlIgnoreCase,
    startsWithIgnoreCase,
    endsWithIgnoreCase,
    containsIgnoreCase,
    toLowerAlloc,
    toUpperAlloc,
    toSnakeCase,
    toCamelCase,
    applyCasing,
    stripOuterQuotes,
    isValidJsIdentifier,
    isJsReservedWord,
    globMatch,
    matchesTablesFilter,
    matchesSchemaFilter,
    POSTGIS_SYSTEM_TABLES,
    isPostgisSystemTable,
    getTablesFilterByExtensions,
    SUPABASE_SYSTEM_ROLES,
    isSupabaseSystemRole,
    NEON_SYSTEM_ROLES,
    isNeonSystemRole,
    fnv1a64,
    sha256Hex,
    generateUuidV4FromSeed,
    generateUuidV4Alloc,
    isValidUuid,
    parseI64Or,
    parseU16Or,
    parseBoolOr,
    formatUtcTimestamp14,
    DiagnosticLevel,
    Diagnostic,
} from "./types.cp";

export {
    ADJECTIVES,
    HEROES,
    WordRng,
    PreparedMigrationTag,
    ParsedMigrationTag,
    totalTagCombinations,
    adjectiveAt,
    heroAt,
    generateWordTag,
    generateRandomTag,
    formatIndexPrefix,
    formatMigrationPrefix,
    sanitizeMigrationName,
    prepareMigrationMetadata,
    parseMigrationTag,
    validateMigrationTag,
    isKnownAdjective,
    isKnownHero,
} from "./words.cp";
