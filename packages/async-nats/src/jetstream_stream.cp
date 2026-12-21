// NATS JetStream Stream Engine: StreamConfig, StreamState, PublishAck, deduplication, CAS, retention & purge
// Ported from crates.io/async-nats@0.53.0 src/jetstream/{stream,publish,account,response}.rs
const std = @import("std");
import { ManagedVec } from "cap:col";

import { NatsErr } from "./errors.cp";
import { subjectMatches } from "./subject.cp";
import {
    HeaderMap, HDR_NATS_MSG_ID, HDR_NATS_EXPECTED_LAST_SEQ,
    HDR_NATS_EXPECTED_LAST_SUBJECT_SEQ, HDR_NATS_EXPECTED_LAST_MSG_ID,
} from "./header.cp";

pub enum RetentionPolicy {
    Limits,
    Interest,
    WorkQueue,
}

pub enum DiscardPolicy {
    Old,
    New,
}

pub enum StorageType {
    File,
    Memory,
}

pub enum CompressionKind {
    None,
    S2,
}

pub struct StreamConfig {
    pub name: string;
    pub subjects: []const string = &.{},
    pub retention: RetentionPolicy = .Limits,
    pub discard: DiscardPolicy = .Old,
    pub storage: StorageType = .Memory,
    pub compression: CompressionKind = .None,
    pub max_messages: i64 = -1,
    pub max_messages_per_subject: i64 = -1,
    pub max_bytes: i64 = -1,
    pub max_age_ns: u64 = 0,
    pub max_msg_size: i32 = -1,
    pub num_replicas: usize = 1,
    pub duplicate_window_ns: u64 = 120000000000, // 2 minutes
    pub allow_direct: bool = true,
    pub allow_rollup: bool = false,
    pub deny_delete: bool = false,
    pub deny_purge: bool = false,
    pub sealed: bool = false;
}

pub struct StreamState {
    pub messages: u64 = 0;
    pub bytes: u64 = 0;
    pub first_sequence: u64 = 0;
    pub last_sequence: u64 = 0;
    pub consumer_count: usize = 0;
    pub deleted_count: u64 = 0;
}

pub struct PublishAck {
    pub stream: string;
    pub sequence: u64;
    pub domain: string = "";
    pub duplicate: bool = false;
}

pub struct StoredMessage {
    pub sequence: u64;
    pub subject: []u8;
    pub payload: []u8;
    pub headers: HeaderMap? = null;
    pub msg_id: ([]u8)? = null;
    pub timestamp_ns: i64 = 0;
    pub deleted: bool = false;

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.subject); }
        unsafe { alloc.free(_.payload); }
        if (h := _.headers) {
            let hm = h;
            hm.deinit();
        }
        if (mid := _.msg_id) { unsafe { alloc.free(mid); } }
    }
}

pub struct JetStreamStream {
    pub alloc: std.mem.Allocator;
    pub name: []u8;
    pub subjects: std.ArrayListUnmanaged([]u8);
    pub config: StreamConfig;
    pub messages: std.ArrayListUnmanaged(StoredMessage);
    pub msg_id_index: std.StringHashMapUnmanaged(u64);
    pub last_seq_by_subject: std.StringHashMapUnmanaged(u64);
    pub last_seq: u64 = 0;
    pub total_bytes: u64 = 0;
    pub live_count: u64 = 0;
    pub deleted_count: u64 = 0;

    pub static fn init(alloc: std.mem.Allocator, cfg: StreamConfig): !JetStreamStream {
        const ndup = unsafe { alloc.dupe(u8, cfg.name) }?;
        errdefer { unsafe { alloc.free(ndup); } }
        let subs = ManagedVec<[]u8>.init(alloc);
        errdefer {
            let k: usize = 0;
            while (k < subs.items.len) { unsafe { alloc.free(subs.items[k]); } k += 1; }
            subs.deinit();
        }
        let i: usize = 0;
        while (i < cfg.subjects.len) {
            subs.push(unsafe { alloc.dupe(u8, cfg.subjects[i]) }?)?;
            i += 1;
        }
        return JetStreamStream{
            alloc: alloc,
            name: ndup,
            subjects: subs,
            config: cfg,
            messages: std.ArrayListUnmanaged(StoredMessage).empty,
            msg_id_index: std.StringHashMapUnmanaged(u64).empty,
            last_seq_by_subject: std.StringHashMapUnmanaged(u64).empty,
        };
    }

    pub fn deinit(*_) {
        unsafe { _.alloc.free(_.name); }
        let i: usize = 0;
        while (i < _.subjects.items.len) { unsafe { _.alloc.free(_.subjects.items[i]); } i += 1; }
        _.subjects.deinit(_.alloc);
        i = 0;
        while (i < _.messages.items.len) { _.messages.items[i].deinit(_.alloc); i += 1; }
        _.messages.deinit(_.alloc);
        let kit = _.last_seq_by_subject.keyIterator();
        while (kp := kit.next()) { unsafe { _.alloc.free(kp.*); } }
        _.last_seq_by_subject.deinit(_.alloc);
        _.msg_id_index.deinit(_.alloc);
    }

    pub fn matchesSubject(subject: string): bool {
        let i: usize = 0;
        while (i < _.subjects.items.len) {
            if (subjectMatches(_.subjects.items[i], subject)) { return true; }
            i += 1;
        }
        return false;
    }

    pub fn state(): StreamState {
        let first_seq: u64 = 0;
        let i: usize = 0;
        while (i < _.messages.items.len) {
            if (!_.messages.items[i].deleted) {
                first_seq = _.messages.items[i].sequence;
                break;
            }
            i += 1;
        }
        return StreamState{
            messages: _.live_count,
            bytes: _.total_bytes,
            first_sequence: first_seq,
            last_sequence: _.last_seq,
            consumer_count: 0,
            deleted_count: _.deleted_count,
        };
    }

    // Publish a message into the stream with optional Nats-Msg-Id dedup and optimistic concurrency (CAS) headers
    pub fn publish(
        *_,
        subject: string,
        headers: (*const HeaderMap)?,
        payload: []const u8,
    ): !PublishAck {
        if (_.config.sealed) {
            return NatsErr.BucketSealed;
        }
        if (_.config.max_msg_size > 0 && payload.len > (_.config.max_msg_size as usize)) {
            return NatsErr.MaxPayloadExceeded;
        }

        // Check headers for dedup and CAS expectations
        let msg_id_str: string? = null;
        if (hptr := headers) {
            if (mid := hptr.get(HDR_NATS_MSG_ID)) {
                msg_id_str = mid;
                if (existing_seq := _.msg_id_index.get(mid)) {
                    return PublishAck{
                        stream: _.name,
                        sequence: existing_seq,
                        duplicate: true,
                    };
                }
            }
            if (exp_seq_s := hptr.get(HDR_NATS_EXPECTED_LAST_SEQ)) {
                const exp_seq = std.fmt.parseInt(u64, exp_seq_s, 10) catch return NatsErr.InvalidHeader;
                if (_.last_seq != exp_seq) {
                    return NatsErr.WrongLastSequence;
                }
            }
            if (exp_sub_seq_s := hptr.get(HDR_NATS_EXPECTED_LAST_SUBJECT_SEQ)) {
                const exp_sub_seq = std.fmt.parseInt(u64, exp_sub_seq_s, 10) catch return NatsErr.InvalidHeader;
                const cur_sub_seq = _.last_seq_by_subject.get(subject) orelse 0;
                if (cur_sub_seq != exp_sub_seq) {
                    return NatsErr.WrongLastSequence;
                }
            }
        }

        _.last_seq += 1;
        const seq = _.last_seq;
        const sdup = unsafe { _.alloc.dupe(u8, subject) }?;
        errdefer { unsafe { _.alloc.free(sdup); } }
        const pdup = unsafe { _.alloc.dupe(u8, payload) }?;
        errdefer { unsafe { _.alloc.free(pdup); } }
        let hclone: HeaderMap? = null;
        if (hptr := headers) {
            hclone = hptr.clone(_.alloc)?;
        }
        let mid_dup: ([]u8)? = null;
        if (ms := msg_id_str) {
            mid_dup = unsafe { _.alloc.dupe(u8, ms) }?;
        }

        _.messages.append(_.alloc, StoredMessage{
            sequence: seq,
            subject: sdup,
            payload: pdup,
            headers: hclone,
            msg_id: mid_dup,
            timestamp_ns: 0,
            deleted: false,
        })?;
        if (md := mid_dup) {
            _.msg_id_index.put(_.alloc, md, seq)?;
        }

        if (existing_ptr := _.last_seq_by_subject.getPtr(subject)) {
            existing_ptr.* = seq;
        } else {
            const skey = unsafe { _.alloc.dupe(u8, subject) }?;
            _.last_seq_by_subject.put(_.alloc, skey, seq)?;
        }

        _.live_count += 1;
        _.total_bytes += payload.len as u64;
        _.enforceLimits();

        return PublishAck{
            stream: _.name,
            sequence: seq,
            duplicate: false,
        };
    }

    fn enforceLimits(*_) {
        if (_.config.max_messages > 0) {
            const max_m = _.config.max_messages as u64;
            let i: usize = 0;
            while (_.live_count > max_m && i < _.messages.items.len) {
                if (!_.messages.items[i].deleted) {
                    _.messages.items[i].deleted = true;
                    _.live_count -= 1;
                    _.deleted_count += 1;
                    _.total_bytes -= _.messages.items[i].payload.len as u64;
                }
                i += 1;
            }
        }
    }

    pub fn getMessage(sequence: u64): (*const StoredMessage)? {
        let i: usize = 0;
        while (i < _.messages.items.len) {
            const m = &_.messages.items[i];
            if (m.sequence == sequence) {
                if (m.deleted) { return null; }
                return m;
            }
            i += 1;
        }
        return null;
    }

    pub fn getLastMessageForSubject(subject: string): (*const StoredMessage)? {
        const seq = _.last_seq_by_subject.get(subject) orelse return null;
        return _.getMessage(seq);
    }

    pub fn deleteMessage(*_, sequence: u64): !bool {
        if (_.config.deny_delete) { return NatsErr.BucketSealed; }
        let i: usize = 0;
        while (i < _.messages.items.len) {
            if (_.messages.items[i].sequence == sequence && !_.messages.items[i].deleted) {
                _.messages.items[i].deleted = true;
                _.live_count -= 1;
                _.deleted_count += 1;
                _.total_bytes -= _.messages.items[i].payload.len as u64;
                return true;
            }
            i += 1;
        }
        return false;
    }

    pub fn purge(*_, filter_subject: string?): !u64 {
        if (_.config.deny_purge) { return NatsErr.BucketSealed; }
        let purged: u64 = 0;
        let i: usize = 0;
        while (i < _.messages.items.len) {
            if (!_.messages.items[i].deleted) {
                const match_ok = if (fs := filter_subject)
                    subjectMatches(fs, _.messages.items[i].subject)
                else
                    true;
                if (match_ok) {
                    _.messages.items[i].deleted = true;
                    _.live_count -= 1;
                    _.deleted_count += 1;
                    _.total_bytes -= _.messages.items[i].payload.len as u64;
                    purged += 1;
                }
            }
            i += 1;
        }
        return purged;
    }

    pub fn seal(*_) {
        _.config.sealed = true;
    }
}
