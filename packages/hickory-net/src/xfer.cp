// DNS transfer layer: DnsRequest, DnsResponse, DnsMultiplexer, DnsExchange, and RetryDnsHandle (src/xfer/*).

const std = @import("std");
import { strEq } from "cap:ascii";
import { ManagedVec } from "cap:col";
import { DnsNetErr, ResponseCode } from "./error.cp";
import { SocketAddr, RuntimeContext } from "./runtime.cp";
import { DnsMessage, DnsQuery, RecordType } from "./wire_dns.cp";

pub const DEFAULT_MAX_ACTIVE_REQUESTS: usize = 256;
pub const DEFAULT_REQUEST_TIMEOUT_MS: u64 = 5000;

/// Per-request options controlling EDNS, case randomization, and recursion (src/xfer/mod.rs).
pub struct DnsRequestOptions {
    use_edns: bool = true,
    edns_set_dnssec_ok: bool = false,
    recursion_desired: bool = true,
    case_randomization: bool = false,
    max_udp_payload: u16 = 1232,

    pub static fn defaultOpts(): DnsRequestOptions { return DnsRequestOptions{}; }
    pub fn withDnssecOk(*_, ok: bool): *DnsRequestOptions { _.edns_set_dnssec_ok = ok; return _; }
    pub fn withCaseRandomization(*_, enabled: bool): *DnsRequestOptions { _.case_randomization = enabled; return _; }
    pub fn withRecursionDesired(*_, rd: bool): *DnsRequestOptions { _.recursion_desired = rd; return _; }
}

/// Outgoing DNS request wrapping a `DnsMessage` and its `DnsRequestOptions`.
pub struct DnsRequest {
    message: DnsMessage,
    options: DnsRequestOptions = DnsRequestOptions.defaultOpts(),
    original_query: DnsQuery? = null,

    pub static fn init(alloc: std.mem.Allocator, msg: DnsMessage, opts: DnsRequestOptions): DnsRequest! {
        let orig: DnsQuery? = null;
        if (msg.queries.items.len > 0) {
            orig = msg.queries.items[0].clone(alloc)?;
        }
        return DnsRequest{ message: msg, options: opts, original_query: orig };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.message.deinit(alloc);
        if (*oq := _.original_query) oq.deinit(alloc);
    }

    pub fn id(): u16 { return _.message.header.id; }
    pub fn setId(*_, new_id: u16) { _.message.header.id = new_id; }
}

/// Incoming DNS response pairing the decoded `DnsMessage` with its raw wire size.
pub struct DnsResponse {
    message: DnsMessage,
    wire_size: usize = 0,
    from_addr: SocketAddr? = null,

    pub static fn fromMessage(msg: DnsMessage, wire_size: usize, from_addr: SocketAddr?): DnsResponse {
        return DnsResponse{ message: msg, wire_size: wire_size, from_addr: from_addr };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.message.deinit(alloc);
    }

    pub fn responseCode(): ResponseCode { return _.message.header.response_code; }
    pub fn isTruncated(): bool { return _.message.header.truncated; }
    pub fn answerCount(): usize { return _.message.answers.items.len; }
}

/// In-flight DNS request slot tracked inside `DnsMultiplexer`.
pub struct ActiveRequestSlot {
    query_id: u16 = 0,
    started_at_ms: u64 = 0,
    timeout_ms: u64 = DEFAULT_REQUEST_TIMEOUT_MS,
    completed: bool = false,
    response: DnsResponse? = null,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (*r := _.response) r.deinit(alloc);
    }

    pub fn isTimedOut(now_ms: u64): bool {
        return !_.completed && now_ms >= _.started_at_ms + _.timeout_ms;
    }
}

/// DNS request/response multiplexer over a shared stream (src/xfer/dns_multiplexer.rs).
/// Assigns unique 16-bit query IDs, enforces `max_active_requests`, matches
/// incoming responses by query ID, and expires timed-out in-flight requests.
pub struct DnsMultiplexer {
    active: ManagedVec<ActiveRequestSlot> = ManagedVec<ActiveRequestSlot>.init(std.heap.page_allocator),
    max_active_requests: usize = DEFAULT_MAX_ACTIVE_REQUESTS,
    timeout_ms: u64 = DEFAULT_REQUEST_TIMEOUT_MS,
    total_sent: u64 = 0,
    total_received: u64 = 0,
    total_timed_out: u64 = 0,

    pub static fn init(max_active: usize, timeout_ms: u64): DnsMultiplexer {
        return DnsMultiplexer{
            max_active_requests: if (max_active == 0) DEFAULT_MAX_ACTIVE_REQUESTS else max_active,
            timeout_ms: if (timeout_ms == 0) DEFAULT_REQUEST_TIMEOUT_MS else timeout_ms,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        for (*s of _.active.items) s.deinit(alloc);
        _.active.deinit();
    }

    pub fn activeCount(): usize { return _.active.items.len; }

    pub fn isIdInUse(id: u16): bool {
        for (s of _.active.items) {
            if (s.query_id == id && !s.completed) return true;
        }
        return false;
    }

    /// Allocate a fresh unused 16-bit query ID and register an in-flight request slot.
    pub fn registerRequest(*_, alloc: std.mem.Allocator, rt: *RuntimeContext): u16! {
        if (_.active.items.len >= _.max_active_requests) return DnsNetErr.MaxActiveRequests;
        let qid: u16 = rt.nextQueryId();
        let tries: usize = 0;
        while (_.isIdInUse(qid) && tries < 64) : (tries += 1) {
            qid = rt.nextQueryId();
        }
        if (_.isIdInUse(qid)) return DnsNetErr.MaxActiveRequests;
        if (_.active.capacity() == 0) {
            _.active.alloc = alloc;
        }
        _.active.push(ActiveRequestSlot{
            query_id: qid,
            started_at_ms: rt.now_ms,
            timeout_ms: _.timeout_ms,
        })?;
        _.total_sent += 1;
        return qid;
    }

    /// Match an incoming `DnsResponse` to its in-flight slot by query ID.
    pub fn completeResponse(*_, resp: DnsResponse): bool {
        const qid = resp.message.header.id;
        for (*slot of _.active.items) {
            if (slot.query_id == qid && !slot.completed) {
                slot.response = resp;
                slot.completed = true;
                _.total_received += 1;
                return true;
            }
        }
        return false;
    }

    /// Take the completed response for `query_id` and free its slot.
    pub fn takeResponse(*_, query_id: u16): DnsResponse? {
        for (i of 0.._.active.items.len) {
            if (_.active.items[i].query_id == query_id && _.active.items[i].completed) {
                const resp = _.active.items[i].response;
                _.active.items[i].response = null;
                * = _.active.swapRemove(@intCast(i));
                return resp;
            }
        }
        return null;
    }

    /// Expire all in-flight slots whose deadline has passed at `now_ms`.
    pub fn expireTimedOut(*_, alloc: std.mem.Allocator, now_ms: u64): usize {
        let write_idx: usize = 0;
        let expired: usize = 0;
        for (i of 0.._.active.items.len) {
            if (_.active.items[i].isTimedOut(now_ms)) {
                _.active.items[i].deinit(alloc);
                expired += 1;
            } else {
                if (write_idx != i) {
                    _.active.items[write_idx] = _.active.items[i];
                }
                write_idx += 1;
            }
        }
        _.active.truncate(write_idx);
        _.total_timed_out += expired;
        return expired;
    }
}

/// Retry policy wrapper mirroring `RetryDnsHandle` in src/xfer/retry_dns_handle.rs.
pub struct RetryDnsPolicy {
    attempts: usize = 3,
    retry_on_servfail: bool = true,
    retry_on_timeout: bool = true,

    pub static fn init(attempts: usize): RetryDnsPolicy {
        return RetryDnsPolicy{ attempts: if (attempts == 0) 1 else attempts };
    }

    pub fn shouldRetryResponse(rcode: ResponseCode, attempt_index: usize): bool {
        if (attempt_index + 1 >= _.attempts) return false;
        if (_.retry_on_servfail && (rcode == .ServFail || rcode == .Refused)) return true;
        return false;
    }

    pub fn shouldRetryTimeout(attempt_index: usize): bool {
        return _.retry_on_timeout && (attempt_index + 1 < _.attempts);
    }
}
