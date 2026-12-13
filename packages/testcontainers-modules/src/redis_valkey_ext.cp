// Extended Redis & Valkey configuration generator, eviction policies, and RESP2 wire encoder (src/valkey/mod.rs, redis/*).

const std = @import("std");
import {
    ContainerPort, WaitFor, ContainerRequest, CopyToContainer,
} from "../../testcontainers/src/index.cp";
import { VALKEY_IMAGE, VALKEY_TAG, VALKEY_PORT, REDIS_IMAGE, REDIS_TAG, REDIS_PORT } from "./nosql_kv.cp";

pub enum EvictionPolicy: u8 {
    NoEviction,
    AllKeysLru,
    VolatileLru,
    AllKeysLfu,
    AllKeysRandom,
    VolatileTtl,

    pub fn asStr(): []const u8 {
        return switch (_) {
            .NoEviction => "noeviction",
            .AllKeysLru => "allkeys-lru",
            .VolatileLru => "volatile-lru",
            .AllKeysLfu => "allkeys-lfu",
            .AllKeysRandom => "allkeys-random",
            .VolatileTtl => "volatile-ttl",
        };
    }
}

/// Generates a `redis.conf` / `valkey.conf` file for fine-grained test container setup.
pub struct KvStoreConfig {
    port: u16 = 6379,
    password: ([]const u8)? = null,
    maxmemory: ([]const u8)? = null,
    eviction_policy: EvictionPolicy = .NoEviction,
    appendonly: bool = false,
    databases: u32 = 16,
    notify_keyspace_events: ([]const u8)? = null,

    pub static fn init(): KvStoreConfig { return KvStoreConfig{}; }
    pub fn withPassword(*_, pass: []const u8): *KvStoreConfig { _.password = pass; return _; }
    pub fn withMaxMemory(*_, mem: []const u8): *KvStoreConfig { _.maxmemory = mem; return _; }
    pub fn withEvictionPolicy(*_, pol: EvictionPolicy): *KvStoreConfig { _.eviction_policy = pol; return _; }
    pub fn withAppendOnly(*_, enabled: bool): *KvStoreConfig { _.appendonly = enabled; return _; }
    pub fn withDatabases(*_, n: u32): *KvStoreConfig { _.databases = n; return _; }
    pub fn withKeyspaceEvents(*_, flags: []const u8): *KvStoreConfig { _.notify_keyspace_events = flags; return _; }

    pub fn renderConf(alloc: std.mem.Allocator): ([]u8)! {
        let out: std.ArrayList(u8) = std.ArrayList(u8).empty;
        errdefer out.deinit(alloc);
        const base = std.fmt.allocPrint(
            alloc,
            "port {d}\ndatabases {d}\nappendonly {s}\nmaxmemory-policy {s}\n",
            .{ _.port, _.databases, if (_.appendonly) "yes" else "no", _.eviction_policy.asStr() },
        )?;
        defer alloc.free(base);
        out.appendSlice(alloc, base)?;

        if (p := _.password) {
            const l = std.fmt.allocPrint(alloc, "requirepass {s}\n", .{p})?;
            defer alloc.free(l);
            out.appendSlice(alloc, l)?;
        }
        if (mm := _.maxmemory) {
            const l = std.fmt.allocPrint(alloc, "maxmemory {s}\n", .{mm})?;
            defer alloc.free(l);
            out.appendSlice(alloc, l)?;
        }
        if (ke := _.notify_keyspace_events) {
            const l = std.fmt.allocPrint(alloc, "notify-keyspace-events \"{s}\"\n", .{ke})?;
            defer alloc.free(l);
            out.appendSlice(alloc, l)?;
        }
        return out.toOwnedSlice(alloc);
    }

    pub fn toValkeyRequest(alloc: std.mem.Allocator, tag: []const u8): ContainerRequest! {
        let req = ContainerRequest.init(alloc, VALKEY_IMAGE, if (tag.len > 0) tag else VALKEY_TAG)?;
        errdefer req.deinit(alloc);
        req.addExposedPort(alloc, ContainerPort.tcp(_.port))?;
        const conf = _.renderConf(alloc)?;
        defer alloc.free(conf);
        req.addCopyTo(alloc, CopyToContainer.fromData(alloc, conf, "/usr/local/etc/valkey/valkey.conf")?)?;
        req.addCmdArg(alloc, "valkey-server")?;
        req.addCmdArg(alloc, "/usr/local/etc/valkey/valkey.conf")?;
        req.addWaitFor(alloc, WaitFor.messageOnStdout(alloc, "Ready to accept connections")?)?;
        return req;
    }
}

/// Encode a RESP2 array command (e.g. `["SET", "key", "value"]`) for Redis/Valkey health probes.
pub fn encodeResp2Command(alloc: std.mem.Allocator, args: []const []const u8): ([]u8)! {
    let out: std.ArrayList(u8) = std.ArrayList(u8).empty;
    errdefer out.deinit(alloc);
    const hdr = std.fmt.allocPrint(alloc, "*{d}\r\n", .{args.len})?;
    defer alloc.free(hdr);
    out.appendSlice(alloc, hdr)?;
    for (a of args) {
        const part = std.fmt.allocPrint(alloc, "${d}\r\n{s}\r\n", .{ a.len, a })?;
        defer alloc.free(part);
        out.appendSlice(alloc, part)?;
    }
    return out.toOwnedSlice(alloc);
}
