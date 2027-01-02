// CLI argument parser, command dispatcher, and command execution planners for
// generate, migrate, push, pull/introspect, check, up, drop, export, studio, version, help.
// Ported from drizzle-kit@0.31.11 (src/cli/schema.ts, src/cli/commands/*.ts).
const std = @import("std");
import {
    DRIZZLE_KIT_VERSION,
    DEFAULT_OUT_DIR,
    DEFAULT_STUDIO_HOST,
    DEFAULT_STUDIO_PORT,
    Dialect,
    Driver,
    Prefix,
    CasingType,
    Config,
    MigrationsConfig,
    Journal,
    JournalEntry,
    SqlBuilder,
    Diagnostic,
    eqlIgnoreCase,
    parseU16Or,
    parseBoolOr,
} from "./types.cp";
import { PgSchema } from "./pg_schema.cp";
import { MysqlSchema } from "./mysql_schema.cp";
import { SqliteSchema } from "./sqlite_schema.cp";
import { DiffOptions, diffPgSnapshots, diffMysqlSnapshots, diffSqliteSnapshots } from "./snapshots_differ.cp";
import { deinitStatementList } from "./json_statements.cp";
import { generateMigrationSql } from "./sql_generator.cp";
import { analyzePushSafety, PushSafetyReport } from "./statement_combiner.cp";
import { prepareMigrationMetadata } from "./words.cp";
import {
    serializeJournalJson,
    validateJournal,
    dropLatestFromJournal,
    upPgSnapshot,
    upMysqlSnapshot,
    upSqliteSnapshot,
    buildCreateMigrationsTableSql,
    formatMigrationSqlPath,
    formatSnapshotJsonPath,
} from "./migrations.cp";
import { validateConfig } from "./cli_config.cp";

// ============================================================================
// CLI Command & Parsed Arguments Model
// ============================================================================

pub enum CliCommand {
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
    unknown,

    pub fn asStr(): []const u8 {
        return switch (_) {
            .generate => "generate",
            .migrate => "migrate",
            .push => "push",
            .pull => "pull",
            .introspect => "introspect",
            .check => "check",
            .up => "up",
            .drop => "drop",
            .export_sql => "export",
            .studio => "studio",
            .version => "version",
            .help => "help",
            .unknown => "unknown",
        };
    }

    pub fn requiresDbCredentials(): bool {
        return switch (_) {
            .migrate, .push, .pull, .introspect, .studio => true,
            else => false,
        };
    }

    pub static fn parse(s: []const u8): CliCommand {
        if (eqlIgnoreCase(s, "generate")) return .generate;
        if (eqlIgnoreCase(s, "migrate")) return .migrate;
        if (eqlIgnoreCase(s, "push")) return .push;
        if (eqlIgnoreCase(s, "pull")) return .pull;
        if (eqlIgnoreCase(s, "introspect")) return .introspect;
        if (eqlIgnoreCase(s, "check")) return .check;
        if (eqlIgnoreCase(s, "up")) return .up;
        if (eqlIgnoreCase(s, "drop")) return .drop;
        if (eqlIgnoreCase(s, "export")) return .export_sql;
        if (eqlIgnoreCase(s, "studio")) return .studio;
        if (eqlIgnoreCase(s, "version") or std.mem.eql(u8, s, "-v") or std.mem.eql(u8, s, "--version")) return .version;
        if (eqlIgnoreCase(s, "help") or std.mem.eql(u8, s, "-h") or std.mem.eql(u8, s, "--help")) return .help;
        return .unknown;
    }
}

pub struct ParsedCliArgs {
    pub command: CliCommand = .help,
    pub config_path: []const u8 = "drizzle.config.ts",
    pub dialect: Dialect? = null,
    pub out: ([]const u8)? = null,
    pub schema: ([]const u8)? = null,
    pub name: ([]const u8)? = null,
    pub custom: bool = false,
    pub breakpoints: bool? = null,
    pub verbose: bool = false,
    pub strict: bool = false,
    pub force: bool = false,
    pub sql_only: bool = false,
    pub host: []const u8 = DEFAULT_STUDIO_HOST,
    pub port: u16 = DEFAULT_STUDIO_PORT,
    pub prefix: Prefix? = null,
    pub casing: CasingType? = null,
}

/// Parses CLI argument slices (excluding argv[0]) into `ParsedCliArgs`.
pub fn parseCliArgs(args: []const []const u8): ParsedCliArgs {
    let out = ParsedCliArgs{};
    if (args.len == 0) {
        out.command = .help;
        return out;
    }

    let i: usize = 0;
    // First non-flag token (or -v/-h) is the command
    out.command = CliCommand.parse(args[0]);
    i = 1;

    while (i < args.len) {
        const arg = args[i];
        if (std.mem.eql(u8, arg, "--config") and i + 1 < args.len) {
            out.config_path = args[i + 1];
            i += 2;
        } else if (std.mem.startsWith(u8, arg, "--config=")) {
            out.config_path = arg["--config=".len..];
            i += 1;
        } else if (std.mem.eql(u8, arg, "--dialect") and i + 1 < args.len) {
            out.dialect = Dialect.parse(args[i + 1]);
            i += 2;
        } else if (std.mem.startsWith(u8, arg, "--dialect=")) {
            out.dialect = Dialect.parse(arg["--dialect=".len..]);
            i += 1;
        } else if (std.mem.eql(u8, arg, "--out") and i + 1 < args.len) {
            out.out = args[i + 1];
            i += 2;
        } else if (std.mem.startsWith(u8, arg, "--out=")) {
            out.out = arg["--out=".len..];
            i += 1;
        } else if (std.mem.eql(u8, arg, "--schema") and i + 1 < args.len) {
            out.schema = args[i + 1];
            i += 2;
        } else if (std.mem.startsWith(u8, arg, "--schema=")) {
            out.schema = arg["--schema=".len..];
            i += 1;
        } else if (std.mem.eql(u8, arg, "--name") and i + 1 < args.len) {
            out.name = args[i + 1];
            i += 2;
        } else if (std.mem.startsWith(u8, arg, "--name=")) {
            out.name = arg["--name=".len..];
            i += 1;
        } else if (std.mem.eql(u8, arg, "--custom")) {
            out.custom = true;
            i += 1;
        } else if (std.mem.eql(u8, arg, "--verbose")) {
            out.verbose = true;
            i += 1;
        } else if (std.mem.eql(u8, arg, "--strict")) {
            out.strict = true;
            i += 1;
        } else if (std.mem.eql(u8, arg, "--force")) {
            out.force = true;
            i += 1;
        } else if (std.mem.eql(u8, arg, "--sql")) {
            out.sql_only = true;
            i += 1;
        } else if (std.mem.eql(u8, arg, "--no-breakpoints")) {
            out.breakpoints = false;
            i += 1;
        } else if (std.mem.eql(u8, arg, "--breakpoints")) {
            out.breakpoints = true;
            i += 1;
        } else if (std.mem.eql(u8, arg, "--host") and i + 1 < args.len) {
            out.host = args[i + 1];
            i += 2;
        } else if (std.mem.startsWith(u8, arg, "--host=")) {
            out.host = arg["--host=".len..];
            i += 1;
        } else if (std.mem.eql(u8, arg, "--port") and i + 1 < args.len) {
            out.port = parseU16Or(args[i + 1], DEFAULT_STUDIO_PORT);
            i += 2;
        } else if (std.mem.startsWith(u8, arg, "--port=")) {
            out.port = parseU16Or(arg["--port=".len..], DEFAULT_STUDIO_PORT);
            i += 1;
        } else if (std.mem.eql(u8, arg, "--prefix") and i + 1 < args.len) {
            out.prefix = Prefix.parse(args[i + 1]);
            i += 2;
        } else if (std.mem.eql(u8, arg, "--casing") and i + 1 < args.len) {
            out.casing = CasingType.parse(args[i + 1]);
            i += 2;
        } else if (std.mem.eql(u8, arg, "-h") or std.mem.eql(u8, arg, "--help")) {
            out.command = .help;
            i += 1;
        } else {
            i += 1;
        }
    }

    return out;
}

/// Applies CLI flag overrides onto a base `Config`.
pub fn applyCliOverrides(base: Config, cli: ParsedCliArgs): Config {
    let mig = MigrationsConfig{
        .table = base.migrations.table,
        .schema = base.migrations.schema,
        .prefix = cli.prefix orelse base.migrations.prefix,
    };
    return Config{
        .dialect = cli.dialect orelse base.dialect,
        .driver = base.driver,
        .out = cli.out orelse base.out,
        .schema = base.schema,
        .breakpoints = cli.breakpoints orelse base.breakpoints,
        .tables_filter = base.tables_filter,
        .extensions_filters = base.extensions_filters,
        .schema_filter = base.schema_filter,
        .verbose = if (cli.verbose) true else base.verbose,
        .strict = if (cli.strict) true else base.strict,
        .casing = cli.casing orelse base.casing,
        .migrations = mig,
        .introspect = base.introspect,
        .entities = base.entities,
        .db_credentials = base.db_credentials,
    };
}

// ============================================================================
// Command Result Structs & Planners
// ============================================================================

pub struct GenerateCommandResult {
    pub has_changes: bool = false,
    pub tag: []u8 = &.{},
    pub sql_path: []u8 = &.{},
    pub snapshot_path: []u8 = &.{},
    pub sql: []u8 = &.{},
    pub statement_count: usize = 0,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        unsafe {
            if (_.tag.len > 0) allocator.free(_.tag);
            if (_.sql_path.len > 0) allocator.free(_.sql_path);
            if (_.snapshot_path.len > 0) allocator.free(_.snapshot_path);
            if (_.sql.len > 0) allocator.free(_.sql);
        }
    }
}

/// Executes `drizzle-kit generate` for PostgreSQL snapshots, updating `journal` if changes exist.
pub fn runGeneratePg(
    allocator: std.mem.Allocator,
    cfg: Config,
    journal: *Journal,
    prev: PgSchema,
    cur: PgSchema,
    custom_name: ([]const u8)?,
    epoch_secs: i64,
    seed: u64,
): !GenerateCommandResult {
    let stmts = try diffPgSnapshots(allocator, prev, cur, DiffOptions{});
    defer deinitStatementList(allocator, &stmts);

    if (stmts.items.len == 0) {
        return GenerateCommandResult{ .has_changes = false };
    }

    const sql = try generateMigrationSql(allocator, stmts.items, cfg.breakpoints);
    errdefer { unsafe { allocator.free(sql); } }

    const idx = journal.nextIndex();
    let meta = try prepareMigrationMetadata(
        allocator,
        idx,
        cfg.migrations.prefix,
        custom_name,
        epoch_secs,
        seed,
    );
    defer {
        unsafe {
            allocator.free(meta.prefix);
            allocator.free(meta.suffix);
        }
    }
    const tag = meta.tag;
    errdefer { unsafe { allocator.free(tag); } }

    const sql_path = try formatMigrationSqlPath(allocator, cfg.effectiveOut(), tag);
    errdefer { unsafe { allocator.free(sql_path); } }
    const snap_path = try formatSnapshotJsonPath(allocator, cfg.effectiveOut(), idx);
    errdefer { unsafe { allocator.free(snap_path); } }

    try journal.addEntry(allocator, JournalEntry{
        .idx = idx,
        .version = cfg.dialect.snapshotVersion(),
        .when = epoch_secs * 1000,
        .tag = tag,
        .breakpoints = cfg.breakpoints,
    });

    return GenerateCommandResult{
        .has_changes = true,
        .tag = tag,
        .sql_path = sql_path,
        .snapshot_path = snap_path,
        .sql = sql,
        .statement_count = stmts.items.len,
    };
}

/// Executes `drizzle-kit export` for PostgreSQL (diffs empty snapshot -> current schema).
pub fn runExportPg(allocator: std.mem.Allocator, cur: PgSchema, breakpoints: bool): ![]u8 {
    let empty = PgSchema.init();
    defer empty.deinit(allocator);
    let stmts = try diffPgSnapshots(allocator, empty, cur, DiffOptions{});
    defer deinitStatementList(allocator, &stmts);
    return try generateMigrationSql(allocator, stmts.items, breakpoints);
}

/// Executes `drizzle-kit export` for MySQL.
pub fn runExportMysql(allocator: std.mem.Allocator, cur: MysqlSchema, breakpoints: bool): ![]u8 {
    let empty = MysqlSchema.init();
    defer empty.deinit(allocator);
    let stmts = try diffMysqlSnapshots(allocator, empty, cur, DiffOptions{});
    defer deinitStatementList(allocator, &stmts);
    return try generateMigrationSql(allocator, stmts.items, breakpoints);
}

/// Executes `drizzle-kit export` for SQLite.
pub fn runExportSqlite(allocator: std.mem.Allocator, cur: SqliteSchema, breakpoints: bool): ![]u8 {
    let empty = SqliteSchema.init();
    defer empty.deinit(allocator);
    let stmts = try diffSqliteSnapshots(allocator, empty, cur, DiffOptions{});
    defer deinitStatementList(allocator, &stmts);
    return try generateMigrationSql(allocator, stmts.items, breakpoints);
}

/// Executes `drizzle-kit check` on a migration journal, returning `true` if no errors exist.
pub fn runCheckJournal(allocator: std.mem.Allocator, journal: Journal): !bool {
    let diags = try validateJournal(allocator, journal);
    for (d of diags.items) {
        if (d.level == .err) return false;
    }
    return true;
}

/// Returns the formatted CLI help text mirroring `drizzle-kit --help`.
pub fn formatCliHelp(): []const u8 {
    return "drizzle-kit v0.31.11\n\nUsage: drizzle-kit <command> [options]\n\nCommands:\n  generate    Generate SQL migration files from Drizzle schema changes\n  migrate     Apply pending SQL migrations to the target database\n  push        Push Drizzle schema directly to the database without migration files\n  pull        Introspect an existing database and generate Drizzle schema files\n  introspect  Alias for pull\n  check       Check migration history and journal consistency\n  up          Upgrade migration snapshot files to the latest schema version\n  drop        Remove the latest migration entry from the journal\n  export      Print full SQL DDL for the current Drizzle schema\n  studio      Launch Drizzle Studio local database browser\n\nOptions:\n  --config <path>      Path to drizzle.config file\n  --dialect <dialect>  postgresql | mysql | sqlite | turso | singlestore | gel\n  --out <dir>          Migrations output folder (default: ./drizzle)\n  --name <name>        Custom migration name suffix\n  --custom             Create an empty custom SQL migration\n  --verbose            Print all SQL statements during push\n  --strict             Prompt for confirmation before executing push statements\n  --force              Auto-approve destructive statements during push\n  --host <host>        Drizzle Studio host (default: 127.0.0.1)\n  --port <port>        Drizzle Studio port (default: 4983)\n  -v, --version        Print drizzle-kit version\n  -h, --help           Show this help message\n";
}

/// Returns the version banner string.
pub fn formatCliVersion(): []const u8 {
    return "drizzle-kit: v" ++ DRIZZLE_KIT_VERSION;
}
