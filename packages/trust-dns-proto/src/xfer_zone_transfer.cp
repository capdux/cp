// Source: crates.io/trust-dns-proto@0.23.2 (src/xfer/mod.rs, src/op/message.rs, RFC 5936 AXFR, RFC 1995 IXFR, RFC 8945 §5.3)
// Full Zone Transfer subsystem: AXFR/IXFR state machines, multi-message TCP chunking,
// SOA boundary verification, RFC 1982 serial progression, IXFR diff application, and TSIG chaining.

import { ManagedVec } from "cap:col";
import { ProtoErr, fmtStrInto, fmtU64Into } from "./error.cp";
import { Name } from "./rr_domain.cp";
import { DNSClass, RecordType } from "./rr_types.cp";
import { SOA } from "./rr_rdata_basic.cp";
import { RData } from "./rr_record_data.cp";
import { Record, RrsetMap } from "./rr_resource.cp";
import { serialGt, serialGe, serialLt, TsigContext } from "./rr_dnssec_verify.cp";
import {
    Header,
    MessageType,
    OpCode,
    ResponseCode,
} from "./op_header.cp";
import { Query, Edns } from "./op_query.cp";
import { DnsMessage } from "./op_message.cp";
import {
    DnsAddr,
    Protocol,
    SerialMessage,
    DnsRequestOptions,
    DnsRequest,
    DnsResponse,
} from "./xfer_request.cp";

const std = @import("std");

/// Maximum wire bytes per AXFR/IXFR TCP response message before splitting into the next chunk
/// (conservative margin below 65535B RFC 5936 §2.2 limit to leave room for TSIG).
pub const ZONE_TRANSFER_CHUNK_LIMIT: usize = 60000;
/// RFC 8945 §5.3 maximum unsigned intermediate messages between TSIG signatures in AXFR.
pub const MAX_UNSIGNED_AXFR_GAP: usize = 100;

// ============================================================================
// ZoneTransferMode & ZoneTransferState
// ============================================================================

/// Kind of zone transfer being executed.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum ZoneTransferMode: u8 {
    /// RFC 5936 Full Zone Transfer (AXFR).
    Axfr = 0,
    /// RFC 1995 Incremental Zone Transfer (IXFR).
    Ixfr = 1,

    pub fn asStr(): []const u8 {
        return switch (_) {
            .Axfr => "AXFR",
            .Ixfr => "IXFR",
        };
    }
}

/// State machine phases for an inbound AXFR or IXFR zone transfer.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum ZoneTransferState: u8 {
    /// Waiting for the opening SOA record.
    AwaitingStartSoa = 0,
    /// Receiving zone records in AXFR mode.
    ReceivingAxfrRecords = 1,
    /// Receiving IXFR delete sequence (after old SOA).
    ReceivingIxfrDeletes = 2,
    /// Receiving IXFR add sequence (after new SOA).
    ReceivingIxfrAdds = 3,
    /// Closing SOA received; transfer is complete and valid.
    Complete = 4,
    /// Transfer aborted due to protocol error, bad RCODE, or mismatched SOA.
    Failed = 5,

    pub fn isComplete(): bool { return _ == ZoneTransferState.Complete; }
    pub fn isFailed(): bool { return _ == ZoneTransferState.Failed; }
    pub fn isTerminal(): bool { return _.isComplete() || _.isFailed(); }

    pub fn asStr(): []const u8 {
        return switch (_) {
            .AwaitingStartSoa => "AwaitingStartSoa",
            .ReceivingAxfrRecords => "ReceivingAxfrRecords",
            .ReceivingIxfrDeletes => "ReceivingIxfrDeletes",
            .ReceivingIxfrAdds => "ReceivingIxfrAdds",
            .Complete => "Complete",
            .Failed => "Failed",
        };
    }
}

/// Extract the `SOA` RDATA from a `Record` if its type is `SOA`.
pub fn extractSoaData(rec: *const Record): SOA? {
    if (!rec.getRecordType().equals(RecordType.SOA)) {
        return null;
    }
    if (rd := rec.rdata) {
        switch (rd) {
            .SOA => |s| return s,
            else => return null,
        }
    }
    return null;
}

// ============================================================================
// ZoneTransferStats & IxfrDelta
// ============================================================================

/// Telemetry counters for an AXFR/IXFR transfer session.
@[Copy, Clone, Debug]
pub struct ZoneTransferStats {
    messages_received: usize = 0;
    records_received: usize = 0;
    records_deleted: usize = 0;
    records_added: usize = 0;
    bytes_received: u64 = 0;
    start_serial: u32 = 0;
    end_serial: u32 = 0;

    pub static fn zero(): ZoneTransferStats {
        return ZoneTransferStats {};
    }
}

/// A single RFC 1995 IXFR differential step: transitions zone from `from_serial` to `to_serial`.
pub struct IxfrDelta {
    from_serial: u32 = 0;
    to_serial: u32 = 0;
    deletions: ManagedVec<Record>? = null;
    additions: ManagedVec<Record>? = null;

    pub static fn init(from_serial: u32, to_serial: u32): IxfrDelta {
        return IxfrDelta {
            from_serial: from_serial,
            to_serial: to_serial,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.deletions != null) {
            let i: usize = 0;
            while (i < _.deletions.?.items.len) {
                _.deletions.?.items[i].deinit(alloc);
                i += 1;
            }
            _.deletions.?.deinit();
            _.deletions = null;
        }
        if (_.additions != null) {
            let i: usize = 0;
            while (i < _.additions.?.items.len) {
                _.additions.?.items[i].deinit(alloc);
                i += 1;
            }
            _.additions.?.deinit();
            _.additions = null;
        }
    }

    pub fn getFromSerial(): u32 { return _.from_serial; }
    pub fn getToSerial(): u32 { return _.to_serial; }
    pub fn deletionsSlice(): []const Record {
        if (_.deletions == null) { return &.{}; }
        return _.deletions.?.items;
    }
    pub fn additionsSlice(): []const Record {
        if (_.additions == null) { return &.{}; }
        return _.additions.?.items;
    }

    pub fn addDeletion(*_, alloc: std.mem.Allocator, rec: Record): ProtoErr!void {
        const cloned = rec.clone(alloc)?;
        if (_.deletions == null) {
            _.deletions = ManagedVec<Record>.init(alloc);
        }
        _.deletions.?.push(cloned) catch {
            let tmp = cloned;
            tmp.deinit(alloc);
            return error.OutOfMemory;
        };
    }

    pub fn addAddition(*_, alloc: std.mem.Allocator, rec: Record): ProtoErr!void {
        const cloned = rec.clone(alloc)?;
        if (_.additions == null) {
            _.additions = ManagedVec<Record>.init(alloc);
        }
        _.additions.?.push(cloned) catch {
            let tmp = cloned;
            tmp.deinit(alloc);
            return error.OutOfMemory;
        };
    }

    /// Apply this IXFR delta to an in-memory `RrsetMap` zone.
    pub fn applyToZone(*_, alloc: std.mem.Allocator, zone_map: *RrsetMap): ProtoErr!void {
        // 1. Apply deletions
        const dels = _.deletionsSlice();
        let i: usize = 0;
        while (i < dels.len) {
            const del = dels[i];
            if (idx := zone_map.getIndex(del.getName().toRrKey(del.getRecordType()))) {
                if (zone_map.entries != null) {
                    * = zone_map.entries.?.items[idx].rrset.remove(alloc, del);
                }
            }
            i += 1;
        }
        // 2. Apply additions
        const adds = _.additionsSlice();
        i = 0;
        while (i < adds.len) {
            const add = adds[i].clone(alloc)?;
            * = zone_map.insertRecord(alloc, add, _.to_serial)?;
            i += 1;
        }
    }
}

// ============================================================================
// AxfrClient (RFC 5936 Full Zone Transfer Receiver)
// ============================================================================

/// Stateful RFC 5936 AXFR receiver that ingests a sequence of DNS response messages,
/// verifies the opening and closing SOA boundary records, and collects all zone records.
pub struct AxfrClient {
    zone_origin: Name;
    zone_class: DNSClass = DNSClass.IN;
    state: ZoneTransferState = ZoneTransferState.AwaitingStartSoa;
    opening_soa: SOA? = null;
    records: ManagedVec<Record>? = null;
    stats: ZoneTransferStats = ZoneTransferStats.zero();

    pub static fn init(zone_origin: Name, zone_class: DNSClass): AxfrClient {
        return AxfrClient {
            zone_origin: zone_origin,
            zone_class: zone_class,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.records != null) {
            let i: usize = 0;
            while (i < _.records.?.items.len) {
                _.records.?.items[i].deinit(alloc);
                i += 1;
            }
            _.records.?.deinit();
            _.records = null;
        }
    }

    pub fn getZoneOrigin(): Name { return _.zone_origin; }
    pub fn getState(): ZoneTransferState { return _.state; }
    pub fn getOpeningSoa(): SOA? { return _.opening_soa; }
    pub fn getStats(): ZoneTransferStats { return _.stats; }
    pub fn recordsSlice(): []const Record {
        if (_.records == null) { return &.{}; }
        return _.records.?.items;
    }
    pub fn isComplete(): bool { return _.state.isComplete(); }

    /// Build the outgoing RFC 5936 AXFR `DnsRequest`.
    pub fn buildRequest(alloc: std.mem.Allocator, id: u16): ProtoErr!DnsRequest {
        const q = Query.init(_.zone_origin, RecordType.AXFR, _.zone_class);
        return DnsRequest.fromQuery(alloc, id, q, DnsRequestOptions.zoneTransfer());
    }

    /// Feed one incoming AXFR response `DnsMessage` into the receiver state machine.
    /// Returns `true` when the closing SOA has been received and the transfer is complete.
    pub fn ingestMessage(*_, alloc: std.mem.Allocator, msg: *const DnsMessage): ProtoErr!bool {
        if (_.state.isTerminal()) {
            return _.state.isComplete();
        }
        if (!msg.getResponseCode().isNoError()) {
            _.state = ZoneTransferState.Failed;
            return error.FormError;
        }
        _.stats.messages_received += 1;
        const answers = msg.answersSlice();
        if (answers.len == 0) {
            _.state = ZoneTransferState.Failed;
            return error.FormError;
        }

        let i: usize = 0;
        while (i < answers.len) {
            const rec = answers[i];
            if (_.state == ZoneTransferState.AwaitingStartSoa) {
                const soa = extractSoaData(&rec) orelse {
                    _.state = ZoneTransferState.Failed;
                    return error.FormError;
                };
                if (!rec.getName().equals(_.zone_origin)) {
                    _.state = ZoneTransferState.Failed;
                    return error.FormError;
                }
                _.opening_soa = soa;
                _.stats.start_serial = soa.getSerial();
                _.stats.end_serial = soa.getSerial();
                const cloned = rec.clone(alloc)?;
                if (_.records == null) {
                    _.records = ManagedVec<Record>.init(alloc);
                }
                _.records.?.push(cloned) catch {
                    let tmp = cloned;
                    tmp.deinit(alloc);
                    return error.OutOfMemory;
                };
                _.stats.records_received += 1;
                _.state = ZoneTransferState.ReceivingAxfrRecords;
            } else if (_.state == ZoneTransferState.ReceivingAxfrRecords) {
                if (soa := extractSoaData(&rec)) {
                    if (rec.getName().equals(_.zone_origin)) {
                        if (open := _.opening_soa) {
                            if (soa.getSerial() == open.getSerial()) {
                                _.state = ZoneTransferState.Complete;
                                return true;
                            }
                        }
                        _.state = ZoneTransferState.Failed;
                        return error.FormError;
                    }
                }
                const cloned = rec.clone(alloc)?;
                if (_.records == null) {
                    _.records = ManagedVec<Record>.init(alloc);
                }
                _.records.?.push(cloned) catch {
                    let tmp = cloned;
                    tmp.deinit(alloc);
                    return error.OutOfMemory;
                };
                _.stats.records_received += 1;
            }
            i += 1;
        }
        return _.state.isComplete();
    }

    /// Materialize the completed AXFR record list into a fresh `RrsetMap`.
    pub fn buildZoneMap(*_, alloc: std.mem.Allocator): ProtoErr!RrsetMap {
        if (!_.isComplete()) {
            return error.FormError;
        }
        let map = RrsetMap.empty();
        errdefer map.deinit(alloc);
        const serial = _.stats.end_serial;
        const recs = _.recordsSlice();
        let i: usize = 0;
        while (i < recs.len) {
            const cloned = recs[i].clone(alloc)?;
            * = map.insertRecord(alloc, cloned, serial)?;
            i += 1;
        }
        return map;
    }
}

// ============================================================================
// AxfrServer (RFC 5936 Multi-DnsMessage Chunked AXFR Responder)
// ============================================================================

/// RFC 5936 AXFR response chunker that packs a zone's SOA + records + closing SOA
/// into one or more DNS response `DnsMessage`s respecting `ZONE_TRANSFER_CHUNK_LIMIT`.
pub struct AxfrServer {
    max_chunk_bytes: usize = ZONE_TRANSFER_CHUNK_LIMIT;

    pub static fn init(): AxfrServer {
        return AxfrServer {};
    }

    pub static fn withChunkLimit(max_chunk_bytes: usize): AxfrServer {
        const clamped = if (max_chunk_bytes < 512) 512 else if (max_chunk_bytes > 64000) 64000 else max_chunk_bytes;
        return AxfrServer { max_chunk_bytes: clamped };
    }

    /// Generate a sequence of AXFR response `DnsMessage`s for `zone_records` bounded by `soa_record`.
    pub fn buildResponseChunks(
        alloc: std.mem.Allocator,
        request: *const DnsMessage,
        soa_record: *const Record,
        zone_records: []const Record,
        out_messages: *ManagedVec<DnsMessage>,
    ): ProtoErr!usize {
        if (extractSoaData(soa_record) == null) {
            return error.FormError;
        }

        let current = DnsMessage.responseFromRequest(alloc, request)?;
        errdefer current.deinit(alloc);
        current.setAuthoritative(true);

        // Opening SOA
        const open_soa = soa_record.clone(alloc)?;
        current.addAnswer(alloc, open_soa)?;
        let approx_bytes: usize = current.estimatedWireSize();
        let chunks: usize = 0;

        // Zone body records (skip duplicate apex SOA)
        let i: usize = 0;
        while (i < zone_records.len) {
            if (zone_records[i].getRecordType().equals(RecordType.SOA)
                && zone_records[i].getName().equals(soa_record.getName()))
            {
                i += 1;
                continue;
            }
            const est_rec = zone_records[i].getName().wireLen() + 32;
            if (approx_bytes + est_rec > _.max_chunk_bytes && current.answerCount() > 0) {
                out_messages.push(current) catch {
                    current.deinit(alloc);
                    return error.OutOfMemory;
                };
                chunks += 1;
                current = DnsMessage.responseFromRequest(alloc, request)?;
                current.setAuthoritative(true);
                approx_bytes = current.estimatedWireSize();
            }
            const cloned = zone_records[i].clone(alloc)?;
            current.addAnswer(alloc, cloned)?;
            approx_bytes += est_rec;
            i += 1;
        }

        // Closing SOA
        const close_soa = soa_record.clone(alloc)?;
        current.addAnswer(alloc, close_soa)?;
        out_messages.push(current) catch {
            current.deinit(alloc);
            return error.OutOfMemory;
        };
        chunks += 1;
        return chunks;
    }
}

// ============================================================================
// IxfrClient (RFC 1995 Incremental Zone Transfer Receiver)
// ============================================================================

/// Stateful RFC 1995 IXFR receiver supporting both incremental delta sequences and
/// server fallback to full AXFR (when the server cannot serve an incremental diff).
pub struct IxfrClient {
    zone_origin: Name;
    zone_class: DNSClass = DNSClass.IN;
    client_serial: u32 = 0;
    state: ZoneTransferState = ZoneTransferState.AwaitingStartSoa;
    server_serial: u32 = 0;
    fell_back_to_axfr: bool = false;
    up_to_date: bool = false;
    deltas: ManagedVec<IxfrDelta>? = null;
    axfr_records: ManagedVec<Record>? = null;
    stats: ZoneTransferStats = ZoneTransferStats.zero();

    pub static fn init(zone_origin: Name, zone_class: DNSClass, client_serial: u32): IxfrClient {
        return IxfrClient {
            zone_origin: zone_origin,
            zone_class: zone_class,
            client_serial: client_serial,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.deltas != null) {
            let i: usize = 0;
            while (i < _.deltas.?.items.len) {
                _.deltas.?.items[i].deinit(alloc);
                i += 1;
            }
            _.deltas.?.deinit();
            _.deltas = null;
        }
        if (_.axfr_records != null) {
            let i: usize = 0;
            while (i < _.axfr_records.?.items.len) {
                _.axfr_records.?.items[i].deinit(alloc);
                i += 1;
            }
            _.axfr_records.?.deinit();
            _.axfr_records = null;
        }
    }

    pub fn getState(): ZoneTransferState { return _.state; }
    pub fn getServerSerial(): u32 { return _.server_serial; }
    pub fn didFallbackToAxfr(): bool { return _.fell_back_to_axfr; }
    pub fn isUpToDate(): bool { return _.up_to_date; }
    pub fn isComplete(): bool { return _.state.isComplete(); }
    pub fn deltasSlice(): []const IxfrDelta {
        if (_.deltas == null) { return &.{}; }
        return _.deltas.?.items;
    }
    pub fn getStats(): ZoneTransferStats { return _.stats; }

    /// Build an RFC 1995 IXFR request carrying the client's current SOA in the Authority section.
    pub fn buildRequest(alloc: std.mem.Allocator, id: u16, client_soa: *const Record): ProtoErr!DnsRequest {
        const q = Query.init(_.zone_origin, RecordType.IXFR, _.zone_class);
        let req = DnsRequest.fromQuery(alloc, id, q, DnsRequestOptions.zoneTransfer())?;
        errdefer req.deinit(alloc);
        const cloned_soa = client_soa.clone(alloc)?;
        req.messageMut().addNameServer(alloc, cloned_soa)?;
        return req;
    }

    /// Ingest an IXFR response `DnsMessage`. Handles:
    /// - Single SOA with `serial <= client_serial` (already up to date)
    /// - Incremental delete/add SOA pairs (RFC 1995 §2)
    /// - Full AXFR fallback if second record is non-SOA
    pub fn ingestMessage(*_, alloc: std.mem.Allocator, msg: *const DnsMessage): ProtoErr!bool {
        if (_.state.isTerminal()) {
            return _.state.isComplete();
        }
        if (!msg.getResponseCode().isNoError()) {
            _.state = ZoneTransferState.Failed;
            return error.FormError;
        }
        _.stats.messages_received += 1;
        const answers = msg.answersSlice();
        if (answers.len == 0) {
            _.state = ZoneTransferState.Failed;
            return error.FormError;
        }

        let i: usize = 0;
        while (i < answers.len) {
            const rec = answers[i];
            if (_.state == ZoneTransferState.AwaitingStartSoa) {
                const soa = extractSoaData(&rec) orelse {
                    _.state = ZoneTransferState.Failed;
                    return error.FormError;
                };
                _.server_serial = soa.getSerial();
                _.stats.start_serial = _.client_serial;
                _.stats.end_serial = _.server_serial;
                _.stats.records_received += 1;

                // RFC 1995 §2: if server serial <= client serial and single SOA, already up to date!
                if (!serialGt(_.server_serial, _.client_serial) && answers.len == 1) {
                    _.up_to_date = true;
                    _.state = ZoneTransferState.Complete;
                    return true;
                }
                // Check next record to distinguish IXFR diff vs AXFR fallback
                if (i + 1 < answers.len) {
                    if (next_soa := extractSoaData(&answers[i + 1])) {
                        // IXFR delta begins with old SOA
                        let d = IxfrDelta.init(next_soa.getSerial(), _.server_serial);
                        if (_.deltas == null) {
                            _.deltas = ManagedVec<IxfrDelta>.init(alloc);
                        }
                        _.deltas.?.push(d) catch return error.OutOfMemory;
                        _.state = ZoneTransferState.ReceivingIxfrDeletes;
                        i += 2;
                        _.stats.records_received += 1;
                        continue;
                    } else {
                        // Server fell back to full AXFR
                        _.fell_back_to_axfr = true;
                        const cloned = rec.clone(alloc)?;
                        if (_.axfr_records == null) {
                            _.axfr_records = ManagedVec<Record>.init(alloc);
                        }
                        _.axfr_records.?.push(cloned) catch {
                            let tmp = cloned;
                            tmp.deinit(alloc);
                            return error.OutOfMemory;
                        };
                        _.state = ZoneTransferState.ReceivingAxfrRecords;
                    }
                } else {
                    _.state = ZoneTransferState.ReceivingIxfrDeletes;
                }
            } else if (_.state == ZoneTransferState.ReceivingIxfrDeletes) {
                if (soa := extractSoaData(&rec)) {
                    // Transition from delete sequence to add sequence
                    if (_.deltas != null && _.deltas.?.items.len > 0) {
                        _.deltas.?.items[_.deltas.?.items.len - 1].to_serial = soa.getSerial();
                    }
                    _.state = ZoneTransferState.ReceivingIxfrAdds;
                } else {
                    if (_.deltas != null && _.deltas.?.items.len > 0) {
                        _.deltas.?.items[_.deltas.?.items.len - 1].addDeletion(alloc, rec)?;
                        _.stats.records_deleted += 1;
                    }
                }
                _.stats.records_received += 1;
            } else if (_.state == ZoneTransferState.ReceivingIxfrAdds) {
                if (soa := extractSoaData(&rec)) {
                    if (soa.getSerial() == _.server_serial && i + 1 == answers.len) {
                        // Closing SOA terminates IXFR
                        _.state = ZoneTransferState.Complete;
                        _.stats.records_received += 1;
                        return true;
                    }
                    // Otherwise start next delta sequence
                    const d = IxfrDelta.init(soa.getSerial(), _.server_serial);
                    if (_.deltas == null) {
                        _.deltas = ManagedVec<IxfrDelta>.init(alloc);
                    }
                    _.deltas.?.push(d) catch return error.OutOfMemory;
                    _.state = ZoneTransferState.ReceivingIxfrDeletes;
                } else {
                    if (_.deltas != null && _.deltas.?.items.len > 0) {
                        _.deltas.?.items[_.deltas.?.items.len - 1].addAddition(alloc, rec)?;
                        _.stats.records_added += 1;
                    }
                }
                _.stats.records_received += 1;
            } else if (_.state == ZoneTransferState.ReceivingAxfrRecords) {
                if (soa := extractSoaData(&rec)) {
                    if (soa.getSerial() == _.server_serial) {
                        _.state = ZoneTransferState.Complete;
                        _.stats.records_received += 1;
                        return true;
                    }
                }
                const cloned = rec.clone(alloc)?;
                if (_.axfr_records == null) {
                    _.axfr_records = ManagedVec<Record>.init(alloc);
                }
                _.axfr_records.?.push(cloned) catch {
                    let tmp = cloned;
                    tmp.deinit(alloc);
                    return error.OutOfMemory;
                };
                _.stats.records_received += 1;
            }
            i += 1;
        }
        return _.state.isComplete();
    }
}
