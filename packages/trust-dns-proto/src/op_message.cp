// Source: crates.io/trust-dns-proto@0.23.2 (src/op/message.rs)
// Full RFC 1035 DNS DnsMessage, MessageParts, EmitMessagePart, MessageFinalizer, MessageVerifier,
// wire serialization/deserialization, EDNS0 OPT handling, truncation, and TSIG/SIG(0) integration.

import { bytesEq } from "cap:bin";
import { ManagedVec } from "cap:col";
import { ProtoErr, fmtStrInto, fmtU64Into } from "./error.cp";
import {
    BinEncoder,
    BinDecoder,
    EncodeMode,
    DEFAULT_UDP_MAX_SIZE,
    MAX_DNS_MESSAGE_SIZE,
} from "./serialize_binary.cp";
import { Name } from "./rr_domain.cp";
import { DNSClass, RecordType } from "./rr_types.cp";
import { TSIG } from "./rr_dnssec_rdata_2.cp";
import { RData } from "./rr_record_data.cp";
import { Record, RecordSet } from "./rr_resource.cp";
import { TsigSigner, TsigContext, DnssecSigner } from "./rr_dnssec_verify.cp";
import {
    DNS_HEADER_LEN,
    Header,
    HeaderCounts,
    MessageType,
    OpCode,
    ResponseCode,
} from "./op_header.cp";
import { Query, Edns, DEFAULT_EDNS_PAYLOAD_SIZE } from "./op_query.cp";

const std = @import("std");

// ============================================================================
// EmitMessagePart (Section Emission Progress & Truncation Reporting)
// ============================================================================

/// Identifies which section of a DNS `DnsMessage` is being emitted or caused truncation.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum EmitMessagePart: u8 {
    Header = 0,
    Queries = 1,
    Answers = 2,
    NameServers = 3,
    Additionals = 4,
    Edns = 5,
    Sig0 = 6,
    Complete = 7,

    pub fn asStr(): []const u8 {
        return switch (_) {
            .Header => "Header",
            .Queries => "Queries",
            .Answers => "Answers",
            .NameServers => "NameServers",
            .Additionals => "Additionals",
            .Edns => "Edns",
            .Sig0 => "Sig0",
            .Complete => "Complete",
        };
    }
}

/// Result metadata returned after emitting a `DnsMessage` to wire bytes.
@[Copy, Clone, Debug]
pub struct EmitResult {
    bytes_written: usize = 0;
    truncated: bool = false;
    last_part: EmitMessagePart = EmitMessagePart.Complete;
    emitted_queries: u16 = 0;
    emitted_answers: u16 = 0;
    emitted_name_servers: u16 = 0;
    emitted_additionals: u16 = 0;

    pub fn isComplete(): bool {
        return !_.truncated && _.last_part == EmitMessagePart.Complete;
    }

    pub fn totalEmittedRecords(): usize {
        return (_.emitted_answers as usize)
            + (_.emitted_name_servers as usize)
            + (_.emitted_additionals as usize);
    }
}

// ============================================================================
// MessageFinalizer & MessageVerifier (TSIG / SIG(0) DnsMessage Authentication)
// ============================================================================

/// Authentication finalizer mode for signing outgoing DNS messages.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum FinalizerKind: u8 {
    None = 0,
    Tsig = 1,
    Sig0 = 2,
}

/// DnsMessage finalizer that appends a TSIG (RFC 8945) or SIG(0) record during wire emission.
pub struct MessageFinalizer {
    kind: FinalizerKind = FinalizerKind.None;
    tsig_signer: TsigSigner? = null;
    fudge_secs: u16 = 300;
    now_unix: u64 = 0;
    request_mac: []u8 = "";
    request_mac_owned: bool = false;

    pub static fn none(): MessageFinalizer {
        return MessageFinalizer {};
    }

    pub static fn withTsig(signer: TsigSigner, now_unix: u64, fudge_secs: u16): MessageFinalizer {
        return MessageFinalizer {
            kind: FinalizerKind.Tsig,
            tsig_signer: signer,
            fudge_secs: fudge_secs,
            now_unix: now_unix,
        };
    }

    pub fn setRequestMac(*_, alloc: std.mem.Allocator, mac: []const u8): ProtoErr!void {
        if (_.request_mac_owned && _.request_mac.len > 0) {
            unsafe { alloc.free(_.request_mac); }
        }
        _.request_mac = "";
        _.request_mac_owned = false;
        if (mac.len > 0) {
            let copy = unsafe { alloc.alloc(u8, mac.len) } catch return error.OutOfMemory;
            let i: usize = 0;
            while (i < mac.len) {
                copy[i] = mac[i];
                i += 1;
            }
            _.request_mac = copy;
            _.request_mac_owned = true;
        }
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.tsig_signer != null) {
            _.tsig_signer.?.deinit(alloc);
            _.tsig_signer = null;
        }
        if (_.request_mac_owned && _.request_mac.len > 0) {
            unsafe { alloc.free(_.request_mac); }
        }
        _.request_mac = "";
        _.request_mac_owned = false;
    }

    pub fn shouldFinalize(): bool {
        return _.kind != FinalizerKind.None;
    }

    /// Sign the already-encoded DNS wire message (prior to appending TSIG) and return the TSIG `Record`.
    pub fn finalizeMessage(
        *_,
        alloc: std.mem.Allocator,
        message_bytes: []const u8,
        original_id: u16,
    ): ProtoErr!(Record?) {
        if (_.kind == FinalizerKind.Tsig) {
            if (signer := _.tsig_signer) {
                const req_mac_opt: ([]const u8)? = if (_.request_mac.len > 0) _.request_mac else null;
                const tsig = signer.signMessage(
                    alloc,
                    message_bytes,
                    _.now_unix,
                    original_id,
                    req_mac_opt,
                )?;
                let rec = Record.fromRdata(signer.key_name, 0, RData { TSIG: tsig });
                rec.setDnsClass(DNSClass.ANY);
                return rec;
            }
        }
        return null;
    }
}

/// Verification outcome for an authenticated DNS message (TSIG / SIG(0)).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum MessageVerifyStatus: u8 {
    Unauthenticated = 0,
    Verified = 1,
    InvalidSignature = 2,
    ExpiredOrSkewed = 3,
    UnknownKey = 4,
    MissingSignature = 5,

    pub fn isOk(): bool {
        return _ == MessageVerifyStatus.Verified;
    }
}

/// Verifier for incoming TSIG-signed DNS wire messages.
pub struct MessageVerifier {
    tsig_signer: TsigSigner? = null;
    now_unix: u64 = 0;
    request_mac: []u8 = "";
    request_mac_owned: bool = false;

    pub static fn withTsig(signer: TsigSigner, now_unix: u64): MessageVerifier {
        return MessageVerifier {
            tsig_signer: signer,
            now_unix: now_unix,
        };
    }

    pub fn setRequestMac(*_, alloc: std.mem.Allocator, mac: []const u8): ProtoErr!void {
        if (_.request_mac_owned && _.request_mac.len > 0) {
            unsafe { alloc.free(_.request_mac); }
        }
        _.request_mac = "";
        _.request_mac_owned = false;
        if (mac.len > 0) {
            let copy = unsafe { alloc.alloc(u8, mac.len) } catch return error.OutOfMemory;
            let i: usize = 0;
            while (i < mac.len) {
                copy[i] = mac[i];
                i += 1;
            }
            _.request_mac = copy;
            _.request_mac_owned = true;
        }
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.tsig_signer != null) {
            _.tsig_signer.?.deinit(alloc);
            _.tsig_signer = null;
        }
        if (_.request_mac_owned && _.request_mac.len > 0) {
            unsafe { alloc.free(_.request_mac); }
        }
        _.request_mac = "";
        _.request_mac_owned = false;
    }

    /// Verify a TSIG record against the unsigned message wire bytes.
    pub fn verifyTsigRecord(
        alloc: std.mem.Allocator,
        unsigned_message_bytes: []const u8,
        tsig_record: *const Record,
    ): ProtoErr!MessageVerifyStatus {
        const signer = _.tsig_signer orelse return MessageVerifyStatus.Unauthenticated;
        if (!tsig_record.getRecordType().equals(RecordType.TSIG)) {
            return MessageVerifyStatus.MissingSignature;
        }
        if (!tsig_record.getName().equals(signer.getKeyName())) {
            return MessageVerifyStatus.UnknownKey;
        }
        const rd = tsig_record.rdata orelse return MessageVerifyStatus.InvalidSignature;
        switch (rd) {
            .DNSSEC => |dr| {
                switch (dr) {
                    .TSIG => |tsig| {
                        const req_mac_opt: ([]const u8)? = if (_.request_mac.len > 0) _.request_mac else null;
                        const ok = signer.verifyMessage(
                            alloc,
                            unsigned_message_bytes,
                            &tsig,
                            _.now_unix,
                            req_mac_opt,
                        ) catch |e| {
                            if (e == error.ExpiredSignature || e == error.NotYetValidSignature) {
                                return MessageVerifyStatus.ExpiredOrSkewed;
                            }
                            return MessageVerifyStatus.InvalidSignature;
                        };
                        return if (ok) MessageVerifyStatus.Verified else MessageVerifyStatus.InvalidSignature;
                    },
                    else => return MessageVerifyStatus.InvalidSignature,
                }
            },
            else => return MessageVerifyStatus.InvalidSignature,
        }
    }
}

// ============================================================================
// MessageParts (Decomposed View of DnsMessage Sections)
// ============================================================================

/// Decomposed parts of a `DnsMessage` (header + owned section lists + optional EDNS + SIG(0)/TSIG).
pub struct MessageParts {
    header: Header = Header.new();
    queries: ManagedVec<Query>? = null;
    answers: ManagedVec<Record>? = null;
    name_servers: ManagedVec<Record>? = null;
    additionals: ManagedVec<Record>? = null;
    sig0: ManagedVec<Record>? = null;
    edns: Edns? = null;

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.queries != null) {
            _.queries.?.deinit();
            _.queries = null;
        }
        if (_.answers != null) {
            let i: usize = 0;
            while (i < _.answers.?.items.len) {
                _.answers.?.items[i].deinit(alloc);
                i += 1;
            }
            _.answers.?.deinit();
            _.answers = null;
        }
        if (_.name_servers != null) {
            let i: usize = 0;
            while (i < _.name_servers.?.items.len) {
                _.name_servers.?.items[i].deinit(alloc);
                i += 1;
            }
            _.name_servers.?.deinit();
            _.name_servers = null;
        }
        if (_.additionals != null) {
            let i: usize = 0;
            while (i < _.additionals.?.items.len) {
                _.additionals.?.items[i].deinit(alloc);
                i += 1;
            }
            _.additionals.?.deinit();
            _.additionals = null;
        }
        if (_.sig0 != null) {
            let i: usize = 0;
            while (i < _.sig0.?.items.len) {
                _.sig0.?.items[i].deinit(alloc);
                i += 1;
            }
            _.sig0.?.deinit();
            _.sig0 = null;
        }
        if (_.edns != null) {
            _.edns.?.deinit(alloc);
            _.edns = null;
        }
    }
}

// ============================================================================
// DnsMessage (RFC 1035 Full DNS DnsMessage)
// ============================================================================

/// Complete DNS DnsMessage containing header, question, answer, authority, additional,
/// optional EDNS0 OPT pseudo-RR, and optional SIG(0)/TSIG authentication records.
pub struct DnsMessage {
    header: Header = Header.new();
    queries: ManagedVec<Query>? = null;
    answers: ManagedVec<Record>? = null;
    name_servers: ManagedVec<Record>? = null;
    additionals: ManagedVec<Record>? = null;
    sig0: ManagedVec<Record>? = null;
    edns: Edns? = null;

    /// Construct an empty DNS `DnsMessage` with a default header.
    pub static fn new(): DnsMessage {
        return DnsMessage {};
    }

    /// Construct a standard recursive DNS Query message with a single question.
    pub static fn newQuery(alloc: std.mem.Allocator, id: u16, q: Query): ProtoErr!DnsMessage {
        let msg = DnsMessage {
            header: Header.newQuery(id),
        };
        errdefer msg.deinit(alloc);
        msg.addQuery(alloc, q)?;
        return msg;
    }

    /// Construct a DNSSEC-enabled recursive query message (RD=1, AD=1, EDNS0 DO=1).
    pub static fn newDnssecQuery(alloc: std.mem.Allocator, id: u16, q: Query): ProtoErr!DnsMessage {
        let msg = DnsMessage {
            header: Header.newDnssecQuery(id),
        };
        errdefer msg.deinit(alloc);
        msg.addQuery(alloc, q)?;
        msg.setEdns(alloc, Edns.withPayloadAndDnssec(DEFAULT_EDNS_PAYLOAD_SIZE, true));
        return msg;
    }

    /// Construct an error response `DnsMessage` from a request ID, OpCode, and ResponseCode.
    pub static fn errorMsg(id: u16, op_code: OpCode, rcode: ResponseCode): DnsMessage {
        let h = Header.init(id, MessageType.Response, op_code);
        h.setResponseCode(rcode);
        return DnsMessage {
            header: h,
        };
    }

    /// Construct a response `DnsMessage` mirroring a request's header and queries.
    pub static fn responseFromRequest(alloc: std.mem.Allocator, request: *const DnsMessage): ProtoErr!DnsMessage {
        let resp = DnsMessage {
            header: Header.responseFromRequest(request.header),
        };
        errdefer resp.deinit(alloc);
        const req_queries = request.queriesSlice();
        let i: usize = 0;
        while (i < req_queries.len) {
            resp.addQuery(alloc, req_queries[i])?;
            i += 1;
        }
        return resp;
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.queries != null) {
            _.queries.?.deinit();
            _.queries = null;
        }
        if (_.answers != null) {
            let i: usize = 0;
            while (i < _.answers.?.items.len) {
                _.answers.?.items[i].deinit(alloc);
                i += 1;
            }
            _.answers.?.deinit();
            _.answers = null;
        }
        if (_.name_servers != null) {
            let i: usize = 0;
            while (i < _.name_servers.?.items.len) {
                _.name_servers.?.items[i].deinit(alloc);
                i += 1;
            }
            _.name_servers.?.deinit();
            _.name_servers = null;
        }
        if (_.additionals != null) {
            let i: usize = 0;
            while (i < _.additionals.?.items.len) {
                _.additionals.?.items[i].deinit(alloc);
                i += 1;
            }
            _.additionals.?.deinit();
            _.additionals = null;
        }
        if (_.sig0 != null) {
            let i: usize = 0;
            while (i < _.sig0.?.items.len) {
                _.sig0.?.items[i].deinit(alloc);
                i += 1;
            }
            _.sig0.?.deinit();
            _.sig0 = null;
        }
        if (_.edns != null) {
            _.edns.?.deinit(alloc);
            _.edns = null;
        }
    }

    pub fn clone(alloc: std.mem.Allocator): ProtoErr!DnsMessage {
        let copy = DnsMessage {
            header: _.header,
        };
        errdefer copy.deinit(alloc);

        const q_sl = _.queriesSlice();
        if (q_sl.len > 0) {
            copy.queries = ManagedVec<Query>.init(alloc);
            let i: usize = 0;
            while (i < q_sl.len) {
                copy.queries.?.push(q_sl[i]) catch return error.OutOfMemory;
                i += 1;
            }
        }
        const a_sl = _.answersSlice();
        if (a_sl.len > 0) {
            copy.answers = ManagedVec<Record>.init(alloc);
            let i: usize = 0;
            while (i < a_sl.len) {
                const rec = a_sl[i].clone(alloc)?;
                copy.answers.?.push(rec) catch {
                    let tmp = rec;
                    tmp.deinit(alloc);
                    return error.OutOfMemory;
                };
                i += 1;
            }
        }
        const ns_sl = _.nameServersSlice();
        if (ns_sl.len > 0) {
            copy.name_servers = ManagedVec<Record>.init(alloc);
            let i: usize = 0;
            while (i < ns_sl.len) {
                const rec = ns_sl[i].clone(alloc)?;
                copy.name_servers.?.push(rec) catch {
                    let tmp = rec;
                    tmp.deinit(alloc);
                    return error.OutOfMemory;
                };
                i += 1;
            }
        }
        const ad_sl = _.additionalsSlice();
        if (ad_sl.len > 0) {
            copy.additionals = ManagedVec<Record>.init(alloc);
            let i: usize = 0;
            while (i < ad_sl.len) {
                const rec = ad_sl[i].clone(alloc)?;
                copy.additionals.?.push(rec) catch {
                    let tmp = rec;
                    tmp.deinit(alloc);
                    return error.OutOfMemory;
                };
                i += 1;
            }
        }
        const s0_sl = _.sig0Slice();
        if (s0_sl.len > 0) {
            copy.sig0 = ManagedVec<Record>.init(alloc);
            let i: usize = 0;
            while (i < s0_sl.len) {
                const rec = s0_sl[i].clone(alloc)?;
                copy.sig0.?.push(rec) catch {
                    let tmp = rec;
                    tmp.deinit(alloc);
                    return error.OutOfMemory;
                };
                i += 1;
            }
        }
        if (ed := _.edns) {
            copy.edns = ed.clone(alloc)?;
        }
        return copy;
    }

    /// Move all sections out of this `DnsMessage` into a `MessageParts` struct.
    pub fn intoParts(*_): MessageParts {
        const parts = MessageParts {
            header: _.header,
            queries: _.queries,
            answers: _.answers,
            name_servers: _.name_servers,
            additionals: _.additionals,
            sig0: _.sig0,
            edns: _.edns,
        };
        _.queries = null;
        _.answers = null;
        _.name_servers = null;
        _.additionals = null;
        _.sig0 = null;
        _.edns = null;
        return parts;
    }

    /// Reconstruct a `DnsMessage` from `MessageParts`.
    pub static fn fromParts(parts: MessageParts): DnsMessage {
        let msg = DnsMessage {
            header: parts.header,
            queries: parts.queries,
            answers: parts.answers,
            name_servers: parts.name_servers,
            additionals: parts.additionals,
            sig0: parts.sig0,
            edns: parts.edns,
        };
        msg.syncHeaderCounts();
        return msg;
    }

    // --- Header Delegation Accessors ---
    pub fn getHeader(): Header { return _.header; }
    pub fn headerMut(*_): *Header { return &_.header; }
    pub fn getId(): u16 { return _.header.getId(); }
    pub fn getMessageType(): MessageType { return _.header.getMessageType(); }
    pub fn getOpCode(): OpCode { return _.header.getOpCode(); }
    pub fn isAuthoritative(): bool { return _.header.isAuthoritative(); }
    pub fn isTruncated(): bool { return _.header.isTruncated(); }
    pub fn isRecursionDesired(): bool { return _.header.isRecursionDesired(); }
    pub fn isRecursionAvailable(): bool { return _.header.isRecursionAvailable(); }
    pub fn isAuthenticData(): bool { return _.header.isAuthenticData(); }
    pub fn isCheckingDisabled(): bool { return _.header.isCheckingDisabled(); }
    pub fn getResponseCode(): ResponseCode { return _.header.getResponseCode(); }

    // --- Header Delegation Mutators ---
    pub fn setHeader(*_, h: Header) { _.header = h; }
    pub fn setId(*_, id: u16) { _.header.setId(id); }
    pub fn setMessageType(*_, mt: MessageType) { _.header.setMessageType(mt); }
    pub fn setOpCode(*_, op: OpCode) { _.header.setOpCode(op); }
    pub fn setAuthoritative(*_, aa: bool) { _.header.setAuthoritative(aa); }
    pub fn setTruncated(*_, tc: bool) { _.header.setTruncated(tc); }
    pub fn setRecursionDesired(*_, rd: bool) { _.header.setRecursionDesired(rd); }
    pub fn setRecursionAvailable(*_, ra: bool) { _.header.setRecursionAvailable(ra); }
    pub fn setAuthenticData(*_, ad: bool) { _.header.setAuthenticData(ad); }
    pub fn setCheckingDisabled(*_, cd: bool) { _.header.setCheckingDisabled(cd); }

    pub fn setResponseCode(*_, rcode: ResponseCode) {
        _.header.setResponseCode(rcode);
        if (_.edns != null) {
            _.edns.?.setRcodeHigh(rcode.high());
        }
    }

    // --- Section Accessors ---
    pub fn queriesSlice(): []const Query {
        if (_.queries == null) { return &.{}; }
        return _.queries.?.items;
    }
    pub fn answersSlice(): []const Record {
        if (_.answers == null) { return &.{}; }
        return _.answers.?.items;
    }
    pub fn answersSliceMut(*_): []Record {
        if (_.answers == null) { return &.{}; }
        return _.answers.?.items;
    }
    pub fn nameServersSlice(): []const Record {
        if (_.name_servers == null) { return &.{}; }
        return _.name_servers.?.items;
    }
    pub fn additionalsSlice(): []const Record {
        if (_.additionals == null) { return &.{}; }
        return _.additionals.?.items;
    }
    pub fn sig0Slice(): []const Record {
        if (_.sig0 == null) { return &.{}; }
        return _.sig0.?.items;
    }

    pub fn queryCount(): usize { return _.queriesSlice().len; }
    pub fn answerCount(): usize { return _.answersSlice().len; }
    pub fn nameServerCount(): usize { return _.nameServersSlice().len; }
    pub fn additionalCount(): usize { return _.additionalsSlice().len; }
    pub fn sig0Count(): usize { return _.sig0Slice().len; }

    /// Return the first query in the question section, if any.
    pub fn firstQuery(): Query? {
        const q_sl = _.queriesSlice();
        if (q_sl.len == 0) {
            return null;
        }
        return q_sl[0];
    }

    /// Return a pointer to the EDNS0 metadata if present.
    pub fn extensions(*_): (*const Edns)? {
        if (_.edns != null) {
            return &_.edns.?;
        }
        return null;
    }

    /// Return a mutable pointer to the EDNS0 metadata, creating a default `Edns` if absent.
    pub fn extensionsMut(*_): *Edns {
        if (_.edns == null) {
            _.edns = Edns.new();
        }
        return &_.edns.?;
    }

    pub fn hasEdns(): bool {
        return _.edns != null;
    }

    /// Determine the effective maximum UDP payload size for this message.
    pub fn maxPayload(): u16 {
        if (ed := _.edns) {
            const p = ed.getMaxPayload();
            return if (p < 512) 512 else p;
        }
        return DEFAULT_UDP_MAX_SIZE as u16;
    }

    // --- Section Mutators ---
    pub fn addQuery(*_, alloc: std.mem.Allocator, q: Query): ProtoErr!void {
        if (_.queries == null) {
            _.queries = ManagedVec<Query>.init(alloc);
        }
        _.queries.?.push(q) catch return error.OutOfMemory;
        _.header.setQueryCount(_.queries.?.items.len as u16);
    }

    pub fn addAnswer(*_, alloc: std.mem.Allocator, record: Record): ProtoErr!void {
        if (_.answers == null) {
            _.answers = ManagedVec<Record>.init(alloc);
        }
        _.answers.?.push(record) catch return error.OutOfMemory;
        _.header.setAnswerCount(_.answers.?.items.len as u16);
    }

    pub fn addAnswers(*_, alloc: std.mem.Allocator, records: []const Record): ProtoErr!void {
        if (_.answers == null) {
            _.answers = ManagedVec<Record>.init(alloc);
        }
        let i: usize = 0;
        while (i < records.len) {
            const cloned = records[i].clone(alloc)?;
            _.answers.?.push(cloned) catch {
                let tmp = cloned;
                tmp.deinit(alloc);
                return error.OutOfMemory;
            };
            i += 1;
        }
        _.header.setAnswerCount(_.answers.?.items.len as u16);
    }

    pub fn addNameServer(*_, alloc: std.mem.Allocator, record: Record): ProtoErr!void {
        if (_.name_servers == null) {
            _.name_servers = ManagedVec<Record>.init(alloc);
        }
        _.name_servers.?.push(record) catch return error.OutOfMemory;
        _.header.setNameServerCount(_.name_servers.?.items.len as u16);
    }

    pub fn addAdditional(*_, alloc: std.mem.Allocator, record: Record): ProtoErr!void {
        if (_.additionals == null) {
            _.additionals = ManagedVec<Record>.init(alloc);
        }
        _.additionals.?.push(record) catch return error.OutOfMemory;
        _.syncHeaderCounts();
    }

    pub fn addSig0(*_, alloc: std.mem.Allocator, record: Record): ProtoErr!void {
        if (_.sig0 == null) {
            _.sig0 = ManagedVec<Record>.init(alloc);
        }
        _.sig0.?.push(record) catch return error.OutOfMemory;
        _.syncHeaderCounts();
    }

    pub fn setEdns(*_, alloc: std.mem.Allocator, edns: Edns) {
        if (_.edns != null) {
            _.edns.?.deinit(alloc);
        }
        _.edns = edns;
        _.edns.?.setRcodeHigh(_.header.extendedRcodeHigh());
        _.syncHeaderCounts();
    }

    pub fn clearEdns(*_, alloc: std.mem.Allocator) {
        if (_.edns != null) {
            _.edns.?.deinit(alloc);
            _.edns = null;
        }
        _.syncHeaderCounts();
    }

    /// Synchronize the 4 header counts with the current section lengths (including OPT + SIG(0)).
    pub fn syncHeaderCounts(*_) {
        _.header.setQueryCount(_.queryCount() as u16);
        _.header.setAnswerCount(_.answerCount() as u16);
        _.header.setNameServerCount(_.nameServerCount() as u16);
        let ar_count: usize = _.additionalCount() + _.sig0Count();
        if (_.edns != null) {
            ar_count += 1;
        }
        _.header.setAdditionalCount(ar_count as u16);
    }

    /// Return true if any answer record matches `record_type`.
    pub fn containsAnswer(record_type: RecordType): bool {
        const a_sl = _.answersSlice();
        let i: usize = 0;
        while (i < a_sl.len) {
            if (a_sl[i].getRecordType().equals(record_type)) {
                return true;
            }
            i += 1;
        }
        return false;
    }

    /// Count how many answer records match `record_type`.
    pub fn countAnswersOfType(record_type: RecordType): usize {
        const a_sl = _.answersSlice();
        let count: usize = 0;
        let i: usize = 0;
        while (i < a_sl.len) {
            if (a_sl[i].getRecordType().equals(record_type)) {
                count += 1;
            }
            i += 1;
        }
        return count;
    }

    /// Compute the minimum TTL across all Answer and Authority records (useful for caching).
    pub fn minTtl(): u32? {
        let min_val: u32? = null;
        const a_sl = _.answersSlice();
        let i: usize = 0;
        while (i < a_sl.len) {
            const t = a_sl[i].getTtl();
            if (cur := min_val) {
                if (t < cur) { min_val = t; }
            } else {
                min_val = t;
            }
            i += 1;
        }
        const ns_sl = _.nameServersSlice();
        i = 0;
        while (i < ns_sl.len) {
            const t = ns_sl[i].getTtl();
            if (cur := min_val) {
                if (t < cur) { min_val = t; }
            } else {
                min_val = t;
            }
            i += 1;
        }
        return min_val;
    }

    /// Check if this response represents a negative answer (NXDOMAIN or NODATA with empty answers).
    pub fn isNegativeResponse(): bool {
        if (!_.header.isResponse()) {
            return false;
        }
        if (_.header.getResponseCode().isNxDomain()) {
            return true;
        }
        return _.header.getResponseCode().isNoError() && _.answerCount() == 0;
    }

    /// Check if this response contains an SOA record in the Authority section (RFC 2308).
    pub fn findAuthoritySoa(*_): (*const Record)? {
        if (_.name_servers == null) { return null; }
        let i: usize = 0;
        while (i < _.name_servers.?.items.len) {
            if (_.name_servers.?.items[i].getRecordType().equals(RecordType.SOA)) {
                return &_.name_servers.?.items[i];
            }
            i += 1;
        }
        return null;
    }

    /// Estimate the uncompressed wire size of this message in bytes.
    pub fn estimatedWireSize(): usize {
        let total: usize = DNS_HEADER_LEN;
        const q_sl = _.queriesSlice();
        let i: usize = 0;
        while (i < q_sl.len) {
            total += q_sl[i].wireLen();
            i += 1;
        }
        const a_sl = _.answersSlice();
        i = 0;
        while (i < a_sl.len) {
            total += a_sl[i].getName().wireLen() + 10 + 16;
            i += 1;
        }
        const ns_sl = _.nameServersSlice();
        i = 0;
        while (i < ns_sl.len) {
            total += ns_sl[i].getName().wireLen() + 10 + 16;
            i += 1;
        }
        const ad_sl = _.additionalsSlice();
        i = 0;
        while (i < ad_sl.len) {
            total += ad_sl[i].getName().wireLen() + 10 + 16;
            i += 1;
        }
        if (ed := _.edns) {
            total += ed.wireLen();
        }
        return total;
    }

    // ========================================================================
    // RFC 1035 Wire Serialization (with Truncation & Optional Finalizer)
    // ========================================================================

    /// Emit the entire DNS message into `encoder`, handling max-size truncation (TC bit)
    /// and optional EDNS0 OPT + SIG(0)/TSIG finalization.
    pub fn emitWithFinalizer(
        alloc: std.mem.Allocator,
        encoder: *BinEncoder,
        finalizer: (*MessageFinalizer)?,
    ): ProtoErr!EmitResult {
        const start_offset = encoder.getOffset();

        // Reserve 12 bytes for header; we will backpatch counts & TC flag at the end.
        let hdr = _.header;
        hdr.setQueryCount(0);
        hdr.setAnswerCount(0);
        hdr.setNameServerCount(0);
        hdr.setAdditionalCount(0);
        hdr.emit(encoder)?;

        let result = EmitResult {
            bytes_written: 0,
            truncated: false,
            last_part: EmitMessagePart.Header,
        };

        // 1. Emit Queries (Question section)
        const q_sl = _.queriesSlice();
        let i: usize = 0;
        while (i < q_sl.len) {
            const checkpoint = encoder.getOffset();
            q_sl[i].emit(encoder) catch |e| {
                switch (e) {
                    error.MaxBufferSizeExceeded => {
                        encoder.truncate(checkpoint);
                        hdr.setTruncated(true);
                        result.truncated = true;
                        result.last_part = EmitMessagePart.Queries;
                    },
                    else => return e,
                }
            };
            if (result.truncated) { break; }
            result.emitted_queries += 1;
            i += 1;
        }

        // 2. Emit Answers
        if (!result.truncated) {
            result.last_part = EmitMessagePart.Answers;
            const a_sl = _.answersSlice();
            i = 0;
            while (i < a_sl.len) {
                const checkpoint = encoder.getOffset();
                a_sl[i].emit(encoder) catch |e| {
                    switch (e) {
                        error.MaxBufferSizeExceeded => {
                            encoder.truncate(checkpoint);
                            hdr.setTruncated(true);
                            result.truncated = true;
                        },
                        else => return e,
                    }
                };
                if (result.truncated) { break; }
                result.emitted_answers += 1;
                i += 1;
            }
        }

        // 3. Emit Name Servers (Authority section)
        if (!result.truncated) {
            result.last_part = EmitMessagePart.NameServers;
            const ns_sl = _.nameServersSlice();
            i = 0;
            while (i < ns_sl.len) {
                const checkpoint = encoder.getOffset();
                ns_sl[i].emit(encoder) catch |e| {
                    switch (e) {
                        error.MaxBufferSizeExceeded => {
                            encoder.truncate(checkpoint);
                            hdr.setTruncated(true);
                            result.truncated = true;
                        },
                        else => return e,
                    }
                };
                if (result.truncated) { break; }
                result.emitted_name_servers += 1;
                i += 1;
            }
        }

        // 4. Emit Additionals (non-OPT)
        if (!result.truncated) {
            result.last_part = EmitMessagePart.Additionals;
            const ad_sl = _.additionalsSlice();
            i = 0;
            while (i < ad_sl.len) {
                const checkpoint = encoder.getOffset();
                ad_sl[i].emit(encoder) catch |e| {
                    switch (e) {
                        error.MaxBufferSizeExceeded => {
                            encoder.truncate(checkpoint);
                            hdr.setTruncated(true);
                            result.truncated = true;
                        },
                        else => return e,
                    }
                };
                if (result.truncated) { break; }
                result.emitted_additionals += 1;
                i += 1;
            }
        }

        // 5. Emit EDNS0 OPT pseudo-RR (if present)
        if (ed := _.edns) {
            if (!result.truncated) {
                result.last_part = EmitMessagePart.Edns;
                const checkpoint = encoder.getOffset();
                let ed_copy = ed.clone(alloc)?;
                defer ed_copy.deinit(alloc);
                ed_copy.setRcodeHigh(hdr.extendedRcodeHigh());
                ed_copy.emit(alloc, encoder) catch |e| {
                    switch (e) {
                        error.MaxBufferSizeExceeded => {
                            encoder.truncate(checkpoint);
                            hdr.setTruncated(true);
                            result.truncated = true;
                        },
                        else => return e,
                    }
                };
                if (!result.truncated) {
                    result.emitted_additionals += 1;
                }
            }
        }

        // 6. Emit existing SIG(0)/TSIG records
        if (!result.truncated) {
            result.last_part = EmitMessagePart.Sig0;
            const s0_sl = _.sig0Slice();
            i = 0;
            while (i < s0_sl.len) {
                const checkpoint = encoder.getOffset();
                s0_sl[i].emit(encoder) catch |e| {
                    switch (e) {
                        error.MaxBufferSizeExceeded => {
                            encoder.truncate(checkpoint);
                            hdr.setTruncated(true);
                            result.truncated = true;
                        },
                        else => return e,
                    }
                };
                if (result.truncated) { break; }
                result.emitted_additionals += 1;
                i += 1;
            }
        }

        // Backpatch header counts before running TSIG/SIG(0) finalizer (TSIG signs header with pre-TSIG ARCOUNT)
        hdr.setQueryCount(result.emitted_queries);
        hdr.setAnswerCount(result.emitted_answers);
        hdr.setNameServerCount(result.emitted_name_servers);
        hdr.setAdditionalCount(result.emitted_additionals);
        const hdr_bytes = hdr.toBytes();
        encoder.writeAt(start_offset, hdr_bytes[0..12])?;

        // 7. Run optional MessageFinalizer (TSIG / SIG(0))
        if (!result.truncated) {
            if (fin := finalizer) {
                if (fin.shouldFinalize()) {
                    const pre_sig_slice = encoder.asSlice()[start_offset..encoder.getOffset()];
                    const sig_rec_maybe: Record? = fin.finalizeMessage(alloc, pre_sig_slice, hdr.getId()) catch |e| return e;
                    if (sig_rec_opt := sig_rec_maybe) {
                        let sig_rec = sig_rec_opt;
                        defer sig_rec.deinit(alloc);
                        sig_rec.emit(encoder)?;
                        result.emitted_additionals += 1;
                        hdr.setAdditionalCount(result.emitted_additionals);
                        const final_hdr = hdr.toBytes();
                        encoder.writeAt(start_offset, final_hdr[0..12])?;
                    }
                }
            }
        }

        if (!result.truncated) {
            result.last_part = EmitMessagePart.Complete;
        }
        result.bytes_written = encoder.getOffset() - start_offset;
        return result;
    }

    /// Emit the DNS message into `encoder` without a finalizer.
    pub fn emit(alloc: std.mem.Allocator, encoder: *BinEncoder): ProtoErr!EmitResult {
        return _.emitWithFinalizer(alloc, encoder, null);
    }

    /// Encode this `DnsMessage` into an owned byte slice with standard wire compression.
    pub fn toBytes(alloc: std.mem.Allocator): ProtoErr![]u8 {
        let enc = BinEncoder.init(alloc);
        defer enc.deinit();
        * = _.emit(alloc, *enc)?;
        return enc.intoOwnedSlice();
    }

    /// Encode this `DnsMessage` into an owned byte slice with a maximum wire size (setting TC if truncated).
    pub fn toBytesWithMaxSize(alloc: std.mem.Allocator, max_size: usize): ProtoErr![]u8 {
        let enc = BinEncoder.withMaxSize(alloc, max_size);
        defer enc.deinit();
        * = _.emit(alloc, *enc)?;
        return enc.intoOwnedSlice();
    }

    // ========================================================================
    // RFC 1035 Wire Deserialization
    // ========================================================================

    /// Decode a complete DNS `DnsMessage` from a `BinDecoder`.
    pub static fn read(alloc: std.mem.Allocator, decoder: *BinDecoder): ProtoErr!DnsMessage {
        const header = Header.read(decoder)?;
        let msg = DnsMessage {
            header: header,
        };
        errdefer msg.deinit(alloc);

        // 1. Read Queries
        let i: u16 = 0;
        while (i < header.getQueryCount()) {
            const q = Query.read(decoder)?;
            if (msg.queries == null) {
                msg.queries = ManagedVec<Query>.init(alloc);
            }
            msg.queries.?.push(q) catch return error.OutOfMemory;
            i += 1;
        }

        // 2. Read Answers
        i = 0;
        while (i < header.getAnswerCount()) {
            const rec = Record.read(alloc, decoder)?;
            if (msg.answers == null) {
                msg.answers = ManagedVec<Record>.init(alloc);
            }
            msg.answers.?.push(rec) catch {
                let tmp = rec;
                tmp.deinit(alloc);
                return error.OutOfMemory;
            };
            i += 1;
        }

        // 3. Read Name Servers (Authority section)
        i = 0;
        while (i < header.getNameServerCount()) {
            const rec = Record.read(alloc, decoder)?;
            if (msg.name_servers == null) {
                msg.name_servers = ManagedVec<Record>.init(alloc);
            }
            msg.name_servers.?.push(rec) catch {
                let tmp = rec;
                tmp.deinit(alloc);
                return error.OutOfMemory;
            };
            i += 1;
        }

        // 4. Read Additionals — separate OPT (EDNS0) and SIG(0)/TSIG records cleanly
        i = 0;
        while (i < header.getAdditionalCount()) {
            let rec = Record.read(alloc, decoder)?;
            const rt = rec.getRecordType();
            if (rt.equals(RecordType.OPT)) {
                const edns = Edns.fromRecord(alloc, &rec) catch |e| {
                    rec.deinit(alloc);
                    return e;
                };
                rec.deinit(alloc);
                if (msg.edns != null) {
                    msg.edns.?.deinit(alloc);
                }
                msg.edns = edns;
                msg.header.mergeExtendedRcode(edns.getRcodeHigh());
            } else if (rt.equals(RecordType.TSIG) || rt.equals(RecordType.SIG)) {
                if (msg.sig0 == null) {
                    msg.sig0 = ManagedVec<Record>.init(alloc);
                }
                msg.sig0.?.push(rec) catch {
                    rec.deinit(alloc);
                    return error.OutOfMemory;
                };
            } else {
                if (msg.additionals == null) {
                    msg.additionals = ManagedVec<Record>.init(alloc);
                }
                msg.additionals.?.push(rec) catch {
                    rec.deinit(alloc);
                    return error.OutOfMemory;
                };
            }
            i += 1;
        }

        return msg;
    }

    /// Decode a DNS `DnsMessage` directly from a raw wire byte slice.
    pub static fn fromBytes(alloc: std.mem.Allocator, data: []const u8): ProtoErr!DnsMessage {
        let decoder = BinDecoder.init(data);
        return DnsMessage.read(alloc, *decoder);
    }

    /// Format a concise human-readable summary of this message into `dst`.
    pub fn formatSummaryInto(dst: []u8): ProtoErr![]const u8 {
        if (dst.len < 96) {
            return error.BufferTooSmall;
        }
        let hbuf: [96]u8 = [0; 96];
        const hstr = _.header.formatInto(hbuf[0..96])?;
        let pos = fmtStrInto(dst, 0, "DNS[");
        pos = fmtStrInto(dst, pos, hstr);
        if (_.edns != null) {
            pos = fmtStrInto(dst, pos, " +EDNS");
        }
        if (_.sig0Count() > 0) {
            pos = fmtStrInto(dst, pos, " +SIG");
        }
        pos = fmtStrInto(dst, pos, "]");
        return dst[0..pos];
    }
}

// ============================================================================
// MessageBuilder (Fluent Builder for Queries & Responses)
// ============================================================================

/// Ergonomic builder for constructing DNS query and response `DnsMessage`s.
pub struct MessageBuilder {
    msg: DnsMessage = DnsMessage.new();

    pub static fn new(): MessageBuilder {
        return MessageBuilder {};
    }

    pub static fn query(id: u16): MessageBuilder {
        return MessageBuilder {
            msg: DnsMessage {
                header: Header.newQuery(id),
            },
        };
    }

    pub static fn response(id: u16): MessageBuilder {
        let h = Header.init(id, MessageType.Response, OpCode.Query);
        h.setRecursionAvailable(true);
        return MessageBuilder {
            msg: DnsMessage {
                header: h,
            },
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.msg.deinit(alloc);
    }

    pub fn setAuthoritative(*_, aa: bool) { _.msg.setAuthoritative(aa); }
    pub fn setRecursionDesired(*_, rd: bool) { _.msg.setRecursionDesired(rd); }
    pub fn setRecursionAvailable(*_, ra: bool) { _.msg.setRecursionAvailable(ra); }
    pub fn setAuthenticData(*_, ad: bool) { _.msg.setAuthenticData(ad); }
    pub fn setCheckingDisabled(*_, cd: bool) { _.msg.setCheckingDisabled(cd); }
    pub fn setResponseCode(*_, rcode: ResponseCode) { _.msg.setResponseCode(rcode); }

    pub fn addQuery(*_, alloc: std.mem.Allocator, q: Query): ProtoErr!void {
        return _.msg.addQuery(alloc, q);
    }

    pub fn addAnswer(*_, alloc: std.mem.Allocator, rec: Record): ProtoErr!void {
        return _.msg.addAnswer(alloc, rec);
    }

    pub fn addAuthority(*_, alloc: std.mem.Allocator, rec: Record): ProtoErr!void {
        return _.msg.addNameServer(alloc, rec);
    }

    pub fn addAdditional(*_, alloc: std.mem.Allocator, rec: Record): ProtoErr!void {
        return _.msg.addAdditional(alloc, rec);
    }

    pub fn withEdns(*_, alloc: std.mem.Allocator, max_payload: u16, dnssec_ok: bool) {
        _.msg.setEdns(alloc, Edns.withPayloadAndDnssec(max_payload, dnssec_ok));
    }

    /// Consume the builder and return the constructed `DnsMessage`.
    pub fn build(*_): DnsMessage {
        const out = _.msg;
        _.msg = DnsMessage.new();
        return out;
    }
}
