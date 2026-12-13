// SQL administration command builders and DSN/connection string formatters for relational DB modules.

const std = @import("std");
import { ExecCommand } from "../../testcontainers/src/index.cp";

/// Generates SQL & CLI admin commands for PostgreSQL containers.
pub struct PostgresAdmin {
    pub static fn createDatabaseExec(alloc: std.mem.Allocator, user: []const u8, db_name: []const u8): ExecCommand! {
        const sql = std.fmt.allocPrint(alloc, "CREATE DATABASE \"{s}\";", .{db_name})?;
        defer alloc.free(sql);
        const argv: [5][]const u8 = ["psql", "-U", user, "-c", sql];
        return ExecCommand.init(alloc, &argv);
    }

    pub static fn dropDatabaseExec(alloc: std.mem.Allocator, user: []const u8, db_name: []const u8): ExecCommand! {
        const sql = std.fmt.allocPrint(alloc, "DROP DATABASE IF EXISTS \"{s}\";", .{db_name})?;
        defer alloc.free(sql);
        const argv: [5][]const u8 = ["psql", "-U", user, "-c", sql];
        return ExecCommand.init(alloc, &argv);
    }

    pub static fn createRoleExec(alloc: std.mem.Allocator, admin_user: []const u8, role: []const u8, pass: []const u8): ExecCommand! {
        const sql = std.fmt.allocPrint(alloc, "CREATE ROLE \"{s}\" WITH LOGIN PASSWORD '{s}';", .{ role, pass })?;
        defer alloc.free(sql);
        const argv: [5][]const u8 = ["psql", "-U", admin_user, "-c", sql];
        return ExecCommand.init(alloc, &argv);
    }

    pub static fn grantAllExec(alloc: std.mem.Allocator, admin_user: []const u8, db_name: []const u8, role: []const u8): ExecCommand! {
        const sql = std.fmt.allocPrint(alloc, "GRANT ALL PRIVILEGES ON DATABASE \"{s}\" TO \"{s}\";", .{ db_name, role })?;
        defer alloc.free(sql);
        const argv: [5][]const u8 = ["psql", "-U", admin_user, "-c", sql];
        return ExecCommand.init(alloc, &argv);
    }

    pub static fn pgIsReadyExec(alloc: std.mem.Allocator, user: []const u8, db: []const u8): ExecCommand! {
        const argv: [5][]const u8 = ["pg_isready", "-U", user, "-d", db];
        return ExecCommand.init(alloc, &argv);
    }

    pub static fn libpqDsn(alloc: std.mem.Allocator, host: []const u8, port: u16, user: []const u8, pass: []const u8, db: []const u8, sslmode: []const u8): ([]u8)! {
        return std.fmt.allocPrint(
            alloc,
            "host={s} port={d} user={s} password={s} dbname={s} sslmode={s}",
            .{ host, port, user, pass, db, if (sslmode.len > 0) sslmode else "disable" },
        );
    }
}

/// Generates SQL & CLI admin commands for MySQL and MariaDB containers.
pub struct MysqlAdmin {
    pub static fn execSql(alloc: std.mem.Allocator, user: []const u8, pass: []const u8, sql: []const u8): ExecCommand! {
        let cmd = ExecCommand{};
        errdefer cmd.deinit(alloc);
        cmd.cmd.append(alloc, alloc.dupe(u8, "mysql")?)?;
        cmd.cmd.append(alloc, alloc.dupe(u8, "-u")?)?;
        cmd.cmd.append(alloc, alloc.dupe(u8, user)?)?;
        if (pass.len > 0) {
            const pflag = std.fmt.allocPrint(alloc, "-p{s}", .{pass})?;
            cmd.cmd.append(alloc, pflag)?;
        }
        cmd.cmd.append(alloc, alloc.dupe(u8, "-e")?)?;
        cmd.cmd.append(alloc, alloc.dupe(u8, sql)?)?;
        return cmd;
    }

    pub static fn createDatabaseExec(alloc: std.mem.Allocator, user: []const u8, pass: []const u8, db_name: []const u8): ExecCommand! {
        const sql = std.fmt.allocPrint(alloc, "CREATE DATABASE IF NOT EXISTS `{s}`;", .{db_name})?;
        defer alloc.free(sql);
        return MysqlAdmin.execSql(alloc, user, pass, sql);
    }

    pub static fn pingExec(alloc: std.mem.Allocator, user: []const u8): ExecCommand! {
        const argv: [4][]const u8 = ["mysqladmin", "ping", "-u", user];
        return ExecCommand.init(alloc, &argv);
    }

    pub static fn jdbcUrl(alloc: std.mem.Allocator, host: []const u8, port: u16, db: []const u8): ([]u8)! {
        return std.fmt.allocPrint(alloc, "jdbc:mysql://{s}:{d}/{s}?useSSL=false&allowPublicKeyRetrieval=true", .{ host, port, db });
    }
}

/// Generates CLI & connection helpers for CockroachDB, CrateDB, Oracle, and RQLite.
pub struct DistributedSqlAdmin {
    pub static fn cockroachSqlExec(alloc: std.mem.Allocator, sql: []const u8): ExecCommand! {
        const argv: [5][]const u8 = ["cockroach", "sql", "--insecure", "-e", sql];
        return ExecCommand.init(alloc, &argv);
    }

    pub static fn cockroachUri(alloc: std.mem.Allocator, host: []const u8, port: u16, db: []const u8): ([]u8)! {
        return std.fmt.allocPrint(alloc, "postgresql://root@{s}:{d}/{s}?sslmode=disable", .{ host, port, db });
    }

    pub static fn oracleEasyConnect(alloc: std.mem.Allocator, host: []const u8, port: u16, service: []const u8): ([]u8)! {
        return std.fmt.allocPrint(alloc, "{s}:{d}/{s}", .{ host, port, if (service.len > 0) service else "FREEPDB1" });
    }

    pub static fn rqliteQueryUrl(alloc: std.mem.Allocator, host: []const u8, port: u16): ([]u8)! {
        return std.fmt.allocPrint(alloc, "http://{s}:{d}/db/query", .{ host, port });
    }

    pub static fn rqliteExecuteUrl(alloc: std.mem.Allocator, host: []const u8, port: u16): ([]u8)! {
        return std.fmt.allocPrint(alloc, "http://{s}:{d}/db/execute", .{ host, port });
    }

    pub static fn crateSqlEndpoint(alloc: std.mem.Allocator, host: []const u8, port: u16): ([]u8)! {
        return std.fmt.allocPrint(alloc, "http://{s}:{d}/_sql", .{ host, port });
    }
}
