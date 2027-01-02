// NoSQL, Key-Value, and Document database modules: Redis, RedisStack, Valkey, Mongo, DynamoDB, ScyllaDB, SurrealDB, OrientDB.

const std = @import("std");
import { OwnedBytes } from "cap:col";
import {
    ContainerPort, WaitFor, HttpWaitStrategy, ContainerRequest,
} from "../../testcontainers/src/index.cp";

// === Redis Standalone (src/redis/standalone.rs) ===
pub const REDIS_IMAGE: []const u8 = "redis";
pub const REDIS_TAG: []const u8 = "5.0";
pub const REDIS_PORT: u16 = 6379;

pub struct Redis {
    tag: []const u8 = REDIS_TAG,
    password: ([]const u8)? = null,
    appendonly: bool = false,

    pub static fn init(): Redis { return Redis{}; }
    pub fn withTag(*_, tag: []const u8): *Redis { _.tag = tag; return _; }
    pub fn withPassword(*_, pass: []const u8): *Redis { _.password = pass; return _; }
    pub fn withAppendOnly(*_, enabled: bool): *Redis { _.appendonly = enabled; return _; }

    pub fn toRequest(alloc: std.mem.Allocator): ContainerRequest! {
        let req = ContainerRequest.init(alloc, REDIS_IMAGE, _.tag)?;
        errdefer req.deinit(alloc);
        req.addExposedPort(alloc, ContainerPort.tcp(REDIS_PORT))?;
        if (_.password != null || _.appendonly) {
            req.addCmdArg(alloc, "redis-server")?;
            if (p := _.password) {
                req.addCmdArg(alloc, "--requirepass")?;
                req.addCmdArg(alloc, p)?;
            }
            if (_.appendonly) {
                req.addCmdArg(alloc, "--appendonly")?;
                req.addCmdArg(alloc, "yes")?;
            }
        }
        req.addWaitFor(alloc, WaitFor.messageOnStdout(alloc, "Ready to accept connections")?)?;
        return req;
    }

    pub fn connectionUri(alloc: std.mem.Allocator, host: []const u8, mapped_port: u16): ([]u8)! {
        if (p := _.password) {
            return std.fmt.allocPrint(alloc, "redis://:{s}@{s}:{d}", .{ p, host, mapped_port });
        }
        return std.fmt.allocPrint(alloc, "redis://{s}:{d}", .{ host, mapped_port });
    }
}

// === Redis Stack (src/redis/stack.rs) ===
pub const REDIS_STACK_IMAGE: []const u8 = "redis/redis-stack-server";
pub const REDIS_STACK_TAG: []const u8 = "7.2.0-v8";

pub struct RedisStack {
    tag: []const u8 = REDIS_STACK_TAG,

    pub static fn init(): RedisStack { return RedisStack{}; }
    pub fn withTag(*_, tag: []const u8): *RedisStack { _.tag = tag; return _; }

    pub fn toRequest(alloc: std.mem.Allocator): ContainerRequest! {
        let req = ContainerRequest.init(alloc, REDIS_STACK_IMAGE, _.tag)?;
        errdefer req.deinit(alloc);
        req.addExposedPort(alloc, ContainerPort.tcp(REDIS_PORT))?;
        req.addWaitFor(alloc, WaitFor.messageOnStdout(alloc, "Ready to accept connections")?)?;
        return req;
    }
}

// === Valkey (src/valkey/mod.rs) ===
pub const VALKEY_IMAGE: []const u8 = "valkey/valkey";
pub const VALKEY_TAG: []const u8 = "8.0.2-alpine";
pub const VALKEY_PORT: u16 = 6379;

pub struct Valkey {
    tag: []const u8 = VALKEY_TAG,
    password: ([]const u8)? = null,
    maxmemory: ([]const u8)? = null,
    databases: u32 = 16,

    pub static fn init(): Valkey { return Valkey{}; }
    pub fn withTag(*_, tag: []const u8): *Valkey { _.tag = tag; return _; }
    pub fn withPassword(*_, pass: []const u8): *Valkey { _.password = pass; return _; }
    pub fn withMaxMemory(*_, mem: []const u8): *Valkey { _.maxmemory = mem; return _; }
    pub fn withDatabases(*_, n: u32): *Valkey { _.databases = n; return _; }

    pub fn toRequest(alloc: std.mem.Allocator): ContainerRequest! {
        let req = ContainerRequest.init(alloc, VALKEY_IMAGE, _.tag)?;
        errdefer req.deinit(alloc);
        req.addExposedPort(alloc, ContainerPort.tcp(VALKEY_PORT))?;
        req.addCmdArg(alloc, "valkey-server")?;
        if (p := _.password) {
            req.addCmdArg(alloc, "--requirepass")?;
            req.addCmdArg(alloc, p)?;
        }
        if (mm := _.maxmemory) {
            req.addCmdArg(alloc, "--maxmemory")?;
            req.addCmdArg(alloc, mm)?;
        }
        let db_str = OwnedBytes.init(alloc);
        db_str.appendFmt("{d}", .{_.databases})?;
        req.addCmdArg(alloc, "--databases")?;
        req.addCmdArg(alloc, db_str.asSlice())?;
        req.addWaitFor(alloc, WaitFor.messageOnStdout(alloc, "Ready to accept connections")?)?;
        return req;
    }
}

// === MongoDB (src/mongo/mod.rs) ===
pub const MONGO_IMAGE: []const u8 = "mongo";
pub const MONGO_TAG: []const u8 = "5.0.6";
pub const MONGO_PORT: u16 = 27017;

pub struct Mongo {
    tag: []const u8 = MONGO_TAG,
    root_username: ([]const u8)? = null,
    root_password: ([]const u8)? = null,
    replica_set: ([]const u8)? = null,

    pub static fn init(): Mongo { return Mongo{}; }
    pub fn withTag(*_, tag: []const u8): *Mongo { _.tag = tag; return _; }
    pub fn withRootCredentials(*_, user: []const u8, pass: []const u8): *Mongo {
        _.root_username = user;
        _.root_password = pass;
        return _;
    }
    pub fn withReplicaSet(*_, rs: []const u8): *Mongo { _.replica_set = rs; return _; }

    pub fn toRequest(alloc: std.mem.Allocator): ContainerRequest! {
        let req = ContainerRequest.init(alloc, MONGO_IMAGE, _.tag)?;
        errdefer req.deinit(alloc);
        req.addExposedPort(alloc, ContainerPort.tcp(MONGO_PORT))?;
        if (u := _.root_username) req.addEnvVar(alloc, "MONGO_INITDB_ROOT_USERNAME", u)?;
        if (p := _.root_password) req.addEnvVar(alloc, "MONGO_INITDB_ROOT_PASSWORD", p)?;
        if (rs := _.replica_set) {
            req.addCmdArg(alloc, "--replSet")?;
            req.addCmdArg(alloc, rs)?;
        }
        req.addWaitFor(alloc, WaitFor.messageOnStdout(alloc, "Waiting for connections")?)?;
        return req;
    }

    pub fn connectionUri(alloc: std.mem.Allocator, host: []const u8, mapped_port: u16): ([]u8)! {
        if (u := _.root_username) {
            const p = _.root_password orelse "";
            return std.fmt.allocPrint(alloc, "mongodb://{s}:{s}@{s}:{d}/", .{ u, p, host, mapped_port });
        }
        return std.fmt.allocPrint(alloc, "mongodb://{s}:{d}/", .{ host, mapped_port });
    }
}

// === DynamoDB Local (src/dynamodb_local/mod.rs) ===
pub const DYNAMODB_IMAGE: []const u8 = "amazon/dynamodb-local";
pub const DYNAMODB_TAG: []const u8 = "2.0.0";
pub const DYNAMODB_PORT: u16 = 8000;

pub struct DynamoDb {
    tag: []const u8 = DYNAMODB_TAG,
    in_memory: bool = true,
    shared_db: bool = false,

    pub static fn init(): DynamoDb { return DynamoDb{}; }
    pub fn withTag(*_, tag: []const u8): *DynamoDb { _.tag = tag; return _; }
    pub fn withSharedDb(*_, shared: bool): *DynamoDb { _.shared_db = shared; return _; }

    pub fn toRequest(alloc: std.mem.Allocator): ContainerRequest! {
        let req = ContainerRequest.init(alloc, DYNAMODB_IMAGE, _.tag)?;
        errdefer req.deinit(alloc);
        req.addExposedPort(alloc, ContainerPort.tcp(DYNAMODB_PORT))?;
        req.addCmdArg(alloc, "-jar")?;
        req.addCmdArg(alloc, "DynamoDBLocal.jar")?;
        if (_.in_memory) req.addCmdArg(alloc, "-inMemory")?;
        if (_.shared_db) req.addCmdArg(alloc, "-sharedDb")?;
        req.addWaitFor(alloc, WaitFor.messageOnStdout(alloc, "Initializing DynamoDB Local")?)?;
        return req;
    }
}

// === ScyllaDB (src/scylladb/mod.rs) ===
pub const SCYLLADB_IMAGE: []const u8 = "scylladb/scylla";
pub const SCYLLADB_TAG: []const u8 = "2025.1.0";
pub const SCYLLADB_CQL_PORT: u16 = 9042;

pub struct ScyllaDB {
    tag: []const u8 = SCYLLADB_TAG,
    smp: u32 = 1,
    memory: []const u8 = "512M",
    developer_mode: bool = true,

    pub static fn init(): ScyllaDB { return ScyllaDB{}; }
    pub fn withTag(*_, tag: []const u8): *ScyllaDB { _.tag = tag; return _; }
    pub fn withSmp(*_, smp: u32): *ScyllaDB { _.smp = smp; return _; }
    pub fn withMemory(*_, mem: []const u8): *ScyllaDB { _.memory = mem; return _; }

    pub fn toRequest(alloc: std.mem.Allocator): ContainerRequest! {
        let req = ContainerRequest.init(alloc, SCYLLADB_IMAGE, _.tag)?;
        errdefer req.deinit(alloc);
        req.addExposedPort(alloc, ContainerPort.tcp(SCYLLADB_CQL_PORT))?;
        let smp_s = OwnedBytes.init(alloc);
        smp_s.appendFmt("{d}", .{_.smp})?;
        req.addCmdArg(alloc, "--smp")?;
        req.addCmdArg(alloc, smp_s.asSlice())?;
        req.addCmdArg(alloc, "--memory")?;
        req.addCmdArg(alloc, _.memory)?;
        req.addCmdArg(alloc, "--developer-mode")?;
        req.addCmdArg(alloc, if (_.developer_mode) "1" else "0")?;
        req.addWaitFor(alloc, WaitFor.messageOnStdout(alloc, "Starting listening for CQL clients")?)?;
        return req;
    }
}

// === SurrealDB (src/surrealdb/mod.rs) ===
pub const SURREALDB_IMAGE: []const u8 = "surrealdb/surrealdb";
pub const SURREALDB_TAG: []const u8 = "v2.2";
pub const SURREALDB_PORT: u16 = 8000;

pub struct SurrealDb {
    tag: []const u8 = SURREALDB_TAG,
    username: []const u8 = "root",
    password: []const u8 = "root",
    strict: bool = false,
    storage: []const u8 = "memory",

    pub static fn init(): SurrealDb { return SurrealDb{}; }
    pub fn withTag(*_, tag: []const u8): *SurrealDb { _.tag = tag; return _; }
    pub fn withCredentials(*_, user: []const u8, pass: []const u8): *SurrealDb {
        _.username = user;
        _.password = pass;
        return _;
    }
    pub fn withStrict(*_, strict: bool): *SurrealDb { _.strict = strict; return _; }
    pub fn withStorage(*_, storage: []const u8): *SurrealDb { _.storage = storage; return _; }

    pub fn toRequest(alloc: std.mem.Allocator): ContainerRequest! {
        let req = ContainerRequest.init(alloc, SURREALDB_IMAGE, _.tag)?;
        errdefer req.deinit(alloc);
        req.addExposedPort(alloc, ContainerPort.tcp(SURREALDB_PORT))?;
        req.addCmdArg(alloc, "start")?;
        req.addCmdArg(alloc, "--user")?;
        req.addCmdArg(alloc, _.username)?;
        req.addCmdArg(alloc, "--pass")?;
        req.addCmdArg(alloc, _.password)?;
        if (_.strict) req.addCmdArg(alloc, "--strict")?;
        req.addCmdArg(alloc, _.storage)?;
        req.addWaitFor(alloc, WaitFor.messageOnStderr(alloc, "Started web server on")?)?;
        return req;
    }
}

// === OrientDB (src/orientdb/mod.rs) ===
pub const ORIENTDB_IMAGE: []const u8 = "orientdb";
pub const ORIENTDB_TAG: []const u8 = "3.2.19";
pub const ORIENTDB_BINARY_PORT: u16 = 2424;
pub const ORIENTDB_HTTP_PORT: u16 = 2480;

pub struct OrientDb {
    tag: []const u8 = ORIENTDB_TAG,
    root_password: []const u8 = "root",

    pub static fn init(): OrientDb { return OrientDb{}; }
    pub fn withRootPassword(*_, pass: []const u8): *OrientDb { _.root_password = pass; return _; }

    pub fn toRequest(alloc: std.mem.Allocator): ContainerRequest! {
        let req = ContainerRequest.init(alloc, ORIENTDB_IMAGE, _.tag)?;
        errdefer req.deinit(alloc);
        req.addExposedPort(alloc, ContainerPort.tcp(ORIENTDB_BINARY_PORT))?;
        req.addExposedPort(alloc, ContainerPort.tcp(ORIENTDB_HTTP_PORT))?;
        req.addEnvVar(alloc, "ORIENTDB_ROOT_PASSWORD", _.root_password)?;
        req.addWaitFor(alloc, WaitFor.messageOnStderr(alloc, "OrientDB Studio available at")?)?;
        return req;
    }
}
