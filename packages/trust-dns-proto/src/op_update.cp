// Source: crates.io/trust-dns-proto@0.23.2 (src/op/update_message.rs)
// RFC 2136 Dynamic DNS Update message builders, prerequisite helpers, validator, and zone applier.

import { ProtoErr, fmtStrInto, fmtU64Into } from "./error.cp";
import { BinEncoder, BinDecoder } from "./serialize_binary.cp";
import { Name } from "./rr_domain.cp";
import { DNSClass, RecordType, RrKey } from "./rr_types.cp";
import { RData } from "./rr_record_data.cp";
import {
    Record,
    RecordSet,
    RrsetMap,
    checkRfc2136Prerequisite,
    applyRfc2136Update,
} from "./rr_resource.cp";
import {
    Header,
    MessageType,
    OpCode,
    ResponseCode,
} from "./op_header.cp";
import { Query, Edns } from "./op_query.cp";
import { DnsMessage, MessageFinalizer, EmitResult } from "./op_message.cp";

const std = @import("std");

// ============================================================================
// RFC 2136 Prerequisite & Update Operation Classification
// ============================================================================

/// Classification of an RFC 2136 §2.4 Prerequisite Resource Record.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum PrerequisiteKind: u8 {
    /// CLASS=ANY, TYPE=ANY, TTL=0, RDLENGTH=0: Name is in use.
    NameInUse = 0,
    /// CLASS=NONE, TYPE=ANY, TTL=0, RDLENGTH=0: Name is NOT in use.
    NameNotInUse = 1,
    /// CLASS=ANY, TYPE=specific, TTL=0, RDLENGTH=0: RRset exists (value independent).
    RrsetExists = 2,
    /// CLASS=NONE, TYPE=specific, TTL=0, RDLENGTH=0: RRset does NOT exist.
    RrsetNotExists = 3,
    /// CLASS=zone_class, TYPE=specific, TTL=0, RDLENGTH>0: RRset exists (value dependent).
    RrsetValueMatches = 4,
    /// Invalid or non-conformant prerequisite record.
    Invalid = 5,

    pub fn isValid(): bool {
        return _ != PrerequisiteKind.Invalid;
    }

    pub fn asStr(): []const u8 {
        return switch (_) {
            .NameInUse => "NameInUse",
            .NameNotInUse => "NameNotInUse",
            .RrsetExists => "RrsetExists",
            .RrsetNotExists => "RrsetNotExists",
            .RrsetValueMatches => "RrsetValueMatches",
            .Invalid => "Invalid",
        };
    }
}

/// Classification of an RFC 2136 §2.5 Update Resource Record.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum UpdateOpKind: u8 {
    /// CLASS=zone_class, TYPE=specific, RDLENGTH>0: Add to an RRset.
    AddToRrset = 0,
    /// CLASS=ANY, TYPE=specific, TTL=0, RDLENGTH=0: Delete an RRset.
    DeleteRrset = 1,
    /// CLASS=ANY, TYPE=ANY, TTL=0, RDLENGTH=0: Delete all RRsets from a name.
    DeleteAllRrsets = 2,
    /// CLASS=NONE, TYPE=specific, TTL=0, RDLENGTH>0: Delete a specific RR from an RRset.
    DeleteFromRrset = 3,
    /// Invalid or non-conformant update record.
    Invalid = 4,

    pub fn isValid(): bool {
        return _ != UpdateOpKind.Invalid;
    }

    pub fn asStr(): []const u8 {
        return switch (_) {
            .AddToRrset => "AddToRrset",
            .DeleteRrset => "DeleteRrset",
            .DeleteAllRrsets => "DeleteAllRrsets",
            .DeleteFromRrset => "DeleteFromRrset",
            .Invalid => "Invalid",
        };
    }
}

/// Classify an RFC 2136 prerequisite record against `zone_class`.
pub fn classifyPrerequisite(rec: *const Record, zone_class: DNSClass): PrerequisiteKind {
    if (rec.getTtl() != 0) {
        return PrerequisiteKind.Invalid;
    }
    const cls = rec.getDnsClass();
    const rt = rec.getRecordType();
    const empty = rec.isEmpty();

    if (cls.equals(DNSClass.ANY)) {
        if (!empty) { return PrerequisiteKind.Invalid; }
        if (rt.equals(RecordType.ANY)) {
            return PrerequisiteKind.NameInUse;
        }
        return PrerequisiteKind.RrsetExists;
    }
    if (cls.equals(DNSClass.NONE)) {
        if (!empty) { return PrerequisiteKind.Invalid; }
        if (rt.equals(RecordType.ANY)) {
            return PrerequisiteKind.NameNotInUse;
        }
        return PrerequisiteKind.RrsetNotExists;
    }
    if (cls.equals(zone_class)) {
        if (rt.equals(RecordType.ANY) || empty) {
            return PrerequisiteKind.Invalid;
        }
        return PrerequisiteKind.RrsetValueMatches;
    }
    return PrerequisiteKind.Invalid;
}

/// Classify an RFC 2136 update record against `zone_class`.
pub fn classifyUpdateOp(rec: *const Record, zone_class: DNSClass): UpdateOpKind {
    const cls = rec.getDnsClass();
    const rt = rec.getRecordType();
    const empty = rec.isEmpty();

    if (cls.equals(zone_class)) {
        if (rt.equals(RecordType.ANY) || empty) {
            return UpdateOpKind.Invalid;
        }
        return UpdateOpKind.AddToRrset;
    }
    if (cls.equals(DNSClass.ANY)) {
        if (rec.getTtl() != 0 || !empty) {
            return UpdateOpKind.Invalid;
        }
        if (rt.equals(RecordType.ANY)) {
            return UpdateOpKind.DeleteAllRrsets;
        }
        return UpdateOpKind.DeleteRrset;
    }
    if (cls.equals(DNSClass.NONE)) {
        if (rec.getTtl() != 0 || rt.equals(RecordType.ANY) || empty) {
            return UpdateOpKind.Invalid;
        }
        return UpdateOpKind.DeleteFromRrset;
    }
    return UpdateOpKind.Invalid;
}

// ============================================================================
// UpdateValidationResult
// ============================================================================

/// Result of validating an RFC 2136 Dynamic Update message per §3.1 - §3.4.
@[Copy, Clone, Debug]
pub struct UpdateValidationResult {
    response_code: ResponseCode = ResponseCode.NoError;
    failed_index: usize = 0;
    failed_section: u8 = 0; // 0=none, 1=zone, 2=prereq, 3=update

    pub static fn ok(): UpdateValidationResult {
        return UpdateValidationResult {};
    }

    pub static fn fail(rcode: ResponseCode, section: u8, idx: usize): UpdateValidationResult {
        return UpdateValidationResult {
            response_code: rcode,
            failed_index: idx,
            failed_section: section,
        };
    }

    pub fn isOk(): bool {
        return _.response_code.isNoError();
    }

    pub fn getResponseCode(): ResponseCode {
        return _.response_code;
    }
}

// ============================================================================
// UpdateMessage (RFC 2136 Wrapper & High-Level Operation Builders)
// ============================================================================

/// High-level RFC 2136 Dynamic DNS Update message wrapper over `DnsMessage`.
///
/// In RFC 2136:
/// - Question section -> Zone section (ZCOUNT = 1, QTYPE = SOA)
/// - Answer section -> Prerequisite section (PRCOUNT)
/// - Authority section -> Update section (UPCOUNT)
/// - Additional section -> Additional data section (ADCOUNT, e.g. TSIG/SIG(0)/EDNS)
pub struct UpdateMessage {
    inner: DnsMessage = DnsMessage.new();

    /// Create an empty Dynamic Update message targeting `zone_origin` (class `IN`).
    pub static fn new(alloc: std.mem.Allocator, id: u16, zone_origin: Name): ProtoErr!UpdateMessage {
        return UpdateMessage.withClass(alloc, id, zone_origin, DNSClass.IN);
    }

    /// Create an empty Dynamic Update message targeting `zone_origin` with explicit `zone_class`.
    pub static fn withClass(
        alloc: std.mem.Allocator,
        id: u16,
        zone_origin: Name,
        zone_class: DNSClass,
    ): ProtoErr!UpdateMessage {
        let msg = DnsMessage {
            header: Header.newUpdate(id),
        };
        errdefer msg.deinit(alloc);
        const zone_query = Query.init(zone_origin, RecordType.SOA, zone_class);
        msg.addQuery(alloc, zone_query)?;
        return UpdateMessage { inner: msg };
    }

    /// Wrap an existing `DnsMessage` as an `UpdateMessage`, verifying `OpCode::Update`.
    pub static fn fromMessage(msg: DnsMessage): ProtoErr!UpdateMessage {
        if (msg.getOpCode() != OpCode.Update) {
            return error.FormError;
        }
        return UpdateMessage { inner: msg };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.inner.deinit(alloc);
    }

    /// Unwrap and return the underlying `DnsMessage`.
    pub fn intoMessage(*_): DnsMessage {
        const out = _.inner;
        _.inner = DnsMessage.new();
        return out;
    }

    pub fn asMessage(*_): *const DnsMessage { return &_.inner; }
    pub fn asMessageMut(*_): *DnsMessage { return &_.inner; }

    // --- RFC 2136 Section Accessors ---
    pub fn zones(): []const Query { return _.inner.queriesSlice(); }
    pub fn prerequisites(): []const Record { return _.inner.answersSlice(); }
    pub fn updates(): []const Record { return _.inner.nameServersSlice(); }
    pub fn additionals(): []const Record { return _.inner.additionalsSlice(); }

    pub fn zone(): Query? { return _.inner.firstQuery(); }
    pub fn getId(): u16 { return _.inner.getId(); }
    pub fn setId(*_, id: u16) { _.inner.setId(id); }

    // --- Low-Level Prerequisite Builders ---

    /// RFC 2136 §2.4.4: Name is in use (`CLASS=ANY, TYPE=ANY, TTL=0, RDLENGTH=0`).
    pub fn addPrereqNameInUse(*_, alloc: std.mem.Allocator, name: Name): ProtoErr!void {
        let rec = Record.update0(name, 0, RecordType.ANY);
        rec.setDnsClass(DNSClass.ANY);
        return _.inner.addAnswer(alloc, rec);
    }

    /// RFC 2136 §2.4.5: Name is NOT in use (`CLASS=NONE, TYPE=ANY, TTL=0, RDLENGTH=0`).
    pub fn addPrereqNameNotInUse(*_, alloc: std.mem.Allocator, name: Name): ProtoErr!void {
        let rec = Record.update0(name, 0, RecordType.ANY);
        rec.setDnsClass(DNSClass.NONE);
        return _.inner.addAnswer(alloc, rec);
    }

    /// RFC 2136 §2.4.1: RRset exists, value independent (`CLASS=ANY, TYPE=rt, TTL=0, RDLENGTH=0`).
    pub fn addPrereqRrsetExists(*_, alloc: std.mem.Allocator, name: Name, rt: RecordType): ProtoErr!void {
        let rec = Record.update0(name, 0, rt);
        rec.setDnsClass(DNSClass.ANY);
        return _.inner.addAnswer(alloc, rec);
    }

    /// RFC 2136 §2.4.3: RRset does NOT exist (`CLASS=NONE, TYPE=rt, TTL=0, RDLENGTH=0`).
    pub fn addPrereqRrsetNotExists(*_, alloc: std.mem.Allocator, name: Name, rt: RecordType): ProtoErr!void {
        let rec = Record.update0(name, 0, rt);
        rec.setDnsClass(DNSClass.NONE);
        return _.inner.addAnswer(alloc, rec);
    }

    /// RFC 2136 §2.4.2: RRset exists, value dependent (`CLASS=zone_class, TYPE=rt, TTL=0, RDATA=rec`).
    pub fn addPrereqRrsetValueMatches(*_, alloc: std.mem.Allocator, record: Record): ProtoErr!void {
        let cloned = record.clone(alloc)?;
        cloned.setTtl(0);
        return _.inner.addAnswer(alloc, cloned);
    }

    // --- Low-Level Update Section Builders ---

    /// RFC 2136 §2.5.1: Add a record to an RRset (`CLASS=zone_class, TTL=ttl, RDATA=rec`).
    pub fn addUpdateRecord(*_, alloc: std.mem.Allocator, record: Record): ProtoErr!void {
        const cloned = record.clone(alloc)?;
        return _.inner.addNameServer(alloc, cloned);
    }

    /// RFC 2136 §2.5.2: Delete an RRset (`CLASS=ANY, TYPE=rt, TTL=0, RDLENGTH=0`).
    pub fn addDeleteRrset(*_, alloc: std.mem.Allocator, name: Name, rt: RecordType): ProtoErr!void {
        let rec = Record.update0(name, 0, rt);
        rec.setDnsClass(DNSClass.ANY);
        return _.inner.addNameServer(alloc, rec);
    }

    /// RFC 2136 §2.5.3: Delete all RRsets from a name (`CLASS=ANY, TYPE=ANY, TTL=0, RDLENGTH=0`).
    pub fn addDeleteAllRrsets(*_, alloc: std.mem.Allocator, name: Name): ProtoErr!void {
        let rec = Record.update0(name, 0, RecordType.ANY);
        rec.setDnsClass(DNSClass.ANY);
        return _.inner.addNameServer(alloc, rec);
    }

    /// RFC 2136 §2.5.4: Delete a specific RR from an RRset (`CLASS=NONE, TYPE=rt, TTL=0, RDATA=rec`).
    pub fn addDeleteFromRrset(*_, alloc: std.mem.Allocator, record: Record): ProtoErr!void {
        let cloned = record.clone(alloc)?;
        cloned.setDnsClass(DNSClass.NONE);
        cloned.setTtl(0);
        return _.inner.addNameServer(alloc, cloned);
    }

    // ========================================================================
    // High-Level Trust-DNS Dynamic Update Factory Constructors
    // ========================================================================

    /// Create a new RRset (`create` operation):
    /// Prerequisite: RRset does not exist; Update: add all records in `rrset`.
    pub static fn create(
        alloc: std.mem.Allocator,
        id: u16,
        rrset: *const RecordSet,
        zone_origin: Name,
        use_edns: bool,
    ): ProtoErr!UpdateMessage {
        let upd = UpdateMessage.withClass(alloc, id, zone_origin, rrset.getDnsClass())?;
        errdefer upd.deinit(alloc);

        upd.addPrereqRrsetNotExists(alloc, rrset.getName(), rrset.getRecordType())?;

        const recs = rrset.recordsSlice();
        let i: usize = 0;
        while (i < recs.len) {
            upd.addUpdateRecord(alloc, recs[i])?;
            i += 1;
        }
        if (use_edns) {
            upd.inner.setEdns(alloc, Edns.new());
        }
        return upd;
    }

    /// Append records to an existing or new RRset (`append` operation):
    /// If `must_exist` is true, adds an `RrsetExists` prerequisite.
    pub static fn append(
        alloc: std.mem.Allocator,
        id: u16,
        rrset: *const RecordSet,
        zone_origin: Name,
        must_exist: bool,
        use_edns: bool,
    ): ProtoErr!UpdateMessage {
        let upd = UpdateMessage.withClass(alloc, id, zone_origin, rrset.getDnsClass())?;
        errdefer upd.deinit(alloc);

        if (must_exist) {
            upd.addPrereqRrsetExists(alloc, rrset.getName(), rrset.getRecordType())?;
        }

        const recs = rrset.recordsSlice();
        let i: usize = 0;
        while (i < recs.len) {
            upd.addUpdateRecord(alloc, recs[i])?;
            i += 1;
        }
        if (use_edns) {
            upd.inner.setEdns(alloc, Edns.new());
        }
        return upd;
    }

    /// Atomic Compare-And-Swap (`compare_and_swap` operation):
    /// - If `current` is null: requires RRset not to exist, then adds `new_rrset`.
    /// - If `current` is provided: requires `current` value match, deletes `current`, then adds `new_rrset`.
    pub static fn compareAndSwap(
        alloc: std.mem.Allocator,
        id: u16,
        current: (*const RecordSet)?,
        new_rrset: *const RecordSet,
        zone_origin: Name,
        use_edns: bool,
    ): ProtoErr!UpdateMessage {
        let upd = UpdateMessage.withClass(alloc, id, zone_origin, new_rrset.getDnsClass())?;
        errdefer upd.deinit(alloc);

        if (cur := current) {
            const cur_recs = cur.recordsSlice();
            if (cur_recs.len == 0) {
                upd.addPrereqRrsetNotExists(alloc, cur.getName(), cur.getRecordType())?;
            } else {
                let i: usize = 0;
                while (i < cur_recs.len) {
                    upd.addPrereqRrsetValueMatches(alloc, cur_recs[i])?;
                    i += 1;
                }
                i = 0;
                while (i < cur_recs.len) {
                    upd.addDeleteFromRrset(alloc, cur_recs[i])?;
                    i += 1;
                }
            }
        } else {
            upd.addPrereqRrsetNotExists(alloc, new_rrset.getName(), new_rrset.getRecordType())?;
        }

        const new_recs = new_rrset.recordsSlice();
        let j: usize = 0;
        while (j < new_recs.len) {
            upd.addUpdateRecord(alloc, new_recs[j])?;
            j += 1;
        }
        if (use_edns) {
            upd.inner.setEdns(alloc, Edns.new());
        }
        return upd;
    }

    /// Delete specific records by RDATA (`delete_by_rdata` operation).
    pub static fn deleteByRdata(
        alloc: std.mem.Allocator,
        id: u16,
        rrset: *const RecordSet,
        zone_origin: Name,
        use_edns: bool,
    ): ProtoErr!UpdateMessage {
        let upd = UpdateMessage.withClass(alloc, id, zone_origin, rrset.getDnsClass())?;
        errdefer upd.deinit(alloc);

        const recs = rrset.recordsSlice();
        let i: usize = 0;
        while (i < recs.len) {
            upd.addDeleteFromRrset(alloc, recs[i])?;
            i += 1;
        }
        if (use_edns) {
            upd.inner.setEdns(alloc, Edns.new());
        }
        return upd;
    }

    /// Delete an entire RRset (`delete_rrset` operation).
    pub static fn deleteRrset(
        alloc: std.mem.Allocator,
        id: u16,
        name: Name,
        rt: RecordType,
        zone_origin: Name,
        zone_class: DNSClass,
        use_edns: bool,
    ): ProtoErr!UpdateMessage {
        let upd = UpdateMessage.withClass(alloc, id, zone_origin, zone_class)?;
        errdefer upd.deinit(alloc);
        upd.addDeleteRrset(alloc, name, rt)?;
        if (use_edns) {
            upd.inner.setEdns(alloc, Edns.new());
        }
        return upd;
    }

    /// Delete all RRsets at a given owner name (`delete_all` operation).
    pub static fn deleteAll(
        alloc: std.mem.Allocator,
        id: u16,
        name: Name,
        zone_origin: Name,
        zone_class: DNSClass,
        use_edns: bool,
    ): ProtoErr!UpdateMessage {
        let upd = UpdateMessage.withClass(alloc, id, zone_origin, zone_class)?;
        errdefer upd.deinit(alloc);
        upd.addDeleteAllRrsets(alloc, name)?;
        if (use_edns) {
            upd.inner.setEdns(alloc, Edns.new());
        }
        return upd;
    }

    // ========================================================================
    // RFC 2136 Validation & In-Memory Zone Execution
    // ========================================================================

    /// Validate structural RFC 2136 rules (§3.1 Zone, §3.2 Prerequisites, §3.4 Prescan).
    pub fn validate(): UpdateValidationResult {
        if (_.inner.getOpCode() != OpCode.Update) {
            return UpdateValidationResult.fail(ResponseCode.FormErr, 1, 0);
        }
        const z_list = _.zones();
        if (z_list.len != 1) {
            return UpdateValidationResult.fail(ResponseCode.FormErr, 1, 0);
        }
        const z = z_list[0];
        if (!z.getQueryType().equals(RecordType.SOA)) {
            return UpdateValidationResult.fail(ResponseCode.FormErr, 1, 0);
        }
        const zone_origin = z.getName();
        const zone_class = z.getQueryClass();

        // Prescan Prerequisites
        const prereqs = _.prerequisites();
        let i: usize = 0;
        while (i < prereqs.len) {
            const p = prereqs[i];
            if (!zone_origin.zoneOf(p.getName())) {
                return UpdateValidationResult.fail(ResponseCode.NotZone, 2, i);
            }
            const kind = classifyPrerequisite(&p, zone_class);
            if (!kind.isValid()) {
                return UpdateValidationResult.fail(ResponseCode.FormErr, 2, i);
            }
            i += 1;
        }

        // Prescan Updates
        const upds = _.updates();
        i = 0;
        while (i < upds.len) {
            const u = upds[i];
            if (!zone_origin.zoneOf(u.getName())) {
                return UpdateValidationResult.fail(ResponseCode.NotZone, 3, i);
            }
            const op_kind = classifyUpdateOp(&u, zone_class);
            if (!op_kind.isValid()) {
                return UpdateValidationResult.fail(ResponseCode.FormErr, 3, i);
            }
            i += 1;
        }

        return UpdateValidationResult.ok();
    }

    /// Evaluate prerequisites and apply all updates atomically to an in-memory `RrsetMap` zone.
    /// Returns the RFC 2136 `ResponseCode` (`NoError`, `FormErr`, `NotZone`, `YXDomain`, `NXDomain`, `YXRRSet`, `NXRRSet`).
    pub fn applyToZone(
        alloc: std.mem.Allocator,
        zone_map: *RrsetMap,
        serial: u32,
    ): ProtoErr!ResponseCode {
        const val = _.validate();
        if (!val.isOk()) {
            return val.getResponseCode();
        }
        const z = _.zone() orelse return ResponseCode.FormErr;
        const zone_class = z.getQueryClass();

        // Check all prerequisites before mutating the zone
        const prereqs = _.prerequisites();
        let i: usize = 0;
        while (i < prereqs.len) {
            const p = prereqs[i];
            const ok = checkRfc2136Prerequisite(zone_map, p);
            if (!ok) {
                const kind = classifyPrerequisite(&p, zone_class);
                return switch (kind) {
                    .NameInUse => ResponseCode.NXDomain,
                    .NameNotInUse => ResponseCode.YXDomain,
                    .RrsetExists, .RrsetValueMatches => ResponseCode.NXRRSet,
                    .RrsetNotExists => ResponseCode.YXRRSet,
                    .Invalid => ResponseCode.FormErr,
                };
            }
            i += 1;
        }

        // Apply all update operations
        const upds = _.updates();
        i = 0;
        while (i < upds.len) {
            * = applyRfc2136Update(alloc, zone_map, upds[i], serial)?;
            i += 1;
        }
        return ResponseCode.NoError;
    }

    /// Emit this Dynamic Update message to wire bytes (with optional TSIG/SIG(0) finalizer).
    pub fn emitWithFinalizer(
        alloc: std.mem.Allocator,
        encoder: *BinEncoder,
        finalizer: (*MessageFinalizer)?,
    ): ProtoErr!EmitResult {
        return _.inner.emitWithFinalizer(alloc, encoder, finalizer);
    }

    /// Encode this Dynamic Update message directly to an owned wire byte slice.
    pub fn toBytes(alloc: std.mem.Allocator): ProtoErr![]u8 {
        return _.inner.toBytes(alloc);
    }

    /// Decode a Dynamic Update message from raw wire bytes.
    pub static fn fromBytes(alloc: std.mem.Allocator, data: []const u8): ProtoErr!UpdateMessage {
        let msg = DnsMessage.fromBytes(alloc, data)?;
        if (msg.getOpCode() != OpCode.Update) {
            msg.deinit(alloc);
            return error.FormError;
        }
        return UpdateMessage { inner: msg };
    }
}
