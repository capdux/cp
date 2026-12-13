// Extended SQL database configuration, init script bundles, and CLI/DSN helpers (Postgres, MySQL, MariaDB).

const std = @import("std");
import {
    ContainerPort, WaitFor, ContainerRequest, CopyToContainer, ExecCommand,
} from "../../testcontainers/src/index.cp";
import { POSTGRES_IMAGE, POSTGRES_TAG, POSTGRES_PORT, MYSQL_IMAGE, MYSQL_TAG, MYSQL_PORT } from "./relational_db.cp";

pub struct SqlInitScript {
    filename: []u8 = [],
    sql_body: []u8 = [],

    pub static fn init(alloc: std.mem.Allocator, filename: []const u8, sql: []const u8): SqlInitScript! {
        const fn_dup = alloc.dupe(u8, filename)?;
        errdefer alloc.free(fn_dup);
        return SqlInitScript{
            filename: fn_dup,
            sql_body: alloc.dupe(u8, sql)?,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.filename.len > 0) alloc.free(_.filename);
        if (_.sql_body.len > 0) alloc.free(_.sql_body);
    }
}

/// PostgreSQL advanced builder with multiple init SQL scripts and custom `-c key=val` server flags.
pub struct PostgresAdvancedBuilder {
    tag: []const u8 = POSTGRES_TAG,
    db_name: []const u8 = "postgres",
    user: []const u8 = "postgres",
    password: []const u8 = "postgres",
    max_connections: u32 = 100,
    shared_buffers: []const u8 = "128MB",
    log_statement: []const u8 = "none",
    scripts: std.ArrayList(SqlInitScript) = std.ArrayList(SqlInitScript).empty,

    pub static fn init(): PostgresAdvancedBuilder { return PostgresAdvancedBuilder{}; }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        for (*s of _.scripts.items) s.deinit(alloc);
        _.scripts.deinit(alloc);
    }

    pub fn withTag(*_, tag: []const u8): *PostgresAdvancedBuilder { _.tag = tag; return _; }
    pub fn withDb(*_, db: []const u8, user: []const u8, pass: []const u8): *PostgresAdvancedBuilder {
        _.db_name = db;
        _.user = user;
        _.password = pass;
        return _;
    }
    pub fn withMaxConnections(*_, n: u32): *PostgresAdvancedBuilder { _.max_connections = n; return _; }
    pub fn withSharedBuffers(*_, sz: []const u8): *PostgresAdvancedBuilder { _.shared_buffers = sz; return _; }
    pub fn withLogStatement(*_, mode: []const u8): *PostgresAdvancedBuilder { _.log_statement = mode; return _; }

    pub fn addInitScript(*_, alloc: std.mem.Allocator, filename: []const u8, sql: []const u8): !void {
        _.scripts.append(alloc, SqlInitScript.init(alloc, filename, sql)?)?;
    }

    pub fn toRequest(alloc: std.mem.Allocator): ContainerRequest! {
        let req = ContainerRequest.init(alloc, POSTGRES_IMAGE, _.tag)?;
        errdefer req.deinit(alloc);
        req.addExposedPort(alloc, ContainerPort.tcp(POSTGRES_PORT))?;
        req.addEnvVar(alloc, "POSTGRES_DB", _.db_name)?;
        req.addEnvVar(alloc, "POSTGRES_USER", _.user)?;
        req.addEnvVar(alloc, "POSTGRES_PASSWORD", _.password)?;

        const mc = std.fmt.allocPrint(alloc, "max_connections={d}", .{_.max_connections})?;
        defer alloc.free(mc);
        req.addCmdArg(alloc, "-c")?;
        req.addCmdArg(alloc, mc)?;

        const sb = std.fmt.allocPrint(alloc, "shared_buffers={s}", .{_.shared_buffers})?;
        defer alloc.free(sb);
        req.addCmdArg(alloc, "-c")?;
        req.addCmdArg(alloc, sb)?;

        const ls = std.fmt.allocPrint(alloc, "log_statement={s}", .{_.log_statement})?;
        defer alloc.free(ls);
        req.addCmdArg(alloc, "-c")?;
        req.addCmdArg(alloc, ls)?;

        for (sc of _.scripts.items) {
            const target = std.fmt.allocPrint(alloc, "/docker-entrypoint-initdb.d/{s}", .{sc.filename})?;
            defer alloc.free(target);
            req.addCopyTo(alloc, CopyToContainer.fromData(alloc, sc.sql_body, target)?)?;
        }
        req.addWaitFor(alloc, WaitFor.messageOnStderr(alloc, "database system is ready to accept connections")?)?;
        return req;
    }

    pub fn buildPsqlExec(alloc: std.mem.Allocator, sql_query: []const u8): ExecCommand! {
        const argv: [7][]const u8 = ["psql", "-U", _.user, "-d", _.db_name, "-c", sql_query];
        return ExecCommand.init(alloc, &argv);
    }

    pub fn jdbcUrl(alloc: std.mem.Allocator, host: []const u8, mapped_port: u16): ([]u8)! {
        return std.fmt.allocPrint(alloc, "jdbc:postgresql://{s}:{d}/{s}", .{ host, mapped_port, _.db_name });
    }
}
