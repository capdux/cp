// packages/google-gax/src/service_config_parser.cp
// gRPC Service Config (gRFC A2) methodConfig resolution with exact -> service wildcard -> global default precedence.

const std = @import("std");
import { ManagedVec } from "cap:col";
import { Status } from "./status.cp";
import { parseGrpcDurationMs } from "./auth_credentials.cp";

/// Single `methodConfig` rule in a gRPC Service Config.
pub struct ServiceMethodRule {
    pub service: string = ""; // "" = global default
    pub method: string = "";  // "" = service-wide wildcard
    pub timeoutMs: u64 = 0;
    pub waitForReady: bool = false;
    pub maxRequestBytes: usize = 0;
    pub maxResponseBytes: usize = 0;
    pub maxAttempts: u32 = 1;
    pub initialBackoffMs: u64 = 100;
    pub maxBackoffMs: u64 = 60000;
    pub backoffMultiplier: f64 = 1.3;
    pub retryUnavailable: bool = false;
    pub retryDeadlineExceeded: bool = false;
}

/// gRPC Service Config resolver implementing gRFC A2 specificity rules:
/// 1) exact `(service, method)` match
/// 2) service-level `(service, "")` match
/// 3) global default `("", "")` match
pub struct ServiceConfigResolver {
    pub rules: ManagedVec<ServiceMethodRule>? = null;
    pub loadBalancingPolicy: string;
    pub retryThrottlingMaxTokens: f64;
    pub retryThrottlingTokenRatio: f64;

    pub static fn init(): ServiceConfigResolver {
        return ServiceConfigResolver{
            rules: null,
            loadBalancingPolicy: "pick_first",
            retryThrottlingMaxTokens: 10.0,
            retryThrottlingTokenRatio: 0.1,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        * = alloc;
        if (_.rules != null) {
            const v = &_.rules.?;
            v.deinit();
            _.rules = null;
        }
    }

    pub fn addRule(*_, alloc: std.mem.Allocator, rule: ServiceMethodRule): void! {
        if (_.rules == null) {
            _.rules = ManagedVec<ServiceMethodRule>.init(alloc);
        }
        const v = &_.rules.?;
        try v.push(rule);
    }

    /// Add a rule specifying timeout as a gRPC duration string (e.g. `"30s"`, `"500ms"`).
    pub fn addDurationRule(
        *_,
        alloc: std.mem.Allocator,
        service: string,
        method: string,
        timeoutStr: string,
        maxAttempts: u32,
        retryUnavailable: bool,
    ): void! {
        try _.addRule(alloc, ServiceMethodRule{
            service: service,
            method: method,
            timeoutMs: parseGrpcDurationMs(timeoutStr) ?? 30000,
            maxAttempts: if (maxAttempts > 0) maxAttempts else 1,
            retryUnavailable: retryUnavailable,
        });
    }

    /// Resolve the most specific `ServiceMethodRule` for `(service, method)`.
    pub fn resolve(service: string, method: string): ServiceMethodRule? {
        if (_.rules == null) return null;
        const v = &_.rules.?;
        const slice = v.asSlice();
        // Priority 1: exact (service, method)
        let i: usize = 0;
        while (i < slice.len) {
            const r = slice[i];
            if (std.mem.eql(u8, r.service, service) && std.mem.eql(u8, r.method, method)) {
                return r;
            }
            i += 1;
        }
        // Priority 2: service wildcard (service, "")
        i = 0;
        while (i < slice.len) {
            const r = slice[i];
            if (std.mem.eql(u8, r.service, service) && r.method.len == 0) {
                return r;
            }
            i += 1;
        }
        // Priority 3: global default ("", "")
        i = 0;
        while (i < slice.len) {
            const r = slice[i];
            if (r.service.len == 0 && r.method.len == 0) {
                return r;
            }
            i += 1;
        }
        return null;
    }

    pub fn isStatusRetryableFor(service: string, method: string, code: Status): bool {
        const rule = _.resolve(service, method) orelse return false;
        if (rule.maxAttempts <= 1) return false;
        if (code == Status.UNAVAILABLE) return rule.retryUnavailable;
        if (code == Status.DEADLINE_EXCEEDED) return rule.retryDeadlineExceeded;
        return false;
    }
}
