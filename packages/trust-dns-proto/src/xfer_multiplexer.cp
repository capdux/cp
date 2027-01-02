// Source: crates.io/trust-dns-proto@0.23.2 (src/xfer/dns_multiplexer.rs)
// DNS Request/Response Multiplexer: DnsMultiplexer, DnsMultiplexerConnect,
// DnsMultiplexerSerialResponse, ActiveRequest, O(1) bitset QueryIdAllocator, timeout sweeping & demux.

import { ManagedVec } from "cap:col";
import { ProtoErr, fmtStrInto, fmtU64Into } from "./error.cp";
import { BinEncoder } from "./serialize_binary.cp";
import {
    Header,
    ResponseCode,
    TransactionIdGenerator,
    peekMessageId,
    patchMessageId,
} from "./op_header.cp";
import { Query } from "./op_query.cp";
import { DnsMessage, MessageFinalizer, MessageVerifier } from "./op_message.cp";
import {
    DnsAddr,
    Protocol,
    SerialMessage,
    DnsRequestOptions,
    DnsRequest,
    DnsResponse,
    DnsResponseStream,
} from "./xfer_request.cp";

const std = @import("std");

/// Default request timeout for multiplexed DNS connections (5 seconds).
pub const DEFAULT_MUX_TIMEOUT_MS: u64 = 5000;
/// Default maximum concurrent in-flight requests per multiplexed stream.
pub const DEFAULT_MAX_IN_FLIGHT: usize = 1024;
/// Maximum attempts to probe for an unused random 16-bit query ID before linear scan.
pub const MAX_ID_PROBE_ATTEMPTS: usize = 32;

// ============================================================================
// QueryIdAllocator (O(1) Bitset-Tracked 16-Bit Query ID Pool)
// ============================================================================

/// Collision-free 16-bit DNS Query ID allocator backed by a 65536-bit (8 KiB) occupancy bitset.
pub struct QueryIdAllocator {
    prng: TransactionIdGenerator = TransactionIdGenerator.init(0xD1B54A32D192ED03);
    used_bits: [1024]u64 = [0; 1024];
    active_count: usize = 0;
    collisions_avoided: u64 = 0;

    pub static fn init(seed: u64): QueryIdAllocator {
        return QueryIdAllocator {
            prng: TransactionIdGenerator.init(seed),
        };
    }

    pub fn activeCount(): usize { return _.active_count; }
    pub fn collisionsAvoided(): u64 { return _.collisions_avoided; }

    pub fn isUsed(id: u16): bool {
        const word_idx: usize = (id as usize) >> 6;
        const bit_idx: u6 = (id & 63) as u6;
        return (_.used_bits[word_idx] & ((1 as u64) << bit_idx)) != 0;
    }

    fn markUsed(*_, id: u16) {
        const word_idx: usize = (id as usize) >> 6;
        const bit_idx: u6 = (id & 63) as u6;
        const mask: u64 = (1 as u64) << bit_idx;
        if ((_.used_bits[word_idx] & mask) == 0) {
            _.used_bits[word_idx] |= mask;
            _.active_count += 1;
        }
    }

    /// Release a previously allocated query ID back to the pool.
    pub fn release(*_, id: u16) {
        const word_idx: usize = (id as usize) >> 6;
        const bit_idx: u6 = (id & 63) as u6;
        const mask: u64 = (1 as u64) << bit_idx;
        if ((_.used_bits[word_idx] & mask) != 0) {
            _.used_bits[word_idx] &= (~mask);
            if (_.active_count > 0) {
                _.active_count -= 1;
            }
        }
    }

    /// Allocate a fresh, currently-unused 16-bit non-zero query ID.
    pub fn allocate(*_): ProtoErr!u16 {
        if (_.active_count >= 65534) {
            return error.Busy;
        }
        let attempt: usize = 0;
        while (attempt < MAX_ID_PROBE_ATTEMPTS) {
            const candidate = _.prng.nextNonZeroId();
            if (!_.isUsed(candidate)) {
                _.markUsed(candidate);
                return candidate;
            }
            _.collisions_avoided += 1;
            attempt += 1;
        }
        // Fallback linear probe from a random starting point
        const start = _.prng.nextNonZeroId();
        let offset: u32 = 0;
        while (offset < 65535) {
            const candidate: u16 = ((start as u32 + offset) % 65535 + 1) as u16;
            if (!_.isUsed(candidate)) {
                _.markUsed(candidate);
                return candidate;
            }
            offset += 1;
        }
        return error.Busy;
    }

    /// Reset all allocations.
    pub fn clear(*_) {
        let i: usize = 0;
        while (i < 1024) {
            _.used_bits[i] = 0;
            i += 1;
        }
        _.active_count = 0;
    }
}

// ============================================================================
// ActiveRequest (Per-Query In-Flight State)
// ============================================================================

/// Lifecycle state of an active multiplexed request.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum ActiveRequestState: u8 {
    InFlight = 0,
    Completed = 1,
    TimedOut = 2,
    Canceled = 3,
    Failed = 4,

    pub fn isTerminal(): bool {
        return _ != ActiveRequestState.InFlight;
    }
}

/// Tracks an in-flight request inside `DnsMultiplexer` (mirrors `ActiveRequest`).
pub struct ActiveRequest {
    /// Wire transaction ID assigned by the multiplexer.
    wire_id: u16 = 0;
    /// Original transaction ID from the caller's `DnsRequest` (restored on response).
    original_id: u16 = 0;
    /// Original question used to validate incoming responses (anti-spoofing).
    original_query: Query? = null;
    /// Request options (e.g. expects_multiple_responses for AXFR/mDNS).
    options: DnsRequestOptions = DnsRequestOptions.defaultOptions();
    /// Timestamp when the request was dispatched (ms).
    started_at_ms: u64 = 0;
    /// Expiration deadline timestamp (ms).
    deadline_ms: u64 = 0;
    /// Current lifecycle state.
    state: ActiveRequestState = ActiveRequestState.InFlight;
    /// Number of responses received so far for this request.
    responses_received: usize = 0;
    /// Buffered responses delivered for this request.
    response_stream: DnsResponseStream = DnsResponseStream.empty();

    pub static fn init(
        wire_id: u16,
        original_id: u16,
        original_query: Query?,
        options: DnsRequestOptions,
        started_at_ms: u64,
        timeout_ms: u64,
    ): ActiveRequest {
        return ActiveRequest {
            wire_id: wire_id,
            original_id: original_id,
            original_query: original_query,
            options: options,
            started_at_ms: started_at_ms,
            deadline_ms: started_at_ms + timeout_ms,
            state: ActiveRequestState.InFlight,
            responses_received: 0,
            response_stream: DnsResponseStream.empty(),
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.response_stream.deinit(alloc);
    }

    pub fn getWireId(): u16 { return _.wire_id; }
    pub fn getOriginalId(): u16 { return _.original_id; }
    pub fn getState(): ActiveRequestState { return _.state; }
    pub fn getResponsesReceived(): usize { return _.responses_received; }
    pub fn isTimedOutAt(now_ms: u64): bool { return _.state == ActiveRequestState.InFlight && now_ms >= _.deadline_ms; }

    /// Validate that an incoming `DnsResponse` matches this request's original query.
    pub fn matchesResponse(resp: *const DnsResponse): bool {
        if (!resp.getHeader().isResponse()) {
            return false;
        }
        if (orig_q := _.original_query) {
            if (resp_q := resp.message.firstQuery()) {
                if (!resp_q.equals(orig_q)) {
                    return false;
                }
            }
        }
        return true;
    }

    /// Complete this request with a timeout error.
    pub fn markTimedOut(*_) {
        _.state = ActiveRequestState.TimedOut;
        _.response_stream.setError(error.Timeout);
    }

    /// Complete this request with a cancellation error.
    pub fn markCanceled(*_) {
        _.state = ActiveRequestState.Canceled;
        _.response_stream.setError(error.Canceled);
    }
}

// ============================================================================
// DnsMultiplexerSerialResponse & DnsMultiplexerStats
// ============================================================================

/// Demultiplexed response event produced when a wire packet matches an `ActiveRequest`.
pub struct DnsMultiplexerSerialResponse {
    wire_id: u16 = 0;
    original_id: u16 = 0;
    response: DnsResponse;
    is_final: bool = true;

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.response.deinit(alloc);
    }

    pub fn getWireId(): u16 { return _.wire_id; }
    pub fn getOriginalId(): u16 { return _.original_id; }
    pub fn getResponse(*_): *const DnsResponse { return &_.response; }
    pub fn isFinal(): bool { return _.is_final; }
}

/// Telemetry counters for `DnsMultiplexer`.
@[Copy, Clone, Debug]
pub struct DnsMultiplexerStats {
    in_flight: usize = 0;
    total_sent: u64 = 0;
    total_matched: u64 = 0;
    total_unsolicited: u64 = 0;
    total_query_mismatches: u64 = 0;
    total_timed_out: u64 = 0;
    total_verify_failures: u64 = 0;
    total_id_collisions_avoided: u64 = 0;

    pub static fn zero(): DnsMultiplexerStats {
        return DnsMultiplexerStats {};
    }
}

// ============================================================================
// DnsMultiplexer (Full In-Flight Request/Response Demultiplexer)
// ============================================================================

/// Multiplexes concurrent DNS requests over a single underlying stream or datagram transport
/// (mirrors `xfer::dns_multiplexer::DnsMultiplexer`).
pub struct DnsMultiplexer {
    remote_addr: DnsAddr = DnsAddr.localhostV4(53);
    protocol: Protocol = Protocol.Tcp;
    timeout_ms: u64 = DEFAULT_MUX_TIMEOUT_MS;
    max_in_flight: usize = DEFAULT_MAX_IN_FLIGHT;
    is_shutdown: bool = false;
    id_alloc: QueryIdAllocator = QueryIdAllocator.init(0xA5A5A5A55A5A5A5A);
    active: ManagedVec<ActiveRequest>? = null;
    outgoing: ManagedVec<SerialMessage>? = null;
    finalizer: MessageFinalizer = MessageFinalizer.none();
    stats: DnsMultiplexerStats = DnsMultiplexerStats.zero();

    pub static fn init(remote_addr: DnsAddr, protocol: Protocol): DnsMultiplexer {
        return DnsMultiplexer {
            remote_addr: remote_addr,
            protocol: protocol,
        };
    }

    pub static fn withConfig(
        remote_addr: DnsAddr,
        protocol: Protocol,
        timeout_ms: u64,
        max_in_flight: usize,
        seed: u64,
    ): DnsMultiplexer {
        return DnsMultiplexer {
            remote_addr: remote_addr,
            protocol: protocol,
            timeout_ms: timeout_ms,
            max_in_flight: if (max_in_flight == 0) DEFAULT_MAX_IN_FLIGHT else max_in_flight,
            id_alloc: QueryIdAllocator.init(seed),
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.active != null) {
            let i: usize = 0;
            while (i < _.active.?.items.len) {
                _.active.?.items[i].deinit(alloc);
                i += 1;
            }
            _.active.?.deinit();
            _.active = null;
        }
        if (_.outgoing != null) {
            let i: usize = 0;
            while (i < _.outgoing.?.items.len) {
                _.outgoing.?.items[i].deinit(alloc);
                i += 1;
            }
            _.outgoing.?.deinit();
            _.outgoing = null;
        }
        _.finalizer.deinit(alloc);
    }

    pub fn setFinalizer(*_, alloc: std.mem.Allocator, fin: MessageFinalizer) {
        _.finalizer.deinit(alloc);
        _.finalizer = fin;
    }

    pub fn getRemoteAddr(): DnsAddr { return _.remote_addr; }
    pub fn getProtocol(): Protocol { return _.protocol; }
    pub fn getTimeoutMs(): u64 { return _.timeout_ms; }
    pub fn isShutdown(): bool { return _.is_shutdown; }
    pub fn inFlightCount(): usize {
        if (_.active == null) { return 0; }
        return _.active.?.items.len;
    }
    pub fn outgoingCount(): usize {
        if (_.outgoing == null) { return 0; }
        return _.outgoing.?.items.len;
    }

    pub fn getStats(): DnsMultiplexerStats {
        let s = _.stats;
        s.in_flight = _.inFlightCount();
        s.total_id_collisions_avoided = _.id_alloc.collisionsAvoided();
        return s;
    }

    fn findActiveIndex(wire_id: u16): usize? {
        if (_.active == null) { return null; }
        let i: usize = 0;
        while (i < _.active.?.items.len) {
            if (_.active.?.items[i].wire_id == wire_id) {
                return i;
            }
            i += 1;
        }
        return null;
    }

    /// Register a `DnsRequest`, allocate a unique wire ID, encode it (with optional finalizer),
    /// and queue the resulting `SerialMessage` for transmission. Returns the assigned `wire_id`.
    pub fn sendRequest(
        *_,
        alloc: std.mem.Allocator,
        request: *DnsRequest,
        now_ms: u64,
    ): ProtoErr!u16 {
        if (_.is_shutdown) {
            return error.Canceled;
        }
        if (_.inFlightCount() >= _.max_in_flight) {
            return error.Busy;
        }
        request.prepareForSend(alloc);
        const orig_id = request.getId();
        const wire_id = _.id_alloc.allocate()?;

        // Temporarily assign wire_id for encoding, then restore original_id on caller's request
        request.setId(wire_id);
        let enc = BinEncoder.init(alloc);
        defer enc.deinit();

        const fin_ptr: (*MessageFinalizer)? = if (_.finalizer.shouldFinalize()) &_.finalizer else null;
        * = request.getMessage().emitWithFinalizer(alloc, *enc, fin_ptr) catch |e| {
            request.setId(orig_id);
            _.id_alloc.release(wire_id);
            return e;
        };
        request.setId(orig_id);

        const wire_bytes = enc.intoOwnedSlice() catch |e| {
            _.id_alloc.release(wire_id);
            return e;
        };
        let serial = SerialMessage.fromOwned(wire_bytes, _.remote_addr);
        if (_.outgoing == null) {
            _.outgoing = ManagedVec<SerialMessage>.init(alloc);
        }
        _.outgoing.?.push(serial) catch {
            serial.deinit(alloc);
            _.id_alloc.release(wire_id);
            return error.OutOfMemory;
        };

        let act = ActiveRequest.init(
            wire_id,
            orig_id,
            request.getOriginalQuery(),
            request.getOptions(),
            now_ms,
            _.timeout_ms,
        );
        if (_.active == null) {
            _.active = ManagedVec<ActiveRequest>.init(alloc);
        }
        _.active.?.push(act) catch {
            act.deinit(alloc);
            _.id_alloc.release(wire_id);
            return error.OutOfMemory;
        };

        _.stats.total_sent += 1;
        return wire_id;
    }

    /// Pop the next queued outgoing `SerialMessage` ready to be written to the transport socket.
    pub fn popOutgoing(*_): SerialMessage? {
        if (_.outgoing == null || _.outgoing.?.items.len == 0) {
            return null;
        }
        return _.outgoing.?.orderedRemove(0);
    }

    /// Feed an incoming wire `SerialMessage` from the transport into the demultiplexer.
    /// Matches it against an in-flight `ActiveRequest`, restores the caller's original ID,
    /// validates the question section, and returns the demuxed response (or `null` if unsolicited).
    pub fn receiveSerialMessage(
        *_,
        alloc: std.mem.Allocator,
        serial: *const SerialMessage,
    ): ProtoErr!(DnsMultiplexerSerialResponse?) {
        const wire_id = serial.peekId() catch {
            _.stats.total_unsolicited += 1;
            return null;
        };
        const idx = _.findActiveIndex(wire_id) orelse {
            _.stats.total_unsolicited += 1;
            return null;
        };

        let resp = DnsResponse.fromSerialMessage(alloc, serial, _.protocol)?;
        errdefer resp.deinit(alloc);

        if (!_.active.?.items[idx].matchesResponse(&resp)) {
            _.stats.total_query_mismatches += 1;
            resp.deinit(alloc);
            return null;
        }

        // Restore caller's original transaction ID
        const orig_id = _.active.?.items[idx].original_id;
        resp.messageMut().setId(orig_id);
        if (resp.asBuffer().len >= 12) {
            * = patchMessageId(resp.buffer, orig_id) catch {};
        }

        _.active.?.items[idx].responses_received += 1;
        _.stats.total_matched += 1;

        const is_final = !_.active.?.items[idx].options.expects_multiple_responses;
        if (is_final) {
            _.active.?.items[idx].state = ActiveRequestState.Completed;
            _.active.?.items[idx].response_stream.finish();
            // Remove completed request and release wire ID
            _.active.?.items[idx].deinit(alloc);
            * = _.active.?.orderedRemove(idx);
            _.id_alloc.release(wire_id);
        }

        return DnsMultiplexerSerialResponse {
            wire_id: wire_id,
            original_id: orig_id,
            response: resp,
            is_final: is_final,
        };
    }

    /// Sweep all in-flight requests at `now_ms`, expiring and removing any past their deadline.
    /// Returns the number of requests timed out.
    pub fn expireTimeouts(*_, alloc: std.mem.Allocator, now_ms: u64): usize {
        if (_.active == null) { return 0; }
        let expired: usize = 0;
        let i: usize = 0;
        while (i < _.active.?.items.len) {
            if (_.active.?.items[i].isTimedOutAt(now_ms)) {
                const wid = _.active.?.items[i].wire_id;
                _.active.?.items[i].markTimedOut();
                _.active.?.items[i].deinit(alloc);
                * = _.active.?.orderedRemove(i);
                _.id_alloc.release(wid);
                _.stats.total_timed_out += 1;
                expired += 1;
            } else {
                i += 1;
            }
        }
        return expired;
    }

    /// Cancel an active request by its wire ID. Returns true if found and canceled.
    pub fn cancelRequest(*_, alloc: std.mem.Allocator, wire_id: u16): bool {
        const idx = _.findActiveIndex(wire_id) orelse return false;
        _.active.?.items[idx].markCanceled();
        _.active.?.items[idx].deinit(alloc);
        * = _.active.?.orderedRemove(idx);
        _.id_alloc.release(wire_id);
        return true;
    }

    /// Shut down the multiplexer, canceling all remaining in-flight requests.
    pub fn shutdown(*_, alloc: std.mem.Allocator) {
        _.is_shutdown = true;
        if (_.active != null) {
            let i: usize = 0;
            while (i < _.active.?.items.len) {
                const wid = _.active.?.items[i].wire_id;
                _.active.?.items[i].markCanceled();
                _.active.?.items[i].deinit(alloc);
                _.id_alloc.release(wid);
                i += 1;
            }
            _.active.?.clearRetainingCapacity();
        }
    }
}

// ============================================================================
// DnsMultiplexerConnect (Builder / Connection Factory)
// ============================================================================

/// Builder / connector state machine for constructing a `DnsMultiplexer`.
pub struct DnsMultiplexerConnect {
    remote_addr: DnsAddr;
    protocol: Protocol;
    timeout_ms: u64 = DEFAULT_MUX_TIMEOUT_MS;
    max_in_flight: usize = DEFAULT_MAX_IN_FLIGHT;
    seed: u64 = 0x517CC1B727220A95;

    pub static fn init(remote_addr: DnsAddr, protocol: Protocol): DnsMultiplexerConnect {
        return DnsMultiplexerConnect {
            remote_addr: remote_addr,
            protocol: protocol,
        };
    }

    pub fn withTimeout(*_, timeout_ms: u64) { _.timeout_ms = timeout_ms; }
    pub fn withMaxInFlight(*_, max_in_flight: usize) { _.max_in_flight = max_in_flight; }
    pub fn withSeed(*_, seed: u64) { _.seed = seed; }

    pub fn connect(): DnsMultiplexer {
        return DnsMultiplexer.withConfig(
            _.remote_addr,
            _.protocol,
            _.timeout_ms,
            _.max_in_flight,
            _.seed,
        );
    }
}
