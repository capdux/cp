// Core NATS Client, Message, Subscription, Queue Group Router, and In-Process NatsBroker
// Ported from crates.io/async-nats@0.53.0 src/{client,message,lib}.rs
const std = @import("std");
import { ManagedVec } from "cap:col";

import { NatsErr, StatusCode } from "./errors.cp";
import { isValidPublishSubject, isValidSubscribeSubject, subjectMatches, Nuid } from "./subject.cp";
import { HeaderMap } from "./header.cp";

pub struct NatsMessage {
    pub alloc: std.mem.Allocator;
    pub subject: []u8;
    pub reply: ([]u8)? = null;
    pub payload: []u8;
    pub headers: HeaderMap? = null;
    pub status: StatusCode? = null;
    pub description: ([]u8)? = null;
    pub length: usize = 0;

    pub static fn init(
        alloc: std.mem.Allocator,
        subject: string,
        reply: string?,
        payload: []const u8,
        headers: HeaderMap?,
    ): !NatsMessage {
        const sdup = unsafe { alloc.dupe(u8, subject) }?;
        errdefer { unsafe { alloc.free(sdup); } }
        let rdup: ([]u8)? = null;
        if (r := reply) {
            rdup = unsafe { alloc.dupe(u8, r) }?;
        }
        errdefer {
            if (rd := rdup) { unsafe { alloc.free(rd); } }
        }
        const pdup = unsafe { alloc.dupe(u8, payload) }?;
        let st: StatusCode? = null;
        if (h := headers) {
            st = h.status;
        }
        return NatsMessage{
            alloc: alloc,
            subject: sdup,
            reply: rdup,
            payload: pdup,
            headers: headers,
            status: st,
            description: null,
            length: payload.len,
        };
    }

    pub fn deinit(*_) {
        if (_.subject.len > 0) { unsafe { _.alloc.free(_.subject); } }
        if (r := _.reply) { unsafe { _.alloc.free(r); } }
        if (_.payload.len > 0) { unsafe { _.alloc.free(_.payload); } }
        if (h := _.headers) {
            let hm = h;
            hm.deinit();
        }
        if (d := _.description) { unsafe { _.alloc.free(d); } }
    }

    pub fn clone(alloc: std.mem.Allocator): !NatsMessage {
        let hclone: HeaderMap? = null;
        if (h := _.headers) {
            hclone = h.clone(alloc)?;
        }
        return NatsMessage.init(alloc, _.subject, _.reply, _.payload, hclone);
    }
}

pub type Message = NatsMessage;

pub struct Statistics {
    pub in_bytes: u64 = 0;
    pub out_bytes: u64 = 0;
    pub in_messages: u64 = 0;
    pub out_messages: u64 = 0;
    pub reconnects: u64 = 0;
}

pub struct SubscriptionEntry {
    pub sid: u64;
    pub subject: []u8;
    pub queue_group: ([]u8)? = null;
    pub max_msgs: u64? = null;
    pub delivered: u64 = 0;
    pub active: bool = true;
    pub inbox: std.ArrayListUnmanaged(NatsMessage);

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.subject); }
        if (q := _.queue_group) { unsafe { alloc.free(q); } }
        let i: usize = 0;
        while (i < _.inbox.items.len) {
            _.inbox.items[i].deinit();
            i += 1;
        }
        _.inbox.deinit(alloc);
    }
}

// Local NATS Broker/Client supporting wildcard routing (* / >), Queue Groups, Headers, and Request-Reply
pub struct Client {
    pub alloc: std.mem.Allocator;
    pub subs: std.ArrayListUnmanaged(SubscriptionEntry);
    pub next_sid: u64 = 1;
    pub queue_rr: u64 = 0;
    pub nuid: Nuid;
    pub stats: Statistics = Statistics{},
    pub max_payload: usize = 1048576;
    pub closed: bool = false;

    pub static fn connectLocal(alloc: std.mem.Allocator): Client {
        return Client{
            alloc: alloc,
            subs: std.ArrayListUnmanaged(SubscriptionEntry).empty,
            next_sid: 1,
            queue_rr: 0,
            nuid: Nuid.init(),
            stats: Statistics{},
            max_payload: 1048576,
            closed: false,
        };
    }

    pub fn deinit(*_) {
        let i: usize = 0;
        while (i < _.subs.items.len) {
            _.subs.items[i].deinit(_.alloc);
            i += 1;
        }
        _.subs.deinit(_.alloc);
    }

    pub fn close(*_) {
        _.closed = true;
    }

    pub fn newInbox(*_, alloc: std.mem.Allocator): ![]u8 {
        return _.nuid.newInbox(alloc, "_INBOX");
    }

    pub fn subscribe(*_, subject: string): !u64 {
        return _.queueSubscribe(subject, null);
    }

    pub fn queueSubscribe(*_, subject: string, queue_group: string?): !u64 {
        if (_.closed) { return NatsErr.ConnectionClosed; }
        if (!isValidSubscribeSubject(subject)) { return NatsErr.InvalidSubject; }
        const sid = _.next_sid;
        _.next_sid += 1;
        const sdup = unsafe { _.alloc.dupe(u8, subject) }?;
        errdefer { unsafe { _.alloc.free(sdup); } }
        let qdup: ([]u8)? = null;
        if (q := queue_group) {
            qdup = unsafe { _.alloc.dupe(u8, q) }?;
        }
        _.subs.append(_.alloc, SubscriptionEntry{
            sid: sid,
            subject: sdup,
            queue_group: qdup,
            inbox: std.ArrayListUnmanaged(NatsMessage).empty,
        })?;
        return sid;
    }

    pub fn unsubscribe(*_, sid: u64, max_msgs: u64?): !void {
        let i: usize = 0;
        while (i < _.subs.items.len) {
            if (_.subs.items[i].sid == sid) {
                if (m := max_msgs) {
                    _.subs.items[i].max_msgs = m;
                    if (_.subs.items[i].delivered >= m) {
                        _.subs.items[i].active = false;
                    }
                } else {
                    _.subs.items[i].active = false;
                }
                return;
            }
            i += 1;
        }
    }

    pub fn publish(*_, subject: string, payload: []const u8): !void {
        return _.publishFull(subject, null, null, payload);
    }

    pub fn publishWithReply(*_, subject: string, reply: string, payload: []const u8): !void {
        return _.publishFull(subject, reply, null, payload);
    }

    pub fn publishWithHeaders(*_, subject: string, headers: *const HeaderMap, payload: []const u8): !void {
        return _.publishFull(subject, null, headers, payload);
    }

    pub fn publishFull(
        *_,
        subject: string,
        reply: string?,
        headers: (*const HeaderMap)?,
        payload: []const u8,
    ): !void {
        if (_.closed) { return NatsErr.ConnectionClosed; }
        if (!isValidPublishSubject(subject)) { return NatsErr.InvalidSubject; }
        if (payload.len > _.max_payload) { return NatsErr.MaxPayloadExceeded; }

        _.stats.out_messages += 1;
        _.stats.out_bytes += payload.len as u64;

        // Track already-dispatched queue groups for this publish
        let dispatched_groups = std.StringHashMapUnmanaged(bool).empty;
        defer dispatched_groups.deinit(_.alloc);

        let i: usize = 0;
        while (i < _.subs.items.len) {
            let sub = &_.subs.items[i];
            if (!sub.active || !subjectMatches(sub.subject, subject)) {
                i += 1;
                continue;
            }
            if (qg := sub.queue_group) {
                if (dispatched_groups.contains(qg)) {
                    i += 1;
                    continue;
                }
                // Collect all active matching subscribers in this queue group and pick one round-robin
                let group_indices = ManagedVec<usize>.init(_.alloc);
                let j = i;
                while (j < _.subs.items.len) {
                    const cand = &_.subs.items[j];
                    if (cand.active && subjectMatches(cand.subject, subject)) {
                        if (cq := cand.queue_group) {
                            if (std.mem.eql(u8, cq, qg)) {
                                group_indices.push(j)?;
                            }
                        }
                    }
                    j += 1;
                }
                if (group_indices.items.len > 0) {
                    const chosen_idx = group_indices.items[(_.queue_rr as usize) % group_indices.items.len];
                    _.queue_rr += 1;
                    _.deliverToSub(&_.subs.items[chosen_idx], subject, reply, headers, payload)?;
                    dispatched_groups.put(_.alloc, qg, true)?;
                }
            } else {
                _.deliverToSub(sub, subject, reply, headers, payload)?;
            }
            i += 1;
        }
    }

    fn deliverToSub(
        *_,
        sub: *SubscriptionEntry,
        subject: string,
        reply: string?,
        headers: (*const HeaderMap)?,
        payload: []const u8,
    ): !void {
        let hclone: HeaderMap? = null;
        if (hptr := headers) {
            hclone = hptr.clone(_.alloc)?;
        }
        const msg = NatsMessage.init(_.alloc, subject, reply, payload, hclone)?;
        sub.inbox.append(_.alloc, msg)?;
        sub.delivered += 1;
        _.stats.in_messages += 1;
        _.stats.in_bytes += payload.len as u64;
        if (lim := sub.max_msgs) {
            if (sub.delivered >= lim) {
                sub.active = false;
            }
        }
    }

    // Pop next message from subscription `sid` (FIFO)
    pub fn nextMessage(*_, sid: u64): NatsMessage? {
        let i: usize = 0;
        while (i < _.subs.items.len) {
            if (_.subs.items[i].sid == sid) {
                if (_.subs.items[i].inbox.items.len == 0) { return null; }
                return _.subs.items[i].inbox.orderedRemove(0);
            }
            i += 1;
        }
        return null;
    }

    pub fn pendingCount(sid: u64): usize {
        let i: usize = 0;
        while (i < _.subs.items.len) {
            if (_.subs.items[i].sid == sid) {
                return _.subs.items[i].inbox.items.len;
            }
            i += 1;
        }
        return 0;
    }
}
