// Source: crates.io/trust-dns-proto@0.23.2 (src/xfer/dns_exchange.rs, retry_dns_handle.rs, mod.rs)
// DNS Exchange pipeline (DnsExchange, DnsExchangeSend, DnsExchangeBackground, DnsExchangeConnect),
// RetryDnsHandle, RetryableError classification, backoff policy, and IgnoreSendError.

import { ManagedVec } from "cap:col";
import { ProtoErr, fmtStrInto, fmtU64Into } from "./error.cp";
import { Query } from "./op_query.cp";
import { Header, ResponseCode } from "./op_header.cp";
import { DnsMessage } from "./op_message.cp";
import {
    DnsAddr,
    Protocol,
    SerialMessage,
    DnsRequestOptions,
    DnsRequest,
    DnsResponse,
    DnsResponseStream,
    DnsRequestSender,
    SendMetrics,
} from "./xfer_request.cp";

const std = @import("std");

/// Default retry attempts for `RetryDnsHandle`.
pub const DEFAULT_RETRY_ATTEMPTS: usize = 2;
/// Default initial backoff in milliseconds.
pub const DEFAULT_INITIAL_BACKOFF_MS: u64 = 50;
/// Default maximum backoff cap in milliseconds.
pub const DEFAULT_MAX_BACKOFF_MS: u64 = 2000;
/// Default exchange request timeout in milliseconds (5 seconds).
pub const DEFAULT_EXCHANGE_TIMEOUT_MS: u64 = 5000;

// ============================================================================
// RetryableError & RetryPolicy
// ============================================================================

/// Decision returned by `RetryableError` evaluation.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum RetryDecision: u8 {
    /// Do not retry; return the error/response immediately.
    DoNotRetry = 0,
    /// Retry on the same transport after backoff.
    RetrySameTransport = 1,
    /// Fallback to TCP (e.g. when UDP response had TC=1 truncation bit set).
    FallbackToTcp = 2,
    /// Retry with refreshed server cookie (e.g. BADCOOKIE).
    RetryWithCookie = 3,

    pub fn shouldRetry(): bool {
        return _ != RetryDecision.DoNotRetry;
    }

    pub fn asStr(): []const u8 {
        return switch (_) {
            .DoNotRetry => "DoNotRetry",
            .RetrySameTransport => "RetrySameTransport",
            .FallbackToTcp => "FallbackToTcp",
            .RetryWithCookie => "RetryWithCookie",
        };
    }
}

/// Classification helpers mirroring `xfer::retry_dns_handle::RetryableError`.
pub struct RetryableError {
    /// Determine whether a `ProtoErr` is transient and retryable.
    pub static fn shouldRetryErr(e: ProtoErr): bool {
        return e == error.Timeout
            || e == error.Io
            || e == error.Busy
            || e == error.Timer;
    }

    /// Determine whether a `ProtoErr` indicates a permanent protocol/format failure.
    pub static fn isFatalErr(e: ProtoErr): bool {
        return e == error.FormError
            || e == error.DecodeError
            || e == error.InvalidName
            || e == error.InvalidSignature
            || e == error.OutOfMemory;
    }

    /// Determine the retry decision for a received `DnsResponse`.
    pub static fn evaluateResponse(resp: *const DnsResponse, policy: RetryPolicy): RetryDecision {
        if (resp.isTruncated() && policy.retry_on_truncated && resp.getProtocol() == Protocol.Udp) {
            return RetryDecision.FallbackToTcp;
        }
        const rcode = resp.getResponseCode();
        const code_u16 = rcode.toU16();
        if (code_u16 == 2 && policy.retry_on_servfail) {
            return RetryDecision.RetrySameTransport;
        }
        if (code_u16 == 5 && policy.retry_on_refused) {
            return RetryDecision.RetrySameTransport;
        }
        if (code_u16 == 23 && policy.retry_on_badcookie) {
            return RetryDecision.RetryWithCookie;
        }
        return RetryDecision.DoNotRetry;
    }

    /// Determine the retry decision for a `ProtoErr`.
    pub static fn evaluateErr(e: ProtoErr, policy: RetryPolicy): RetryDecision {
        if (e == error.Timeout && policy.retry_on_timeout) {
            return RetryDecision.RetrySameTransport;
        }
        if ((e == error.Io || e == error.Busy) && policy.retry_on_io) {
            return RetryDecision.RetrySameTransport;
        }
        return RetryDecision.DoNotRetry;
    }
}

/// Configurable retry and exponential backoff policy for `RetryDnsHandle`.
@[Copy, Clone, Debug]
pub struct RetryPolicy {
    /// Number of retries after the initial attempt (total attempts = 1 + max_retries).
    max_retries: usize = DEFAULT_RETRY_ATTEMPTS;
    /// Base backoff delay in milliseconds before the first retry.
    initial_backoff_ms: u64 = DEFAULT_INITIAL_BACKOFF_MS;
    /// Maximum backoff delay cap in milliseconds.
    max_backoff_ms: u64 = DEFAULT_MAX_BACKOFF_MS;
    /// Multiplier applied per retry attempt (typically 2).
    backoff_multiplier: u64 = 2;
    retry_on_timeout: bool = true;
    retry_on_io: bool = true;
    retry_on_servfail: bool = true;
    retry_on_refused: bool = true;
    retry_on_truncated: bool = true;
    retry_on_badcookie: bool = true;

    pub static fn defaultPolicy(): RetryPolicy {
        return RetryPolicy {};
    }

    pub static fn noRetry(): RetryPolicy {
        return RetryPolicy {
            max_retries: 0,
            retry_on_timeout: false,
            retry_on_io: false,
            retry_on_servfail: false,
            retry_on_refused: false,
            retry_on_truncated: false,
            retry_on_badcookie: false,
        };
    }

    pub static fn aggressive(max_retries: usize): RetryPolicy {
        return RetryPolicy {
            max_retries: max_retries,
            initial_backoff_ms: 25,
            max_backoff_ms: 1000,
            backoff_multiplier: 2,
            retry_on_timeout: true,
            retry_on_io: true,
            retry_on_servfail: true,
            retry_on_refused: true,
            retry_on_truncated: true,
            retry_on_badcookie: true,
        };
    }

    /// Compute backoff delay in milliseconds for 0-based `retry_index`.
    pub fn backoffForAttempt(retry_index: usize): u64 {
        let delay = _.initial_backoff_ms;
        let i: usize = 0;
        while (i < retry_index) {
            if (delay >= _.max_backoff_ms) {
                return _.max_backoff_ms;
            }
            const next = delay *| _.backoff_multiplier;
            delay = if (next > _.max_backoff_ms) _.max_backoff_ms else next;
            i += 1;
        }
        return delay;
    }

    pub fn totalMaxAttempts(): usize {
        return _.max_retries + 1;
    }
}

/// Diagnostic record of a single attempt executed by `RetryDnsHandle`.
@[Copy, Clone, Debug]
pub struct RetryAttemptRecord {
    attempt_number: usize = 0;
    backoff_before_ms: u64 = 0;
    decision: RetryDecision = RetryDecision.DoNotRetry;
    succeeded: bool = false;
    response_code: ResponseCode = ResponseCode.NoError;
    had_error: bool = false;
}

/// Summary report returned after a retry-wrapped execution.
pub struct RetryExecutionReport {
    attempts: ManagedVec<RetryAttemptRecord>? = null;
    total_backoff_ms: u64 = 0;
    succeeded: bool = false;

    pub static fn empty(): RetryExecutionReport {
        return RetryExecutionReport {};
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        * = alloc;
        if (_.attempts != null) {
            _.attempts.?.deinit();
            _.attempts = null;
        }
    }

    pub fn pushAttempt(*_, alloc: std.mem.Allocator, rec: RetryAttemptRecord): ProtoErr!void {
        if (_.attempts == null) {
            _.attempts = ManagedVec<RetryAttemptRecord>.init(alloc);
        }
        _.attempts.?.push(rec) catch return error.OutOfMemory;
    }

    pub fn attemptCount(): usize {
        if (_.attempts == null) { return 0; }
        return _.attempts.?.items.len;
    }
    pub fn totalBackoffMs(): u64 { return _.total_backoff_ms; }
    pub fn didSucceed(): bool { return _.succeeded; }
    pub fn records(): []const RetryAttemptRecord {
        if (_.attempts == null) { return &.{}; }
        return _.attempts.?.items;
    }
}

// ============================================================================
// IgnoreSendError
// ============================================================================

/// Utility wrapper matching `xfer::IgnoreSendError` — absorbs channel-closed send errors
/// during graceful shutdown while surfacing all other errors.
pub struct IgnoreSendError {
    pub static fn ignore(res: ProtoErr!void): ProtoErr!void {
        res catch |e| {
            if (e == error.Canceled) {
                return;
            }
            return e;
        };
    }

    pub static fn wasClosed(res: ProtoErr!void): bool {
        res catch |e| {
            return e == error.Canceled;
        };
        return false;
    }
}

// ============================================================================
// ExchangeState & PendingExchangeItem
// ============================================================================

/// Lifecycle state of a `DnsExchange` / `DnsExchangeBackground` pair.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum ExchangeState: u8 {
    Connecting = 0,
    Ready = 1,
    Draining = 2,
    Closed = 3,
    Failed = 4,

    pub fn canAcceptRequests(): bool {
        return _ == ExchangeState.Ready;
    }

    pub fn isTerminal(): bool {
        return _ == ExchangeState.Closed || _ == ExchangeState.Failed;
    }

    pub fn asStr(): []const u8 {
        return switch (_) {
            .Connecting => "Connecting",
            .Ready => "Ready",
            .Draining => "Draining",
            .Closed => "Closed",
            .Failed => "Failed",
        };
    }
}

/// A queued request inside the exchange channel waiting to be driven by `DnsExchangeBackground`.
pub struct PendingExchangeItem {
    token: u64 = 0;
    request: DnsRequest;
    submitted_at_ms: u64 = 0;
    deadline_ms: u64 = 0;
    completed: bool = false;
    response_stream: DnsResponseStream? = null;

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.request.deinit(alloc);
        if (_.response_stream != null) {
            _.response_stream.?.deinit(alloc);
            _.response_stream = null;
        }
    }

    pub fn isExpired(now_ms: u64): bool {
        return _.deadline_ms > 0 && now_ms >= _.deadline_ms;
    }
}

// ============================================================================
// DnsExchangeSend (In-Flight Request Handle)
// ============================================================================

/// Represents an in-flight request submitted to a `DnsExchange` (mirrors `xfer::DnsExchangeSend`).
pub struct DnsExchangeSend {
    token: u64 = 0;
    resolved: bool = false;
    stream: DnsResponseStream? = null;
    send_error: ProtoErr? = null;

    pub static fn pending(token: u64): DnsExchangeSend {
        return DnsExchangeSend {
            token: token,
            resolved: false,
        };
    }

    pub static fn ready(token: u64, stream: DnsResponseStream): DnsExchangeSend {
        return DnsExchangeSend {
            token: token,
            resolved: true,
            stream: stream,
        };
    }

    pub static fn failed(token: u64, e: ProtoErr): DnsExchangeSend {
        return DnsExchangeSend {
            token: token,
            resolved: true,
            send_error: e,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.stream != null) {
            _.stream.?.deinit(alloc);
            _.stream = null;
        }
    }

    pub fn getToken(): u64 { return _.token; }
    pub fn isReady(): bool { return _.resolved; }

    /// Take the resolved `DnsResponseStream` (or propagate the send error).
    pub fn takeStream(*_): ProtoErr!DnsResponseStream {
        if (e := _.send_error) {
            _.send_error = null;
            return e;
        }
        if (s := _.stream) {
            _.stream = null;
            return s;
        }
        return error.Busy;
    }
}

// ============================================================================
// DnsExchange & DnsExchangeBackground
// ============================================================================

/// Shared channel & state backing a `DnsExchange` (client handle) and `DnsExchangeBackground` (driver).
pub struct DnsExchangeChannel {
    state: ExchangeState = ExchangeState.Ready;
    max_queue_len: usize = 256;
    timeout_ms: u64 = DEFAULT_EXCHANGE_TIMEOUT_MS;
    next_token: u64 = 1;
    queue: ManagedVec<PendingExchangeItem>? = null;
    total_submitted: u64 = 0;
    total_completed: u64 = 0;
    total_timed_out: u64 = 0;

    pub static fn init(max_queue_len: usize, timeout_ms: u64): DnsExchangeChannel {
        return DnsExchangeChannel {
            state: ExchangeState.Ready,
            max_queue_len: if (max_queue_len == 0) 64 else max_queue_len,
            timeout_ms: timeout_ms,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.queue != null) {
            let i: usize = 0;
            while (i < _.queue.?.items.len) {
                _.queue.?.items[i].deinit(alloc);
                i += 1;
            }
            _.queue.?.deinit();
            _.queue = null;
        }
        _.state = ExchangeState.Closed;
    }

    pub fn pendingCount(): usize {
        if (_.queue == null) { return 0; }
        let count: usize = 0;
        let i: usize = 0;
        while (i < _.queue.?.items.len) {
            if (!_.queue.?.items[i].completed) {
                count += 1;
            }
            i += 1;
        }
        return count;
    }

    pub fn submit(*_, alloc: std.mem.Allocator, request: DnsRequest, now_ms: u64): ProtoErr!u64 {
        const deadline: u64 = if (_.timeout_ms > 0) (now_ms + _.timeout_ms) else 0;
        let item = PendingExchangeItem {
            token: _.next_token,
            request: request,
            submitted_at_ms: now_ms,
            deadline_ms: deadline,
            completed: false,
            response_stream: null,
        };
        if (!_.state.canAcceptRequests()) {
            item.deinit(alloc);
            return error.Canceled;
        }
        const cur_len = if (_.queue != null) _.queue.?.items.len else 0;
        if (cur_len >= _.max_queue_len) {
            item.deinit(alloc);
            return error.Busy;
        }
        const tok = _.next_token;
        _.next_token += 1;
        if (_.queue == null) {
            _.queue = ManagedVec<PendingExchangeItem>.init(alloc);
        }
        _.queue.?.push(item) catch {
            item.deinit(alloc);
            return error.OutOfMemory;
        };
        _.total_submitted += 1;
        return tok;
    }

    /// Collect the completed `DnsResponseStream` for `token`, removing the entry from the queue.
    pub fn takeResponse(*_, alloc: std.mem.Allocator, token: u64): ProtoErr!(DnsResponseStream?) {
        if (_.queue == null) { return error.Canceled; }
        let i: usize = 0;
        while (i < _.queue.?.items.len) {
            if (_.queue.?.items[i].token == token) {
                if (!_.queue.?.items[i].completed) {
                    return null;
                }
                const stream = _.queue.?.items[i].response_stream;
                _.queue.?.items[i].response_stream = null;
                _.queue.?.items[i].deinit(alloc);
                * = _.queue.?.orderedRemove(i);
                return stream;
            }
            i += 1;
        }
        return error.Canceled;
    }
}

/// Client-facing DNS exchange handle (`xfer::DnsExchange`).
pub struct DnsExchange {
    channel: *DnsExchangeChannel;
    protocol: Protocol = Protocol.Udp;

    pub static fn init(channel: *DnsExchangeChannel, protocol: Protocol): DnsExchange {
        return DnsExchange {
            channel: channel,
            protocol: protocol,
        };
    }

    pub fn getProtocol(): Protocol { return _.protocol; }
    pub fn getState(): ExchangeState { return _.channel.state; }
    pub fn isClosed(): bool { return _.channel.state.isTerminal(); }

    /// Submit a `DnsRequest` into the exchange queue.
    pub fn send(*_, alloc: std.mem.Allocator, request: DnsRequest, now_ms: u64): ProtoErr!DnsExchangeSend {
        const tok = _.channel.submit(alloc, request, now_ms) catch |e| {
            return DnsExchangeSend.failed(0, e);
        };
        return DnsExchangeSend.pending(tok);
    }

    /// Poll/collect the response stream for a previously submitted `DnsExchangeSend`.
    pub fn pollResponse(*_, alloc: std.mem.Allocator, handle: *DnsExchangeSend): ProtoErr!bool {
        if (handle.resolved) {
            return true;
        }
        if (stream_opt := _.channel.takeResponse(alloc, handle.token)?) {
            handle.stream = stream_opt;
            handle.resolved = true;
            return true;
        }
        return false;
    }

    /// Request graceful drain & shutdown of the exchange.
    pub fn shutdown(*_) {
        if (!_.channel.state.isTerminal()) {
            _.channel.state = ExchangeState.Draining;
        }
    }
}

/// Background driver (`xfer::DnsExchangeBackground`) that drains queued requests from
/// `DnsExchangeChannel`, dispatches them through `DnsRequestSender`, and enforces timeouts.
pub struct DnsExchangeBackground {
    channel: *DnsExchangeChannel;
    sender: DnsRequestSender;

    pub static fn init(channel: *DnsExchangeChannel, sender: DnsRequestSender): DnsExchangeBackground {
        return DnsExchangeBackground {
            channel: channel,
            sender: sender,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.sender.deinit(alloc);
    }

    pub fn senderMut(*_): *DnsRequestSender { return &_.sender; }

    /// Run one background tick at timestamp `now_ms`: expire timed-out requests and dispatch pending ones.
    /// Returns the number of requests processed in this tick.
    pub fn driveOnce(*_, alloc: std.mem.Allocator, now_ms: u64): ProtoErr!usize {
        let processed: usize = 0;
        if (_.channel.queue != null) {
            let i: usize = 0;
            while (i < _.channel.queue.?.items.len) {
                if (!_.channel.queue.?.items[i].completed) {
                    if (_.channel.queue.?.items[i].isExpired(now_ms)) {
                        _.channel.queue.?.items[i].response_stream = DnsResponseStream.fromError(error.Timeout);
                        _.channel.queue.?.items[i].completed = true;
                        _.channel.total_timed_out += 1;
                        processed += 1;
                    } else {
                        const stream = _.sender.sendMessage(alloc, &_.channel.queue.?.items[i].request) catch |e| {
                            _.channel.queue.?.items[i].response_stream = DnsResponseStream.fromError(e);
                            _.channel.queue.?.items[i].completed = true;
                            processed += 1;
                            i += 1;
                            continue;
                        };
                        _.channel.queue.?.items[i].response_stream = stream;
                        _.channel.queue.?.items[i].completed = true;
                        _.channel.total_completed += 1;
                        processed += 1;
                    }
                }
                i += 1;
            }
        }
        if (_.channel.state == ExchangeState.Draining && _.channel.pendingCount() == 0) {
            _.sender.shutdown();
            _.channel.state = ExchangeState.Closed;
        }
        return processed;
    }
}

/// Connection state machine (`xfer::DnsExchangeConnect`) that establishes a `DnsExchange`
/// and `DnsExchangeBackground` pair for a target `DnsAddr` and `Protocol`.
pub struct DnsExchangeConnect {
    target_addr: DnsAddr;
    protocol: Protocol;
    max_queue_len: usize = 256;
    timeout_ms: u64 = DEFAULT_EXCHANGE_TIMEOUT_MS;
    state: ExchangeState = ExchangeState.Connecting;

    pub static fn init(target_addr: DnsAddr, protocol: Protocol): DnsExchangeConnect {
        return DnsExchangeConnect {
            target_addr: target_addr,
            protocol: protocol,
            state: ExchangeState.Connecting,
        };
    }

    pub fn withTimeout(*_, timeout_ms: u64) { _.timeout_ms = timeout_ms; }
    pub fn withMaxQueueLen(*_, max_len: usize) { _.max_queue_len = max_len; }
    pub fn getState(): ExchangeState { return _.state; }

    /// Materialize the connected `DnsExchangeChannel` and `DnsExchangeBackground`.
    pub fn finishConnect(*_, channel: *DnsExchangeChannel): DnsExchangeBackground {
        channel.state = ExchangeState.Ready;
        channel.max_queue_len = _.max_queue_len;
        channel.timeout_ms = _.timeout_ms;
        _.state = ExchangeState.Ready;
        const sender = DnsRequestSender.init(_.target_addr, _.protocol);
        return DnsExchangeBackground.init(channel, sender);
    }
}

// ============================================================================
// RetryDnsHandle (Automatic Retry Wrapper over DnsRequestSender)
// ============================================================================

/// Retry-capable DNS client handle (`xfer::retry_dns_handle::RetryDnsHandle`).
/// Automatically retries transient errors, SERVFAIL/REFUSED responses, and optionally
/// falls back to a secondary TCP sender when a UDP response arrives with `TC=1`.
pub struct RetryDnsHandle {
    primary: DnsRequestSender;
    tcp_fallback: DnsRequestSender? = null;
    policy: RetryPolicy = RetryPolicy.defaultPolicy();

    pub static fn init(primary: DnsRequestSender, max_retries: usize): RetryDnsHandle {
        let pol = RetryPolicy.defaultPolicy();
        pol.max_retries = max_retries;
        return RetryDnsHandle {
            primary: primary,
            policy: pol,
        };
    }

    pub static fn withPolicy(primary: DnsRequestSender, policy: RetryPolicy): RetryDnsHandle {
        return RetryDnsHandle {
            primary: primary,
            policy: policy,
        };
    }

    pub fn setTcpFallback(*_, alloc: std.mem.Allocator, fallback: DnsRequestSender) {
        if (_.tcp_fallback != null) {
            _.tcp_fallback.?.deinit(alloc);
        }
        _.tcp_fallback = fallback;
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.primary.deinit(alloc);
        if (_.tcp_fallback != null) {
            _.tcp_fallback.?.deinit(alloc);
            _.tcp_fallback = null;
        }
    }

    pub fn getPolicy(): RetryPolicy { return _.policy; }
    pub fn setPolicy(*_, policy: RetryPolicy) { _.policy = policy; }
    pub fn primaryMut(*_): *DnsRequestSender { return &_.primary; }
    pub fn tcpFallbackMut(*_): (*DnsRequestSender)? {
        if (_.tcp_fallback != null) {
            return &_.tcp_fallback.?;
        }
        return null;
    }

    /// Execute a `DnsRequest` with retry & TCP fallback logic, recording an execution report.
    pub fn sendWithReport(
        *_,
        alloc: std.mem.Allocator,
        request: *DnsRequest,
        report: *RetryExecutionReport,
    ): ProtoErr!DnsResponse {
        const max_attempts = _.policy.totalMaxAttempts();
        let attempt: usize = 0;
        let use_tcp = false;
        let last_err: ProtoErr = error.Timeout;

        while (attempt < max_attempts) {
            const backoff = if (attempt == 0) 0 else _.policy.backoffForAttempt(attempt - 1);
            report.total_backoff_ms += backoff;

            let stream_res: ProtoErr!DnsResponseStream = undefined;
            if (use_tcp && _.tcp_fallback != null) {
                stream_res = _.tcp_fallback.?.sendMessage(alloc, request);
            } else {
                stream_res = _.primary.sendMessage(alloc, request);
            }

            let stream = stream_res catch |e| {
                last_err = e;
                const dec_act = RetryableError.evaluateErr(e, _.policy);
                report.pushAttempt(alloc, RetryAttemptRecord {
                    attempt_number: attempt + 1,
                    backoff_before_ms: backoff,
                    decision: dec_act,
                    succeeded: false,
                    had_error: true,
                })?;
                if (!dec_act.shouldRetry() || attempt + 1 >= max_attempts) {
                    return e;
                }
                _.primary.metrics.recordRetry();
                attempt += 1;
                continue;
            };
            defer stream.deinit(alloc);

            let resp = stream.firstAnswer(alloc) catch |e| {
                last_err = e;
                const dec_act = RetryableError.evaluateErr(e, _.policy);
                report.pushAttempt(alloc, RetryAttemptRecord {
                    attempt_number: attempt + 1,
                    backoff_before_ms: backoff,
                    decision: dec_act,
                    succeeded: false,
                    had_error: true,
                })?;
                if (!dec_act.shouldRetry() || attempt + 1 >= max_attempts) {
                    return e;
                }
                _.primary.metrics.recordRetry();
                attempt += 1;
                continue;
            };

            const dec_act = RetryableError.evaluateResponse(&resp, _.policy);
            if (!dec_act.shouldRetry() || attempt + 1 >= max_attempts) {
                report.pushAttempt(alloc, RetryAttemptRecord {
                    attempt_number: attempt + 1,
                    backoff_before_ms: backoff,
                    decision: dec_act,
                    succeeded: true,
                    response_code: resp.getResponseCode(),
                    had_error: false,
                }) catch {
                    resp.deinit(alloc);
                    return error.OutOfMemory;
                };
                report.succeeded = true;
                return resp;
            }

            // Retryable response (e.g. SERVFAIL, REFUSED, or TC=1 fallback to TCP)
            const rcode = resp.getResponseCode();
            resp.deinit(alloc);
            report.pushAttempt(alloc, RetryAttemptRecord {
                attempt_number: attempt + 1,
                backoff_before_ms: backoff,
                decision: dec_act,
                succeeded: false,
                response_code: rcode,
                had_error: false,
            })?;

            if (dec_act == RetryDecision.FallbackToTcp && _.tcp_fallback != null) {
                use_tcp = true;
            }
            _.primary.metrics.recordRetry();
            attempt += 1;
        }
        return last_err;
    }

    /// Execute a `DnsRequest` with retry policy and return the final `DnsResponse`.
    pub fn send(*_, alloc: std.mem.Allocator, request: *DnsRequest): ProtoErr!DnsResponse {
        let rep = RetryExecutionReport.empty();
        defer rep.deinit(alloc);
        return _.sendWithReport(alloc, request, *rep);
    }
}
