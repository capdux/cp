// Unified `JetStreamContext`, `AccountInfo`, `ConnectOptions`, `ReconnectPolicy`, and `NatsDateTime`
// Ported from crates.io/async-nats@0.53.0 src/jetstream/{context,account}.rs & src/{options,datetime}.rs
const std = @import("std");
import { ManagedStringMap } from "cap:col";
import { NatsErr } from "./errors.cp";
import { HeaderMap } from "./header.cp";
import { Client } from "./client.cp";
import { JetStreamStream, StreamConfig, PublishAck, StreamState } from "./jetstream_stream.cp";
import { KvStore, ObjectStore, PullConsumer, ConsumerConfig } from "./jetstream_kv_obj.cp";

pub struct AccountLimits {
    pub max_memory: i64 = -1,
    pub max_storage: i64 = -1,
    pub max_streams: i64 = -1,
    pub max_consumers: i64 = -1,
    pub max_ack_pending: i64 = -1,
    pub memory_max_stream_bytes: i64 = -1,
    pub storage_max_stream_bytes: i64 = -1,
}

pub struct AccountInfo {
    pub memory: u64 = 0,
    pub storage: u64 = 0,
    pub streams: usize = 0,
    pub consumers: usize = 0,
    pub limits: AccountLimits = AccountLimits{},
}

pub struct JetStreamContext {
    pub alloc: std.mem.Allocator;
    pub prefix: []u8;
    pub streams: ManagedStringMap<*JetStreamStream>;
    pub kv_stores: ManagedStringMap<*KvStore>;
    pub obj_stores: ManagedStringMap<*ObjectStore>;

    pub static fn init(alloc: std.mem.Allocator, prefix: string): !JetStreamContext {
        return JetStreamContext{
            alloc: alloc,
            prefix: unsafe { alloc.dupe(u8, prefix) }?,
            streams: ManagedStringMap<*JetStreamStream>.init(alloc),
            kv_stores: ManagedStringMap<*KvStore>.init(alloc),
            obj_stores: ManagedStringMap<*ObjectStore>.init(alloc),
        };
    }

    pub static fn default(alloc: std.mem.Allocator): !JetStreamContext {
        return JetStreamContext.init(alloc, "$JS.API");
    }

    pub fn deinit(*_) {
        unsafe { _.alloc.free(_.prefix); }
        let si: usize = 0;
        while (si < _.streams.slotCount()) : (si += 1) {
            if (_.streams.isOccupied(si)) {
                const sp = _.streams.valueAt(si);
                sp.deinit();
                unsafe { _.alloc.destroy(sp); }
            }
        }
        _.streams.deinit();

        let ki: usize = 0;
        while (ki < _.kv_stores.slotCount()) : (ki += 1) {
            if (_.kv_stores.isOccupied(ki)) {
                const kp = _.kv_stores.valueAt(ki);
                kp.deinit();
                unsafe { _.alloc.destroy(kp); }
            }
        }
        _.kv_stores.deinit();

        let oi: usize = 0;
        while (oi < _.obj_stores.slotCount()) : (oi += 1) {
            if (_.obj_stores.isOccupied(oi)) {
                const op = _.obj_stores.valueAt(oi);
                op.deinit();
                unsafe { _.alloc.destroy(op); }
            }
        }
        _.obj_stores.deinit();
    }

    pub fn createStream(*_, cfg: StreamConfig): !*JetStreamStream {
        if (_.streams.contains(cfg.name)) {
            return NatsErr.StreamAlreadyExists;
        }
        let s_ptr = unsafe { _.alloc.create(JetStreamStream) }?;
        errdefer { unsafe { _.alloc.destroy(s_ptr); } }
        s_ptr.* = JetStreamStream.init(_.alloc, cfg)?;
        _.streams.put(s_ptr.name, s_ptr)?;
        return s_ptr;
    }

    pub fn getStream(name: string): !*JetStreamStream {
        return _.streams.get(name) orelse NatsErr.StreamNotFound;
    }

    pub fn deleteStream(*_, name: string): !void {
        const s_ptr = _.streams.fetchRemove(name) orelse return NatsErr.StreamNotFound;
        s_ptr.deinit();
        unsafe { _.alloc.destroy(s_ptr); }
    }

    // Publish to the first matching JetStream stream
    pub fn publish(*_, subject: string, headers: (*const HeaderMap)?, payload: []const u8): !PublishAck {
        let si: usize = 0;
        while (si < _.streams.slotCount()) : (si += 1) {
            if (_.streams.isOccupied(si)) {
                const sp = _.streams.valueAt(si);
                if (sp.matchesSubject(subject)) {
                    return sp.publish(subject, headers, payload);
                }
            }
        }
        return NatsErr.StreamNotFound;
    }

    pub fn createKeyValue(*_, bucket: string): !*KvStore {
        if (_.kv_stores.contains(bucket)) {
            return NatsErr.StreamAlreadyExists;
        }
        let kv_ptr = unsafe { _.alloc.create(KvStore) }?;
        errdefer { unsafe { _.alloc.destroy(kv_ptr); } }
        kv_ptr.* = KvStore.init(_.alloc, bucket)?;
        _.kv_stores.put(kv_ptr.bucket, kv_ptr)?;
        return kv_ptr;
    }

    pub fn getKeyValue(bucket: string): !*KvStore {
        return _.kv_stores.get(bucket) orelse NatsErr.BucketNotFound;
    }

    pub fn createObjectStore(*_, bucket: string, chunk_size: usize): !*ObjectStore {
        if (_.obj_stores.contains(bucket)) {
            return NatsErr.StreamAlreadyExists;
        }
        let os_ptr = unsafe { _.alloc.create(ObjectStore) }?;
        errdefer { unsafe { _.alloc.destroy(os_ptr); } }
        os_ptr.* = ObjectStore.init(_.alloc, bucket, chunk_size)?;
        _.obj_stores.put(os_ptr.bucket, os_ptr)?;
        return os_ptr;
    }

    pub fn getObjectStore(bucket: string): !*ObjectStore {
        return _.obj_stores.get(bucket) orelse NatsErr.BucketNotFound;
    }

    pub fn accountInfo(): AccountInfo {
        let mem: u64 = 0;
        let si: usize = 0;
        while (si < _.streams.slotCount()) : (si += 1) {
            if (_.streams.isOccupied(si)) {
                mem += _.streams.valueAt(si).total_bytes;
            }
        }
        return AccountInfo{
            memory: mem,
            storage: 0,
            streams: _.streams.count(),
            consumers: 0,
        };
    }
}

pub enum AuthKind {
    None,
    Token,
    UserAndPassword,
    NKey,
    Jwt,
    Credentials,
}

pub struct ConnectOptions {
    pub name: string? = null;
    pub auth_kind: AuthKind = .None;
    pub token: string? = null;
    pub username: string? = null;
    pub password: string? = null;
    pub ping_interval_ms: u64 = 60000;
    pub request_timeout_ms: u64 = 10000;
    pub connection_timeout_ms: u64 = 5000;
    pub max_reconnects: usize? = null;
    pub retry_on_initial_connect: bool = false;
    pub ignore_discovered_servers: bool = false;
    pub retain_servers_order: bool = false;
    pub tls_required: bool = false;
    pub echo: bool = true;
    pub inbox_prefix: string = "_INBOX";

    pub static fn init(): ConnectOptions {
        return ConnectOptions{};
    }

    pub fn withName(*_, n: string): *ConnectOptions {
        _.name = n;
        return _;
    }

    pub fn withToken(*_, tok: string): *ConnectOptions {
        _.auth_kind = .Token;
        _.token = tok;
        return _;
    }

    pub fn withUserAndPassword(*_, user: string, pass: string): *ConnectOptions {
        _.auth_kind = .UserAndPassword;
        _.username = user;
        _.password = pass;
        return _;
    }

    pub fn withPingIntervalMs(*_, ms: u64): *ConnectOptions {
        _.ping_interval_ms = ms;
        return _;
    }

    pub fn withRequestTimeoutMs(*_, ms: u64): *ConnectOptions {
        _.request_timeout_ms = ms;
        return _;
    }

    pub fn requireTls(*_, yes: bool): *ConnectOptions {
        _.tls_required = yes;
        return _;
    }
}

// Exponential backoff reconnect delay calculator (matching connector.rs)
pub fn calcReconnectDelayMs(attempt: usize, base_ms: u64, max_ms: u64): u64 {
    if (attempt == 0) { return 0; }
    const shift: u6 = if (attempt > 10) 10 else (attempt as u6);
    const delay = base_ms << shift;
    return if (delay > max_ms) max_ms else delay;
}

// RFC 3339 timestamp parser/formatter used by JetStream metadata (datetime.rs)
pub struct NatsDateTime {
    pub year: u16 = 1970;
    pub month: u8 = 1;
    pub day: u8 = 1;
    pub hour: u8 = 0;
    pub minute: u8 = 0;
    pub second: u8 = 0;
    pub nanos: u32 = 0;

    pub static fn parseRfc3339(s: string): !NatsDateTime {
        if (s.len < 20 || s[4] != '-' || s[7] != '-' || (s[10] != 'T' && s[10] != 't') || s[13] != ':' || s[16] != ':') {
            return NatsErr.InvalidProtocol;
        }
        let dt = NatsDateTime{};
        dt.year = std.fmt.parseInt(u16, s[0..4], 10) catch return NatsErr.InvalidProtocol;
        dt.month = std.fmt.parseInt(u8, s[5..7], 10) catch return NatsErr.InvalidProtocol;
        dt.day = std.fmt.parseInt(u8, s[8..10], 10) catch return NatsErr.InvalidProtocol;
        dt.hour = std.fmt.parseInt(u8, s[11..13], 10) catch return NatsErr.InvalidProtocol;
        dt.minute = std.fmt.parseInt(u8, s[14..16], 10) catch return NatsErr.InvalidProtocol;
        dt.second = std.fmt.parseInt(u8, s[17..19], 10) catch return NatsErr.InvalidProtocol;
        if (s.len > 20 && s[19] == '.') {
            let end: usize = 20;
            while (end < s.len && s[end] >= '0' && s[end] <= '9') { end += 1; }
            const frac = s[20..end];
            let ns: u32 = 0;
            let mult: u32 = 100000000;
            let i: usize = 0;
            while (i < frac.len && mult > 0) {
                ns += ((frac[i] - '0') as u32) * mult;
                mult /= 10;
                i += 1;
            }
            dt.nanos = ns;
        }
        return dt;
    }

    pub fn formatRfc3339(alloc: std.mem.Allocator): ![]u8 {
        return std.fmt.allocPrint(alloc, "{d:0>4}-{d:0>2}-{d:0>2}T{d:0>2}:{d:0>2}:{d:0>2}Z", .{
            _.year, _.month, _.day, _.hour, _.minute, _.second,
        });
    }
}
