// cap/test/testPkgDrizzleKit.cp — Comprehensive unit & integration tests for `drizzle-kit@0.31.11`
const std = @import("std");
import { expect } from "cap:test";
import {
    DRIZZLE_KIT_VERSION,
    BREAKPOINT,
    ORIGIN_UUID,
    Dialect,
    Driver,
    Prefix,
    CasingType,
    IntrospectCasing,
    SslMode,
    Config,
    Journal,
    JournalEntry,
    MigrationsConfig,
    StringPair,
    toSnakeCase,
    toCamelCase,
    globMatch,
    matchesTablesFilter,
    generateUuidV4FromSeed,
    isValidUuid,
    sha256Hex,
    joinStatementsWithBreakpoints,
    splitStatementsByBreakpoint,
    ADJECTIVES,
    HEROES,
    totalTagCombinations,
    generateWordTag,
    prepareMigrationMetadata,
    parseMigrationTag,
    validateMigrationTag,
    PgColumn,
    PgIndex,
    PgForeignKey,
    PgUniqueConstraint,
    PgCheckConstraint,
    PgPolicy,
    PgPolicyFor,
    PgTable,
    PgEnum,
    PgSequence,
    PgRole,
    PgView,
    PgSchema,
    MysqlColumn,
    MysqlIndex,
    MysqlTable,
    MysqlSchema,
    SqliteColumn,
    SqliteIndex,
    SqliteForeignKey,
    SqliteTable,
    SqliteSchema,
    SingleStoreColumn,
    SingleStoreTable,
    SingleStoreSchema,
    GelSchema,
    gelTypeToDrizzleBuilder,
    normalizePgType,
    pgFkName,
    pgUniqueName,
    validatePgSchema,
    normalizeMysqlType,
    resolveSqliteAffinity,
    normalizeSqliteType,
    sqliteRequiresTableRecreation,
    computeLevenshtein,
    computeSimilarity,
    detectRenameCandidates,
    DiffOptions,
    TableRenameHint,
    ColumnRenameHint,
    diffPgSnapshots,
    diffMysqlSnapshots,
    diffSqliteSnapshots,
    diffSingleStoreSnapshots,
    deinitStatementList,
    fromJson,
    generateMigrationSql,
    combineAlterTableSql,
    analyzePushSafety,
    buildPgTablesQuery,
    buildPgSchemaFromRows,
    PgIntrospectColumnRow,
    PgIntrospectEnumRow,
    PgIntrospectFkRow,
    pgSchemaToTypeScript,
    pgRelationsToTypeScript,
    mysqlSchemaToTypeScript,
    sqliteSchemaToTypeScript,
    serializeJournalJson,
    parseJournalJson,
    validateJournal,
    MigrationFile,
    AppliedMigration,
    planPendingMigrations,
    buildCreateMigrationsTableSql,
    upPgSnapshot,
    dropLatestFromJournal,
    parseConnectionUrl,
    defineConfig,
    validateConfig,
    parseConfigJson,
    parseCliArgs,
    CliCommand,
    runGeneratePg,
    runExportPg,
    formatCliVersion,
    StudioServerConfig,
    StudioRowsQuery,
    StudioFilter,
    StudioAction,
    buildStudioSelectQuery,
    buildStudioInsertQuery,
    generateDrizzleJson,
    generateMigration,
    generateSQL,
    pushSchema,
    generateSQLiteMigration,
    pushSQLiteSchema,
    startStudioPostgresServer,
    validateSnapshotJson,
    validateSnapshotChain,
    CommonSnapshotHeader,
    preparePgMigrationBundle,
    PrepareOptions,
    buildPgPushPlan,
    TableRowCount,
    parsePgVectorType,
    buildPgVectorHnswIndexSql,
    VectorDistanceMetric,
    parsePostgisType,
    redactConnectionUrl,
    resolveDriver,
    parsePgSnapshotJson,
    generateRollbackPlan,
    topologicalSortPgTables,
    renderDiffMarkdownReport,
    parseSqliteCreateTableDdl,
    parsePgIndexDef,
    parsePgCreateEnumDdl,
    parseMysqlCreateTableDdl,
    buildMigrationExecutionPlan,
    dispatchStudioRequest,
    StudioDispatchRequest,
    exportRowsToCsv,
    PgTableBuilder,
    upgradeSnapshotJsonAuto,
    lookupDrizzleType,
    generateDrizzleConfigTs,
    lintMigrationStatements,
    LintOptions,
    clonePgSchema,
    pgSchemaEquals,
    stripSqlComments,
    minifySql,
    validateSqlSyntaxBalance,
    MigrationHistory,
    detectCloudProviderFromUrl,
    supabaseConfig,
    tursoConfig,
    cloudflareD1Config,
    computePgSchemaSummary,
    pgSchemaToMermaidEr,
    SeedBatch,
    SeedRow,
    SqlValue,
    generateUpsertBatchSql,
    generateDeterministicPgSeedSql,
    translatePgSchemaToSqlite,
    translateSqliteSchemaToPg,
    buildPgAuthSchemaTemplate,
    buildPgVectorRagSchemaTemplate,
    buildMysqlEcommerceSchemaTemplate,
    buildSqliteNotesSchemaTemplate,
} from "drizzle-kit";

fn main(): !void {
    const allocator = std.heap.page_allocator;

    // 1. Core types, dialects, casing, glob filter, UUID, breakpoints
    {
        expect(std.mem.eql(u8, DRIZZLE_KIT_VERSION, "0.31.11"));
        expect(std.mem.eql(u8, BREAKPOINT, "--> statement-breakpoint\n"));
        expect(Dialect.parse("postgresql").? == .postgresql);
        expect(Dialect.parse("turso").? == .turso);
        expect(Dialect.parse("singlestore").? == .singlestore);
        expect(Dialect.parse("gel").? == .gel);
        expect(Dialect.postgresql.defaultPort() == 5432);
        expect(Dialect.mysql.defaultPort() == 3306);

        const snake = try toSnakeCase(allocator, "userProfileId");
        defer allocator.free(snake);
        expect(std.mem.eql(u8, snake, "user_profile_id"));

        const camel = try toCamelCase(allocator, "user_profile_id");
        defer allocator.free(camel);
        expect(std.mem.eql(u8, camel, "userProfileId"));

        expect(globMatch("app_*", "app_users"));
        expect(!globMatch("app_*", "sys_users"));
        expect(matchesTablesFilter("users", &.{ "*", "!spatial_ref_sys" }));
        expect(!matchesTablesFilter("spatial_ref_sys", &.{ "*", "!spatial_ref_sys" }));

        const uuid = generateUuidV4FromSeed(123456);
        expect(isValidUuid(&uuid));

        const joined = try joinStatementsWithBreakpoints(allocator, &.{ "CREATE TABLE a (id int)", "CREATE TABLE b (id int)" }, true);
        defer allocator.free(joined);
        expect(std.mem.indexOf(u8, joined, "--> statement-breakpoint") != null);

        let split = try splitStatementsByBreakpoint(allocator, joined);
        defer split.deinit(allocator);
        expect(split.items.len == 2);
    }

    // 2. Migration tag word generator (upstream 383 adjectives x 920 heroes)
    {
        expect(ADJECTIVES.len == 383);
        expect(HEROES.len == 920);
        expect(totalTagCombinations() == 383 * 920);

        const w1 = try generateWordTag(allocator, 42);
        defer allocator.free(w1);
        const w2 = try generateWordTag(allocator, 42);
        defer allocator.free(w2);
        expect(std.mem.eql(u8, w1, w2));
        expect(std.mem.indexOfScalar(u8, w1, '_') != null);

        let meta = try prepareMigrationMetadata(allocator, 3, .index, "init_users", 1700000000, 99);
        defer meta.deinit(allocator);
        expect(std.mem.eql(u8, meta.prefix, "0003"));
        expect(std.mem.eql(u8, meta.tag, "0003_init_users"));

        const parsed = parseMigrationTag(meta.tag);
        expect(parsed.valid);
        expect(parsed.index.? == 3);
        expect(validateMigrationTag(meta.tag));
    }

    // 3. PostgreSQL schema diffing, SQL DDL generation, and ALTER TABLE combining
    {
        let prev = PgSchema.init();
        defer prev.deinit(allocator);

        let cur = try buildPgAuthSchemaTemplate(allocator);
        defer cur.deinit(allocator);

        const norm_t = try normalizePgType(allocator, "int4");
        defer allocator.free(norm_t);
        expect(std.mem.eql(u8, norm_t, "integer"));

        const fk_n = try pgFkName(allocator, "posts", &.{"user_id"}, "users", &.{"id"});
        defer allocator.free(fk_n);
        expect(std.mem.eql(u8, fk_n, "posts_user_id_users_id_fk"));

        let v_diags = try validatePgSchema(allocator, cur);
        defer v_diags.deinit(allocator);
        expect(v_diags.items.len == 0);

        let stmts = try diffPgSnapshots(allocator, prev, cur, DiffOptions{});
        defer deinitStatementList(allocator, &stmts);
        expect(stmts.items.len >= 8);

        const sql = try generateMigrationSql(allocator, stmts.items, true);
        defer allocator.free(sql);
        expect(std.mem.indexOf(u8, sql, "CREATE TYPE \"public\".\"user_role\" AS ENUM") != null);
        expect(std.mem.indexOf(u8, sql, "CREATE TABLE \"public\".\"users\"") != null);
        expect(std.mem.indexOf(u8, sql, "ENABLE ROW LEVEL SECURITY") != null);
        expect(std.mem.indexOf(u8, sql, "CREATE POLICY \"users_self_select\"") != null);
        expect(std.mem.indexOf(u8, sql, "CREATE VIEW \"public\".\"active_users_view\"") != null);
        expect(validateSqlSyntaxBalance(sql));

        // Clone v1 -> mutate v2 (add column + alter column + add enum value + rename column)
        let v2 = try clonePgSchema(allocator, cur);
        defer v2.deinit(allocator);
        expect(pgSchemaEquals(cur, v2));

        try v2.enums.items[0].addValue(allocator, "superadmin");
        try v2.tables.items[0].addColumn(allocator, PgColumn.init("bio", "text"));

        let diff2 = try diffPgSnapshots(allocator, cur, v2, DiffOptions{});
        defer deinitStatementList(allocator, &diff2);
        expect(diff2.items.len == 2);

        const sql2 = try generateMigrationSql(allocator, diff2.items, true);
        defer allocator.free(sql2);
        expect(std.mem.indexOf(u8, sql2, "ALTER TYPE \"public\".\"user_role\" ADD VALUE 'superadmin';") != null);
        expect(std.mem.indexOf(u8, sql2, "ALTER TABLE \"public\".\"users\" ADD COLUMN \"bio\" text;") != null);

        // Compound ALTER TABLE combiner
        let combined = try combineAlterTableSql(allocator, .postgresql, &.{
            "ALTER TABLE \"public\".\"users\" ADD COLUMN \"a\" text;",
            "ALTER TABLE \"public\".\"users\" ADD COLUMN \"b\" integer;",
        });
        defer {
            for (s of combined.items) allocator.free(s);
            combined.deinit(allocator);
        }
        expect(combined.items.len == 1);
        expect(std.mem.indexOf(u8, combined.items[0], "ADD COLUMN \"a\" text, ADD COLUMN \"b\" integer;") != null);
    }

    // 4. MySQL type normalization, diffing, SQL DDL, and SHOW CREATE TABLE parser
    {
        const mt1 = try normalizeMysqlType(allocator, "int(11)");
        defer allocator.free(mt1);
        expect(std.mem.eql(u8, mt1, "int"));
        const mt2 = try normalizeMysqlType(allocator, "tinyint(1)");
        defer allocator.free(mt2);
        expect(std.mem.eql(u8, mt2, "boolean"));

        let empty_my = MysqlSchema.init();
        defer empty_my.deinit(allocator);
        let ecom = try buildMysqlEcommerceSchemaTemplate(allocator);
        defer ecom.deinit(allocator);

        let stmts = try diffMysqlSnapshots(allocator, empty_my, ecom, DiffOptions{});
        defer deinitStatementList(allocator, &stmts);
        const sql = try generateMigrationSql(allocator, stmts.items, true);
        defer allocator.free(sql);
        expect(std.mem.indexOf(u8, sql, "CREATE TABLE `customers`") != null);
        expect(std.mem.indexOf(u8, sql, "AUTO_INCREMENT") != null);

        let parsed_my = try parseMysqlCreateTableDdl(allocator, "CREATE TABLE `items` (`id` int(11) NOT NULL AUTO_INCREMENT, `title` varchar(120) NOT NULL, PRIMARY KEY (`id`)) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4;");
        defer parsed_my.deinit(allocator);
        expect(std.mem.eql(u8, parsed_my.table.name, "items"));
        expect(parsed_my.table.columns.items.len == 2);
        expect(std.mem.eql(u8, parsed_my.options.engine, "InnoDB"));
    }

    // 5. SQLite affinity, table recreation detection, 12-step SQL, and DDL parser
    {
        expect(resolveSqliteAffinity("INTEGER") == .integer);
        expect(resolveSqliteAffinity("VARCHAR(255)") == .text);
        expect(resolveSqliteAffinity("DOUBLE PRECISION") == .real);
        expect(resolveSqliteAffinity("BLOB") == .blob);

        let sq1 = try buildSqliteNotesSchemaTemplate(allocator);
        defer sq1.deinit(allocator);
        let sq2 = try buildSqliteNotesSchemaTemplate(allocator);
        defer sq2.deinit(allocator);

        // Alter column type on `notes.pinned` from integer -> text triggers table recreation
        sq2.tables.items[1].columns.items[4].col_type = "text";
        expect(sqliteRequiresTableRecreation(sq1.tables.items[1], sq2.tables.items[1]));

        let sq_sqls = try generateSQLiteMigration(allocator, sq1, sq2);
        defer {
            for (s of sq_sqls.items) allocator.free(s);
            sq_sqls.deinit(allocator);
        }
        expect(sq_sqls.items.len >= 6);
        expect(std.mem.eql(u8, sq_sqls.items[0], "PRAGMA foreign_keys=OFF;"));
        expect(std.mem.indexOf(u8, sq_sqls.items[1], "CREATE TABLE `__new_notes`") != null);

        let parsed_sq = try parseSqliteCreateTableDdl(allocator, "CREATE TABLE `tasks` (`id` integer PRIMARY KEY AUTOINCREMENT NOT NULL, `title` text NOT NULL DEFAULT 'untitled');");
        defer parsed_sq.deinit(allocator);
        expect(std.mem.eql(u8, parsed_sq.name, "tasks"));
        expect(parsed_sq.columns.items.len == 2);
        expect(parsed_sq.columns.items[0].autoincrement);
    }

    // 6. Introspection codegen, migration journal, snapshot round-trip & upgraders
    {
        let auth = try buildPgAuthSchemaTemplate(allocator);
        defer auth.deinit(allocator);

        const ts_code = try pgSchemaToTypeScript(allocator, auth, .camel);
        defer allocator.free(ts_code);
        expect(std.mem.indexOf(u8, ts_code, "from \"drizzle-orm/pg-core\"") != null);
        expect(std.mem.indexOf(u8, ts_code, "export const users = pgTable(\"users\"") != null);

        const rel_code = try pgRelationsToTypeScript(allocator, auth, .camel);
        defer allocator.free(rel_code);
        expect(std.mem.indexOf(u8, rel_code, "sessionsRelations = relations(sessions") != null);

        // Journal round-trip & validation
        let jrn = Journal.init(.postgresql);
        defer jrn.deinit(allocator);
        try jrn.addEntry(allocator, JournalEntry{ .idx = 0, .version = "7", .when = 1700000000000, .tag = "0000_init", .breakpoints = true });
        try jrn.addEntry(allocator, JournalEntry{ .idx = 1, .version = "7", .when = 1700000005000, .tag = "0001_add_bio", .breakpoints = true });

        const j_json = try serializeJournalJson(allocator, jrn);
        defer allocator.free(j_json);
        let j_parsed = try parseJournalJson(allocator, j_json);
        defer j_parsed.deinit(allocator);
        expect(j_parsed.entries.items.len == 2);
        expect(std.mem.eql(u8, j_parsed.entries.items[1].tag, "0001_add_bio"));

        let j_diags = try validateJournal(allocator, j_parsed);
        defer j_diags.deinit(allocator);
        expect(j_diags.items.len == 0);

        const dropped = dropLatestFromJournal(&j_parsed);
        expect(dropped != null and std.mem.eql(u8, dropped.?.tag, "0001_add_bio"));

        // Snapshot JSON round-trip & validation
        const snap_json = try generateDrizzleJson(allocator, auth, ORIGIN_UUID, .none);
        defer allocator.free(snap_json);
        let val_res = try validateSnapshotJson(allocator, snap_json);
        defer val_res.deinit(allocator);
        expect(val_res.valid);

        let reparsed_pg = try parsePgSnapshotJson(allocator, snap_json);
        defer reparsed_pg.deinit(allocator);
        expect(reparsed_pg.tables.items.len == 3);
        expect(reparsed_pg.enums.items.len == 1);

        // Snapshot v5 -> v7 upgrader
        let old_pg = PgSchema.init();
        defer old_pg.deinit(allocator);
        old_pg.version = "5";
        const up_res = upPgSnapshot(&old_pg);
        expect(up_res.upgraded);
        expect(std.mem.eql(u8, old_pg.version, "7"));
    }

    // 7. CLI config, CLI commands, presets, Studio, programmatic API, extensions, rollback, lint, seed, translator
    {
        const parsed_url = parseConnectionUrl("postgresql://alice:s3cr3t@db.neon.tech:5432/prod?sslmode=require");
        expect(parsed_url.valid);
        expect(std.mem.eql(u8, parsed_url.user, "alice"));
        expect(std.mem.eql(u8, parsed_url.host, "db.neon.tech"));
        expect(parsed_url.port == 5432);
        expect(parsed_url.ssl_mode == .require);

        const redacted = try redactConnectionUrl(allocator, "postgresql://alice:s3cr3t@db.neon.tech:5432/prod");
        defer allocator.free(redacted);
        expect(std.mem.indexOf(u8, redacted, "s3cr3t") == null);
        expect(std.mem.indexOf(u8, redacted, "****") != null);

        expect(detectCloudProviderFromUrl("postgres://x:y@aws-0-us-east-1.pooler.supabase.com:6543/postgres") == .supabase);
        const supa = supabaseConfig("postgres://localhost/db", "");
        expect(supa.migrations.prefix == .supabase);

        const cli = parseCliArgs(&.{ "generate", "--dialect", "postgresql", "--name", "add_posts", "--verbose" });
        expect(cli.command == .generate);
        expect(cli.dialect.? == .postgresql);
        expect(cli.verbose);

        // Studio CRUD & CSV export
        const sel_sql = try buildStudioSelectQuery(allocator, StudioRowsQuery{
            .dialect = .postgresql,
            .schema = "public",
            .table = "users",
            .limit = 25,
            .offset = 50,
            .order_by = "created_at",
            .filters = &.{StudioFilter{ .column = "is_active", .op = "=", .value = "true" }},
        });
        defer allocator.free(sel_sql);
        expect(std.mem.indexOf(u8, sel_sql, "LIMIT 25 OFFSET 50") != null);

        const csv = try exportRowsToCsv(allocator, &.{ "id", "name" }, &.{ &.{ "1", "Alice, Jr." } });
        defer allocator.free(csv);
        expect(std.mem.indexOf(u8, csv, "\"Alice, Jr.\"") != null);

        // pgvector & PostGIS extensions
        const vec = parsePgVectorType("vector(1536)");
        expect(vec.valid and vec.dimensions == 1536);
        const hnsw_sql = try buildPgVectorHnswIndexSql(allocator, "public", "chunks", "chunks_emb_idx", "embedding", .cosine, 16, 64);
        defer allocator.free(hnsw_sql);
        expect(std.mem.indexOf(u8, hnsw_sql, "USING hnsw (\"embedding\" vector_cosine_ops)") != null);
        const pgis = parsePostgisType("geometry(Point,4326)");
        expect(pgis.valid and pgis.srid == 4326);

        // Programmatic pushSchema, rollback DDL, linter, topological sort, Mermaid ER, seed, translator
        let empty_pg = PgSchema.init();
        defer empty_pg.deinit(allocator);
        let rag = try buildPgVectorRagSchemaTemplate(allocator);
        defer rag.deinit(allocator);

        let push_res = try pushSchema(allocator, rag, empty_pg);
        defer push_res.deinit(allocator);
        expect(push_res.has_data_loss);
        expect(push_res.warningCount() >= 3);

        let fwd_stmts = try diffPgSnapshots(allocator, empty_pg, rag, DiffOptions{});
        defer deinitStatementList(allocator, &fwd_stmts);
        let rb = try generateRollbackPlan(allocator, fwd_stmts.items);
        defer rb.deinit(allocator);
        expect(rb.fully_reversible);
        expect(rb.down_statements.items.len == fwd_stmts.items.len);

        let lint_rep = try lintMigrationStatements(allocator, fwd_stmts.items, LintOptions{ .require_concurrent_indexes = true });
        defer lint_rep.deinit(allocator);
        expect(lint_rep.warning_count >= 1);

        let topo = try topologicalSortPgTables(allocator, rag);
        defer topo.deinit(allocator);
        expect(topo.items.len == 3);
        expect(std.mem.eql(u8, topo.items[0], "organizations"));
        expect(std.mem.eql(u8, topo.items[1], "documents"));
        expect(std.mem.eql(u8, topo.items[2], "document_chunks"));

        const mermaid = try pgSchemaToMermaidEr(allocator, rag);
        defer allocator.free(mermaid);
        expect(std.mem.indexOf(u8, mermaid, "erDiagram") != null);
        expect(std.mem.indexOf(u8, mermaid, "organizations ||--o{ documents") != null);

        const seed_sql = try generateDeterministicPgSeedSql(allocator, rag.tables.items[0], 2, 777);
        defer allocator.free(seed_sql);
        expect(std.mem.indexOf(u8, seed_sql, "INSERT INTO \"public\".\"organizations\"") != null);

        let translated_sq = try translatePgSchemaToSqlite(allocator, rag);
        defer translated_sq.deinit(allocator);
        expect(translated_sq.tables.items.len == 3);

        let back_pg = try translateSqliteSchemaToPg(allocator, translated_sq);
        defer back_pg.deinit(allocator);
        expect(back_pg.tables.items.len == 3);

        expect(lookupDrizzleType(.postgresql, "jsonb") != null);
        expect(std.mem.eql(u8, gelTypeToDrizzleBuilder("std::uuid"), "uuid"));
    }
}
