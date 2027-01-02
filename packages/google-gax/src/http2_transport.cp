// packages/google-gax/src/http2_transport.cp
// gRPC-over-HTTP/2 pseudo-headers, subchannel load-balancing pool, GOAWAY graceful drain,
// and transport request/response header construction (`src/grpc.js`).

const std = @import("std");
import { ManagedVec } from "cap:col";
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
    pub subchannels: ManagedVec<Subchannel>? = null;
    pub rrCursor: usize;
    pub nextId: u64;

    pub static fn init(policy: LoadBalancePolicy): GrpcChannelPool {
        return GrpcChannelPool{
            policy: policy,
            subchannels: null,
            rrCursor: 0,
            nextId: 1,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        * = alloc;
        if (_.subchannels != null) {
            const v = &_.subchannels.?;
            v.deinit();
            _.subchannels = null;
        }
    }

    pub fn addSubchannel(*_, alloc: std.mem.Allocator, target: string, maxStreams: u32): u64! {
        const id = _.nextId;
        _.nextId += 1;
        if (_.subchannels == null) {
            _.subchannels = ManagedVec<Subchannel>.init(alloc);
        }
        const v = &_.subchannels.?;
        try v.push(Subchannel{
            id: id,
            target: target,
            state: SubchannelState.Ready,
            maxConcurrentStreams: if (maxStreams > 0) maxStreams else 100,
        });
        return id;
    }

    /// Pick an available subchannel index and increment its active stream count.
    pub fn pickSubchannel(*_): usize? {
        if (_.subchannels == null) return null;
        const v = &_.subchannels.?;
        const slice = v.asMutSlice();
        const n = slice.len;
        if (n == 0) return null;

        switch (_.policy) {
            LoadBalancePolicy.PickFirst => {
                let i: usize = 0;
                while (i < n) {
                    if (slice[i].isAccepting()) {
                        slice[i].activeStreams += 1;
                        slice[i].totalRequests += 1;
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
                    if (slice[idx].isAccepting()) {
                        _.rrCursor = (idx + 1) % n;
                        slice[idx].activeStreams += 1;
                        slice[idx].totalRequests += 1;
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
                    const sc = slice[i];
                    if (sc.isAccepting() && sc.activeStreams < bestStreams) {
                        bestStreams = sc.activeStreams;
                        bestIdx = i;
                    }
                    i += 1;
                }
                if (idx := bestIdx) {
                    slice[idx].activeStreams += 1;
                    slice[idx].totalRequests += 1;
                }
                return bestIdx;
            },
        }
    }

    pub fn releaseStream(*_, idx: usize, failed: bool) {
        if (_.subchannels == null) return;
        const v = &_.subchannels.?;
        const slice = v.asMutSlice();
        if (idx >= slice.len) return;
        if (slice[idx].activeStreams > 0) {
            slice[idx].activeStreams -= 1;
        }
        if (failed) slice[idx].totalErrors += 1;
    }

    /// Mark a subchannel as draining after receiving an HTTP/2 `GOAWAY` frame.
    pub fn onGoAway(*_, idx: usize) {
        if (_.subchannels == null) return;
        const v = &_.subchannels.?;
        const slice = v.asMutSlice();
        if (idx >= slice.len) return;
        slice[idx].goAwayReceived = true;
    }

    pub fn readyCount(): usize {
        let cnt: usize = 0;
        if (_.subchannels != null) {
            const slice = _.subchannels.?.asSlice();
            let i: usize = 0;
            while (i < slice.len) {
                if (slice[i].isAccepting()) cnt += 1;
                i += 1;
            }
        }
        return cnt;
    }
}

/// Complete HTTP/2 gRPC request header block (`:method`, `:scheme`, `:path`, `:authority`, `content-type`, `te`).
pub struct GrpcHttp2RequestHeaders {
    pub path: []u8 = "",
    pub timeoutHeader: []u8 = "",
    pub headers: ManagedVec<KeyValueParam>? = null;

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.path.len > 0) unsafe { alloc.free(_.path); }
        if (_.timeoutHeader.len > 0) unsafe { alloc.free(_.timeoutHeader); }
        if (_.headers != null) {
            const v = &_.headers.?;
            v.deinit();
            _.headers = null;
        }
    }

    pub fn get(key: string): string? {
        if (_.headers != null) {
            const slice = _.headers.?.asSlice();
            let i: usize = 0;
            while (i < slice.len) {
                if (eqIgnoreCase(slice[i].key, key)) return slice[i].value;
                i += 1;
            }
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
    let out = GrpcHttp2RequestHeaders{
        headers: ManagedVec<KeyValueParam>.init(alloc),
    };
    errdefer out.deinit(alloc);

    const hv = &out.headers.?;
    out.path = try std.fmt.allocPrint(alloc, "/{s}/{s}", .{ fullServiceName, methodName });
    try hv.push(KeyValueParam{ key: ":method", value: "POST" });
    try hv.push(KeyValueParam{ key: ":scheme", value: "https" });
    try hv.push(KeyValueParam{ key: ":path", value: out.path });
    try hv.push(KeyValueParam{ key: ":authority", value: authority });
    try hv.push(KeyValueParam{ key: "content-type", value: "application/grpc" });
    try hv.push(KeyValueParam{ key: "te", value: "trailers" });
    try hv.push(KeyValueParam{ key: "grpc-encoding", value: "identity" });
    try hv.push(KeyValueParam{ key: "grpc-accept-encoding", value: "identity,gzip" });

    if (userAgent.len > 0) {
        try hv.push(KeyValueParam{ key: "user-agent", value: userAgent });
    }
    if (timeoutMs > 0) {
        out.timeoutHeader = try formatGrpcTimeout(alloc, timeoutMs);
        try hv.push(KeyValueParam{ key: "grpc-timeout", value: out.timeoutHeader });
    }
    if (bearerToken.len > 0) {
        try hv.push(KeyValueParam{ key: "authorization", value: bearerToken });
    }
    return out;
}
