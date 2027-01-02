// SQL administration command builders and DSN/connection string formatters for relational DB modules.

const std = @import("std");
import { OwnedBytes, ManagedVec } from "cap:col";
import { ExecCommand } from "../../testcontainers/src/index.cp";

/// Generates SQL & CLI admin commands for PostgreSQL containers.
pub struct PostgresAdmin {
    pub static fn createDatabaseExec(alloc: std.mem.Allocator, user: []const u8, db_name: []const u8): ExecCommand! {
        let sql = OwnedBytes.init(alloc);
        sql.appendFmt("CREATE DATABASE \"{s}\";", .{db_name})?;
        const argv: [5][]const u8 = ["psql", "-U", user, "-c", sql.asSlice()];
        return ExecCommand.init(alloc, &argv);
    }

    pub static fn dropDatabaseExec(alloc: std.mem.Allocator, user: []const u8, db_name: []const u8): ExecCommand! {
        let sql = OwnedBytes.init(alloc);
        sql.appendFmt("DROP DATABASE IF EXISTS \"{s}\";", .{db_name})?;
        const argv: [5][]const u8 = ["psql", "-U", user, "-c", sql.asSlice()];
        return ExecCommand.init(alloc, &argv);
    }

    pub static fn createRoleExec(alloc: std.mem.Allocator, admin_user: []const u8, role: []const u8, pass: []const u8): ExecCommand! {
        let sql = OwnedBytes.init(alloc);
        sql.appendFmt("CREATE ROLE \"{s}\" WITH LOGIN PASSWORD '{s}';", .{ role, pass })?;
        const argv: [5][]const u8 = ["psql", "-U", admin_user, "-c", sql.asSlice()];
        return ExecCommand.init(alloc, &argv);
    }

    pub static fn grantAllExec(alloc: std.mem.Allocator, admin_user: []const u8, db_name: []const u8, role: []const u8): ExecCommand! {
        let sql = OwnedBytes.init(alloc);
        sql.appendFmt("GRANT ALL PRIVILEGES ON DATABASE \"{s}\" TO \"{s}\";", .{ db_name, role })?;
        const argv: [5][]const u8 = ["psql", "-U", admin_user, "-c", sql.asSlice()];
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
        let pflag = OwnedBytes.init(alloc);
        let argv = ManagedVec<[]const u8>.init(alloc);
        argv.push("mysql")?;
        argv.push("-u")?;
        argv.push(user)?;
        if (pass.len > 0) {
            pflag.appendFmt("-p{s}", .{pass})?;
            argv.push(pflag.asSlice())?;
        }
        argv.push("-e")?;
        argv.push(sql)?;
        return ExecCommand.init(alloc, argv.asSlice());
    }

    pub static fn createDatabaseExec(alloc: std.mem.Allocator, user: []const u8, pass: []const u8, db_name: []const u8): ExecCommand! {
        let sql = OwnedBytes.init(alloc);
        sql.appendFmt("CREATE DATABASE IF NOT EXISTS `{s}`;", .{db_name})?;
        return MysqlAdmin.execSql(alloc, user, pass, sql.asSlice());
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
