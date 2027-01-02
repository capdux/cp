// Admin & protocol request builders for NoSQL & KV modules (Redis, Valkey, Mongo, DynamoDB, ScyllaDB, SurrealDB, OrientDB).

const std = @import("std");
import { OwnedBytes } from "cap:col";
import { ExecCommand } from "../../testcontainers/src/index.cp";
import { encodeResp2Command } from "./redis_valkey_ext.cp";

/// Redis & Valkey CLI and RESP2 probe helpers.
pub struct RedisValkeyAdmin {
    pub static fn pingResp2(alloc: std.mem.Allocator): ([]u8)! {
        const args: [1][]const u8 = ["PING"];
        return encodeResp2Command(alloc, &args);
    }

    pub static fn authResp2(alloc: std.mem.Allocator, password: []const u8): ([]u8)! {
        const args: [2][]const u8 = ["AUTH", password];
        return encodeResp2Command(alloc, &args);
    }

    pub static fn flushAllExec(alloc: std.mem.Allocator, binary: []const u8): ExecCommand! {
        const argv: [2][]const u8 = [binary, "FLUSHALL"];
        return ExecCommand.init(alloc, &argv);
    }

    pub static fn setKeyExec(alloc: std.mem.Allocator, binary: []const u8, key: []const u8, val: []const u8): ExecCommand! {
        const argv: [4][]const u8 = [binary, "SET", key, val];
        return ExecCommand.init(alloc, &argv);
    }
}

/// MongoDB admin command helpers (`mongosh` / `mongo`).
pub struct MongoAdmin {
    pub static fn evalExec(alloc: std.mem.Allocator, js_expr: []const u8): ExecCommand! {
        const argv: [4][]const u8 = ["mongosh", "--quiet", "--eval", js_expr];
        return ExecCommand.init(alloc, &argv);
    }

    pub static fn createCollectionExec(alloc: std.mem.Allocator, db: []const u8, collection: []const u8): ExecCommand! {
        let expr = OwnedBytes.init(alloc);
        expr.appendFmt("db.getSiblingDB('{s}').createCollection('{s}')", .{ db, collection })?;
        return MongoAdmin.evalExec(alloc, expr.asSlice());
    }

    pub static fn pingExec(alloc: std.mem.Allocator): ExecCommand! {
        return MongoAdmin.evalExec(alloc, "db.adminCommand('ping')");
    }
}

/// DynamoDB Local JSON API request payload builders.
pub struct DynamoDbAdmin {
    pub static fn endpointUrl(alloc: std.mem.Allocator, host: []const u8, port: u16): ([]u8)! {
        return std.fmt.allocPrint(alloc, "http://{s}:{d}", .{ host, port });
    }

    pub static fn createSimpleTableJson(alloc: std.mem.Allocator, table_name: []const u8, pk_name: []const u8, pk_type: []const u8): ([]u8)! {
        return std.fmt.allocPrint(
            alloc,
            "{{\"TableName\":\"{s}\",\"AttributeDefinitions\":[{{\"AttributeName\":\"{s}\",\"AttributeType\":\"{s}\"}}],\"KeySchema\":[{{\"AttributeName\":\"{s}\",\"KeyType\":\"HASH\"}}],\"BillingMode\":\"PAY_PER_REQUEST\"}}",
            .{ table_name, pk_name, pk_type, pk_name },
        );
    }
}

/// ScyllaDB CQL & SurrealDB SurrealQL admin helpers.
pub struct ScyllaSurrealAdmin {
    pub static fn cqlshExec(alloc: std.mem.Allocator, cql: []const u8): ExecCommand! {
        const argv: [3][]const u8 = ["cqlsh", "-e", cql];
        return ExecCommand.init(alloc, &argv);
    }

    pub static fn createKeyspaceCql(alloc: std.mem.Allocator, keyspace: []const u8, rf: u32): ([]u8)! {
        return std.fmt.allocPrint(
            alloc,
            "CREATE KEYSPACE IF NOT EXISTS {s} WITH replication = {{'class': 'SimpleStrategy', 'replication_factor': {d}}};",
            .{ keyspace, rf },
        );
    }

    pub static fn surrealDefineNsDb(alloc: std.mem.Allocator, ns: []const u8, db: []const u8): ([]u8)! {
        return std.fmt.allocPrint(alloc, "DEFINE NAMESPACE IF NOT EXISTS {s}; USE NS {s}; DEFINE DATABASE IF NOT EXISTS {s};", .{ ns, ns, db });
    }

    pub static fn orientHttpUrl(alloc: std.mem.Allocator, host: []const u8, port: u16, db: []const u8): ([]u8)! {
        return std.fmt.allocPrint(alloc, "http://{s}:{d}/database/{s}", .{ host, port, db });
    }
}
