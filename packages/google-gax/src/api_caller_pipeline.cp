// packages/google-gax/src/api_caller_pipeline.cp
// Unified `createApiCall` + `ApiCaller` polymorphic dispatch pipeline (`src/createApiCall.js`,
// `src/apiCaller.js`, `src/normalCalls/normalApiCaller.js`, `src/clientInterface.js`).

const std = @import("std");
import { Status, GoogleError } from "./status.cp";
import { CallSettings, RetryExecutor, RetryDecision, OngoingCall } from "./gax_settings.cp";
import { MetadataMap, CredentialsProvider } from "./auth_credentials.cp";
import { TracerHelper, GaxLogger, ObsLogRecord, ObsSeverity } from "./observability.cp";
import { RpcLatencyHistogram } from "./observability_ext.cp";
import { EndpointHealthTracker } from "./fallback_stub_engine.cp";
import { KeyValueParam, buildRoutingHeader } from "./routing_header.cp";

/// Type of GAX API call descriptor (`Descriptor` subclasses in `src/descriptor.js`).
pub enum ApiCallKind {
    Normal = 0,
    Paged = 1,
    Bundled = 2,
    LongRunning = 3,
    ServerStreaming = 4,
    ClientStreaming = 5,
    BidiStreaming = 6,
}

/// Context passed into an RPC call invocation through the GAX pipeline.
pub struct ApiCallRequest {
    pub serviceName: string = "";
    pub methodName: string = "";
    pub kind: ApiCallKind = ApiCallKind.Normal;
    pub payload: string = "";
    pub routingParams: []const KeyValueParam = &.{};
    pub settingsOverride: CallSettings? = null;
}

/// Outcome of a single simulated or executed RPC attempt.
pub struct AttemptResult {
    pub status: Status = Status.OK;
    pub responsePayload: string = "";
    pub errorMessage: string = "";
    pub serverRetryDelayMs: u64? = null;
    pub latencyMs: u64 = 0;
}

/// Final outcome returned by `ApiCallPipeline.executeCall`.
pub struct ApiCallOutcome {
    pub status: Status = Status.OK;
    pub responsePayload: string = "";
    pub errorMessage: string = "";
    pub attemptsMade: u32 = 0;
    pub totalLatencyMs: u64 = 0;
    pub totalBackoffMs: u64 = 0;
    pub circuitRejected: bool = false;
    pub authRejected: bool = false;
    pub routingHeaderSent: []u8 = "";

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.routingHeaderSent.len > 0) unsafe { alloc.free(_.routingHeaderSent); }
    }

    pub fn isOk(): bool {
        return _.status == Status.OK;
    }
}

/// End-to-end GAX RPC execution pipeline integrating:
/// - `CallSettings` merging
/// - `CredentialsProvider` auth & universe domain checks
/// - `x-goog-request-params` routing header construction
/// - `EndpointHealthTracker` circuit-breaker
/// - `RetryExecutor` exponential backoff & jitter
/// - `TracerHelper`, `GaxLogger`, and `RpcLatencyHistogram` observability
pub struct ApiCallPipeline {
    pub endpoint: string;
    pub port: u16;
    pub defaultSettings: CallSettings;
    pub health: EndpointHealthTracker;
    pub tracer: TracerHelper;
    pub logger: GaxLogger;
    pub latencyHist: RpcLatencyHistogram;
    pub nextCallId: u64;
    pub totalCalls: u64;
    pub totalFailures: u64;

    pub static fn init(endpoint: string, port: u16, defaultSettings: CallSettings): ApiCallPipeline {
        return ApiCallPipeline{
            endpoint: endpoint,
            port: if (port > 0) port else 443,
            defaultSettings: defaultSettings,
            health: EndpointHealthTracker.init(5, 30000),
            tracer: TracerHelper.init(true),
            logger: GaxLogger.init(true, ObsSeverity.Info),
            latencyHist: RpcLatencyHistogram.init(),
            nextCallId: 1,
            totalCalls: 0,
            totalFailures: 0,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.tracer.deinit(alloc);
        _.logger.deinit(alloc);
    }

    /// Execute a request against a deterministic sequence of `AttemptResult`s (for transport integration & testing).
    pub fn executeWithAttempts(
        *_,
        alloc: std.mem.Allocator,
        req: ApiCallRequest,
        creds: *CredentialsProvider,
        attempts: []const AttemptResult,
        startNowMs: u64,
    ): ApiCallOutcome! {
        _.totalCalls += 1;
        let outcome = ApiCallOutcome{};
        errdefer outcome.deinit(alloc);

        const settings = if (ov := req.settingsOverride)
            _.defaultSettings.merge(ov)
        else
            _.defaultSettings;

        // 1. Circuit-breaker check
        if (!_.health.allowRequest(startNowMs)) {
            _.totalFailures += 1;
            outcome.status = Status.UNAVAILABLE;
            outcome.errorMessage = "Endpoint circuit breaker is open";
            outcome.circuitRejected = true;
            return outcome;
        }

        // 2. Metadata + Credentials + Universe domain validation
        let md = MetadataMap.init();
        defer md.deinit(alloc);
        const authOk = try creds.applyToMetadata(alloc, &md, startNowMs);
        if (!authOk) {
            _.totalFailures += 1;
            outcome.status = Status.UNAUTHENTICATED;
            outcome.errorMessage = "Credential validation or universe domain check failed";
            outcome.authRejected = true;
            return outcome;
        }

        // 3. Routing header (`x-goog-request-params`)
        if (req.routingParams.len > 0) {
            outcome.routingHeaderSent = try buildRoutingHeader(alloc, req.routingParams);
            try md.set(alloc, "x-goog-request-params", outcome.routingHeaderSent);
        }

        // 4. Start OpenTelemetry RPC span
        const spanIdx = try _.tracer.startRpcSpan(alloc, req.serviceName, req.methodName, _.endpoint, _.port, startNowMs);
        const callId = _.nextCallId;
        _.nextCallId += 1;
        let ongoing = OngoingCall.init(callId, startNowMs, settings.timeoutMs);

        // 5. Retry loop over attempts
        let retryExec = RetryExecutor.init(settings.backoff, startNowMs, callId);
        let curNow = startNowMs;
        let idx: usize = 0;

        while (idx < attempts.len) {
            ongoing.start();
            const att = attempts[idx];
            outcome.attemptsMade += 1;
            outcome.totalLatencyMs += att.latencyMs;
            curNow += att.latencyMs;

            if (att.status == Status.OK) {
                ongoing.complete();
                _.health.onSuccess();
                _.latencyHist.observe(outcome.totalLatencyMs);
                _.tracer.endSpan(spanIdx, Status.OK, "", curNow);
                try _.logger.log(alloc, ObsLogRecord{
                    severity: ObsSeverity.Info,
                    event: "rpc_ok",
                    rpcService: req.serviceName,
                    rpcMethod: req.methodName,
                    status: Status.OK,
                    message: "RPC succeeded",
                });
                outcome.status = Status.OK;
                outcome.responsePayload = att.responsePayload;
                return outcome;
            }

            _.health.onFailure(att.status, curNow);
            const canRetryCode = settings.shouldRetryStatus(att.status);
            const decision = retryExec.evaluateFailure(att.status, canRetryCode, curNow, att.serverRetryDelayMs);

            if (!decision.shouldRetry || idx + 1 >= attempts.len) {
                ongoing.fail(att.status);
                _.totalFailures += 1;
                _.latencyHist.observe(outcome.totalLatencyMs);
                _.tracer.endSpan(spanIdx, att.status, att.errorMessage, curNow);
                try _.logger.log(alloc, ObsLogRecord{
                    severity: ObsSeverity.Error,
                    event: "rpc_failed",
                    rpcService: req.serviceName,
                    rpcMethod: req.methodName,
                    status: att.status,
                    message: att.errorMessage,
                });
                outcome.status = att.status;
                outcome.errorMessage = att.errorMessage;
                return outcome;
            }

            outcome.totalBackoffMs += decision.delayMs;
            curNow += decision.delayMs;
            idx += 1;
        }

        outcome.status = Status.UNKNOWN;
        outcome.errorMessage = "No attempts provided";
        _.tracer.endSpan(spanIdx, Status.UNKNOWN, outcome.errorMessage, curNow);
        return outcome;
    }

    /// Return success rate in `[0.0, 1.0]`.
    pub fn successRate(): f64 {
        if (_.totalCalls == 0) return 1.0;
        const okCount = _.totalCalls - _.totalFailures;
        return f64(okCount) / f64(_.totalCalls);
    }
}
