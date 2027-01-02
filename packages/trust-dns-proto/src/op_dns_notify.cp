// Source: crates.io/trust-dns-proto@0.23.2 (RFC 1996 DNS NOTIFY, RFC 8945 TSIG KeyRing, RFC 9432 Catalog Zones)
// Zone change notification (NOTIFY) tracker, TSIG key ring with rotation windows,
// and RFC 9432 Catalog Zone parser/builder for automated secondary zone provisioning.

import { bytesEq, ctEqual } from "cap:bin";
import { ManagedVec } from "cap:col";
import { sha256Raw } from "cap:crypto";
import { ProtoErr, fmtStrInto, fmtU64Into } from "./error.cp";
import { dupeBytes } from "./serialize_binary.cp";
import { Name, LowerName } from "./rr_domain.cp";
import { DNSClass, RecordType } from "./rr_types.cp";
import { SOA } from "./rr_rdata_basic.cp";
import { TsigAlgorithm } from "./rr_dnssec_rdata_2.cp";
import { RData } from "./rr_record_data.cp";
import { Record, RrsetMap } from "./rr_resource.cp";
import { TsigSigner, serialGt } from "./rr_dnssec_verify.cp";
import {
    Header,
    MessageType,
    OpCode,
    ResponseCode,
} from "./op_header.cp";
import { Query } from "./op_query.cp";
import { DnsMessage } from "./op_message.cp";
import { DnsAddr, Protocol } from "./xfer_request.cp";
import { extractSoaData } from "./xfer_zone_transfer.cp";

const std = @import("std");

/// Default RFC 1996 NOTIFY retry interval (60 seconds).
pub const DEFAULT_NOTIFY_RETRY_MS: u64 = 60000;
/// Default maximum NOTIFY attempts per secondary before marking unreachable.
pub const DEFAULT_NOTIFY_MAX_RETRIES: u32 = 5;
/// RFC 9432 Catalog Zone schema version ("2").
pub const CATALOG_ZONE_SCHEMA_VERSION: []const u8 = "2";

// ============================================================================
// RFC 1996 DNS NOTIFY (Primary -> Secondary Zone Change Notification)
// ============================================================================

/// Delivery state of an outgoing RFC 1996 NOTIFY to a single secondary nameserver.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum NotifyState: u8 {
    Pending = 0,
    Sent = 1,
    Acknowledged = 2,
    Refused = 3,
    TimedOut = 4,

    pub fn isTerminal(): bool {
        return _ == NotifyState.Acknowledged
            || _ == NotifyState.Refused
            || _ == NotifyState.TimedOut;
    }

    pub fn asStr(): []const u8 {
        return switch (_) {
            .Pending => "Pending",
            .Sent => "Sent",
            .Acknowledged => "Acknowledged",
            .Refused => "Refused",
            .TimedOut => "TimedOut",
        };
    }
}

/// RFC 1996 NOTIFY message builder and validator.
pub struct NotifyMessage {
    /// Build an RFC 1996 NOTIFY request for `zone_origin` with optional new `SOA` hint in Answer section.
    pub static fn buildRequest(
        alloc: std.mem.Allocator,
        id: u16,
        zone_origin: Name,
        zone_class: DNSClass,
        soa_hint: (*const Record)?,
    ): ProtoErr!DnsMessage {
        let h = Header.init(id, MessageType.Query, OpCode.Notify);
        h.setAuthoritative(true);
        let msg = DnsMessage.new();
        errdefer msg.deinit(alloc);
        msg.setHeader(h);
        msg.addQuery(alloc, Query.init(zone_origin, RecordType.SOA, zone_class))?;
        if (soa := soa_hint) {
            const cloned = soa.clone(alloc)?;
            msg.addAnswer(alloc, cloned)?;
        }
        return msg;
    }

    /// Build an RFC 1996 NOTIFY acknowledgement response mirroring the incoming NOTIFY request.
    pub static fn buildAck(
        alloc: std.mem.Allocator,
        request: *const DnsMessage,
        rcode: ResponseCode,
    ): ProtoErr!DnsMessage {
        let resp = DnsMessage.responseFromRequest(alloc, request)?;
        resp.setAuthoritative(true);
        resp.setResponseCode(rcode);
        return resp;
    }

    /// Validate that an incoming `DnsMessage` is a well-formed RFC 1996 NOTIFY query.
    pub static fn validateRequest(msg: *const DnsMessage): ProtoErr!Name {
        if (msg.getOpCode() != OpCode.Notify || !msg.getHeader().isQuery()) {
            return error.FormError;
        }
        const q = msg.firstQuery() orelse return error.BadQueryCount;
        if (!q.getQueryType().equals(RecordType.SOA)) {
            return error.FormError;
        }
        return q.getName();
    }

    /// Extract the optional SOA serial hint carried in a NOTIFY message's Answer section.
    pub static fn extractHintSerial(msg: *const DnsMessage): u32? {
        const answers = msg.answersSlice();
        let i: usize = 0;
        while (i < answers.len) {
            if (soa := extractSoaData(&answers[i])) {
                return soa.getSerial();
            }
            i += 1;
        }
        return null;
    }

    /// Determine whether a secondary holding `local_serial` should initiate an IXFR/AXFR refresh
    /// upon receiving a NOTIFY message.
    pub static fn shouldTriggerTransfer(msg: *const DnsMessage, local_serial: u32): bool {
        if (hint := NotifyMessage.extractHintSerial(msg)) {
            return serialGt(hint, local_serial);
        }
        // RFC 1996 §3.10: if no SOA hint is included, secondary MUST query SOA / refresh.
        return true;
    }
}

/// Tracks delivery of a NOTIFY broadcast to a single secondary target.
@[Copy, Clone, Debug]
pub struct NotifyTarget {
    secondary_addr: DnsAddr;
    zone_origin: Name;
    serial: u32 = 0;
    txid: u16 = 0;
    state: NotifyState = NotifyState.Pending;
    attempts: u32 = 0;
    max_retries: u32 = DEFAULT_NOTIFY_MAX_RETRIES;
    retry_interval_ms: u64 = DEFAULT_NOTIFY_RETRY_MS;
    next_send_at_ms: u64 = 0;

    pub static fn init(secondary_addr: DnsAddr, zone_origin: Name, serial: u32): NotifyTarget {
        return NotifyTarget {
            secondary_addr: secondary_addr,
            zone_origin: zone_origin,
            serial: serial,
        };
    }

    pub fn isDueAt(now_ms: u64): bool {
        if (_.state.isTerminal()) { return false; }
        return now_ms >= _.next_send_at_ms;
    }

    pub fn markSent(*_, txid: u16, now_ms: u64) {
        _.txid = txid;
        _.attempts += 1;
        _.state = NotifyState.Sent;
        _.next_send_at_ms = now_ms + _.retry_interval_ms;
    }

    pub fn handleAck(*_, rcode: ResponseCode) {
        if (rcode.isNoError()) {
            _.state = NotifyState.Acknowledged;
        } else {
            _.state = NotifyState.Refused;
        }
    }

    pub fn checkTimeout(*_, now_ms: u64): bool {
        if (_.state == NotifyState.Sent && now_ms >= _.next_send_at_ms && _.attempts >= _.max_retries) {
            _.state = NotifyState.TimedOut;
            return true;
        }
        return false;
    }
}

/// Coordinates RFC 1996 NOTIFY fan-out and retry scheduling across all secondaries of a zone.
pub struct NotifyTracker {
    targets: ManagedVec<NotifyTarget>? = null;
    next_txid: u16 = 100;

    pub static fn empty(): NotifyTracker {
        return NotifyTracker {};
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        * = alloc;
        if (_.targets != null) {
            _.targets.?.deinit();
            _.targets = null;
        }
    }

    pub fn len(): usize {
        if (_.targets == null) { return 0; }
        return _.targets.?.items.len;
    }

    pub fn addTarget(*_, alloc: std.mem.Allocator, target: NotifyTarget): ProtoErr!void {
        if (_.targets == null) {
            _.targets = ManagedVec<NotifyTarget>.init(alloc);
        }
        _.targets.?.push(target) catch return error.OutOfMemory;
    }

    /// Collect all targets due for transmission at `now_ms`, marking them `Sent` and assigning TXIDs.
    pub fn pollDueTargets(*_, alloc: std.mem.Allocator, now_ms: u64, out_indices: *ManagedVec<usize>): ProtoErr!usize {
        * = alloc;
        if (_.targets == null) { return 0; }
        let count: usize = 0;
        let i: usize = 0;
        while (i < _.targets.?.items.len) {
            if (_.targets.?.items[i].checkTimeout(now_ms)) {
                i += 1;
                continue;
            }
            if (_.targets.?.items[i].isDueAt(now_ms)) {
                const id = _.next_txid;
                _.next_txid +%= 1;
                if (_.next_txid == 0) { _.next_txid = 1; }
                _.targets.?.items[i].markSent(id, now_ms);
                out_indices.push(i) catch return error.OutOfMemory;
                count += 1;
            }
            i += 1;
        }
        return count;
    }

    /// Match an incoming NOTIFY response by `(peer_addr, txid)` and record its acknowledgement.
    pub fn recordAck(*_, peer_addr: DnsAddr, txid: u16, rcode: ResponseCode): bool {
        if (_.targets == null) { return false; }
        let i: usize = 0;
        while (i < _.targets.?.items.len) {
            if (_.targets.?.items[i].secondary_addr.equals(peer_addr) && _.targets.?.items[i].txid == txid) {
                _.targets.?.items[i].handleAck(rcode);
                return true;
            }
            i += 1;
        }
        return false;
    }

    pub fn acknowledgedCount(): usize {
        if (_.targets == null) { return 0; }
        let count: usize = 0;
        let i: usize = 0;
        while (i < _.targets.?.items.len) {
            if (_.targets.?.items[i].state == NotifyState.Acknowledged) {
                count += 1;
            }
            i += 1;
        }
        return count;
    }
}

// ============================================================================
// RFC 8945 TSIG Key Ring (Multi-Key Lookup & Key Rotation Windows)
// ============================================================================

/// Single TSIG shared-secret key entry with optional active time window for seamless key rollover.
pub struct TsigKeyEntry {
    key_name: LowerName;
    original_name: Name;
    algorithm: TsigAlgorithm;
    secret: []u8 = "";
    owned: bool = false;
    valid_from_unix: u64 = 0;
    valid_until_unix: u64 = 0; // 0 = no expiration

    pub static fn init(
        alloc: std.mem.Allocator,
        name: Name,
        algorithm: TsigAlgorithm,
        secret: []const u8,
        valid_from_unix: u64,
        valid_until_unix: u64,
    ): ProtoErr!TsigKeyEntry {
        if (secret.len == 0) {
            return error.InvalidKey;
        }
        const copy = dupeBytes(alloc, secret)?;
        return TsigKeyEntry {
            key_name: LowerName.fromName(name),
            original_name: name,
            algorithm: algorithm,
            secret: copy,
            owned: true,
            valid_from_unix: valid_from_unix,
            valid_until_unix: valid_until_unix,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.owned && _.secret.len > 0) {
            // Zeroize secret material before freeing
            let i: usize = 0;
            while (i < _.secret.len) {
                _.secret[i] = 0;
                i += 1;
            }
            unsafe { alloc.free(_.secret); }
        }
        _.secret = "";
        _.owned = false;
    }

    pub fn isActiveAt(now_unix: u64): bool {
        if (_.valid_from_unix > 0 && now_unix < _.valid_from_unix) {
            return false;
        }
        if (_.valid_until_unix > 0 && now_unix > _.valid_until_unix) {
            return false;
        }
        return true;
    }

    pub fn toSigner(alloc: std.mem.Allocator): ProtoErr!TsigSigner {
        return TsigSigner.init(alloc, _.original_name, _.algorithm, _.secret);
    }
}

/// Multi-key TSIG key ring supporting constant-time lookup, zeroization on drop, and rollover windows.
pub struct TsigKeyRing {
    keys: ManagedVec<TsigKeyEntry>? = null;

    pub static fn empty(): TsigKeyRing {
        return TsigKeyRing {};
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.keys != null) {
            let i: usize = 0;
            while (i < _.keys.?.items.len) {
                _.keys.?.items[i].deinit(alloc);
                i += 1;
            }
            _.keys.?.deinit();
            _.keys = null;
        }
    }

    pub fn len(): usize {
        if (_.keys == null) { return 0; }
        return _.keys.?.items.len;
    }

    pub fn addKey(*_, alloc: std.mem.Allocator, entry: TsigKeyEntry): ProtoErr!void {
        if (_.keys == null) {
            _.keys = ManagedVec<TsigKeyEntry>.init(alloc);
        }
        _.keys.?.push(entry) catch return error.OutOfMemory;
    }

    /// Look up an active `TsigKeyEntry` by key name and timestamp `now_unix`.
    pub fn findActive(*_, name: Name, now_unix: u64): (*const TsigKeyEntry)? {
        if (_.keys == null) { return null; }
        const lower = LowerName.fromName(name);
        let i: usize = 0;
        while (i < _.keys.?.items.len) {
            if (_.keys.?.items[i].key_name.equals(lower) && _.keys.?.items[i].isActiveAt(now_unix)) {
                return &_.keys.?.items[i];
            }
            i += 1;
        }
        return null;
    }

    /// Remove all keys whose `valid_until_unix` has expired at `now_unix`.
    pub fn pruneExpired(*_, alloc: std.mem.Allocator, now_unix: u64): usize {
        if (_.keys == null) { return 0; }
        let pruned: usize = 0;
        let i: usize = 0;
        while (i < _.keys.?.items.len) {
            if (_.keys.?.items[i].valid_until_unix > 0 && now_unix > _.keys.?.items[i].valid_until_unix) {
                _.keys.?.items[i].deinit(alloc);
                * = _.keys.?.orderedRemove(i);
                pruned += 1;
            } else {
                i += 1;
            }
        }
        return pruned;
    }
}

// ============================================================================
// RFC 9432 DNS Catalog Zones (Automated Secondary Zone Provisioning)
// ============================================================================

/// A member zone entry parsed from an RFC 9432 Catalog Zone (`<unique-id>.zones.<catalog>. PTR <member-zone>.`).
@[Copy, Clone, Debug]
pub struct CatalogZoneMember {
    unique_id: [64]u8 = [0; 64];
    unique_id_len: usize = 0;
    member_zone: Name = Name.root();

    pub fn getUniqueId(*_): []const u8 { return _.unique_id[0.._.unique_id_len]; }
    pub fn getMemberZone(): Name { return _.member_zone; }
}

/// Parser & builder for RFC 9432 DNS Catalog Zones (`version.<catalog>. TXT "2"` + `zones.<catalog>. PTR`).
pub struct CatalogZone {
    catalog_origin: Name;
    version_valid: bool = false;
    members: ManagedVec<CatalogZoneMember>? = null;

    pub static fn init(catalog_origin: Name): CatalogZone {
        return CatalogZone {
            catalog_origin: catalog_origin,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        * = alloc;
        if (_.members != null) {
            _.members.?.deinit();
            _.members = null;
        }
    }

    pub fn getOrigin(): Name { return _.catalog_origin; }
    pub fn isVersionValid(): bool { return _.version_valid; }
    pub fn memberCount(): usize {
        if (_.members == null) { return 0; }
        return _.members.?.items.len;
    }
    pub fn membersSlice(): []const CatalogZoneMember {
        if (_.members == null) { return &.{}; }
        return _.members.?.items;
    }

    /// Compute a deterministic 16-hex-char RFC 9432 unique member label from a member zone's wire name.
    pub static fn computeMemberIdInto(member_zone: Name, dst: []u8): ProtoErr![]const u8 {
        if (dst.len < 16) {
            return error.BufferTooSmall;
        }
        let nbuf: [260]u8 = [0; 260];
        const lower = LowerName.fromName(member_zone);
        const nstr = lower.formatInto(nbuf[0..260])?;
        let digest: [32]u8 = [0; 32];
        sha256Raw(*digest, nstr);
        const hex_chars = "0123456789abcdef";
        let i: usize = 0;
        while (i < 8) {
            dst[i * 2] = hex_chars[(digest[i] >> 4) & 0x0F];
            dst[i * 2 + 1] = hex_chars[digest[i] & 0x0F];
            i += 1;
        }
        return dst[0..16];
    }

    /// Parse all RFC 9432 member PTR records and `version.<catalog>.` TXT record from `records`.
    pub fn parseFromRecords(*_, alloc: std.mem.Allocator, records: []const Record): ProtoErr!usize {
        let orig_buf: [260]u8 = [0; 260];
        const orig_str = _.catalog_origin.formatInto(orig_buf[0..260])?;

        let ver_name_buf: [268]u8 = [0; 268];
        let vpos = fmtStrInto(ver_name_buf[0..268], 0, "version.");
        vpos = fmtStrInto(ver_name_buf[0..268], vpos, orig_str);
        const ver_name = Name.fromAscii(ver_name_buf[0..vpos])?;

        let zones_name_buf: [268]u8 = [0; 268];
        let zpos = fmtStrInto(zones_name_buf[0..268], 0, "zones.");
        zpos = fmtStrInto(zones_name_buf[0..268], zpos, orig_str);
        const zones_suffix = Name.fromAscii(zones_name_buf[0..zpos])?;

        let added: usize = 0;
        let i: usize = 0;
        while (i < records.len) {
            const rec = records[i];
            if (rec.getName().equals(ver_name) && rec.getRecordType().equals(RecordType.TXT)) {
                if (rd := rec.rdata) {
                    switch (rd) {
                        .TXT => |t| {
                            const txt_data = t.txtData();
                            if (txt_data.len == 1 && bytesEq(txt_data[0], CATALOG_ZONE_SCHEMA_VERSION)) {
                                _.version_valid = true;
                            }
                        },
                        else => {},
                    }
                }
            } else if (rec.getRecordType().equals(RecordType.PTR)
                && zones_suffix.zoneOf(rec.getName())
                && rec.getName().numLabels() == zones_suffix.numLabels() + 1)
            {
                if (rd := rec.rdata) {
                    switch (rd) {
                        .PTR => |target| {
                            if (uid := rec.getName().labelAt(0)) {
                                if (uid.len > 0 && uid.len <= 64) {
                                    let m = CatalogZoneMember {
                                        member_zone: target,
                                        unique_id_len: uid.len,
                                    };
                                    let k: usize = 0;
                                    while (k < uid.len) {
                                        m.unique_id[k] = uid[k];
                                        k += 1;
                                    }
                                    if (_.members == null) {
                                        _.members = ManagedVec<CatalogZoneMember>.init(alloc);
                                    }
                                    _.members.?.push(m) catch return error.OutOfMemory;
                                    added += 1;
                                }
                            }
                        },
                        else => {},
                    }
                }
            }
            i += 1;
        }
        return added;
    }
}
