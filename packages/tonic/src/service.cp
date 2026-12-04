// Source: crates.io/tonic (https://github.com/hyperium/tonic)
// gRPC Service middleware: Interceptor, InterceptorLayer, InterceptedService,
// Layered, LayerExt, RecoverError, RecoverErrorLayer, Routes, RoutesBuilder, and Router.

import {
    GRPC_CONTENT_TYPE,
    bytesEqual,
    bytesEqualIgnoreAsciiCase,
} from "./metadata_encoding.cp";
import { MetadataValue } from "./metadata_value.cp";
import { MetadataMap } from "./metadata_map.cp";
import { Code, Status } from "./status.cp";
import { Request, Response } from "./request_response.cp";
import {
    HttpRequestEnvelope,
    HttpResponseEnvelope,
} from "./client.cp";
import { NamedService } from "./server.cp";

const FEATURE_ROUTER: bool = true;
const FEATURE_SERVER: bool = true;
const FEATURE_CHANNEL: bool = true;

/// Maximum number of gRPC services registered in a `Routes` table.
pub const MAX_REGISTERED_ROUTES: usize = 64;

/// Result of running an `Interceptor` on an inbound or outbound `Request`.
@[Clone, Debug]
pub struct InterceptResult {
    /// Modified request when the interceptor allows the call to proceed.
    pub request: Request?,
    /// Rejection `Status` when the interceptor aborts the call (e.g. `Unauthenticated`).
    pub status: Status?,

    /// Allows the request to continue.
    pub static fn allow(req: Request): InterceptResult {
        return InterceptResult { request: req, status: null };
    }

    /// Rejects the request with the given gRPC `Status`.
    pub static fn reject(st: Status): InterceptResult {
        return InterceptResult { request: null, status: st };
    }

    /// Returns true if the interceptor allowed the request.
    pub fn isAllowed(): bool {
        return _.request != null && _.status == null;
    }
}

/// Represent a gRPC interceptor that can inspect/modify requests or reject them with a `Status`.
/// Mirrors `tonic::service::Interceptor`.
pub trait Interceptor {
    /// Intercepts a `Request` before it is sent (client) or handled (server).
    fn interceptCall(req: Request): InterceptResult;
}

/// Sealed trait for `LayerExt`.
pub trait LayerSealed {
    /// Marker method confirming layer compatibility.
    fn isLayerSealed(): bool;
}

/// Extension trait for composing service middleware layers (`tonic::service::LayerExt`).
pub trait LayerExt {
    /// Returns the human-readable name of this middleware layer.
    fn layerName(): string;
}

/// Built-in bearer token authentication interceptor (common tonic pattern).
@[Copy, Clone, Debug, PartialEq, Eq]
pub struct BearerAuthInterceptor {
    pub expected_buf: [256]u8,
    pub expected_len: usize,

    /// Creates a new `BearerAuthInterceptor` requiring `"authorization: Bearer <token>"`.
    pub static fn new(token: string): BearerAuthInterceptor {
        let buf: [256]u8 = [0; 256];
        let lim = token.len;
        if (lim > 256) {
            lim = 256;
        }
        let i: usize = 0;
        while (i < lim) {
            buf[i] = token[i];
            i += 1;
        }
        return BearerAuthInterceptor { expected_buf: buf, expected_len: lim };
    }

    /// Returns the expected authorization header string.
    pub fn expectedToken(): string {
        return _.expected_buf[0.._.expected_len];
    }
}

impl Interceptor for BearerAuthInterceptor {
    fn interceptCall(req: Request): InterceptResult {
        const md = req.metadata();
        const auth = md.get("authorization") ?? return InterceptResult.reject(
            Status.unauthenticated("Missing authorization metadata"),
        );
        const s = auth.toStr() ?? return InterceptResult.reject(
            Status.unauthenticated("Invalid authorization metadata"),
        );
        if (!bytesEqual(s, _.expected_buf[0.._.expected_len])) {
            return InterceptResult.reject(
                Status.unauthenticated("No valid auth token"),
            );
        }
        return InterceptResult.allow(req);
    }
}

/// A middleware layer that applies an `Interceptor` to a service (`tonic::service::InterceptorLayer`).
@[Copy, Clone, Debug, PartialEq, Eq]
pub struct InterceptorLayer {
    pub auth_enabled: bool,
    pub auth: BearerAuthInterceptor,
    pub inject_header_key_buf: [64]u8,
    pub inject_header_key_len: usize,
    pub inject_header_val_buf: [128]u8,
    pub inject_header_val_len: usize,

    /// Creates a pass-through `InterceptorLayer`.
    pub static fn passthrough(): InterceptorLayer {
        const kbuf: [64]u8 = [0; 64];
        const vbuf: [128]u8 = [0; 128];
        return InterceptorLayer {
            auth_enabled: false,
            auth: BearerAuthInterceptor.new(""),
            inject_header_key_buf: kbuf,
            inject_header_key_len: 0,
            inject_header_val_buf: vbuf,
            inject_header_val_len: 0,
        };
    }

    /// Creates an `InterceptorLayer` enforcing a bearer token.
    pub static fn withBearerAuth(token: string): InterceptorLayer {
        let layer = InterceptorLayer.passthrough();
        layer.auth_enabled = true;
        layer.auth = BearerAuthInterceptor.new(token);
        return layer;
    }

    /// Configures a static metadata header to inject into every intercepted request.
    pub fn withInjectedHeader(*_, key: string, val: string) {
        let klim = key.len;
        if (klim > 64) { klim = 64; }
        let i: usize = 0;
        while (i < klim) {
            _.inject_header_key_buf[i] = key[i];
            i += 1;
        }
        _.inject_header_key_len = klim;

        let vlim = val.len;
        if (vlim > 128) { vlim = 128; }
        let j: usize = 0;
        while (j < vlim) {
            _.inject_header_val_buf[j] = val[j];
            j += 1;
        }
        _.inject_header_val_len = vlim;
    }

    /// Executes this layer's interception logic on `req`.
    pub fn apply(req: Request): InterceptResult {
        let mut_req = req.clone();
        if (_.inject_header_key_len > 0) {
            const k = _.inject_header_key_buf[0.._.inject_header_key_len];
            const v = _.inject_header_val_buf[0.._.inject_header_val_len];
            * = mut_req.metadataMut().insert(k, MetadataValue.fromRawUnchecked(v, false));
        }
        if (_.auth_enabled) {
            return _.auth.interceptCall(mut_req);
        }
        return InterceptResult.allow(mut_req);
    }
}

impl LayerSealed for InterceptorLayer {
    fn isLayerSealed(): bool {
        return true;
    }
}

impl LayerExt for InterceptorLayer {
    fn layerName(): string {
        return "InterceptorLayer";
    }
}

/// A service wrapped with an `InterceptorLayer` (`tonic::service::InterceptedService<S, F>`).
@[Clone, Debug]
pub struct InterceptedService {
    /// Name of the wrapped gRPC service.
    pub svc_name_buf: [128]u8,
    pub svc_name_len: usize,
    /// Interceptor middleware layer.
    pub interceptor: InterceptorLayer,
    /// Total requests intercepted.
    pub intercepted_count: u64,
    /// Total requests rejected by the interceptor.
    pub rejected_count: u64,

    /// Creates a new `InterceptedService` wrapping `svc_name` with `layer`.
    pub static fn new(svc_name: string, layer: InterceptorLayer): InterceptedService {
        let buf: [128]u8 = [0; 128];
        let lim = svc_name.len;
        if (lim > 128) { lim = 128; }
        let i: usize = 0;
        while (i < lim) {
            buf[i] = svc_name[i];
            i += 1;
        }
        return InterceptedService {
            svc_name_buf: buf,
            svc_name_len: lim,
            interceptor: layer,
            intercepted_count: 0,
            rejected_count: 0,
        };
    }

    /// Runs the interceptor on an inbound `HttpRequestEnvelope`.
    /// Returns `null` if allowed, or an error `HttpResponseEnvelope` if rejected.
    pub fn checkEnvelope(*_, env: HttpRequestEnvelope): HttpResponseEnvelope? {
        _.intercepted_count += 1;
        const req = Request.fromHttp(env.headers, env.extensions, env.body.asBytes());
        const res = _.interceptor.apply(req);
        if (st := res.status) {
            _.rejected_count += 1;
            return HttpResponseEnvelope.fromStatus(st);
        }
        return null;
    }
}

impl NamedService for InterceptedService {
    fn serviceName(): string {
        return _.svc_name_buf[0.._.svc_name_len];
    }
}

/// A tower layer that recovers inner service errors into HTTP 200 gRPC `Status` responses.
/// Mirrors `tonic::service::RecoverErrorLayer`.
@[Copy, Clone, Debug, PartialEq, Eq]
pub struct RecoverErrorLayer {
    pub default_code: Code,

    /// Creates a new `RecoverErrorLayer` (defaults to `Code.Unknown` for unrecognized errors).
    pub static fn new(): RecoverErrorLayer {
        return RecoverErrorLayer { default_code: Code.Unknown };
    }

    /// Creates a `RecoverErrorLayer` with a custom fallback gRPC `Code`.
    pub static fn withDefaultCode(c: Code): RecoverErrorLayer {
        return RecoverErrorLayer { default_code: c };
    }

    /// Recovers a `Status` into a gRPC `HttpResponseEnvelope`.
    pub fn recoverStatus(st: Status): HttpResponseEnvelope {
        return HttpResponseEnvelope.fromStatus(st);
    }

    /// Recovers an arbitrary error message into a gRPC `HttpResponseEnvelope`.
    pub fn recoverMessage(msg: string): HttpResponseEnvelope {
        return HttpResponseEnvelope.fromStatus(Status.new(_.default_code, msg));
    }
}

impl LayerSealed for RecoverErrorLayer {
    fn isLayerSealed(): bool {
        return true;
    }
}

impl LayerExt for RecoverErrorLayer {
    fn layerName(): string {
        return "RecoverErrorLayer";
    }
}

/// Middleware wrapper service that converts service errors into gRPC `Status` HTTP responses.
/// Mirrors `tonic::service::RecoverError<S>`.
@[Copy, Clone, Debug, PartialEq, Eq]
pub struct RecoverError {
    pub layer: RecoverErrorLayer,
    pub recovered_errors: u64,

    /// Creates a new `RecoverError` middleware service.
    pub static fn new(): RecoverError {
        return RecoverError {
            layer: RecoverErrorLayer.new(),
            recovered_errors: 0,
        };
    }

    /// Converts a failed `Status` into an HTTP 200 gRPC response and increments metrics.
    pub fn handleStatusError(*_, st: Status): HttpResponseEnvelope {
        _.recovered_errors += 1;
        return _.layer.recoverStatus(st);
    }
}

/// Composed middleware wrapper (`tonic::service::Layered<L, S>`).
@[Copy, Clone, Debug, PartialEq, Eq]
pub struct Layered {
    pub interceptor: InterceptorLayer,
    pub recover: RecoverErrorLayer,

    /// Creates a composed `Layered` stack combining an `InterceptorLayer` and `RecoverErrorLayer`.
    pub static fn new(ic: InterceptorLayer, rec: RecoverErrorLayer): Layered {
        return Layered { interceptor: ic, recover: rec };
    }
}

/// Registered route entry in a `Routes` table mapping `/{service_name}/{*rest}` to a service ID.
@[Copy, Clone, Debug, PartialEq, Eq]
pub struct RouteEntry {
    pub active: bool,
    pub service_id: u32,
    pub name_buf: [128]u8,
    pub name_len: usize,

    /// Creates an empty inactive route entry.
    pub static fn empty(): RouteEntry {
        const buf: [128]u8 = [0; 128];
        return RouteEntry {
            active: false,
            service_id: 0,
            name_buf: buf,
            name_len: 0,
        };
    }

    /// Creates an active route entry for `svc_name` with `id`.
    pub static fn create(svc_name: string, id: u32): RouteEntry {
        let buf: [128]u8 = [0; 128];
        let lim = svc_name.len;
        if (lim > 128) { lim = 128; }
        let i: usize = 0;
        while (i < lim) {
            buf[i] = svc_name[i];
            i += 1;
        }
        return RouteEntry {
            active: true,
            service_id: id,
            name_buf: buf,
            name_len: lim,
        };
    }

    /// Returns the registered gRPC service name.
    pub fn serviceName(): string {
        return _.name_buf[0.._.name_len];
    }

    /// Returns true if HTTP/2 request path `req_path` (e.g. `"/pkg.Service/Method"`) matches this service.
    pub fn matchesPath(req_path: string): bool {
        if (!_.active || req_path.len < _.name_len + 2) {
            return false;
        }
        if (req_path[0] != 47) {
            return false; // must start with '/'
        }
        if (req_path[1 + _.name_len] != 47) {
            return false; // must be followed by '/'
        }
        return bytesEqual(req_path[1..(1 + _.name_len)], _.name_buf[0.._.name_len]);
    }
}

/// Collection of gRPC service routes (`tonic::service::Routes`).
///
/// Matches incoming HTTP/2 paths of the form `/{package.Service}/{Method}` and returns
/// `Code.Unimplemented` for unknown services.
@cfg(FEATURE_ROUTER)
@[Clone, Debug]
pub struct Routes {
    pub entries: [64]RouteEntry,
    pub count: usize,
    pub prepared: bool,

    /// Creates an empty `Routes` collection.
    pub static fn new(): Routes {
        let arr: [64]RouteEntry = [RouteEntry.empty(); 64];
        return Routes {
            entries: arr,
            count: 0,
            prepared: false,
        };
    }

    /// Creates a new `RoutesBuilder` for ergonomic route registration.
    pub static fn builder(): RoutesBuilder {
        return RoutesBuilder.new();
    }

    /// Registers a named gRPC service with a unique `service_id`.
    pub fn addService(*_, svc_name: string, service_id: u32): bool {
        if (_.count >= MAX_REGISTERED_ROUTES) {
            return false;
        }
        let i: usize = 0;
        while (i < _.count) {
            if (_.entries[i].active && bytesEqual(_.entries[i].serviceName(), svc_name)) {
                _.entries[i].service_id = service_id;
                return true;
            }
            i += 1;
        }
        _.entries[_.count] = RouteEntry.create(svc_name, service_id);
        _.count += 1;
        return true;
    }

    /// Marks the route table as finalized and ready for concurrent dispatch.
    pub fn prepare(*_) {
        _.prepared = true;
    }

    /// Looks up the `service_id` matching an HTTP/2 gRPC path (e.g. `"/helloworld.Greeter/SayHello"`).
    /// Returns `null` if no registered service matches.
    pub fn matchPath(req_path: string): u32? {
        let i: usize = 0;
        while (i < _.count) {
            if (_.entries[i].matchesPath(req_path)) {
                return _.entries[i].service_id;
            }
            i += 1;
        }
        return null;
    }

    /// Returns an HTTP 200 `Code.Unimplemented` gRPC response for unmatched routes.
    pub static fn unimplementedResponse(): HttpResponseEnvelope {
        return HttpResponseEnvelope.fromStatus(Status.unimplemented("Service not implemented"));
    }

    /// Returns the number of registered gRPC services.
    pub fn serviceCount(): usize {
        return _.count;
    }
}

/// Builder for constructing a `Routes` collection (`tonic::service::RoutesBuilder`).
@cfg(FEATURE_ROUTER)
@[Clone, Debug]
pub struct RoutesBuilder {
    pub inner: Routes,

    /// Creates a new `RoutesBuilder`.
    pub static fn new(): RoutesBuilder {
        return RoutesBuilder { inner: Routes.new() };
    }

    /// Adds a service to the builder.
    pub fn addService(*_, svc_name: string, service_id: u32) {
        * = _.inner.addService(svc_name, service_id);
    }

    /// Conditionally adds a service if `svc_name` is non-null.
    pub fn addOptionalService(*_, svc_name: string?, service_id: u32) {
        if (name := svc_name) {
            * = _.inner.addService(name, service_id);
        }
    }

    /// Consumes the builder and returns the finalized `Routes`.
    pub fn routes(): Routes {
        let out = _.inner.clone();
        out.prepare();
        return out;
    }
}

/// Concurrency-limiting middleware layer restricting simultaneous in-flight gRPC calls.
@[Copy, Clone, Debug, PartialEq, Eq]
pub struct ConcurrencyLimitLayer {
    pub max_in_flight: usize,

    /// Creates a new `ConcurrencyLimitLayer` with `limit` permits.
    pub static fn new(limit: usize): ConcurrencyLimitLayer {
        return ConcurrencyLimitLayer { max_in_flight: limit };
    }
}

impl LayerSealed for ConcurrencyLimitLayer {
    fn isLayerSealed(): bool {
        return true;
    }
}

impl LayerExt for ConcurrencyLimitLayer {
    fn layerName(): string {
        return "ConcurrencyLimitLayer";
    }
}

/// Active concurrency limiter tracking in-flight RPC permits.
@[Copy, Clone, Debug, PartialEq, Eq]
pub struct ConcurrencyLimiter {
    pub max_in_flight: usize,
    pub current_in_flight: usize,
    pub total_acquired: u64,
    pub total_rejected: u64,

    /// Creates a new `ConcurrencyLimiter` with `max_permits`.
    pub static fn new(max_permits: usize): ConcurrencyLimiter {
        return ConcurrencyLimiter {
            max_in_flight: max_permits,
            current_in_flight: 0,
            total_acquired: 0,
            total_rejected: 0,
        };
    }

    /// Attempts to acquire an execution permit; returns `null` if acquired or
    /// `Status.resourceExhausted` if the concurrency limit is reached.
    pub fn tryAcquire(*_): Status? {
        if (_.current_in_flight >= _.max_in_flight) {
            _.total_rejected += 1;
            return Status.resourceExhausted("Concurrency limit exceeded");
        }
        _.current_in_flight += 1;
        _.total_acquired += 1;
        return null;
    }

    /// Releases an execution permit when an RPC finishes.
    pub fn release(*_) {
        if (_.current_in_flight > 0) {
            _.current_in_flight -= 1;
        }
    }

    /// Returns the number of currently available permits.
    pub fn availablePermits(): usize {
        if (_.current_in_flight >= _.max_in_flight) {
            return 0;
        }
        return _.max_in_flight - _.current_in_flight;
    }
}

/// Token-bucket rate-limiting middleware layer.
@[Copy, Clone, Debug, PartialEq, Eq]
pub struct RateLimitLayer {
    pub max_requests: u64,
    pub window_ms: u64,

    /// Creates a new `RateLimitLayer` allowing `max_reqs` per `win_ms` milliseconds.
    pub static fn new(max_reqs: u64, win_ms: u64): RateLimitLayer {
        return RateLimitLayer { max_requests: max_reqs, window_ms: win_ms };
    }
}

impl LayerSealed for RateLimitLayer {
    fn isLayerSealed(): bool {
        return true;
    }
}

impl LayerExt for RateLimitLayer {
    fn layerName(): string {
        return "RateLimitLayer";
    }
}

/// Active token-bucket rate limiter enforcing gRPC request quotas.
@[Copy, Clone, Debug, PartialEq, Eq]
pub struct RateLimiter {
    pub max_requests: u64,
    pub window_ms: u64,
    pub remaining: u64,
    pub window_start_ms: u64,
    pub total_allowed: u64,
    pub total_throttled: u64,

    /// Creates a new `RateLimiter` initialized at `now_ms`.
    pub static fn new(max_reqs: u64, win_ms: u64, now_ms: u64): RateLimiter {
        return RateLimiter {
            max_requests: max_reqs,
            window_ms: win_ms,
            remaining: max_reqs,
            window_start_ms: now_ms,
            total_allowed: 0,
            total_throttled: 0,
        };
    }

    /// Checks whether a request at timestamp `now_ms` is permitted.
    /// Returns `null` if allowed, or `Status.resourceExhausted` if throttled.
    pub fn check(*_, now_ms: u64): Status? {
        if (now_ms >= _.window_start_ms + _.window_ms) {
            _.window_start_ms = now_ms;
            _.remaining = _.max_requests;
        }
        if (_.remaining == 0) {
            _.total_throttled += 1;
            return Status.resourceExhausted("Rate limit exceeded");
        }
        _.remaining -= 1;
        _.total_allowed += 1;
        return null;
    }
}

/// Composable Tower-style service middleware stack (`ServiceStack`).
@[Copy, Clone, Debug, PartialEq, Eq]
pub struct ServiceStack {
    pub interceptor: InterceptorLayer,
    pub recover: RecoverErrorLayer,
    pub concurrency: ConcurrencyLimiter?,
    pub rate_limiter: RateLimiter?,

    /// Creates a default `ServiceStack` with passthrough interceptor and error recovery.
    pub static fn new(): ServiceStack {
        return ServiceStack {
            interceptor: InterceptorLayer.passthrough(),
            recover: RecoverErrorLayer.new(),
            concurrency: null,
            rate_limiter: null,
        };
    }

    /// Attaches an `InterceptorLayer`.
    pub fn withInterceptor(*_, ic: InterceptorLayer) {
        _.interceptor = ic;
    }

    /// Attaches a `ConcurrencyLimiter`.
    pub fn withConcurrencyLimit(*_, max_permits: usize) {
        _.concurrency = ConcurrencyLimiter.new(max_permits);
    }

    /// Attaches a `RateLimiter`.
    pub fn withRateLimit(*_, max_reqs: u64, win_ms: u64, now_ms: u64) {
        _.rate_limiter = RateLimiter.new(max_reqs, win_ms, now_ms);
    }

    /// Evaluates all configured middleware layers on `req` at timestamp `now_ms`.
    pub fn evaluate(*_, req: Request, now_ms: u64): InterceptResult {
        if (rl := _.rate_limiter) {
            let mut_rl = rl;
            const rl_err = mut_rl.check(now_ms);
            _.rate_limiter = mut_rl;
            if (st := rl_err) {
                return InterceptResult.reject(st);
            }
        }
        if (cl := _.concurrency) {
            let mut_cl = cl;
            const cl_err = mut_cl.tryAcquire();
            _.concurrency = mut_cl;
            if (st := cl_err) {
                return InterceptResult.reject(st);
            }
        }
        return _.interceptor.apply(req);
    }
}
