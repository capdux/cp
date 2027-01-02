// Extended Meilisearch, SurrealDB, MongoDB, and MSSQL helper configurations.

const std = @import("std");
import { OwnedBytes } from "cap:col";
import {
    ContainerPort, WaitFor, HttpWaitStrategy, ContainerRequest, ExecCommand,
} from "../../testcontainers/src/index.cp";
import { MEILISEARCH_IMAGE, MEILISEARCH_TAG, MEILISEARCH_PORT } from "./analytics_search.cp";
import { SURREALDB_IMAGE, SURREALDB_TAG, SURREALDB_PORT } from "./nosql_kv.cp";

pub enum MeiliLogLevel: u8 {
    Off,
    Error,
    Warn,
    Info,
    Debug,
    Trace,

    pub fn asStr(): []const u8 {
        return switch (_) {
            .Off => "OFF",
            .Error => "ERROR",
            .Warn => "WARN",
            .Info => "INFO",
            .Debug => "DEBUG",
            .Trace => "TRACE",
        };
    }
}

/// Detailed Meilisearch container configuration (src/meilisearch/mod.rs).
pub struct MeilisearchBuilder {
    tag: []const u8 = MEILISEARCH_TAG,
    master_key: ([]const u8)? = null,
    env_mode: []const u8 = "development",
    log_level: MeiliLogLevel = .Info,
    http_payload_size_limit: u64 = 100 * 1024 * 1024,
    no_analytics: bool = true,
    dump_dir: ([]const u8)? = null,

    pub static fn init(): MeilisearchBuilder { return MeilisearchBuilder{}; }
    pub fn withMasterKey(*_, key: []const u8): *MeilisearchBuilder { _.master_key = key; return _; }
    pub fn withLogLevel(*_, lvl: MeiliLogLevel): *MeilisearchBuilder { _.log_level = lvl; return _; }
    pub fn withPayloadSizeLimit(*_, bytes: u64): *MeilisearchBuilder { _.http_payload_size_limit = bytes; return _; }
    pub fn withDumpDir(*_, dir: []const u8): *MeilisearchBuilder { _.dump_dir = dir; return _; }

    pub fn toRequest(alloc: std.mem.Allocator): ContainerRequest! {
        let req = ContainerRequest.init(alloc, MEILISEARCH_IMAGE, _.tag)?;
        errdefer req.deinit(alloc);
        req.addExposedPort(alloc, ContainerPort.tcp(MEILISEARCH_PORT))?;
        req.addEnvVar(alloc, "MEILI_ENV", _.env_mode)?;
        req.addEnvVar(alloc, "MEILI_LOG_LEVEL", _.log_level.asStr())?;
        let psl = OwnedBytes.init(alloc);
        psl.appendFmt("{d}", .{_.http_payload_size_limit})?;
        req.addEnvVar(alloc, "MEILI_HTTP_PAYLOAD_SIZE_LIMIT", psl.asSlice())?;
        if (mk := _.master_key) req.addEnvVar(alloc, "MEILI_MASTER_KEY", mk)?;
        if (_.no_analytics) req.addEnvVar(alloc, "MEILI_NO_ANALYTICS", "true")?;
        if (dd := _.dump_dir) req.addEnvVar(alloc, "MEILI_DUMP_DIR", dd)?;
        let hw = HttpWaitStrategy.init(alloc, "/health")?;
        * = hw.withPort(ContainerPort.tcp(MEILISEARCH_PORT)).withExpectedStatusCode(200);
        req.addWaitFor(alloc, WaitFor.httpStrategy(hw))?;
        return req;
    }
}

/// SurrealDB log level and WebSocket/HTTP endpoint builder.
pub enum SurrealLogLevel: u8 {
    None,
    Error,
    Warn,
    Info,
    Debug,
    Trace,

    pub fn asStr(): []const u8 {
        return switch (_) {
            .None => "none",
            .Error => "error",
            .Warn => "warn",
            .Info => "info",
            .Debug => "debug",
            .Trace => "trace",
        };
    }
}

pub struct SurrealDbBuilder {
    tag: []const u8 = SURREALDB_TAG,
    user: []const u8 = "root",
    pass: []const u8 = "root",
    log_level: SurrealLogLevel = .Info,
    strict: bool = false,
    allow_all_caps: bool = false,
    storage_backend: []const u8 = "memory",

    pub static fn init(): SurrealDbBuilder { return SurrealDbBuilder{}; }
    pub fn withLogLevel(*_, lvl: SurrealLogLevel): *SurrealDbBuilder { _.log_level = lvl; return _; }
    pub fn withStrict(*_, s: bool): *SurrealDbBuilder { _.strict = s; return _; }
    pub fn withAllowAllCaps(*_, allow: bool): *SurrealDbBuilder { _.allow_all_caps = allow; return _; }

    pub fn toRequest(alloc: std.mem.Allocator): ContainerRequest! {
        let req = ContainerRequest.init(alloc, SURREALDB_IMAGE, _.tag)?;
        errdefer req.deinit(alloc);
        req.addExposedPort(alloc, ContainerPort.tcp(SURREALDB_PORT))?;
        req.addCmdArg(alloc, "start")?;
        req.addCmdArg(alloc, "--user")?;
        req.addCmdArg(alloc, _.user)?;
        req.addCmdArg(alloc, "--pass")?;
        req.addCmdArg(alloc, _.pass)?;
        req.addCmdArg(alloc, "--log")?;
        req.addCmdArg(alloc, _.log_level.asStr())?;
        if (_.strict) req.addCmdArg(alloc, "--strict")?;
        if (_.allow_all_caps) req.addCmdArg(alloc, "--allow-all")?;
        req.addCmdArg(alloc, _.storage_backend)?;
        req.addWaitFor(alloc, WaitFor.messageOnStderr(alloc, "Started web server on")?)?;
        return req;
    }

    pub static fn wsEndpoint(alloc: std.mem.Allocator, host: []const u8, mapped_port: u16): ([]u8)! {
        return std.fmt.allocPrint(alloc, "ws://{s}:{d}/rpc", .{ host, mapped_port });
    }
}

/// Build a MongoDB `mongosh --eval "rs.initiate()"` exec command for single-node replica set init.
pub fn buildMongoReplicaSetInitExec(alloc: std.mem.Allocator): ExecCommand! {
    const argv: [3][]const u8 = ["mongosh", "--eval", "rs.initiate()"];
    return ExecCommand.init(alloc, &argv);
}

/// Format an ADO.NET / SQL Server connection string for `MssqlServer`.
pub fn formatMssqlConnectionString(alloc: std.mem.Allocator, host: []const u8, port: u16, user: []const u8, pass: []const u8, db: []const u8): ([]u8)! {
    return std.fmt.allocPrint(
        alloc,
        "Server={s},{d};Database={s};User Id={s};Password={s};TrustServerCertificate=True;",
        .{ host, port, db, user, pass },
    );
}
