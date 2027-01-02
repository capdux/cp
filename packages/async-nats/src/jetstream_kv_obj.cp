// JetStream Consumers (Pull & Push), Key-Value Store (KV), Object Store, and NATS Micro Services
// Ported from crates.io/async-nats@0.53.0 src/jetstream/{consumer/*,kv/*,object_store/*,context}.rs & src/service/*.rs
const std = @import("std");
import { OwnedBytes, ManagedVec, ManagedStringMap, ManagedAutoMap } from "cap:col";

import { NatsErr } from "./errors.cp";
import { subjectMatches } from "./subject.cp";
import { HeaderMap, HDR_KV_OPERATION, HDR_NATS_EXPECTED_LAST_SUBJECT_SEQ } from "./header.cp";
import { JetStreamStream, StreamConfig, StoredMessage, PublishAck } from "./jetstream_stream.cp";

pub enum AckPolicy {
    Explicit,
    None,
    All,
}

pub enum DeliverPolicy {
    All,
    Last,
    New,
    ByStartSequence,
    LastPerSubject,
}

pub enum AckKind {
    Ack,
    Nak,
    Progress,
    Term,
}

pub struct ConsumerConfig {
    pub durable_name: string? = null;
    pub filter_subject: string = "";
    pub ack_policy: AckPolicy = .Explicit,
    pub deliver_policy: DeliverPolicy = .All,
    pub opt_start_seq: u64 = 1;
    pub max_deliver: i64 = -1,
    pub max_ack_pending: i64 = 1000,
}

pub struct ConsumerInfo {
    pub stream_name: string;
    pub name: string;
    pub delivered_stream_seq: u64;
    pub ack_floor_stream_seq: u64;
    pub num_ack_pending: usize;
    pub num_redelivered: u64;
}

pub struct PullConsumer {
    pub alloc: std.mem.Allocator;
    pub name: []u8;
    pub config: ConsumerConfig;
    pub stream: *JetStreamStream;
    pub next_stream_seq: u64 = 1;
    pub delivered_seq: u64 = 0;
    pub ack_floor: u64 = 0;
    pub pending_acks: ManagedAutoMap<u64, u64>; // stream_seq -> delivery_count
    pub redeliver_queue: ManagedVec<u64>;
    pub num_redelivered: u64 = 0;

    pub static fn init(alloc: std.mem.Allocator, stream: *JetStreamStream, cfg: ConsumerConfig): !PullConsumer {
        const nm = cfg.durable_name orelse "ephemeral";
        let start_seq: u64 = 1;
        switch (cfg.deliver_policy) {
            .All => { start_seq = 1; },
            .Last => { start_seq = if (stream.last_seq > 0) stream.last_seq else 1; },
            .New => { start_seq = stream.last_seq + 1; },
            .ByStartSequence => { start_seq = cfg.opt_start_seq; },
            .LastPerSubject => { start_seq = 1; },
        }
        return PullConsumer{
            alloc: alloc,
            name: unsafe { alloc.dupe(u8, nm) }?,
            config: cfg,
            stream: stream,
            next_stream_seq: start_seq,
            pending_acks: ManagedAutoMap<u64, u64>.init(alloc),
            redeliver_queue: ManagedVec<u64>.init(alloc),
        };
    }

    pub fn deinit(*_) {
        unsafe { _.alloc.free(_.name); }
        _.pending_acks.deinit();
        _.redeliver_queue.deinit();
    }

    // Fetch up to `max_messages` matching messages from the backing stream
    pub fn fetch(*_, alloc: std.mem.Allocator, max_messages: usize): ![]*const StoredMessage {
        let batch = ManagedVec<*const StoredMessage>.init(alloc);

        // 1. Redeliver any NAK'd messages first
        while (batch.items.len < max_messages && _.redeliver_queue.items.len > 0) {
            const rseq = _.redeliver_queue.orderedRemove(0) orelse break;
            if (msg := _.stream.getMessage(rseq)) {
                batch.push(msg)?;
                if (cnt := _.pending_acks.getPtr(rseq)) {
                    cnt.* += 1;
                } else {
                    _.pending_acks.put(rseq, 1)?;
                }
                _.num_redelivered += 1;
            }
        }

        // 2. Scan forward from next_stream_seq
        while (batch.items.len < max_messages && _.next_stream_seq <= _.stream.last_seq) {
            const seq = _.next_stream_seq;
            _.next_stream_seq += 1;
            if (msg := _.stream.getMessage(seq)) {
                if (_.config.filter_subject.len == 0 || subjectMatches(_.config.filter_subject, msg.subject)) {
                    batch.push(msg)?;
                    _.delivered_seq = seq;
                    if (_.config.ack_policy == .Explicit || _.config.ack_policy == .All) {
                        _.pending_acks.put(seq, 1)?;
                    } else {
                        _.ack_floor = seq;
                    }
                }
            }
        }
        return batch.toOwnedSlice();
    }

    pub fn ack(*_, stream_seq: u64, kind: AckKind): !void {
        switch (kind) {
            .Ack => {
                * = _.pending_acks.remove(stream_seq);
                if (stream_seq > _.ack_floor) { _.ack_floor = stream_seq; }
            },
            .Term => {
                * = _.pending_acks.remove(stream_seq);
                if (stream_seq > _.ack_floor) { _.ack_floor = stream_seq; }
            },
            .Nak => {
                _.redeliver_queue.push(stream_seq)?;
            },
            .Progress => {},
        }
    }

    pub fn info(): ConsumerInfo {
        return ConsumerInfo{
            stream_name: _.stream.name,
            name: _.name,
            delivered_stream_seq: _.delivered_seq,
            ack_floor_stream_seq: _.ack_floor,
            num_ack_pending: _.pending_acks.count(),
            num_redelivered: _.num_redelivered,
        };
    }
}

// JetStream Key-Value Store (KV) backed by a JetStreamStream
pub enum KvOperation {
    Put,
    Delete,
    Purge,
}

pub struct KvEntry {
    pub bucket: string;
    pub key: string;
    pub value: []const u8;
    pub revision: u64;
    pub operation: KvOperation;
}

pub struct KvStore {
    pub alloc: std.mem.Allocator;
    pub bucket: []u8;
    pub prefix: []u8;
    pub stream: JetStreamStream;

    pub static fn init(alloc: std.mem.Allocator, bucket: string): !KvStore {
        const bdup = unsafe { alloc.dupe(u8, bucket) }?;
        errdefer { unsafe { alloc.free(bdup); } }
        let pbuf = OwnedBytes.init(alloc);
        pbuf.appendSlice("$KV.")?;
        pbuf.appendSlice(bucket)?;
        pbuf.appendByte('.')?;
        const prefix = pbuf.toOwnedSlice()?;
        errdefer { unsafe { alloc.free(prefix); } }

        let pat_buf = OwnedBytes.init(alloc);
        pat_buf.appendSlice(prefix)?;
        pat_buf.appendByte('>')?;
        const subj_arr: [1]string = [ pat_buf.items ];

        let sname_buf = OwnedBytes.init(alloc);
        sname_buf.appendSlice("KV_")?;
        sname_buf.appendSlice(bucket)?;

        const stream = JetStreamStream.init(alloc, StreamConfig{
            name: sname_buf.items,
            subjects: &subj_arr,
        })?;
        return KvStore{
            alloc: alloc,
            bucket: bdup,
            prefix: prefix,
            stream: stream,
        };
    }

    pub fn deinit(*_) {
        unsafe { _.alloc.free(_.bucket); }
        unsafe { _.alloc.free(_.prefix); }
        _.stream.deinit();
    }

    fn keySubject(alloc: std.mem.Allocator, key: string): ![]u8 {
        let out = unsafe { alloc.alloc(u8, _.prefix.len + key.len) }?;
        @memcpy(out[0.._.prefix.len], _.prefix);
        @memcpy(out[_.prefix.len..], key);
        return out;
    }

    pub fn put(*_, key: string, value: []const u8): !u64 {
        const subj = _.keySubject(_.alloc, key)?;
        defer { unsafe { _.alloc.free(subj); } }
        const ack = _.stream.publish(subj, null, value)?;
        return ack.sequence;
    }

    // Create only if key does not exist (CAS expected_last_subject_seq == 0)
    pub fn create(*_, key: string, value: []const u8): !u64 {
        const subj = _.keySubject(_.alloc, key)?;
        defer { unsafe { _.alloc.free(subj); } }
        let hdrs = HeaderMap.init(_.alloc);
        defer hdrs.deinit();
        hdrs.insert(HDR_NATS_EXPECTED_LAST_SUBJECT_SEQ, "0")?;
        const ack = _.stream.publish(subj, &hdrs, value) catch return NatsErr.KeyAlreadyExists;
        return ack.sequence;
    }

    // Update only if current revision matches `last_revision` (CAS)
    pub fn update(*_, key: string, value: []const u8, last_revision: u64): !u64 {
        const subj = _.keySubject(_.alloc, key)?;
        defer { unsafe { _.alloc.free(subj); } }
        let hdrs = HeaderMap.init(_.alloc);
        defer hdrs.deinit();
        let rev_buf: [32]u8 = [0; 32];
        const rev_s = std.fmt.bufPrint(&rev_buf, "{d}", .{last_revision}) catch return NatsErr.OutOfMemory;
        hdrs.insert(HDR_NATS_EXPECTED_LAST_SUBJECT_SEQ, rev_s)?;
        const ack = _.stream.publish(subj, &hdrs, value) catch return NatsErr.KeyWrongLastRevision;
        return ack.sequence;
    }

    pub fn delete(*_, key: string): !u64 {
        const subj = _.keySubject(_.alloc, key)?;
        defer { unsafe { _.alloc.free(subj); } }
        let hdrs = HeaderMap.init(_.alloc);
        defer hdrs.deinit();
        hdrs.insert(HDR_KV_OPERATION, "DEL")?;
        const ack = _.stream.publish(subj, &hdrs, "")?;
        return ack.sequence;
    }

    pub fn entry(key: string): !KvEntry? {
        const subj = _.keySubject(_.alloc, key)?;
        defer { unsafe { _.alloc.free(subj); } }
        const msg = _.stream.getLastMessageForSubject(subj) orelse return null;
        let op = KvOperation.Put;
        if (h := msg.headers) {
            if (v := h.get(HDR_KV_OPERATION)) {
                if (std.mem.eql(u8, v, "DEL")) { op = .Delete; }
                else if (std.mem.eql(u8, v, "PURGE")) { op = .Purge; }
            }
        }
        return KvEntry{
            bucket: _.bucket,
            key: key,
            value: msg.payload,
            revision: msg.sequence,
            operation: op,
        };
    }

    pub fn get(key: string): !([]const u8)? {
        const e = (_.entry(key)?) orelse return null;
        if (e.operation != .Put) { return null; }
        return e.value;
    }
}

// JetStream Object Store with chunking + SHA-256 integrity verification
pub struct ObjectInfo {
    pub name: []u8;
    pub bucket: []u8;
    pub size: usize;
    pub chunks: usize;
    pub digest_sha256: [32]u8;
    pub deleted: bool = false;

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.name); }
        unsafe { alloc.free(_.bucket); }
    }
}

pub struct ObjectStore {
    pub alloc: std.mem.Allocator;
    pub bucket: []u8;
    pub chunk_size: usize = 131072; // 128 KiB default
    pub metas: ManagedStringMap<ObjectInfo>;
    pub blobs: ManagedStringMap<[]u8>;

    pub static fn init(alloc: std.mem.Allocator, bucket: string, chunk_size: usize): !ObjectStore {
        return ObjectStore{
            alloc: alloc,
            bucket: unsafe { alloc.dupe(u8, bucket) }?,
            chunk_size: if (chunk_size > 0) chunk_size else 131072,
            metas: ManagedStringMap<ObjectInfo>.init(alloc),
            blobs: ManagedStringMap<[]u8>.init(alloc),
        };
    }

    pub fn deinit(*_) {
        unsafe { _.alloc.free(_.bucket); }
        let mi: usize = 0;
        while (mi < _.metas.slotCount()) : (mi += 1) {
            if (_.metas.isOccupied(mi)) {
                _.metas.valuePtrAt(mi).deinit(_.alloc);
            }
        }
        _.metas.deinit();
        let bi: usize = 0;
        while (bi < _.blobs.slotCount()) : (bi += 1) {
            if (_.blobs.isOccupied(bi)) {
                unsafe { _.alloc.free(_.blobs.valueAt(bi)); }
            }
        }
        _.blobs.deinit();
    }

    pub fn put(*_, name: string, data: []const u8): !ObjectInfo {
        let digest: [32]u8 = [0; 32];
        std.crypto.hash.sha2.Sha256.hash(data, &digest, .{});
        const chunks = if (data.len == 0) 0 as usize else (data.len + _.chunk_size - 1) / _.chunk_size;
        const info = ObjectInfo{
            name: unsafe { _.alloc.dupe(u8, name) }?,
            bucket: unsafe { _.alloc.dupe(u8, _.bucket) }?,
            size: data.len,
            chunks: chunks,
            digest_sha256: digest,
            deleted: false,
        };
        if (old := _.metas.getPtr(name)) {
            old.deinit(_.alloc);
            old.* = info;
        } else {
            _.metas.put(info.name, info)?;
        }
        const bdup = unsafe { _.alloc.dupe(u8, data) }?;
        if (old_b := _.blobs.getPtr(name)) {
            unsafe { _.alloc.free(old_b.*); }
            old_b.* = bdup;
        } else {
            _.blobs.put(name, bdup)?;
        }
        return info;
    }

    pub fn get(alloc: std.mem.Allocator, name: string): ![]u8 {
        const meta = _.metas.get(name) orelse return NatsErr.ObjectNotFound;
        if (meta.deleted) { return NatsErr.ObjectNotFound; }
        const blob = _.blobs.get(name) orelse return NatsErr.ObjectNotFound;
        let check: [32]u8 = [0; 32];
        std.crypto.hash.sha2.Sha256.hash(blob, &check, .{});
        if (!std.mem.eql(u8, &check, &meta.digest_sha256)) {
            return NatsErr.DigestMismatch;
        }
        return unsafe { alloc.dupe(u8, blob) };
    }

    pub fn delete(*_, name: string): !void {
        let meta = _.metas.getPtr(name) orelse return NatsErr.ObjectNotFound;
        meta.deleted = true;
    }
}

// NATS Micro Services Framework ($SRV.PING / $SRV.INFO / $SRV.STATS)
pub struct EndpointStats {
    pub name: []u8;
    pub subject: []u8;
    pub num_requests: u64 = 0;
    pub num_errors: u64 = 0;
    pub total_processing_ns: u64 = 0;

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.name); }
        unsafe { alloc.free(_.subject); }
    }

    pub fn avgProcessingNs(): u64 {
        if (_.num_requests == 0) { return 0; }
        return _.total_processing_ns / _.num_requests;
    }
}

pub struct MicroService {
    pub alloc: std.mem.Allocator;
    pub name: []u8;
    pub version: []u8;
    pub description: []u8;
    pub endpoints: ManagedVec<EndpointStats>;

    pub static fn init(alloc: std.mem.Allocator, name: string, version: string, description: string): !MicroService {
        return MicroService{
            alloc: alloc,
            name: unsafe { alloc.dupe(u8, name) }?,
            version: unsafe { alloc.dupe(u8, version) }?,
            description: unsafe { alloc.dupe(u8, description) }?,
            endpoints: ManagedVec<EndpointStats>.init(alloc),
        };
    }

    pub fn deinit(*_) {
        unsafe { _.alloc.free(_.name); }
        unsafe { _.alloc.free(_.version); }
        unsafe { _.alloc.free(_.description); }
        let i: usize = 0;
        while (i < _.endpoints.items.len) {
            _.endpoints.items[i].deinit(_.alloc);
            i += 1;
        }
        _.endpoints.deinit();
    }

    pub fn addEndpoint(*_, ep_name: string, subject: string): !void {
        _.endpoints.push(EndpointStats{
            name: unsafe { _.alloc.dupe(u8, ep_name) }?,
            subject: unsafe { _.alloc.dupe(u8, subject) }?,
        })?;
    }

    pub fn recordCall(*_, ep_name: string, elapsed_ns: u64, is_err: bool) {
        let i: usize = 0;
        while (i < _.endpoints.items.len) {
            if (std.mem.eql(u8, _.endpoints.items[i].name, ep_name)) {
                _.endpoints.items[i].num_requests += 1;
                if (is_err) { _.endpoints.items[i].num_errors += 1; }
                _.endpoints.items[i].total_processing_ns += elapsed_ns;
                return;
            }
            i += 1;
        }
    }

    pub fn pingJson(alloc: std.mem.Allocator): ![]u8 {
        return std.fmt.allocPrint(alloc, "{{\"type\":\"io.nats.micro.v1.ping_response\",\"name\":\"{s}\",\"version\":\"{s}\"}}", .{
            _.name, _.version,
        });
    }
}
