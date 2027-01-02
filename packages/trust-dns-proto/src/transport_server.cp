// Source: crates.io/trust-dns-proto@0.23.2 (Multi-transport DNS Server Pipeline, ACL, Authority Routing & Audit Log)
// Unified DNS Server request dispatcher across UDP/TCP/DoT/DoH/DoQ/mDNS:
// AccessControlList (IPv4/IPv6 CIDR matching), ZoneAuthorityStore, DnsRequestContext,
// QueryAuditLog, and DnsServerRouter (Query / Update / AXFR / Status / Notify).

import { bytesEq } from "cap:bin";
import { ManagedVec } from "cap:col";
import { ProtoErr, fmtStrInto, fmtU64Into } from "./error.cp";
import { Name, LowerName } from "./rr_domain.cp";
import { DNSClass, RecordType, RrKey } from "./rr_types.cp";
import { Record, RrsetMap, hasAnyAtName } from "./rr_resource.cp";
import {
    Header,
    MessageType,
    OpCode,
    ResponseCode,
} from "./op_header.cp";
import { Query, Edns, DEFAULT_EDNS_PAYLOAD_SIZE } from "./op_query.cp";
import { DnsMessage } from "./op_message.cp";
import { UpdateMessage } from "./op_update.cp";
import {
    DnsAddr,
    Protocol,
    SerialMessage,
} from "./xfer_request.cp";
import { UdpRateLimiter, RrlAction } from "./transport_udp.cp";

const std = @import("std");

// ============================================================================
// AccessControlList (IPv4/IPv6 CIDR Allow/Deny Policy)
// ============================================================================

/// Action for an ACL rule.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum AclAction: u8 {
    Allow = 0,
    Deny = 1,
    AllowUpdate = 2,
    AllowAxfr = 3,
}

/// Single IPv4 or IPv6 CIDR rule for DNS server access control.
@[Copy, Clone, Debug]
pub struct CidrRule {
    is_v6: bool = false;
    network: [16]u8 = [0; 16];
    prefix_len: u8 = 0;
    action: AclAction = AclAction.Allow;

    pub static fn initV4(net: [4]u8, prefix_len: u8, action: AclAction): ProtoErr!CidrRule {
        if (prefix_len > 32) {
            return error.InvalidIpAddr;
        }
        let r = CidrRule {
            is_v6: false,
            prefix_len: prefix_len,
            action: action,
        };
        r.network[0] = net[0];
        r.network[1] = net[1];
        r.network[2] = net[2];
        r.network[3] = net[3];
        return r;
    }

    pub static fn initV6(net: [16]u8, prefix_len: u8, action: AclAction): ProtoErr!CidrRule {
        if (prefix_len > 128) {
            return error.InvalidIpAddr;
        }
        return CidrRule {
            is_v6: true,
            network: net,
            prefix_len: prefix_len,
            action: action,
        };
    }

    /// Match a `DnsAddr` against this CIDR prefix.
    pub fn matches(addr: DnsAddr): bool {
        if (_.is_v6 != addr.isV6()) {
            return false;
        }
        const total_bytes: usize = if (_.is_v6) 16 else 4;
        const full_bytes: usize = (_.prefix_len as usize) / 8;
        const rem_bits: u3 = ((_.prefix_len as usize) % 8) as u3;
        const addr_bytes = addr.v6Bytes();

        let i: usize = 0;
        while (i < full_bytes && i < total_bytes) {
            if (addr_bytes[i] != _.network[i]) {
                return false;
            }
            i += 1;
        }
        if (rem_bits > 0 && full_bytes < total_bytes) {
            const shift: u3 = (8 - (rem_bits as u8)) as u3;
            const mask: u8 = (0xFF as u8) << shift;
            if ((addr_bytes[full_bytes] & mask) != (_.network[full_bytes] & mask)) {
                return false;
            }
        }
        return true;
    }
}

/// Ordered CIDR Access Control List for DNS server queries, dynamic updates, and AXFR transfers.
pub struct AccessControlList {
    rules: ManagedVec<CidrRule>? = null;
    default_allow_query: bool = true;
    default_allow_update: bool = false;
    default_allow_axfr: bool = false;

    pub static fn init(): AccessControlList {
        return AccessControlList {};
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        * = alloc;
        if (_.rules != null) {
            _.rules.?.deinit();
            _.rules = null;
        }
    }

    pub fn addRule(*_, alloc: std.mem.Allocator, rule: CidrRule): ProtoErr!void {
        if (_.rules == null) {
            _.rules = ManagedVec<CidrRule>.init(alloc);
        }
        _.rules.?.push(rule) catch return error.OutOfMemory;
    }

    pub fn canQuery(addr: DnsAddr): bool {
        if (_.rules != null) {
            let i: usize = 0;
            while (i < _.rules.?.items.len) {
                if (_.rules.?.items[i].matches(addr)) {
                    if (_.rules.?.items[i].action == AclAction.Deny) { return false; }
                    if (_.rules.?.items[i].action == AclAction.Allow) { return true; }
                }
                i += 1;
            }
        }
        return _.default_allow_query;
    }

    pub fn canUpdate(addr: DnsAddr): bool {
        if (_.rules != null) {
            let i: usize = 0;
            while (i < _.rules.?.items.len) {
                if (_.rules.?.items[i].matches(addr)) {
                    if (_.rules.?.items[i].action == AclAction.Deny) { return false; }
                    if (_.rules.?.items[i].action == AclAction.AllowUpdate) { return true; }
                }
                i += 1;
            }
        }
        return _.default_allow_update;
    }

    pub fn canAxfr(addr: DnsAddr): bool {
        if (_.rules != null) {
            let i: usize = 0;
            while (i < _.rules.?.items.len) {
                if (_.rules.?.items[i].matches(addr)) {
                    if (_.rules.?.items[i].action == AclAction.Deny) { return false; }
                    if (_.rules.?.items[i].action == AclAction.AllowAxfr) { return true; }
                }
                i += 1;
            }
        }
        return _.default_allow_axfr;
    }
}

// ============================================================================
// ZoneAuthority & ZoneAuthorityStore
// ============================================================================

/// An authoritative DNS zone held in memory by `ZoneAuthorityStore`.
pub struct ZoneAuthority {
    origin: Name;
    lower_origin: LowerName;
    dns_class: DNSClass = DNSClass.IN;
    serial: u32 = 1;
    allow_dynamic_update: bool = false;
    records: RrsetMap = RrsetMap.empty();

    pub static fn init(origin: Name, dns_class: DNSClass, serial: u32): ZoneAuthority {
        return ZoneAuthority {
            origin: origin,
            lower_origin: LowerName.fromName(origin),
            dns_class: dns_class,
            serial: serial,
            records: RrsetMap.empty(),
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.records.deinit(alloc);
    }

    pub fn getOrigin(): Name { return _.origin; }
    pub fn getSerial(): u32 { return _.serial; }
    pub fn setAllowDynamicUpdate(*_, allow: bool) { _.allow_dynamic_update = allow; }
    pub fn allowsDynamicUpdate(): bool { return _.allow_dynamic_update; }
    pub fn recordCount(): usize { return _.records.totalRecordCount(); }

    pub fn upsertRecord(*_, alloc: std.mem.Allocator, rec: Record): ProtoErr!bool {
        return _.records.insertRecord(alloc, rec, _.serial);
    }

    /// Look up a `Query` in this authoritative zone and populate a response `DnsMessage`.
    pub fn resolveQuery(
        *_,
        alloc: std.mem.Allocator,
        request: *const DnsMessage,
        q: Query,
    ): ProtoErr!DnsMessage {
        let resp = DnsMessage.responseFromRequest(alloc, request)?;
        errdefer resp.deinit(alloc);
        resp.setAuthoritative(true);

        const qname = q.getName();
        const qtype = q.getQueryType();

        // 1. Direct match for (qname, qtype)
        if (rrset := _.records.getByNameAndType(qname, qtype)) {
            const recs = rrset.recordsSlice();
            let i: usize = 0;
            while (i < recs.len) {
                const c = recs[i].clone(alloc)?;
                resp.addAnswer(alloc, c)?;
                i += 1;
            }
            // Include RRSIGs if client requested DNSSEC OK
            if (ed := request.edns) {
                if (ed.isDnssecOk()) {
                    const sigs = rrset.rrsigsSlice();
                    let s: usize = 0;
                    while (s < sigs.len) {
                        const sc = sigs[s].clone(alloc)?;
                        resp.addAnswer(alloc, sc)?;
                        s += 1;
                    }
                }
            }
            resp.setResponseCode(ResponseCode.NoError);
            return resp;
        }

        // 2. Check for CNAME at qname
        if (!qtype.equals(RecordType.CNAME)) {
            if (cname_set := _.records.getByNameAndType(qname, RecordType.CNAME)) {
                const crecs = cname_set.recordsSlice();
                let i: usize = 0;
                while (i < crecs.len) {
                    const c = crecs[i].clone(alloc)?;
                    resp.addAnswer(alloc, c)?;
                    i += 1;
                }
                resp.setResponseCode(ResponseCode.NoError);
                return resp;
            }
        }

        // 3. NODATA vs NXDOMAIN: attach zone SOA in Authority section (RFC 2308)
        if (soa_set := _.records.getByNameAndType(_.origin, RecordType.SOA)) {
            const srecs = soa_set.recordsSlice();
            if (srecs.len > 0) {
                const sc = srecs[0].clone(alloc)?;
                resp.addNameServer(alloc, sc)?;
            }
        }

        if (hasAnyAtName(&_.records, qname)) {
            resp.setResponseCode(ResponseCode.NoError);
        } else {
            resp.setResponseCode(ResponseCode.NXDomain);
        }
        return resp;
    }
}

/// Multi-zone authority store using longest-suffix zone matching (RFC 1034 §4.3.2).
pub struct ZoneAuthorityStore {
    zones: ManagedVec<ZoneAuthority>? = null;

    pub static fn empty(): ZoneAuthorityStore {
        return ZoneAuthorityStore {};
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.zones != null) {
            let i: usize = 0;
            while (i < _.zones.?.items.len) {
                _.zones.?.items[i].deinit(alloc);
                i += 1;
            }
            _.zones.?.deinit();
            _.zones = null;
        }
    }

    pub fn len(): usize {
        if (_.zones == null) { return 0; }
        return _.zones.?.items.len;
    }

    pub fn addZone(*_, alloc: std.mem.Allocator, zone: ZoneAuthority): ProtoErr!void {
        if (_.zones == null) {
            _.zones = ManagedVec<ZoneAuthority>.init(alloc);
        }
        _.zones.?.push(zone) catch return error.OutOfMemory;
    }

    /// Find the most specific authoritative zone (longest label match) covering `qname`.
    pub fn findBestZoneMut(*_, qname: Name): (*ZoneAuthority)? {
        if (_.zones == null) { return null; }
        let best_idx: usize? = null;
        let best_labels: usize = 0;
        let i: usize = 0;
        while (i < _.zones.?.items.len) {
            const orig = _.zones.?.items[i].getOrigin();
            if (orig.zoneOf(qname)) {
                const n = orig.numLabels();
                if (best_idx == null || n > best_labels) {
                    best_idx = i;
                    best_labels = n;
                }
            }
            i += 1;
        }
        if (idx := best_idx) {
            return &_.zones.?.items[idx];
        }
        return null;
    }
}

// ============================================================================
// QueryAuditLog & DnsRequestContext
// ============================================================================

/// Metadata context for an incoming DNS server request.
@[Copy, Clone, Debug]
pub struct DnsRequestContext {
    client_addr: DnsAddr;
    protocol: Protocol = Protocol.Udp;
    received_at_sec: u64 = 0;
    wire_len: usize = 0;
    tls_authenticated: bool = false;

    pub static fn init(client_addr: DnsAddr, protocol: Protocol, now_sec: u64, wire_len: usize): DnsRequestContext {
        return DnsRequestContext {
            client_addr: client_addr,
            protocol: protocol,
            received_at_sec: now_sec,
            wire_len: wire_len,
            tls_authenticated: protocol.isEncrypted(),
        };
    }
}

/// Compact audit entry recorded for each handled DNS server request.
@[Copy, Clone, Debug]
pub struct QueryAuditEntry {
    timestamp_sec: u64 = 0;
    client_addr: DnsAddr = DnsAddr.unspecifiedV4(0);
    protocol: Protocol = Protocol.Udp;
    op_code: OpCode = OpCode.Query;
    response_code: ResponseCode = ResponseCode.NoError;
    answer_count: u16 = 0;
    truncated: bool = false;
    rate_limited: bool = false;
}

/// Fixed-capacity ring buffer audit log for DNS server observability.
pub struct QueryAuditLog {
    entries: [64]QueryAuditEntry = [QueryAuditEntry {}; 64];
    write_pos: usize = 0;
    total_recorded: u64 = 0;

    pub static fn init(): QueryAuditLog {
        return QueryAuditLog {};
    }

    pub fn record(*_, entry: QueryAuditEntry) {
        _.entries[_.write_pos] = entry;
        _.write_pos = (_.write_pos + 1) % 64;
        _.total_recorded += 1;
    }

    pub fn totalRecorded(): u64 { return _.total_recorded; }

    pub fn latest(): QueryAuditEntry? {
        if (_.total_recorded == 0) {
            return null;
        }
        const idx = if (_.write_pos == 0) 63 else (_.write_pos - 1);
        return _.entries[idx];
    }
}

// ============================================================================
// DnsServerRouter (Unified Multi-Protocol Authoritative Request Router)
// ============================================================================

/// Server-wide metrics across all transport protocols.
@[Copy, Clone, Debug]
pub struct DnsServerStats {
    queries_handled: u64 = 0;
    updates_handled: u64 = 0;
    refused_by_acl: u64 = 0;
    rate_limited_dropped: u64 = 0;
    rate_limited_slipped: u64 = 0;
    form_errors: u64 = 0;

    pub static fn zero(): DnsServerStats {
        return DnsServerStats {};
    }
}

/// Unified multi-protocol DNS server request router integrating ACLs, UDP RRL,
/// authoritative zone lookup, RFC 2136 Dynamic Updates, and audit logging.
pub struct DnsServerRouter {
    store: ZoneAuthorityStore = ZoneAuthorityStore.empty();
    acl: AccessControlList = AccessControlList.init();
    rrl: UdpRateLimiter = UdpRateLimiter.init(20, 2);
    audit: QueryAuditLog = QueryAuditLog.init();
    enable_udp_rrl: bool = true;
    server_max_udp_payload: usize = 1232;
    stats: DnsServerStats = DnsServerStats.zero();

    pub static fn init(): DnsServerRouter {
        return DnsServerRouter {};
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.store.deinit(alloc);
        _.acl.deinit(alloc);
    }

    pub fn storeMut(*_): *ZoneAuthorityStore { return &_.store; }
    pub fn aclMut(*_): *AccessControlList { return &_.acl; }
    pub fn getStats(): DnsServerStats { return _.stats; }
    pub fn getAuditLog(*_): *const QueryAuditLog { return &_.audit; }
    pub fn setEnableUdpRrl(*_, enabled: bool) { _.enable_udp_rrl = enabled; }

    /// Route an incoming `DnsMessage` under `ctx` and produce the response `DnsMessage` (or `null` if RRL dropped).
    pub fn handleMessage(
        *_,
        alloc: std.mem.Allocator,
        request: *const DnsMessage,
        ctx: DnsRequestContext,
    ): ProtoErr!(DnsMessage?) {
        // 1. UDP Response Rate Limiting check
        if (ctx.protocol == Protocol.Udp && _.enable_udp_rrl) {
            const act = _.rrl.evaluate(ctx.client_addr, ctx.received_at_sec);
            if (act == RrlAction.Drop) {
                _.stats.rate_limited_dropped += 1;
                _.audit.record(QueryAuditEntry {
                    timestamp_sec: ctx.received_at_sec,
                    client_addr: ctx.client_addr,
                    protocol: ctx.protocol,
                    op_code: request.getOpCode(),
                    response_code: ResponseCode.NoError,
                    rate_limited: true,
                });
                return null;
            }
            if (act == RrlAction.SlipTruncated) {
                _.stats.rate_limited_slipped += 1;
                let slip = DnsMessage.responseFromRequest(alloc, request)?;
                slip.setTruncated(true);
                slip.setResponseCode(ResponseCode.NoError);
                _.audit.record(QueryAuditEntry {
                    timestamp_sec: ctx.received_at_sec,
                    client_addr: ctx.client_addr,
                    protocol: ctx.protocol,
                    op_code: request.getOpCode(),
                    response_code: ResponseCode.NoError,
                    truncated: true,
                    rate_limited: true,
                });
                return slip;
            }
        }

        // 2. Dispatch by OpCode
        const op = request.getOpCode();
        if (op == OpCode.Query) {
            if (!_.acl.canQuery(ctx.client_addr)) {
                _.stats.refused_by_acl += 1;
                let ref_msg = DnsMessage.errorMsg(request.getId(), op, ResponseCode.Refused);
                _.audit.record(QueryAuditEntry {
                    timestamp_sec: ctx.received_at_sec,
                    client_addr: ctx.client_addr,
                    protocol: ctx.protocol,
                    op_code: op,
                    response_code: ResponseCode.Refused,
                });
                return ref_msg;
            }
            const q = request.firstQuery() orelse {
                _.stats.form_errors += 1;
                return DnsMessage.errorMsg(request.getId(), op, ResponseCode.FormErr);
            };
            const zone = _.store.findBestZoneMut(q.getName()) orelse {
                let resp = DnsMessage.responseFromRequest(alloc, request)?;
                resp.setResponseCode(ResponseCode.Refused);
                return resp;
            };
            const resp = zone.resolveQuery(alloc, request, q)?;
            _.stats.queries_handled += 1;
            _.audit.record(QueryAuditEntry {
                timestamp_sec: ctx.received_at_sec,
                client_addr: ctx.client_addr,
                protocol: ctx.protocol,
                op_code: op,
                response_code: resp.getResponseCode(),
                answer_count: resp.answerCount() as u16,
                truncated: resp.isTruncated(),
            });
            return resp;
        }

        if (op == OpCode.Update) {
            if (!_.acl.canUpdate(ctx.client_addr)) {
                _.stats.refused_by_acl += 1;
                return DnsMessage.errorMsg(request.getId(), op, ResponseCode.Refused);
            }
            const cloned_req = request.clone(alloc)?;
            let upd = UpdateMessage.fromMessage(cloned_req) catch {
                _.stats.form_errors += 1;
                return DnsMessage.errorMsg(request.getId(), op, ResponseCode.FormErr);
            };
            defer upd.deinit(alloc);

            const zq = upd.zone() orelse {
                _.stats.form_errors += 1;
                return DnsMessage.errorMsg(request.getId(), op, ResponseCode.FormErr);
            };
            let zone = _.store.findBestZoneMut(zq.getName()) orelse {
                return DnsMessage.errorMsg(request.getId(), op, ResponseCode.NotAuth);
            };
            if (!zone.allowsDynamicUpdate()) {
                return DnsMessage.errorMsg(request.getId(), op, ResponseCode.Refused);
            }
            zone.serial +%= 1;
            const rcode = upd.applyToZone(alloc, &zone.records, zone.serial)?;
            _.stats.updates_handled += 1;
            let resp = DnsMessage.responseFromRequest(alloc, request)?;
            resp.setResponseCode(rcode);
            _.audit.record(QueryAuditEntry {
                timestamp_sec: ctx.received_at_sec,
                client_addr: ctx.client_addr,
                protocol: ctx.protocol,
                op_code: op,
                response_code: rcode,
            });
            return resp;
        }

        if (op == OpCode.Status) {
            let resp = DnsMessage.responseFromRequest(alloc, request)?;
            resp.setResponseCode(ResponseCode.NoError);
            return resp;
        }

        return DnsMessage.errorMsg(request.getId(), op, ResponseCode.NotImp);
    }
}
