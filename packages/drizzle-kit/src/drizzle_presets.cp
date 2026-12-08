// Cloud Provider & Driver Presets for Drizzle-Kit Configuration.
// Encapsulates provider-specific defaults (Supabase, Neon, Vercel Postgres,
// PlanetScale, TiDB, Turso, Cloudflare D1, PGlite, AWS RDS Data API, SingleStore, Gel).
const std = @import("std");
import {
    DEFAULT_OUT_DIR,
    DEFAULT_PG_SCHEMA,
    Dialect,
    Driver,
    Prefix,
    SslMode,
    Config,
    DbCredentials,
    MigrationsConfig,
    RolesConfig,
    EntitiesConfig,
    SqlBuilder,
    containsIgnoreCase,
    startsWithIgnoreCase,
} from "./types.cp";

pub enum CloudProvider {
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
    local_generic,

    pub fn asStr(): []const u8 {
        return switch (_) {
            .supabase => "supabase",
            .neon => "neon",
            .vercel_postgres => "vercel-postgres",
            .planetscale => "planetscale",
            .tidb => "tidb",
            .turso => "turso",
            .cloudflare_d1 => "cloudflare-d1",
            .pglite => "pglite",
            .aws_data_api => "aws-data-api",
            .singlestore_cloud => "singlestore-cloud",
            .gel_cloud => "gel-cloud",
            .local_generic => "local",
        };
    }

    pub fn defaultDialect(): Dialect {
        return switch (_) {
            .supabase, .neon, .vercel_postgres, .pglite, .aws_data_api => .postgresql,
            .planetscale, .tidb => .mysql,
            .turso => .turso,
            .cloudflare_d1 => .sqlite,
            .singlestore_cloud => .singlestore,
            .gel_cloud => .gel,
            .local_generic => .postgresql,
        };
    }

    pub fn defaultDriver(): Driver {
        return switch (_) {
            .cloudflare_d1 => .d1_http,
            .pglite => .pglite,
            .aws_data_api => .aws_data_api,
            else => .none,
        };
    }

    pub fn recommendedPrefix(): Prefix {
        return switch (_) {
            .supabase => .supabase,
            else => .index,
        };
    }

    pub fn requiresTls(): bool {
        return switch (_) {
            .supabase, .neon, .vercel_postgres, .planetscale, .tidb, .turso, .cloudflare_d1, .aws_data_api, .singlestore_cloud, .gel_cloud => true,
            .pglite, .local_generic => false,
        };
    }
}

/// Detects the likely `CloudProvider` from a database connection URL.
pub fn detectCloudProviderFromUrl(url: []const u8): CloudProvider {
    if (containsIgnoreCase(url, "supabase.co") or containsIgnoreCase(url, "supabase.com") or containsIgnoreCase(url, "pooler.supabase")) {
        return .supabase;
    }
    if (containsIgnoreCase(url, "neon.tech")) return .neon;
    if (containsIgnoreCase(url, "vercel-storage.com")) return .vercel_postgres;
    if (containsIgnoreCase(url, "psdb.cloud") or containsIgnoreCase(url, "planetscale")) return .planetscale;
    if (containsIgnoreCase(url, "tidbcloud.com")) return .tidb;
    if (containsIgnoreCase(url, "turso.io") or startsWithIgnoreCase(url, "libsql://")) return .turso;
    if (containsIgnoreCase(url, "singlestore.com")) return .singlestore_cloud;
    if (startsWithIgnoreCase(url, "gel://") or startsWithIgnoreCase(url, "edgedb://")) return .gel_cloud;
    return .local_generic;
}

/// Creates a pre-configured `Config` tailored for Supabase PostgreSQL projects.
pub fn supabaseConfig(url: []const u8, out_dir: []const u8): Config {
    let cfg = Config.defaultFor(.postgresql);
    cfg.out = if (out_dir.len > 0) out_dir else "./supabase/migrations";
    cfg.migrations.prefix = .supabase;
    cfg.db_credentials.url = url;
    cfg.db_credentials.ssl.mode = .require;
    cfg.entities.roles = RolesConfig{
        .enabled = true,
        .provider = "supabase",
    };
    return cfg;
}

/// Creates a pre-configured `Config` tailored for Neon serverless PostgreSQL.
pub fn neonConfig(url: []const u8, out_dir: []const u8): Config {
    let cfg = Config.defaultFor(.postgresql);
    cfg.out = if (out_dir.len > 0) out_dir else DEFAULT_OUT_DIR;
    cfg.db_credentials.url = url;
    cfg.db_credentials.ssl.mode = .require;
    cfg.entities.roles = RolesConfig{
        .enabled = true,
        .provider = "neon",
    };
    return cfg;
}

/// Creates a pre-configured `Config` tailored for Vercel Postgres.
pub fn vercelPostgresConfig(url: []const u8, out_dir: []const u8): Config {
    let cfg = Config.defaultFor(.postgresql);
    cfg.out = if (out_dir.len > 0) out_dir else DEFAULT_OUT_DIR;
    cfg.db_credentials.url = url;
    cfg.db_credentials.ssl.mode = .require;
    return cfg;
}

/// Creates a pre-configured `Config` tailored for PlanetScale MySQL.
pub fn planetscaleConfig(url: []const u8, out_dir: []const u8): Config {
    let cfg = Config.defaultFor(.mysql);
    cfg.out = if (out_dir.len > 0) out_dir else DEFAULT_OUT_DIR;
    cfg.db_credentials.url = url;
    cfg.db_credentials.ssl.mode = .require;
    return cfg;
}

/// Creates a pre-configured `Config` tailored for TiDB Cloud MySQL.
pub fn tidbConfig(url: []const u8, out_dir: []const u8): Config {
    let cfg = Config.defaultFor(.mysql);
    cfg.out = if (out_dir.len > 0) out_dir else DEFAULT_OUT_DIR;
    cfg.db_credentials.url = url;
    cfg.db_credentials.ssl.mode = .verify_full;
    return cfg;
}

/// Creates a pre-configured `Config` tailored for Turso / libSQL.
pub fn tursoConfig(url: []const u8, auth_token: []const u8, out_dir: []const u8): Config {
    let cfg = Config.defaultFor(.turso);
    cfg.out = if (out_dir.len > 0) out_dir else DEFAULT_OUT_DIR;
    cfg.db_credentials.url = url;
    cfg.db_credentials.auth_token = auth_token;
    return cfg;
}

/// Creates a pre-configured `Config` tailored for Cloudflare D1 HTTP API.
pub fn cloudflareD1Config(account_id: []const u8, database_id: []const u8, token: []const u8, out_dir: []const u8): Config {
    let cfg = Config.defaultFor(.sqlite);
    cfg.driver = .d1_http;
    cfg.out = if (out_dir.len > 0) out_dir else DEFAULT_OUT_DIR;
    cfg.db_credentials.account_id = account_id;
    cfg.db_credentials.database_id = database_id;
    cfg.db_credentials.token = token;
    return cfg;
}

/// Creates a pre-configured `Config` tailored for PGlite embedded PostgreSQL.
pub fn pgliteConfig(data_dir: []const u8, out_dir: []const u8): Config {
    let cfg = Config.defaultFor(.postgresql);
    cfg.driver = .pglite;
    cfg.out = if (out_dir.len > 0) out_dir else DEFAULT_OUT_DIR;
    cfg.db_credentials.url = data_dir;
    return cfg;
}

/// Creates a pre-configured `Config` tailored for AWS Aurora RDS Data API.
pub fn awsDataApiConfig(database: []const u8, secret_arn: []const u8, resource_arn: []const u8, out_dir: []const u8): Config {
    let cfg = Config.defaultFor(.postgresql);
    cfg.driver = .aws_data_api;
    cfg.out = if (out_dir.len > 0) out_dir else DEFAULT_OUT_DIR;
    cfg.db_credentials.database = database;
    cfg.db_credentials.secret_arn = secret_arn;
    cfg.db_credentials.resource_arn = resource_arn;
    return cfg;
}

/// Creates a pre-configured `Config` tailored for local SQLite files.
pub fn localSqliteConfig(file_path: []const u8, out_dir: []const u8): Config {
    let cfg = Config.defaultFor(.sqlite);
    cfg.out = if (out_dir.len > 0) out_dir else DEFAULT_OUT_DIR;
    cfg.db_credentials.url = file_path;
    return cfg;
}

/// Creates a pre-configured `Config` tailored for SingleStore Cloud.
pub fn singleStoreCloudConfig(url: []const u8, out_dir: []const u8): Config {
    let cfg = Config.defaultFor(.singlestore);
    cfg.out = if (out_dir.len > 0) out_dir else DEFAULT_OUT_DIR;
    cfg.db_credentials.url = url;
    cfg.db_credentials.ssl.mode = .require;
    return cfg;
}

/// Creates a pre-configured `Config` tailored for Gel / EdgeDB.
pub fn gelConfig(out_dir: []const u8): Config {
    let cfg = Config.defaultFor(.gel);
    cfg.out = if (out_dir.len > 0) out_dir else DEFAULT_OUT_DIR;
    return cfg;
}
