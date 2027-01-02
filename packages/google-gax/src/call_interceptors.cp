// packages/google-gax/src/call_interceptors.cp
// Composable GAX/gRPC client interceptor chain (header injection, request validation, timeout clamping, short-circuit).

const std = @import("std");
import { ManagedVec } from "cap:col";
import { Status } from "./status.cp";
import { MetadataMap } from "./auth_credentials.cp";

/// Phase of interceptor execution.
pub enum InterceptorPhase {
    BeforeSend = 0,
    AfterReceive = 1,
    OnError = 2,
}

/// Action returned by an interceptor step.
pub enum InterceptorAction {
    Continue = 0,
    ShortCircuitOk = 1,
    AbortWithStatus = 2,
}

/// Configurable rule executed by `InterceptorChain`.
pub enum InterceptorKind {
    InjectHeader = 0,
    RequireHeader = 1,
    ClampTimeout = 2,
    BlockMethod = 3,
}

pub struct InterceptorRule {
    pub name: string = "";
    pub kind: InterceptorKind = InterceptorKind.InjectHeader;
    pub key: string = "";
    pub value: string = "";
    pub maxTimeoutMs: u64 = 0;
    pub abortStatus: Status = Status.PERMISSION_DENIED;
    pub enabled: bool = true;
}

/// Mutable call context passed through `InterceptorChain`.
pub struct InterceptedCallContext {
    pub serviceName: string = "";
    pub methodName: string = "";
    pub timeoutMs: u64 = 30000;
    pub metadata: MetadataMap = MetadataMap.init(),
    pub aborted: bool = false,
    pub abortStatus: Status = Status.OK,
    pub abortReason: string = "",
    pub rulesExecuted: usize = 0,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.metadata.deinit(alloc);
    }
}

/// Ordered chain of client RPC interceptors.
pub struct InterceptorChain {
    pub rules: ManagedVec<InterceptorRule>? = null;

    pub static fn init(): InterceptorChain {
        return InterceptorChain{ rules: null };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        * = alloc;
        if (_.rules != null) {
            const v = &_.rules.?;
            v.deinit();
            _.rules = null;
        }
    }

    pub fn addHeaderInjection(*_, alloc: std.mem.Allocator, name: string, key: string, value: string): void! {
        if (_.rules == null) {
            _.rules = ManagedVec<InterceptorRule>.init(alloc);
        }
        const v = &_.rules.?;
        try v.push(InterceptorRule{
            name: name,
            kind: InterceptorKind.InjectHeader,
            key: key,
            value: value,
        });
    }

    pub fn addRequiredHeader(*_, alloc: std.mem.Allocator, name: string, key: string): void! {
        if (_.rules == null) {
            _.rules = ManagedVec<InterceptorRule>.init(alloc);
        }
        const v = &_.rules.?;
        try v.push(InterceptorRule{
            name: name,
            kind: InterceptorKind.RequireHeader,
            key: key,
            abortStatus: Status.INVALID_ARGUMENT,
        });
    }

    pub fn addTimeoutClamp(*_, alloc: std.mem.Allocator, name: string, maxMs: u64): void! {
        if (_.rules == null) {
            _.rules = ManagedVec<InterceptorRule>.init(alloc);
        }
        const v = &_.rules.?;
        try v.push(InterceptorRule{
            name: name,
            kind: InterceptorKind.ClampTimeout,
            maxTimeoutMs: maxMs,
        });
    }

    pub fn addMethodBlock(*_, alloc: std.mem.Allocator, name: string, methodName: string, status: Status): void! {
        if (_.rules == null) {
            _.rules = ManagedVec<InterceptorRule>.init(alloc);
        }
        const v = &_.rules.?;
        try v.push(InterceptorRule{
            name: name,
            kind: InterceptorKind.BlockMethod,
            key: methodName,
            abortStatus: status,
        });
    }

    /// Run all enabled interceptors on `ctx` in registration order.
    pub fn runBeforeSend(alloc: std.mem.Allocator, ctx: *InterceptedCallContext): InterceptorAction! {
        if (_.rules != null) {
            const slice = _.rules.?.asSlice();
            let i: usize = 0;
            while (i < slice.len) {
                const r = slice[i];
                if (!r.enabled) {
                    i += 1;
                    continue;
                }
                ctx.rulesExecuted += 1;
                switch (r.kind) {
                    InterceptorKind.InjectHeader => {
                        try ctx.metadata.set(alloc, r.key, r.value);
                    },
                    InterceptorKind.RequireHeader => {
                        if (ctx.metadata.getFirst(r.key) == null) {
                            ctx.aborted = true;
                            ctx.abortStatus = r.abortStatus;
                            ctx.abortReason = "required header missing";
                            return InterceptorAction.AbortWithStatus;
                        }
                    },
                    InterceptorKind.ClampTimeout => {
                        if (r.maxTimeoutMs > 0 && (ctx.timeoutMs == 0 || ctx.timeoutMs > r.maxTimeoutMs)) {
                            ctx.timeoutMs = r.maxTimeoutMs;
                        }
                    },
                    InterceptorKind.BlockMethod => {
                        if (std.mem.eql(u8, ctx.methodName, r.key)) {
                            ctx.aborted = true;
                            ctx.abortStatus = r.abortStatus;
                            ctx.abortReason = "method blocked by interceptor";
                            return InterceptorAction.AbortWithStatus;
                        }
                    },
                }
                i += 1;
            }
        }
        return InterceptorAction.Continue;
    }

    pub fn count(): usize {
        if (_.rules != null) return _.rules.?.length();
        return 0;
    }
}
