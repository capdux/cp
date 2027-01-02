// packages/google-gax/src/fallback_stub_engine.cp
// Extended `fallback.js`, `fallbackRest.js`, and `fallbackServiceStub.js` runtime:
// ServiceDescriptorIndex, FallbackStubRegistry, Content-Type negotiation, and endpoint health circuit-breaker.

const std = @import("std");
import { ManagedVec } from "cap:col";
import { eqIgnoreCase, trim } from "cap:ascii";
import { Status } from "./status.cp";
import { HttpMethod, HttpRule, KeyValueParam, httpMethodStr } from "./routing_header.cp";
import { TransportMode, buildFallbackRpcUrl } from "./grpc_fallback.cp";
import { FallbackHttpRequest, buildFallbackRestRequest } from "./http_transcoder_ext.cp";

/// Content-Type negotiation for fallback transport (`application/x-protobuf` vs `application/json`).
pub enum FallbackContentType {
    Protobuf = 0,
    Json = 1,
    GrpcWebProto = 2,
    GrpcWebText = 3,
}

pub fn contentTypeHeaderValue(ct: FallbackContentType): string {
    return switch (ct) {
        FallbackContentType.Protobuf => "application/x-protobuf",
        FallbackContentType.Json => "application/json",
        FallbackContentType.GrpcWebProto => "application/grpc-web+proto",
        FallbackContentType.GrpcWebText => "application/grpc-web-text+proto",
    };
}

pub fn parseContentType(header: string): FallbackContentType {
    const s = trim(header);
    if (std.mem.indexOf(u8, s, "grpc-web-text") != null) return FallbackContentType.GrpcWebText;
    if (std.mem.indexOf(u8, s, "grpc-web") != null) return FallbackContentType.GrpcWebProto;
    if (std.mem.indexOf(u8, s, "x-protobuf") != null || std.mem.indexOf(u8, s, "protobuf") != null) {
        return FallbackContentType.Protobuf;
    }
    return FallbackContentType.Json;
}

/// Registered RPC method definition inside `FallbackStubRegistry`.
pub struct FallbackMethodDef {
    pub serviceName: string = "";
    pub methodName: string = "";
    pub httpRule: HttpRule = HttpRule{},
    pub isServerStreaming: bool = false;
    pub isClientStreaming: bool = false;
    pub totalCalls: u64 = 0;
    pub totalErrors: u64 = 0;
}

/// Fallback service stub registry (`createStub` in `src/fallbackServiceStub.js`).
pub struct FallbackStubRegistry {
    pub endpoint: string;
    pub port: u16;
    pub mode: TransportMode;
    pub methods: ManagedVec<FallbackMethodDef>? = null;

    pub static fn init(endpoint: string, port: u16, mode: TransportMode): FallbackStubRegistry {
        return FallbackStubRegistry{
            endpoint: endpoint,
            port: if (port > 0) port else 443,
            mode: mode,
            methods: null,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        * = alloc;
        if (_.methods != null) {
            const v = &_.methods.?;
            v.deinit();
            _.methods = null;
        }
    }

    pub fn registerMethod(*_, alloc: std.mem.Allocator, def: FallbackMethodDef): void! {
        if (_.methods == null) {
            _.methods = ManagedVec<FallbackMethodDef>.init(alloc);
        }
        const v = &_.methods.?;
        try v.push(def);
    }

    pub fn findMethod(serviceName: string, methodName: string): usize? {
        if (_.methods != null) {
            const slice = _.methods.?.asSlice();
            let i: usize = 0;
            while (i < slice.len) {
                if (std.mem.eql(u8, slice[i].serviceName, serviceName) &&
                    std.mem.eql(u8, slice[i].methodName, methodName)) {
                    return i;
                }
                i += 1;
            }
        }
        return null;
    }

    /// Build a ready-to-send fallback HTTP request for `(serviceName, methodName)`.
    pub fn prepareCall(
        *_,
        alloc: std.mem.Allocator,
        serviceName: string,
        methodName: string,
        fields: []const KeyValueParam,
        bodyJson: string,
    ): FallbackHttpRequest?! {
        const idx = _.findMethod(serviceName, methodName) orelse return null;
        const v = &_.methods.?;
        const slice = v.asMutSlice();
        slice[idx].totalCalls += 1;
        const m = slice[idx];

        if (_.mode == TransportMode.FallbackRest) {
            return buildFallbackRestRequest(alloc, _.endpoint, m.httpRule, fields, bodyJson);
        }

        const url = try buildFallbackRpcUrl(alloc, _.endpoint, _.port, serviceName, methodName);
        const bodyCopy = try unsafe { alloc.dupe(u8, bodyJson) };
        return FallbackHttpRequest{
            method: "POST",
            fullUrl: url,
            contentType: contentTypeHeaderValue(FallbackContentType.Protobuf),
            bodyJson: bodyCopy,
        };
    }

    pub fn recordError(*_, serviceName: string, methodName: string) {
        if (idx := _.findMethod(serviceName, methodName)) {
            const v = &_.methods.?;
            const slice = v.asMutSlice();
            slice[idx].totalErrors += 1;
        }
    }
}

/// Circuit-breaker / endpoint health state for resilient fallback routing.
pub enum CircuitState {
    Closed = 0,
    Open = 1,
    HalfOpen = 2,
}

pub struct EndpointHealthTracker {
    pub state: CircuitState;
    pub consecutiveFailures: u32;
    pub failureThreshold: u32;
    pub openDurationMs: u64;
    pub openedAtMs: u64;
    pub totalSuccesses: u64;
    pub totalFailures: u64;

    pub static fn init(failureThreshold: u32, openDurationMs: u64): EndpointHealthTracker {
        return EndpointHealthTracker{
            state: CircuitState.Closed,
            consecutiveFailures: 0,
            failureThreshold: if (failureThreshold > 0) failureThreshold else 5,
            openDurationMs: if (openDurationMs > 0) openDurationMs else 30000,
            openedAtMs: 0,
            totalSuccesses: 0,
            totalFailures: 0,
        };
    }

    pub fn allowRequest(*_, nowMs: u64): bool {
        if (_.state == CircuitState.Closed) return true;
        if (_.state == CircuitState.Open) {
            if (nowMs >= _.openedAtMs + _.openDurationMs) {
                _.state = CircuitState.HalfOpen;
                return true;
            }
            return false;
        }
        return true; // HalfOpen allows probe
    }

    pub fn onSuccess(*_) {
        _.totalSuccesses += 1;
        _.consecutiveFailures = 0;
        _.state = CircuitState.Closed;
    }

    pub fn onFailure(*_, status: Status, nowMs: u64) {
        _.totalFailures += 1;
        if (status == Status.UNAVAILABLE || status == Status.DEADLINE_EXCEEDED || status == Status.INTERNAL) {
            _.consecutiveFailures += 1;
            if (_.consecutiveFailures >= _.failureThreshold) {
                _.state = CircuitState.Open;
                _.openedAtMs = nowMs;
            }
        }
    }
}
