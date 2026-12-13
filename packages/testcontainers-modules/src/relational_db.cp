// Relational database container modules: Postgres, MySQL, MariaDB, MSSQL Server, Oracle, CockroachDB, CrateDB, RQLite.

const std = @import("std");
import {
    ContainerPort, WaitFor, HttpWaitStrategy, ContainerRequest, CopyToContainer,
} from "../../testcontainers/src/index.cp";

// === PostgreSQL (src/postgres/mod.rs) ===
pub const POSTGRES_IMAGE: []const u8 = "postgres";
pub const POSTGRES_TAG: []const u8 = "11-alpine";
pub const POSTGRES_PORT: u16 = 5432;

pub struct Postgres {
    tag: []const u8 = POSTGRES_TAG,
    db_name: []const u8 = "postgres",
    user: []const u8 = "postgres",
    password: []const u8 = "postgres",
    host_auth_method: ([]const u8)? = null,
    init_sql: ([]const u8)? = null,

    pub static fn init(): Postgres { return Postgres{}; }
    pub fn withTag(*_, tag: []const u8): *Postgres { _.tag = tag; return _; }
    pub fn withDbName(*_, name: []const u8): *Postgres { _.db_name = name; return _; }
    pub fn withUser(*_, user: []const u8): *Postgres { _.user = user; return _; }
    pub fn withPassword(*_, pass: []const u8): *Postgres { _.password = pass; return _; }
    pub fn withHostAuthMethod(*_, method: []const u8): *Postgres { _.host_auth_method = method; return _; }
    pub fn withInitSql(*_, sql: []const u8): *Postgres { _.init_sql = sql; return _; }

    pub fn toRequest(alloc: std.mem.Allocator): ContainerRequest! {
        let req = ContainerRequest.init(alloc, POSTGRES_IMAGE, _.tag)?;
        errdefer req.deinit(alloc);
        req.addExposedPort(alloc, ContainerPort.tcp(POSTGRES_PORT))?;
        req.addEnvVar(alloc, "POSTGRES_DB", _.db_name)?;
        req.addEnvVar(alloc, "POSTGRES_USER", _.user)?;
        req.addEnvVar(alloc, "POSTGRES_PASSWORD", _.password)?;
        if (ham := _.host_auth_method) {
            req.addEnvVar(alloc, "POSTGRES_HOST_AUTH_METHOD", ham)?;
        }
        if (sql := _.init_sql) {
            req.addCopyTo(alloc, CopyToContainer.fromData(alloc, sql, "/docker-entrypoint-initdb.d/init.sql")?)?;
        }
        req.addWaitFor(alloc, WaitFor.messageOnStderr(alloc, "database system is ready to accept connections")?)?;
        return req;
    }

    pub fn connectionUri(alloc: std.mem.Allocator, host: []const u8, mapped_port: u16): ([]u8)! {
        return std.fmt.allocPrint(alloc, "postgres://{s}:{s}@{s}:{d}/{s}", .{
            _.user, _.password, host, mapped_port, _.db_name,
        });
    }
}

// === MySQL (src/mysql/mod.rs) ===
pub const MYSQL_IMAGE: []const u8 = "mysql";
pub const MYSQL_TAG: []const u8 = "8.1";
pub const MYSQL_PORT: u16 = 3306;

pub struct Mysql {
    tag: []const u8 = MYSQL_TAG,
    root_password: ([]const u8)? = null,
    allow_empty_root: bool = true,
    database: ([]const u8)? = null,
    user: ([]const u8)? = null,
    password: ([]const u8)? = null,
    init_sql: ([]const u8)? = null,

    pub static fn init(): Mysql { return Mysql{}; }
    pub fn withTag(*_, tag: []const u8): *Mysql { _.tag = tag; return _; }
    pub fn withRootPassword(*_, pass: []const u8): *Mysql {
        _.root_password = pass;
        _.allow_empty_root = false;
        return _;
    }
    pub fn withDatabase(*_, db: []const u8): *Mysql { _.database = db; return _; }
    pub fn withUser(*_, user: []const u8, pass: []const u8): *Mysql {
        _.user = user;
        _.password = pass;
        return _;
    }
    pub fn withInitSql(*_, sql: []const u8): *Mysql { _.init_sql = sql; return _; }

    pub fn toRequest(alloc: std.mem.Allocator): ContainerRequest! {
        let req = ContainerRequest.init(alloc, MYSQL_IMAGE, _.tag)?;
        errdefer req.deinit(alloc);
        req.addExposedPort(alloc, ContainerPort.tcp(MYSQL_PORT))?;
        if (rp := _.root_password) {
            req.addEnvVar(alloc, "MYSQL_ROOT_PASSWORD", rp)?;
        } else if (_.allow_empty_root) {
            req.addEnvVar(alloc, "MYSQL_ALLOW_EMPTY_PASSWORD", "yes")?;
        }
        if (db := _.database) req.addEnvVar(alloc, "MYSQL_DATABASE", db)?;
        if (u := _.user) req.addEnvVar(alloc, "MYSQL_USER", u)?;
        if (p := _.password) req.addEnvVar(alloc, "MYSQL_PASSWORD", p)?;
        if (sql := _.init_sql) {
            req.addCopyTo(alloc, CopyToContainer.fromData(alloc, sql, "/docker-entrypoint-initdb.d/init.sql")?)?;
        }
        req.addWaitFor(alloc, WaitFor.messageOnStderr(alloc, "ready for connections.")?)?;
        return req;
    }

    pub fn connectionUri(alloc: std.mem.Allocator, host: []const u8, mapped_port: u16): ([]u8)! {
        const u = _.user orelse "root";
        const p = _.password orelse (_.root_password orelse "");
        const db = _.database orelse "";
        return std.fmt.allocPrint(alloc, "mysql://{s}:{s}@{s}:{d}/{s}", .{ u, p, host, mapped_port, db });
    }
}

// === MariaDB (src/mariadb/mod.rs) ===
pub const MARIADB_IMAGE: []const u8 = "mariadb";
pub const MARIADB_TAG: []const u8 = "11.3";
pub const MARIADB_PORT: u16 = 3306;

pub struct Mariadb {
    tag: []const u8 = MARIADB_TAG,
    root_password: ([]const u8)? = null,
    database: ([]const u8)? = null,
    user: ([]const u8)? = null,
    password: ([]const u8)? = null,

    pub static fn init(): Mariadb { return Mariadb{}; }
    pub fn withTag(*_, tag: []const u8): *Mariadb { _.tag = tag; return _; }
    pub fn withRootPassword(*_, pass: []const u8): *Mariadb { _.root_password = pass; return _; }
    pub fn withDatabase(*_, db: []const u8): *Mariadb { _.database = db; return _; }
    pub fn withUser(*_, u: []const u8, p: []const u8): *Mariadb { _.user = u; _.password = p; return _; }

    pub fn toRequest(alloc: std.mem.Allocator): ContainerRequest! {
        let req = ContainerRequest.init(alloc, MARIADB_IMAGE, _.tag)?;
        errdefer req.deinit(alloc);
        req.addExposedPort(alloc, ContainerPort.tcp(MARIADB_PORT))?;
        if (rp := _.root_password) {
            req.addEnvVar(alloc, "MARIADB_ROOT_PASSWORD", rp)?;
        } else {
            req.addEnvVar(alloc, "MARIADB_ALLOW_EMPTY_ROOT_PASSWORD", "yes")?;
        }
        if (db := _.database) req.addEnvVar(alloc, "MARIADB_DATABASE", db)?;
        if (u := _.user) req.addEnvVar(alloc, "MARIADB_USER", u)?;
        if (p := _.password) req.addEnvVar(alloc, "MARIADB_PASSWORD", p)?;
        req.addWaitFor(alloc, WaitFor.messageOnStderr(alloc, "mariadbd: ready for connections.")?)?;
        return req;
    }
}

// === Microsoft SQL Server (src/mssql_server/mod.rs) ===
pub const MSSQL_IMAGE: []const u8 = "mcr.microsoft.com/mssql/server";
pub const MSSQL_TAG: []const u8 = "2022-CU14-ubuntu-22.04";
pub const MSSQL_PORT: u16 = 1433;

pub struct MssqlServer {
    tag: []const u8 = MSSQL_TAG,
    accept_eula: bool = false,
    sa_password: []const u8 = "yourStrong(!)Password",
    pid: []const u8 = "Developer",

    pub static fn init(): MssqlServer { return MssqlServer{}; }
    pub fn withAcceptEula(*_): *MssqlServer { _.accept_eula = true; return _; }
    pub fn withSaPassword(*_, pass: []const u8): *MssqlServer { _.sa_password = pass; return _; }
    pub fn withPid(*_, pid: []const u8): *MssqlServer { _.pid = pid; return _; }

    pub fn toRequest(alloc: std.mem.Allocator): ContainerRequest! {
        let req = ContainerRequest.init(alloc, MSSQL_IMAGE, _.tag)?;
        errdefer req.deinit(alloc);
        req.addExposedPort(alloc, ContainerPort.tcp(MSSQL_PORT))?;
        req.addEnvVar(alloc, "ACCEPT_EULA", if (_.accept_eula) "Y" else "N")?;
        req.addEnvVar(alloc, "MSSQL_SA_PASSWORD", _.sa_password)?;
        req.addEnvVar(alloc, "MSSQL_PID", _.pid)?;
        req.addWaitFor(alloc, WaitFor.messageOnStdout(alloc, "SQL Server is now ready for client connections.")?)?;
        return req;
    }
}

// === Oracle Database Free (src/oracle/free.rs) ===
pub const ORACLE_IMAGE: []const u8 = "gvenzl/oracle-free";
pub const ORACLE_TAG: []const u8 = "23-slim-faststart";
pub const ORACLE_PORT: u16 = 1521;

pub struct Oracle {
    tag: []const u8 = ORACLE_TAG,
    password: []const u8 = "oracle",
    app_user: ([]const u8)? = null,
    app_user_password: ([]const u8)? = null,

    pub static fn init(): Oracle { return Oracle{}; }
    pub fn withPassword(*_, pass: []const u8): *Oracle { _.password = pass; return _; }
    pub fn withAppUser(*_, user: []const u8, pass: []const u8): *Oracle {
        _.app_user = user;
        _.app_user_password = pass;
        return _;
    }

    pub fn toRequest(alloc: std.mem.Allocator): ContainerRequest! {
        let req = ContainerRequest.init(alloc, ORACLE_IMAGE, _.tag)?;
        errdefer req.deinit(alloc);
        req.addExposedPort(alloc, ContainerPort.tcp(ORACLE_PORT))?;
        req.addEnvVar(alloc, "ORACLE_PASSWORD", _.password)?;
        if (u := _.app_user) req.addEnvVar(alloc, "APP_USER", u)?;
        if (p := _.app_user_password) req.addEnvVar(alloc, "APP_USER_PASSWORD", p)?;
        req.addWaitFor(alloc, WaitFor.messageOnStdout(alloc, "DATABASE IS READY TO USE!")?)?;
        return req;
    }
}

// === CockroachDB (src/cockroach_db/mod.rs) ===
pub const COCKROACH_IMAGE: []const u8 = "cockroachdb/cockroach";
pub const COCKROACH_TAG: []const u8 = "v24.1.1";
pub const COCKROACH_SQL_PORT: u16 = 26257;
pub const COCKROACH_HTTP_PORT: u16 = 8080;

pub struct CockroachDb {
    tag: []const u8 = COCKROACH_TAG,
    insecure: bool = true,
    database: ([]const u8)? = null,

    pub static fn init(): CockroachDb { return CockroachDb{}; }
    pub fn withTag(*_, tag: []const u8): *CockroachDb { _.tag = tag; return _; }
    pub fn withDatabase(*_, db: []const u8): *CockroachDb { _.database = db; return _; }

    pub fn toRequest(alloc: std.mem.Allocator): ContainerRequest! {
        let req = ContainerRequest.init(alloc, COCKROACH_IMAGE, _.tag)?;
        errdefer req.deinit(alloc);
        req.addExposedPort(alloc, ContainerPort.tcp(COCKROACH_SQL_PORT))?;
        req.addExposedPort(alloc, ContainerPort.tcp(COCKROACH_HTTP_PORT))?;
        req.addCmdArg(alloc, "start-single-node")?;
        if (_.insecure) req.addCmdArg(alloc, "--insecure")?;
        if (db := _.database) req.addEnvVar(alloc, "COCKROACH_DATABASE", db)?;
        let hw = HttpWaitStrategy.init(alloc, "/health?ready=1")?;
        * = hw.withPort(ContainerPort.tcp(COCKROACH_HTTP_PORT)).withExpectedStatusCode(200);
        req.addWaitFor(alloc, WaitFor.httpStrategy(hw))?;
        return req;
    }
}

// === CrateDB (src/cratedb/mod.rs) ===
pub const CRATEDB_IMAGE: []const u8 = "crate";
pub const CRATEDB_TAG: []const u8 = "5.10.6";
pub const CRATEDB_HTTP_PORT: u16 = 4200;
pub const CRATEDB_PG_PORT: u16 = 5432;

pub struct CrateDB {
    tag: []const u8 = CRATEDB_TAG,
    heap_size: []const u8 = "512m",

    pub static fn init(): CrateDB { return CrateDB{}; }
    pub fn withTag(*_, tag: []const u8): *CrateDB { _.tag = tag; return _; }
    pub fn withHeapSize(*_, sz: []const u8): *CrateDB { _.heap_size = sz; return _; }

    pub fn toRequest(alloc: std.mem.Allocator): ContainerRequest! {
        let req = ContainerRequest.init(alloc, CRATEDB_IMAGE, _.tag)?;
        errdefer req.deinit(alloc);
        req.addExposedPort(alloc, ContainerPort.tcp(CRATEDB_HTTP_PORT))?;
        req.addExposedPort(alloc, ContainerPort.tcp(CRATEDB_PG_PORT))?;
        req.addEnvVar(alloc, "CRATE_HEAP_SIZE", _.heap_size)?;
        req.addWaitFor(alloc, WaitFor.messageOnStdout(alloc, "started")?)?;
        return req;
    }
}

// === RQLite (src/rqlite/mod.rs) ===
pub const RQLITE_IMAGE: []const u8 = "rqlite/rqlite";
pub const RQLITE_TAG: []const u8 = "8.36.3";
pub const RQLITE_HTTP_PORT: u16 = 4001;
pub const RQLITE_RAFT_PORT: u16 = 4002;

pub struct RQLite {
    tag: []const u8 = RQLITE_TAG,

    pub static fn init(): RQLite { return RQLite{}; }
    pub fn withTag(*_, tag: []const u8): *RQLite { _.tag = tag; return _; }

    pub fn toRequest(alloc: std.mem.Allocator): ContainerRequest! {
        let req = ContainerRequest.init(alloc, RQLITE_IMAGE, _.tag)?;
        errdefer req.deinit(alloc);
        req.addExposedPort(alloc, ContainerPort.tcp(RQLITE_HTTP_PORT))?;
        req.addExposedPort(alloc, ContainerPort.tcp(RQLITE_RAFT_PORT))?;
        req.addWaitFor(alloc, WaitFor.messageOnStderr(alloc, "is now Leader")?)?;
        return req;
    }
}
