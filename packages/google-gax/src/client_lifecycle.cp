// packages/google-gax/src/client_lifecycle.cp
// GAPIC Client base lifecycle (`initialize`, `close`, `getProjectId`, `getUniverseDomain`),
// request ID generator, and multi-client registry.

const std = @import("std");
import { GrpcClientOptions, resolveApiEndpoint, DEFAULT_UNIVERSE_DOMAIN } from "./grpc_fallback.cp";
import { WarningRegistry } from "./status.cp";

/// Lifecycle state of a generated Google Cloud GAPIC client.
pub enum ClientLifecycleState {
    Uninitialized = 0,
    Ready = 1,
    Closing = 2,
    Closed = 3,
}

/// Deterministic UUIDv4-formatted request ID generator (`x-goog-request-id` / `idempotency_token`).
pub struct RequestIdGenerator {
    pub state: u64;
    pub generatedCount: u64;

    pub static fn init(seed: u64): RequestIdGenerator {
        return RequestIdGenerator{
            state: if (seed != 0) seed else 0x123456789abcdef0,
            generatedCount: 0,
        };
    }

    fn nextU64(*_): u64 {
        let x = _.state;
        x ^= x << 13;
        x ^= x >> 7;
        x ^= x << 17;
        _.state = x;
        return x;
    }

    /// Generate a canonical 36-character UUIDv4 string (`xxxxxxxx-xxxx-4xxx-8xxx-xxxxxxxxxxxx`).
    pub fn nextUuid(*_, alloc: std.mem.Allocator): []u8! {
        const a = _.nextU64();
        const b = _.nextU64();
        _.generatedCount += 1;

        let bytes: [16]u8 = undefined;
        std.mem.writeInt(u64, bytes[0..8], a, .big);
        std.mem.writeInt(u64, bytes[8..16], b, .big);
        bytes[6] = (bytes[6] & 0x0f) | 0x40; // version 4
        bytes[8] = (bytes[8] & 0x3f) | 0x80; // variant RFC 4122

        const hex = "0123456789abcdef";
        let out = try unsafe { alloc.alloc(u8, 36) };
        let p: usize = 0;
        let i: usize = 0;
        while (i < 16) {
            if (i == 4 || i == 6 || i == 8 || i == 10) {
                out[p] = '-';
                p += 1;
            }
            out[p] = hex[(bytes[i] >> 4) & 0x0f];
            out[p + 1] = hex[bytes[i] & 0x0f];
            p += 2;
            i += 1;
        }
        return out;
    }
}

/// Base lifecycle controller shared by all Google Cloud GAPIC clients (`src/clientInterface.js`).
pub struct GapicClientBase {
    pub serviceName: string;
    pub defaultHost: string;
    pub options: GrpcClientOptions;
    pub state: ClientLifecycleState;
    pub resolvedEndpoint: []u8;
    pub projectId: string;
    pub warnings: WarningRegistry;
    pub reqIds: RequestIdGenerator;

    pub static fn init(serviceName: string, defaultHost: string, opts: GrpcClientOptions, projectId: string): GapicClientBase {
        return GapicClientBase{
            serviceName: serviceName,
            defaultHost: defaultHost,
            options: opts,
            state: ClientLifecycleState.Uninitialized,
            resolvedEndpoint: "",
            projectId: projectId,
            warnings: WarningRegistry.init(),
            reqIds: RequestIdGenerator.init(0x5eedc0de),
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.resolvedEndpoint.len > 0) unsafe { alloc.free(_.resolvedEndpoint); }
        _.warnings.deinit(alloc);
    }

    /// Initialize client stub & resolve final endpoint (idempotent).
    pub fn initialize(*_, alloc: std.mem.Allocator): void! {
        if (_.state == ClientLifecycleState.Ready) return;
        if (_.resolvedEndpoint.len > 0) unsafe { alloc.free(_.resolvedEndpoint); }
        _.resolvedEndpoint = try resolveApiEndpoint(alloc, _.options, _.defaultHost);
        _.state = ClientLifecycleState.Ready;
    }

    /// Close client and transition to terminal `Closed` state.
    pub fn close(*_) {
        _.state = ClientLifecycleState.Closed;
    }

    pub fn isReady(): bool {
        return _.state == ClientLifecycleState.Ready;
    }

    pub fn getUniverseDomain(): string {
        if (_.options.universeDomain.len > 0) return _.options.universeDomain;
        return DEFAULT_UNIVERSE_DOMAIN;
    }

    pub fn getProjectId(): string {
        return _.projectId;
    }
}
