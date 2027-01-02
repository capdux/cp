// packages/google-gax/src/client_config.cp
// Pure-CP port of `google-gax@6.18.0` `constructSettings` & `*_client_config.json` policy engine:
// retry_codes, retry_params, method configs, bundling configs, and per-method CallSettings resolution.

const std = @import("std");
import { OwnedBytes, ManagedVec } from "cap:col";

import { trim, eqIgnoreCase } from "cap:ascii";
import { Status, parseStatus } from "./status.cp";
import { BackoffSettings, BundleOptions, CallSettings, ClientSettingsMap } from "./gax_settings.cp";

/// Named retry code group (`"idempotent": ["UNAVAILABLE", "DEADLINE_EXCEEDED"]`).
pub struct RetryCodeGroup {
    pub name: string = "";
    pub codes: ManagedVec<Status>? = null;

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        * = alloc;
        if (_.codes != null) {
            const v = &_.codes.?;
            v.deinit();
            _.codes = null;
        }
    }

    pub fn contains(code: Status): bool {
        if (_.codes != null) {
            const slice = _.codes.?.asSlice();
            let i: usize = 0;
            while (i < slice.len) {
                if (slice[i] == code) return true;
                i += 1;
            }
        }
        return false;
    }
}

/// Named retry parameter preset (`"default": { initial_retry_delay_millis: 100, ... }`).
pub struct RetryParamPreset {
    pub name: string = "";
    pub backoff: BackoffSettings = BackoffSettings{},
}

/// Per-RPC method configuration inside a GAPIC `interface` block.
pub struct MethodPolicySpec {
    pub methodName: string = "";
    pub timeoutMillis: u64 = 60000;
    pub retryCodesName: string = "non_idempotent";
    pub retryParamsName: string = "default";
    pub hasBundling: bool = false;
    pub bundling: BundleOptions = BundleOptions{},
}

/// Complete GAPIC service interface configuration (`interfaces["google.pubsub.v1.Publisher"]`).
pub struct InterfaceConfig {
    pub serviceName: string;
    pub retryCodeGroups: ManagedVec<RetryCodeGroup>? = null;
    pub retryParamPresets: ManagedVec<RetryParamPreset>? = null;
    pub methods: ManagedVec<MethodPolicySpec>? = null;

    pub static fn init(serviceName: string): InterfaceConfig {
        return InterfaceConfig{
            serviceName: serviceName,
            retryCodeGroups: null,
            retryParamPresets: null,
            methods: null,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.retryCodeGroups != null) {
            const v = &_.retryCodeGroups.?;
            const slice = v.asMutSlice();
            let i: usize = 0;
            while (i < slice.len) {
                slice[i].deinit(alloc);
                i += 1;
            }
            v.deinit();
            _.retryCodeGroups = null;
        }
        if (_.retryParamPresets != null) {
            const v = &_.retryParamPresets.?;
            v.deinit();
            _.retryParamPresets = null;
        }
        if (_.methods != null) {
            const v = &_.methods.?;
            v.deinit();
            _.methods = null;
        }
    }

    pub fn addRetryCodeGroup(*_, alloc: std.mem.Allocator, name: string, codesCsv: string): void! {
        let grp = RetryCodeGroup{
            name: name,
            codes: ManagedVec<Status>.init(alloc),
        };
        errdefer grp.deinit(alloc);
        let it = std.mem.splitScalar(u8, codesCsv, ',');
        while (tok := it.next()) {
            const c = trim(tok);
            if (c.len > 0) {
                const cv = &grp.codes.?;
                try cv.push(parseStatus(c));
            }
        }
        if (_.retryCodeGroups == null) {
            _.retryCodeGroups = ManagedVec<RetryCodeGroup>.init(alloc);
        }
        const v = &_.retryCodeGroups.?;
        try v.push(grp);
    }

    pub fn addRetryParamPreset(*_, alloc: std.mem.Allocator, name: string, backoff: BackoffSettings): void! {
        if (_.retryParamPresets == null) {
            _.retryParamPresets = ManagedVec<RetryParamPreset>.init(alloc);
        }
        const v = &_.retryParamPresets.?;
        try v.push(RetryParamPreset{
            name: name,
            backoff: backoff,
        });
    }

    pub fn addMethod(*_, alloc: std.mem.Allocator, spec: MethodPolicySpec): void! {
        if (_.methods == null) {
            _.methods = ManagedVec<MethodPolicySpec>.init(alloc);
        }
        const v = &_.methods.?;
        try v.push(spec);
    }

    pub fn findRetryCodeGroup(name: string): RetryCodeGroup? {
        if (_.retryCodeGroups != null) {
            const slice = _.retryCodeGroups.?.asSlice();
            let i: usize = 0;
            while (i < slice.len) {
                if (std.mem.eql(u8, slice[i].name, name)) return slice[i];
                i += 1;
            }
        }
        return null;
    }

    pub fn findRetryParamPreset(name: string): RetryParamPreset? {
        if (_.retryParamPresets != null) {
            const slice = _.retryParamPresets.?.asSlice();
            let i: usize = 0;
            while (i < slice.len) {
                if (std.mem.eql(u8, slice[i].name, name)) return slice[i];
                i += 1;
            }
        }
        return null;
    }

    /// Resolve all configured RPC methods into a `ClientSettingsMap` (`constructSettings`).
    pub fn constructSettings(alloc: std.mem.Allocator): ClientSettingsMap! {
        let map = ClientSettingsMap.init();
        errdefer map.deinit(alloc);

        if (_.methods != null) {
            const slice = _.methods.?.asSlice();
            let i: usize = 0;
            while (i < slice.len) {
                const m = slice[i];
                let cs = CallSettings{
                    timeoutMs: m.timeoutMillis,
                    isBundling: m.hasBundling,
                    apiName: _.serviceName,
                    retryOnUnavailable: false,
                    retryOnDeadlineExceeded: false,
                    retryOnResourceExhausted: false,
                    retryOnAborted: false,
                    retryOnInternal: false,
                };

                if (preset := _.findRetryParamPreset(m.retryParamsName)) {
                    cs.backoff = preset.backoff;
                }
                if (grp := _.findRetryCodeGroup(m.retryCodesName)) {
                    cs.retryOnUnavailable = grp.contains(Status.UNAVAILABLE);
                    cs.retryOnDeadlineExceeded = grp.contains(Status.DEADLINE_EXCEEDED);
                    cs.retryOnResourceExhausted = grp.contains(Status.RESOURCE_EXHAUSTED);
                    cs.retryOnAborted = grp.contains(Status.ABORTED);
                    cs.retryOnInternal = grp.contains(Status.INTERNAL);
                }

                try map.set(alloc, m.methodName, cs);
                i += 1;
            }
        }
        return map;
    }
}

/// Preset factory creating standard Google Cloud GAPIC retry policies (`idempotent` / `non_idempotent`).
pub fn createStandardInterfaceConfig(alloc: std.mem.Allocator, serviceName: string): InterfaceConfig! {
    let cfg = InterfaceConfig.init(serviceName);
    errdefer cfg.deinit(alloc);

    try cfg.addRetryCodeGroup(alloc, "idempotent", "UNAVAILABLE,DEADLINE_EXCEEDED");
    try cfg.addRetryCodeGroup(alloc, "non_idempotent", "");
    try cfg.addRetryCodeGroup(alloc, "retry_all_transient", "UNAVAILABLE,DEADLINE_EXCEEDED,RESOURCE_EXHAUSTED,ABORTED,INTERNAL");

    try cfg.addRetryParamPreset(alloc, "default", BackoffSettings{
        initialRetryDelayMillis: 100,
        retryDelayMultiplier: 1.3,
        maxRetryDelayMillis: 60000,
        initialRpcTimeoutMillis: 20000,
        rpcTimeoutMultiplier: 1.0,
        maxRpcTimeoutMillis: 20000,
        totalTimeoutMillis: 600000,
    });
    try cfg.addRetryParamPreset(alloc, "fast", BackoffSettings{
        initialRetryDelayMillis: 50,
        retryDelayMultiplier: 1.5,
        maxRetryDelayMillis: 5000,
        initialRpcTimeoutMillis: 5000,
        rpcTimeoutMultiplier: 1.0,
        maxRpcTimeoutMillis: 5000,
        totalTimeoutMillis: 30000,
    });
    return cfg;
}

/// API client header version token pair (`gl-node/22.0.0`, `gax/6.18.0`, `gapic/1.2.3`).
pub struct ApiClientToken {
    pub name: string = "";
    pub version: string = "";
}

/// Builder for RFC-compliant `x-goog-api-client` telemetry headers.
pub struct ApiClientHeaderBuilder {
    pub tokens: ManagedVec<ApiClientToken>? = null;

    pub static fn init(): ApiClientHeaderBuilder {
        return ApiClientHeaderBuilder{ tokens: null };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        * = alloc;
        if (_.tokens != null) {
            const v = &_.tokens.?;
            v.deinit();
            _.tokens = null;
        }
    }

    pub fn add(*_, alloc: std.mem.Allocator, name: string, version: string): void! {
        if (_.tokens == null) {
            _.tokens = ManagedVec<ApiClientToken>.init(alloc);
        }
        const v = &_.tokens.?;
        try v.push(ApiClientToken{ name: name, version: version });
    }

    pub fn build(alloc: std.mem.Allocator): []u8! {
        let out = OwnedBytes.init(alloc);
        if (_.tokens != null) {
            const slice = _.tokens.?.asSlice();
            let i: usize = 0;
            while (i < slice.len) {
                if (i > 0) try out.appendByte(' ');
                try out.appendSlice(slice[i].name);
                try out.appendByte('/');
                try out.appendSlice(slice[i].version);
                i += 1;
            }
        }
        return out.toOwnedSlice();
    }
}

/// Validate a `BackoffSettings` struct and return an error reason if any invariant is violated.
pub fn validateBackoffSettings(b: BackoffSettings): string? {
    if (b.retryDelayMultiplier < 1.0) return "retryDelayMultiplier must be >= 1.0";
    if (b.rpcTimeoutMultiplier < 1.0) return "rpcTimeoutMultiplier must be >= 1.0";
    if (b.initialRetryDelayMillis > b.maxRetryDelayMillis && b.maxRetryDelayMillis > 0) {
        return "initialRetryDelayMillis exceeds maxRetryDelayMillis";
    }
    if (b.initialRpcTimeoutMillis > b.maxRpcTimeoutMillis && b.maxRpcTimeoutMillis > 0) {
        return "initialRpcTimeoutMillis exceeds maxRpcTimeoutMillis";
    }
    return null;
}

/// Validate a `BundleOptions` struct and return an error reason if invalid.
pub fn validateBundleOptions(b: BundleOptions): string? {
    if (b.elementCountLimit > 0 && b.elementCountThreshold > b.elementCountLimit) {
        return "elementCountThreshold exceeds elementCountLimit";
    }
    if (b.requestByteLimit > 0 && b.requestByteThreshold > b.requestByteLimit) {
        return "requestByteThreshold exceeds requestByteLimit";
    }
    return null;
}

/// Compute effective per-call deadline timestamp (ms) from `nowMs`, `CallSettings`, and optional override.
pub fn computeCallDeadlineMs(nowMs: u64, settings: CallSettings, overrideTimeoutMs: u64?): u64 {
    const t = overrideTimeoutMs ?? settings.timeoutMs;
    if (t == 0) return 0;
    return nowMs + t;
}

/// Check if an API method name is in canonical `PascalCase` or `camelCase` form and normalize to lowerCamel.
pub fn normalizeRpcMethodName(alloc: std.mem.Allocator, methodName: string): []u8! {
    let out = try unsafe { alloc.dupe(u8, methodName) };
    if (out.len > 0 && out[0] >= 'A' && out[0] <= 'Z') {
        out[0] += 32;
    }
    return out;
}
