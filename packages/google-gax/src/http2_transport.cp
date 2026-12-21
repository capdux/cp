// packages/google-gax/src/http2_transport.cp
// gRPC-over-HTTP/2 pseudo-headers, subchannel load-balancing pool, GOAWAY graceful drain,
// and transport request/response header construction (`src/grpc.js`).

const std = @import("std");
import { eqIgnoreCase } from "cap:ascii";
import { KeyValueParam } from "./routing_header.cp";
import { formatGrpcTimeout } from "./grpc_framing.cp";

/// gRPC subchannel connectivity states (gRPC Connectivity Semantics spec).
pub enum SubchannelState {
    Idle = 0,
    Connecting = 1,
    Ready = 2,
    TransientFailure = 3,
    Shutdown = 4,
}

/// Load-balancing policy across gRPC subchannels.
pub enum LoadBalancePolicy {
    PickFirst = 0,
    RoundRobin = 1,
    LeastActive = 2,
}

/// Individual gRPC subchannel state & counters.
pub struct Subchannel {
    pub id: u64 = 0,
    pub target: string = "",
    pub state: SubchannelState = SubchannelState.Ready,
    pub activeStreams: u32 = 0,
    pub maxConcurrentStreams: u32 = 100,
    pub goAwayReceived: bool = false,
    pub totalRequests: u64 = 0,
    pub totalErrors: u64 = 0,

    pub fn isAccepting(): bool {
        return _.state == SubchannelState.Ready && !_.goAwayReceived && _.activeStreams < _.maxConcurrentStreams;
    }
}

/// Multi-subchannel gRPC Channel Pool with PickFirst / RoundRobin / LeastActive load balancing.
pub struct GrpcChannelPool {
    pub policy: LoadBalancePolicy;
    pub subchannels: std.ArrayListUnmanaged(Subchannel);
    pub rrCursor: usize;
    pub nextId: u64;

    pub static fn init(policy: LoadBalancePolicy): GrpcChannelPool {
        return GrpcChannelPool{
            policy: policy,
            subchannels: .empty,
            rrCursor: 0,
            nextId: 1,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.subchannels.deinit(alloc);
    }

    pub fn addSubchannel(*_, alloc: std.mem.Allocator, target: string, maxStreams: u32): u64! {
        const id = _.nextId;
        _.nextId += 1;
        try _.subchannels.append(alloc, Subchannel{
            id: id,
            target: target,
            state: SubchannelState.Ready,
            maxConcurrentStreams: if (maxStreams > 0) maxStreams else 100,
        });
        return id;
    }

    /// Pick an available subchannel index and increment its active stream count.
    pub fn pickSubchannel(*_): usize? {
        const n = _.subchannels.items.len;
        if (n == 0) return null;

        switch (_.policy) {
            LoadBalancePolicy.PickFirst => {
                let i: usize = 0;
                while (i < n) {
                    if (_.subchannels.items[i].isAccepting()) {
                        _.subchannels.items[i].activeStreams += 1;
                        _.subchannels.items[i].totalRequests += 1;
                        return i;
                    }
                    i += 1;
                }
                return null;
            },
            LoadBalancePolicy.RoundRobin => {
                let tries: usize = 0;
                while (tries < n) {
                    const idx = (_.rrCursor + tries) % n;
                    if (_.subchannels.items[idx].isAccepting()) {
                        _.rrCursor = (idx + 1) % n;
                        _.subchannels.items[idx].activeStreams += 1;
                        _.subchannels.items[idx].totalRequests += 1;
                        return idx;
                    }
                    tries += 1;
                }
                return null;
            },
            LoadBalancePolicy.LeastActive => {
                let bestIdx: usize? = null;
                let bestStreams: u32 = 0xffffffff;
                let i: usize = 0;
                while (i < n) {
                    const sc = _.subchannels.items[i];
                    if (sc.isAccepting() && sc.activeStreams < bestStreams) {
                        bestStreams = sc.activeStreams;
                        bestIdx = i;
                    }
                    i += 1;
                }
                if (idx := bestIdx) {
                    _.subchannels.items[idx].activeStreams += 1;
                    _.subchannels.items[idx].totalRequests += 1;
                }
                return bestIdx;
            },
        }
    }

    pub fn releaseStream(*_, idx: usize, failed: bool) {
        if (idx >= _.subchannels.items.len) return;
        if (_.subchannels.items[idx].activeStreams > 0) {
            _.subchannels.items[idx].activeStreams -= 1;
        }
        if (failed) _.subchannels.items[idx].totalErrors += 1;
    }

    /// Mark a subchannel as draining after receiving an HTTP/2 `GOAWAY` frame.
    pub fn onGoAway(*_, idx: usize) {
        if (idx >= _.subchannels.items.len) return;
        _.subchannels.items[idx].goAwayReceived = true;
    }

    pub fn readyCount(): usize {
        let cnt: usize = 0;
        let i: usize = 0;
        while (i < _.subchannels.items.len) {
            if (_.subchannels.items[i].isAccepting()) cnt += 1;
            i += 1;
        }
        return cnt;
    }
}

/// Complete HTTP/2 gRPC request header block (`:method`, `:scheme`, `:path`, `:authority`, `content-type`, `te`).
pub struct GrpcHttp2RequestHeaders {
    pub path: []u8 = "",
    pub timeoutHeader: []u8 = "",
    pub headers: std.ArrayListUnmanaged(KeyValueParam) = .empty,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.path.len > 0) unsafe { alloc.free(_.path); }
        if (_.timeoutHeader.len > 0) unsafe { alloc.free(_.timeoutHeader); }
        _.headers.deinit(alloc);
    }

    pub fn get(key: string): string? {
        let i: usize = 0;
        while (i < _.headers.items.len) {
            if (eqIgnoreCase(_.headers.items[i].key, key)) return _.headers.items[i].value;
            i += 1;
        }
        return null;
    }
}

/// Build canonical HTTP/2 headers for a gRPC RPC invocation.
pub fn buildGrpcHttp2Headers(
    alloc: std.mem.Allocator,
    authority: string,
    fullServiceName: string,
    methodName: string,
    timeoutMs: u64,
    userAgent: string,
    bearerToken: string,
): GrpcHttp2RequestHeaders! {
    let out = GrpcHttp2RequestHeaders{};
    errdefer out.deinit(alloc);

    out.path = try std.fmt.allocPrint(alloc, "/{s}/{s}", .{ fullServiceName, methodName });
    try out.headers.append(alloc, KeyValueParam{ key: ":method", value: "POST" });
    try out.headers.append(alloc, KeyValueParam{ key: ":scheme", value: "https" });
    try out.headers.append(alloc, KeyValueParam{ key: ":path", value: out.path });
    try out.headers.append(alloc, KeyValueParam{ key: ":authority", value: authority });
    try out.headers.append(alloc, KeyValueParam{ key: "content-type", value: "application/grpc" });
    try out.headers.append(alloc, KeyValueParam{ key: "te", value: "trailers" });
    try out.headers.append(alloc, KeyValueParam{ key: "grpc-encoding", value: "identity" });
    try out.headers.append(alloc, KeyValueParam{ key: "grpc-accept-encoding", value: "identity,gzip" });

    if (userAgent.len > 0) {
        try out.headers.append(alloc, KeyValueParam{ key: "user-agent", value: userAgent });
    }
    if (timeoutMs > 0) {
        out.timeoutHeader = try formatGrpcTimeout(alloc, timeoutMs);
        try out.headers.append(alloc, KeyValueParam{ key: "grpc-timeout", value: out.timeoutHeader });
    }
    if (bearerToken.len > 0) {
        try out.headers.append(alloc, KeyValueParam{ key: "authorization", value: bearerToken });
    }
    return out;
}
