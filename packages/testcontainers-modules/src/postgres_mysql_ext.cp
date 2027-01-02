// Extended SQL database configuration, init script bundles, and CLI/DSN helpers (Postgres, MySQL, MariaDB).

const std = @import("std");
import { OwnedBytes, ManagedVec } from "cap:col";
import {
    ContainerPort, WaitFor, ContainerRequest, CopyToContainer, ExecCommand,
} from "../../testcontainers/src/index.cp";
import { POSTGRES_IMAGE, POSTGRES_TAG, POSTGRES_PORT, MYSQL_IMAGE, MYSQL_TAG, MYSQL_PORT } from "./relational_db.cp";

pub struct SqlInitScript {
    filename: OwnedBytes = OwnedBytes.init(std.heap.page_allocator),
    sql_body: OwnedBytes = OwnedBytes.init(std.heap.page_allocator),

    pub static fn init(alloc: std.mem.Allocator, filename: []const u8, sql: []const u8): SqlInitScript! {
        let s = SqlInitScript{};
        errdefer s.deinit(alloc);
        s.filename = OwnedBytes.fromSlice(alloc, filename)?;
        s.sql_body = OwnedBytes.fromSlice(alloc, sql)?;
        return s;
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        * = alloc;
        _.filename.deinit();
        _.sql_body.deinit();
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
    scripts: ManagedVec<SqlInitScript> = ManagedVec<SqlInitScript>.init(std.heap.page_allocator),

    pub static fn init(): PostgresAdvancedBuilder { return PostgresAdvancedBuilder{}; }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        for (*s of _.scripts.items) s.deinit(alloc);
        _.scripts.deinit();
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
        if (_.scripts.buf.len == 0) _.scripts.alloc = alloc;
        _.scripts.push(SqlInitScript.init(alloc, filename, sql)?)?;
    }

    pub fn toRequest(alloc: std.mem.Allocator): ContainerRequest! {
        let req = ContainerRequest.init(alloc, POSTGRES_IMAGE, _.tag)?;
        errdefer req.deinit(alloc);
        req.addExposedPort(alloc, ContainerPort.tcp(POSTGRES_PORT))?;
        req.addEnvVar(alloc, "POSTGRES_DB", _.db_name)?;
        req.addEnvVar(alloc, "POSTGRES_USER", _.user)?;
        req.addEnvVar(alloc, "POSTGRES_PASSWORD", _.password)?;

        let tmp = OwnedBytes.init(alloc);
        tmp.appendFmt("max_connections={d}", .{_.max_connections})?;
        req.addCmdArg(alloc, "-c")?;
        req.addCmdArg(alloc, tmp.asSlice())?;

        tmp.clear();
        tmp.appendFmt("shared_buffers={s}", .{_.shared_buffers})?;
        req.addCmdArg(alloc, "-c")?;
        req.addCmdArg(alloc, tmp.asSlice())?;

        tmp.clear();
        tmp.appendFmt("log_statement={s}", .{_.log_statement})?;
        req.addCmdArg(alloc, "-c")?;
        req.addCmdArg(alloc, tmp.asSlice())?;

        for (i of 0.._.scripts.items.len) {
            const sc = &_.scripts.items[i];
            tmp.clear();
            tmp.appendFmt("/docker-entrypoint-initdb.d/{s}", .{sc.filename.asSlice()})?;
            req.addCopyTo(alloc, CopyToContainer.fromData(alloc, sc.sql_body.asSlice(), tmp.asSlice())?)?;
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
