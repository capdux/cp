// Sentry Transport abstractions, bounded queue, rate-limit handling, and concrete backends
// (Reqwest, Curl, Ureq, EmbeddedSVC, Memory).
// Mirrors `crates.io/sentry@0.49.6/src/transports/{mod,thread,tokio_thread,reqwest,curl,ureq,embedded_svc_http}.rs`.

const std = @import("std");
import { Dsn, Scheme, DEFAULT_USER_AGENT } from "./dsn.cp";
import { Envelope, nowUnixMs } from "./protocol.cp";
import { RateLimiter, RateLimitingCategory, ClientReportRecorder, ClientReportReason } from "./ratelimit.cp";

pub const HTTP_PAYLOAD_TOO_LARGE: u16 = 413;
pub const HTTP_RATE_LIMIT_STATUS: u16 = 429;
pub const HTTP_PAYLOAD_TOO_LARGE_MESSAGE: []const u8 = "Envelope was discarded due to size limits (HTTP 413).";
pub const DEFAULT_CHANNEL_CAPACITY: usize = 30;
pub const DEFAULT_SHUTDOWN_TIMEOUT_MS: u64 = 2000;

pub enum TransportKind {
    Reqwest, Curl, Ureq, EmbeddedSvc, Memory, Noop,

    pub fn asStr(): []const u8 {
        if (_ == TransportKind.Reqwest) return "reqwest";
        if (_ == TransportKind.Curl) return "curl";
        if (_ == TransportKind.Ureq) return "ureq";
        if (_ == TransportKind.EmbeddedSvc) return "embedded-svc-http";
        if (_ == TransportKind.Memory) return "memory";
        return "noop";
    }
}

pub enum TlsProvider { NativeTls, Rustls, GlobalCaStore }

pub struct HttpTransportConfig {
    pub dsn: Dsn, pub user_agent: []const u8,
    pub http_proxy: ([]const u8)?, pub https_proxy: ([]const u8)?,
    pub accept_invalid_certs: bool, pub channel_capacity: usize,
    pub gzip_enabled: bool, pub tls_provider: TlsProvider, pub timeout_ms: u64,

    pub static fn fromDsn(dsn: Dsn): HttpTransportConfig {
        return HttpTransportConfig {
            dsn: dsn, user_agent: DEFAULT_USER_AGENT, http_proxy: null, https_proxy: null,
            accept_invalid_certs: false, channel_capacity: DEFAULT_CHANNEL_CAPACITY,
            gzip_enabled: false, tls_provider: TlsProvider.NativeTls, timeout_ms: 5000,
        };
    }

    pub fn deinit(*_) { _.dsn.deinit(); }

    pub fn resolveProxy(): ([]const u8)? {
        if (_.dsn.scheme == Scheme.Https) { if (p := _.https_proxy) return p; }
        if (p := _.http_proxy) return p;
        return null;
    }

    pub fn buildAuthHeader(alloc: std.mem.Allocator): ![]u8 { return try _.dsn.toAuth(_.user_agent).toHeaderString(alloc); }
    pub fn envelopeUrl(alloc: std.mem.Allocator): ![]u8 { return try _.dsn.envelopeApiUrl(alloc); }
}

pub struct HttpResponse {
    pub status: u16, pub retry_after: ([]const u8)?, pub sentry_rate_limits: ([]const u8)?, pub body: []const u8,

    pub static fn ok(): HttpResponse {
        return HttpResponse { status: 200, retry_after: null, sentry_rate_limits: null, body: "{\"id\":\"ok\"}" };
    }
    pub static fn statusOnly(code: u16): HttpResponse {
        return HttpResponse { status: code, retry_after: null, sentry_rate_limits: null, body: "" };
    }
}

pub enum TransportSendResult { Ok, RateLimited, PayloadTooLarge, SendError, NetworkError, QueueOverflow, InternalError }

/// Options for configuring the background transport thread/queue (clamps 0 -> 1).
pub struct TransportThreadOptions {
    pub channel_capacity: usize,

    pub static fn new(): TransportThreadOptions { return TransportThreadOptions { channel_capacity: DEFAULT_CHANNEL_CAPACITY }; }
    pub fn withChannelCapacity(capacity: usize): TransportThreadOptions {
        return TransportThreadOptions { channel_capacity: if (capacity == 0) 1 else capacity };
    }
}

pub struct SentRequest {
    pub url: []u8, pub auth_header: []u8, pub payload: []u8, pub compressed: bool,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.url.len > 0) unsafe { alloc.free(_.url); }
        if (_.auth_header.len > 0) unsafe { alloc.free(_.auth_header); }
        if (_.payload.len > 0) unsafe { alloc.free(_.payload); }
        _.url = &.{}; _.auth_header = &.{}; _.payload = &.{};
    }
}

/// Bounded queue and rate-limiting dispatcher shared by `StdTransportThread` / `TokioTransportThread`.
pub struct BackgroundTransportQueue {
    pub alloc: std.mem.Allocator, pub capacity: usize, pub shutdown_flag: bool,
    pub queue: std.ArrayList(Envelope), pub rate_limiter: RateLimiter,
    pub recorder: ClientReportRecorder, pub sent_requests: std.ArrayList(SentRequest),
    pub target_url: []u8, pub auth_header: []u8, pub gzip_enabled: bool,
    pub simulated_response: HttpResponse?, pub simulate_network_error: bool, pub flush_count: u64,

    pub static fn init(alloc: std.mem.Allocator, target_url: []const u8, auth_header: []const u8, capacity: usize, gzip_enabled: bool): !BackgroundTransportQueue {
        const clamped: usize = if (capacity == 0) 1 else capacity;
        const url_copy = try unsafe { alloc.dupe(u8, target_url) };
        errdefer { unsafe { alloc.free(url_copy); } }
        const auth_copy = try unsafe { alloc.dupe(u8, auth_header) };
        return BackgroundTransportQueue {
            alloc: alloc, capacity: clamped, shutdown_flag: false,
            queue: std.ArrayList(Envelope).empty, rate_limiter: RateLimiter.new(),
            recorder: ClientReportRecorder.new(alloc), sent_requests: std.ArrayList(SentRequest).empty,
            target_url: url_copy, auth_header: auth_copy, gzip_enabled: gzip_enabled,
            simulated_response: null, simulate_network_error: false, flush_count: 0,
        };
    }

    pub fn deinit(*_) {
        _.shutdown_flag = true;
        let i: usize = 0;
        while (i < _.queue.items.len) { _.queue.items[i].deinit(); i += 1; }
        _.queue.deinit(_.alloc);
        let j: usize = 0;
        while (j < _.sent_requests.items.len) { _.sent_requests.items[j].deinit(_.alloc); j += 1; }
        _.sent_requests.deinit(_.alloc);
        _.recorder.deinit();
        if (_.target_url.len > 0) unsafe { _.alloc.free(_.target_url); }
        if (_.auth_header.len > 0) unsafe { _.alloc.free(_.auth_header); }
    }

    pub fn enqueue(*_, envelope: *const Envelope): TransportSendResult {
        if (_.shutdown_flag) {
            _.recorder.recordLostEnvelope(envelope, ClientReportReason.InternalError);
            return TransportSendResult.InternalError;
        }
        if (_.queue.items.len >= _.capacity) {
            _.recorder.recordLostEnvelope(envelope, ClientReportReason.QueueOverflow);
            return TransportSendResult.QueueOverflow;
        }
        const copy = envelope.clone(_.alloc) catch {
            _.recorder.recordLostEnvelope(envelope, ClientReportReason.InternalError);
            return TransportSendResult.InternalError;
        };
        _.queue.append(_.alloc, copy) catch {
            let tmp = copy; tmp.deinit();
            _.recorder.recordLostEnvelope(envelope, ClientReportReason.InternalError);
            return TransportSendResult.InternalError;
        };
        return TransportSendResult.Ok;
    }

    pub fn processHttpResponse(*_, envelope: *const Envelope, resp: HttpResponse, now_ms: i64): TransportSendResult {
        _.rate_limiter.updateFromHeaders(resp.sentry_rate_limits, resp.retry_after, resp.status, now_ms);
        if (resp.status == HTTP_PAYLOAD_TOO_LARGE) {
            _.recorder.recordLostEnvelope(envelope, ClientReportReason.SendError);
            return TransportSendResult.PayloadTooLarge;
        }
        if (resp.status == HTTP_RATE_LIMIT_STATUS) return TransportSendResult.RateLimited;
        if (resp.status >= 400 && resp.status <= 599) {
            _.recorder.recordLostEnvelope(envelope, ClientReportReason.SendError);
            return TransportSendResult.SendError;
        }
        return TransportSendResult.Ok;
    }

    pub fn drainAt(*_, now_ms: i64): usize {
        let delivered: usize = 0;
        let i: usize = 0;
        while (i < _.queue.items.len) {
            const env = &_.queue.items[i];
            if (_.rate_limiter.isDisabledAt(RateLimitingCategory.Any, now_ms) != null) {
                _.recorder.recordLostEnvelope(env, ClientReportReason.RatelimitBackoff);
                _.queue.items[i].deinit();
                i += 1;
                continue;
            }
            const maybe_filtered = _.rate_limiter.filterAt(_.alloc, env, &_.recorder, now_ms) catch null;
            _.queue.items[i].deinit();
            if (f_val := maybe_filtered) {
                let filtered = f_val;
                defer filtered.deinit();
                if (_.simulate_network_error) {
                    _.recorder.recordLostEnvelope(&filtered, ClientReportReason.NetworkError);
                    i += 1;
                    continue;
                }
                const payload = filtered.serialize(_.alloc) catch {
                    _.recorder.recordLostEnvelope(&filtered, ClientReportReason.InternalError);
                    i += 1;
                    continue;
                };
                const resp = _.simulated_response orelse HttpResponse.ok();
                const res = _.processHttpResponse(&filtered, resp, now_ms);
                if (res == TransportSendResult.Ok) {
                    const ucopy = unsafe { _.alloc.dupe(u8, _.target_url) } catch { unsafe { _.alloc.free(payload); } i += 1; continue; };
                    const acopy = unsafe { _.alloc.dupe(u8, _.auth_header) } catch { unsafe { _.alloc.free(payload); } unsafe { _.alloc.free(ucopy); } i += 1; continue; };
                    _.sent_requests.append(_.alloc, SentRequest { url: ucopy, auth_header: acopy, payload: payload, compressed: _.gzip_enabled }) catch {
                        unsafe { _.alloc.free(payload); } unsafe { _.alloc.free(ucopy); } unsafe { _.alloc.free(acopy); }
                    };
                    delivered += 1;
                } else { unsafe { _.alloc.free(payload); } }
            }
            i += 1;
        }
        _.queue.clearRetainingCapacity();
        return delivered;
    }

    pub fn flush(*_, timeout_ms: u64): bool {
        * = timeout_ms;
        if (_.shutdown_flag) return false;
        * = _.drainAt(nowUnixMs());
        _.flush_count += 1;
        return true;
    }

    pub fn shutdown(*_, timeout_ms: u64): bool {
        const ok = _.flush(timeout_ms);
        _.shutdown_flag = true;
        return ok;
    }

    pub fn pendingCount(): usize { return _.queue.items.len; }
    pub fn sentCount(): usize { return _.sent_requests.items.len; }
}

fn initQueueFromConfig(alloc: std.mem.Allocator, cfg: *const HttpTransportConfig, cap_override: usize?): !BackgroundTransportQueue {
    const url = try cfg.envelopeUrl(alloc);
    defer { unsafe { alloc.free(url); } }
    const auth = try cfg.buildAuthHeader(alloc);
    defer { unsafe { alloc.free(auth); } }
    return try BackgroundTransportQueue.init(alloc, url, auth, cap_override orelse cfg.channel_capacity, cfg.gzip_enabled);
}

pub struct ReqwestHttpTransportOptions {
    pub general_options: HttpTransportConfig, pub custom_client_name: ([]const u8)?,

    pub static fn fromOptions(opts: HttpTransportConfig): ReqwestHttpTransportOptions {
        return ReqwestHttpTransportOptions { general_options: opts, custom_client_name: null };
    }
    pub fn withClientName(name: []const u8): ReqwestHttpTransportOptions { return ReqwestHttpTransportOptions { general_options: _.general_options, custom_client_name: name }; }
    pub fn build(alloc: std.mem.Allocator): !ReqwestHttpTransport { return try ReqwestHttpTransport.withOptions(alloc, _.*); }
}

pub struct ReqwestHttpTransport {
    pub queue: BackgroundTransportQueue, pub accept_invalid_certs: bool, pub resolved_proxy: ([]const u8)?,

    pub static fn withOptions(alloc: std.mem.Allocator, opts: ReqwestHttpTransportOptions): !ReqwestHttpTransport {
        return ReqwestHttpTransport {
            queue: try initQueueFromConfig(alloc, &opts.general_options, null),
            accept_invalid_certs: opts.general_options.accept_invalid_certs,
            resolved_proxy: opts.general_options.resolveProxy(),
        };
    }
    pub fn deinit(*_) { _.queue.deinit(); }
    pub fn sendEnvelope(*_, envelope: *const Envelope): TransportSendResult { return _.queue.enqueue(envelope); }
    pub fn flush(*_, timeout_ms: u64): bool { return _.queue.flush(timeout_ms); }
    pub fn shutdown(*_, timeout_ms: u64): bool { return _.queue.shutdown(timeout_ms); }
}

pub struct CurlHttpTransportOptions {
    pub general_options: HttpTransportConfig, pub verbose: bool,

    pub static fn fromOptions(opts: HttpTransportConfig): CurlHttpTransportOptions {
        return CurlHttpTransportOptions { general_options: opts, verbose: true };
    }
    pub fn withVerbose(verbose: bool): CurlHttpTransportOptions { return CurlHttpTransportOptions { general_options: _.general_options, verbose: verbose }; }
    pub fn build(alloc: std.mem.Allocator): !CurlHttpTransport { return try CurlHttpTransport.withOptions(alloc, _.*); }
}

pub struct CurlHttpTransport {
    pub queue: BackgroundTransportQueue, pub verbose: bool, pub accept_invalid_certs: bool, pub resolved_proxy: ([]const u8)?,

    pub static fn withOptions(alloc: std.mem.Allocator, opts: CurlHttpTransportOptions): !CurlHttpTransport {
        return CurlHttpTransport {
            queue: try initQueueFromConfig(alloc, &opts.general_options, null),
            verbose: opts.verbose, accept_invalid_certs: opts.general_options.accept_invalid_certs,
            resolved_proxy: opts.general_options.resolveProxy(),
        };
    }
    pub fn deinit(*_) { _.queue.deinit(); }
    pub fn sendEnvelope(*_, envelope: *const Envelope): TransportSendResult { return _.queue.enqueue(envelope); }
    pub fn flush(*_, timeout_ms: u64): bool { return _.queue.flush(timeout_ms); }
    pub fn shutdown(*_, timeout_ms: u64): bool { return _.queue.shutdown(timeout_ms); }
}

pub struct UreqHttpTransportOptions {
    pub general_options: HttpTransportConfig, pub tls_provider: TlsProvider,

    pub static fn fromOptions(opts: HttpTransportConfig): UreqHttpTransportOptions {
        return UreqHttpTransportOptions { general_options: opts, tls_provider: opts.tls_provider };
    }
    pub fn withTlsProvider(provider: TlsProvider): UreqHttpTransportOptions { return UreqHttpTransportOptions { general_options: _.general_options, tls_provider: provider }; }
    pub fn build(alloc: std.mem.Allocator): !UreqHttpTransport { return try UreqHttpTransport.withOptions(alloc, _.*); }
}

pub struct UreqHttpTransport {
    pub queue: BackgroundTransportQueue, pub tls_provider: TlsProvider, pub accept_invalid_certs: bool, pub resolved_proxy: ([]const u8)?,

    pub static fn withOptions(alloc: std.mem.Allocator, opts: UreqHttpTransportOptions): !UreqHttpTransport {
        return UreqHttpTransport {
            queue: try initQueueFromConfig(alloc, &opts.general_options, null),
            tls_provider: opts.tls_provider, accept_invalid_certs: opts.general_options.accept_invalid_certs,
            resolved_proxy: opts.general_options.resolveProxy(),
        };
    }
    pub fn deinit(*_) { _.queue.deinit(); }
    pub fn sendEnvelope(*_, envelope: *const Envelope): TransportSendResult { return _.queue.enqueue(envelope); }
    pub fn flush(*_, timeout_ms: u64): bool { return _.queue.flush(timeout_ms); }
    pub fn shutdown(*_, timeout_ms: u64): bool { return _.queue.shutdown(timeout_ms); }
}

pub struct EmbeddedSVCHttpTransportOptions {
    pub general_options: HttpTransportConfig, pub use_global_ca_store: bool,

    pub static fn fromOptions(opts: HttpTransportConfig): EmbeddedSVCHttpTransportOptions {
        return EmbeddedSVCHttpTransportOptions { general_options: opts, use_global_ca_store: true };
    }
    pub fn build(alloc: std.mem.Allocator): !EmbeddedSVCHttpTransport { return try EmbeddedSVCHttpTransport.withOptions(alloc, _); }
}

pub struct EmbeddedSVCHttpTransport {
    pub queue: BackgroundTransportQueue, pub use_global_ca_store: bool,

    pub static fn withOptions(alloc: std.mem.Allocator, opts: EmbeddedSVCHttpTransportOptions): !EmbeddedSVCHttpTransport {
        return EmbeddedSVCHttpTransport {
            queue: try initQueueFromConfig(alloc, &opts.general_options, 1),
            use_global_ca_store: opts.use_global_ca_store,
        };
    }
    pub fn deinit(*_) { _.queue.deinit(); }
    pub fn sendEnvelope(*_, envelope: *const Envelope): TransportSendResult {
        const res = _.queue.enqueue(envelope);
        if (res != TransportSendResult.Ok) return res;
        * = _.queue.drainAt(nowUnixMs());
        return TransportSendResult.Ok;
    }
    pub fn flush(*_, timeout_ms: u64): bool { return _.queue.flush(timeout_ms); }
    pub fn shutdown(*_, timeout_ms: u64): bool { return _.queue.shutdown(timeout_ms); }
}

pub struct MemoryTransport {
    pub queue: BackgroundTransportQueue,

    pub static fn new(alloc: std.mem.Allocator, capacity: usize): !MemoryTransport {
        return MemoryTransport {
            queue: try BackgroundTransportQueue.init(
                alloc, "https://memory.sentry.local/api/0/envelope/",
                "Sentry sentry_key=memory, sentry_version=7", capacity, false,
            ),
        };
    }
    pub fn deinit(*_) { _.queue.deinit(); }
    pub fn sendEnvelope(*_, envelope: *const Envelope): TransportSendResult { return _.queue.enqueue(envelope); }
    pub fn flush(*_, timeout_ms: u64): bool { return _.queue.flush(timeout_ms); }
    pub fn shutdown(*_, timeout_ms: u64): bool { return _.queue.shutdown(timeout_ms); }
    pub fn sentCount(): usize { return _.queue.sentCount(); }
}

pub struct TransportHandle {
    pub kind: TransportKind, pub queue: BackgroundTransportQueue,
    pub accept_invalid_certs: bool, pub tls_provider: TlsProvider, pub resolved_proxy: ([]const u8)?,

    pub fn deinit(*_) { _.queue.deinit(); }
    pub fn sendEnvelope(*_, envelope: *const Envelope): TransportSendResult {
        if (_.kind == TransportKind.Noop) return TransportSendResult.Ok;
        const res = _.queue.enqueue(envelope);
        if (_.kind == TransportKind.EmbeddedSvc && res == TransportSendResult.Ok) * = _.queue.drainAt(nowUnixMs());
        return res;
    }
    pub fn flush(*_, timeout_ms: u64): bool { return if (_.kind == TransportKind.Noop) true else _.queue.flush(timeout_ms); }
    pub fn shutdown(*_, timeout_ms: u64): bool { return if (_.kind == TransportKind.Noop) true else _.queue.shutdown(timeout_ms); }
}

pub struct DefaultTransportFactory {
    pub kind: TransportKind,

    pub static fn defaultFactory(): DefaultTransportFactory { return DefaultTransportFactory { kind: TransportKind.Reqwest }; }
    pub static fn forKind(kind: TransportKind): DefaultTransportFactory { return DefaultTransportFactory { kind: kind }; }

    pub fn createTransportWithOptions(alloc: std.mem.Allocator, opts: *const HttpTransportConfig): !TransportHandle {
        const cap_override: usize? = if (_.kind == TransportKind.EmbeddedSvc) 1 else null;
        return TransportHandle {
            kind: _.kind, queue: try initQueueFromConfig(alloc, opts, cap_override),
            accept_invalid_certs: opts.accept_invalid_certs, tls_provider: opts.tls_provider,
            resolved_proxy: opts.resolveProxy(),
        };
    }
}
