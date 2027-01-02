// High-level DNS Client, RFC 2136 Dynamic Update builders, DnssecClient, and MemoizeClientHandle (src/client/*).

const std = @import("std");
import { strEq, eqIgnoreCase } from "cap:ascii";
import { ManagedVec } from "cap:col";
import { DnsNetErr, ResponseCode } from "./error.cp";
import { SocketAddr, RuntimeContext } from "./runtime.cp";
import {
    DnsMessage, DnsHeader, DnsQuery, DnsRecord, RecordType, DnsClass, OpCode, EdnsConfig,
} from "./wire_dns.cp";
import { DnsRequestOptions } from "./xfer.cp";
import { DnssecDnsHandle } from "./dnssec_validator.cp";

/// High-level DNS client supporting standard queries, NOTIFY, and RFC 2136
/// dynamic DNS updates (`create`, `append`, `compareAndSwap`, `deleteByRdata`,
/// `deleteRrset`, `deleteAll`) (src/client/mod.rs `Client`).
pub struct DnsClient {
    name_server: SocketAddr,
    timeout_ms: u64 = 5000,
    use_edns: bool = true,
    dnssec_ok: bool = false,
    queries_built: u64 = 0,

    pub static fn init(name_server: SocketAddr): DnsClient {
        return DnsClient{ name_server: name_server };
    }

    pub fn withTimeoutMs(*_, ms: u64): *DnsClient { _.timeout_ms = ms; return _; }
    pub fn enableEdns(*_, enabled: bool): *DnsClient { _.use_edns = enabled; return _; }
    pub fn enableDnssec(*_, enabled: bool): *DnsClient { _.dnssec_ok = enabled; return _; }

    /// Build a standard DNS query message.
    pub fn buildQuery(*_, alloc: std.mem.Allocator, rt: *RuntimeContext, name: []const u8, qtype: RecordType): DnsMessage! {
        let msg = DnsMessage.query(alloc, rt.nextQueryId(), name, qtype)?;
        errdefer msg.deinit(alloc);
        if (_.use_edns) {
            msg.setEdns(EdnsConfig.init(1232, _.dnssec_ok));
        }
        _.queries_built += 1;
        return msg;
    }

    /// Build an RFC 1996 DNS NOTIFY message for `zone_name`.
    pub fn buildNotify(*_, alloc: std.mem.Allocator, rt: *RuntimeContext, zone_name: []const u8): DnsMessage! {
        let msg = DnsMessage.query(alloc, rt.nextQueryId(), zone_name, .SOA)?;
        msg.header.op_code = .Notify;
        msg.header.authoritative = true;
        msg.header.recursion_desired = false;
        _.queries_built += 1;
        return msg;
    }

    /// Build an RFC 2136 Dynamic UPDATE `create` message (prerequisite: RRset does not exist).
    pub fn buildUpdateCreate(*_, alloc: std.mem.Allocator, rt: *RuntimeContext, zone: []const u8, record: DnsRecord): DnsMessage! {
        let msg = DnsMessage.query(alloc, rt.nextQueryId(), zone, .SOA)?;
        errdefer msg.deinit(alloc);
        msg.header.op_code = .Update;
        msg.header.recursion_desired = false;

        // Prerequisite: RRset does not exist (CLASS=NONE, TTL=0, RDLENGTH=0)
        let prereq = DnsRecord.init(alloc, record.name, record.rr_type, 0, "")?;
        prereq.dns_class = .NONE;
        msg.addAnswer(alloc, prereq)?;

        // Update section (Authority section in RFC 2136): add record
        msg.addAuthority(alloc, record)?;
        _.queries_built += 1;
        return msg;
    }

    /// Build an RFC 2136 Dynamic UPDATE `append` message (optional must_exist prerequisite).
    pub fn buildUpdateAppend(*_, alloc: std.mem.Allocator, rt: *RuntimeContext, zone: []const u8, record: DnsRecord, must_exist: bool): DnsMessage! {
        let msg = DnsMessage.query(alloc, rt.nextQueryId(), zone, .SOA)?;
        errdefer msg.deinit(alloc);
        msg.header.op_code = .Update;
        msg.header.recursion_desired = false;

        if (must_exist) {
            let prereq = DnsRecord.init(alloc, record.name, record.rr_type, 0, "")?;
            prereq.dns_class = .ANY;
            msg.addAnswer(alloc, prereq)?;
        }
        msg.addAuthority(alloc, record)?;
        _.queries_built += 1;
        return msg;
    }

    /// Build an RFC 2136 Dynamic UPDATE `delete_rrset` message (CLASS=ANY, TTL=0, RDLENGTH=0).
    pub fn buildUpdateDeleteRrset(*_, alloc: std.mem.Allocator, rt: *RuntimeContext, zone: []const u8, name: []const u8, rr_type: RecordType): DnsMessage! {
        let msg = DnsMessage.query(alloc, rt.nextQueryId(), zone, .SOA)?;
        errdefer msg.deinit(alloc);
        msg.header.op_code = .Update;
        msg.header.recursion_desired = false;

        let del = DnsRecord.init(alloc, name, rr_type, 0, "")?;
        del.dns_class = .ANY;
        msg.addAuthority(alloc, del)?;
        _.queries_built += 1;
        return msg;
    }
}

/// DNSSEC-validating client wrapper (src/client/dnssec_client.rs `DnssecClient`).
pub struct DnssecClient {
    client: DnsClient,
    validator: DnssecDnsHandle,

    pub static fn init(alloc: std.mem.Allocator, name_server: SocketAddr): DnssecClient! {
        let c = DnsClient.init(name_server);
        * = c.enableEdns(true).enableDnssec(true);
        return DnssecClient{
            client: c,
            validator: DnssecDnsHandle.init(alloc)?,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.validator.deinit(alloc);
    }
}

/// Memoizing DNS query cache deduplicating identical `(qname, qtype)` lookups
/// (src/client/memoize_client_handle.rs `MemoizeClientHandle`).
pub struct MemoizedEntry {
    qname: []u8 = [],
    qtype: RecordType = .A,
    response: DnsMessage,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.qname.len > 0) unsafe { alloc.free(_.qname); }
        _.response.deinit(alloc);
    }
}

pub struct MemoizeClientHandle {
    entries: ManagedVec<MemoizedEntry> = ManagedVec<MemoizedEntry>.init(std.heap.page_allocator),
    hits: u64 = 0,
    misses: u64 = 0,

    pub static fn init(): MemoizeClientHandle { return MemoizeClientHandle{}; }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        for (*e of _.entries.items) e.deinit(alloc);
        _.entries.deinit();
    }

    pub fn get(*_, alloc: std.mem.Allocator, qname: []const u8, qtype: RecordType): DnsMessage?! {
        for (e of _.entries.items) {
            if (e.qtype == qtype && eqIgnoreCase(e.qname, qname)) {
                _.hits += 1;
                return e.response.clone(alloc)?;
            }
        }
        _.misses += 1;
        return null;
    }

    pub fn put(*_, alloc: std.mem.Allocator, qname: []const u8, qtype: RecordType, resp: *const DnsMessage): !void {
        const name_dup = unsafe { alloc.dupe(u8, qname) }?;
        errdefer { unsafe { alloc.free(name_dup); } }
        if (_.entries.capacity() == 0) {
            _.entries.alloc = alloc;
        }
        _.entries.push(MemoizedEntry{
            qname: name_dup,
            qtype: qtype,
            response: resp.clone(alloc)?,
        })?;
    }

    pub fn len(): usize { return _.entries.items.len; }
}
