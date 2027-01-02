// HTTP/2 DoH connection state machine, stream ID allocator, and GOAWAY drain logic (src/h2.rs).

const std = @import("std");
import { ManagedVec } from "cap:col";
import { DnsNetErr } from "./error.cp";
import { SocketAddr } from "./runtime.cp";
import { DnsMessage } from "./wire_dns.cp";
import { DohRequest, DohResponse, HttpVersion, DEFAULT_DNS_QUERY_PATH } from "./http_doh.cp";

pub const H2_DEFAULT_MAX_CONCURRENT_STREAMS: u32 = 100;
pub const H2_DEFAULT_INITIAL_WINDOW_SIZE: u32 = 65535;

pub enum H2StreamState: u8 {
    Open,
    HalfClosedLocal,
    HalfClosedRemote,
    Closed,
}

pub struct H2StreamSlot {
    stream_id: u32 = 1,
    state: H2StreamState = .Open,
    query_id_orig: u16 = 0,
}

/// HTTP/2 DoH client connection manager (mirrors `HttpsClientStream` in src/h2.rs).
pub struct HttpsClientStream {
    name_server: SocketAddr,
    dns_name: []u8 = [],
    http_endpoint: []u8 = [],
    next_stream_id: u32 = 1,
    max_concurrent_streams: u32 = H2_DEFAULT_MAX_CONCURRENT_STREAMS,
    goaway_received: bool = false,
    last_goaway_stream_id: u32 = 0,
    streams: ManagedVec<H2StreamSlot> = ManagedVec<H2StreamSlot>.init(std.heap.page_allocator),
    total_requests: u64 = 0,

    pub static fn init(alloc: std.mem.Allocator, ns: SocketAddr, dns_name: []const u8, endpoint: []const u8): HttpsClientStream! {
        const dn = unsafe { alloc.dupe(u8, dns_name) }?;
        errdefer { unsafe { alloc.free(dn); } }
        return HttpsClientStream{
            name_server: ns,
            dns_name: dn,
            http_endpoint: unsafe { alloc.dupe(u8, if (endpoint.len > 0) endpoint else DEFAULT_DNS_QUERY_PATH) }?,
            streams: ManagedVec<H2StreamSlot>.init(alloc),
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.dns_name.len > 0) unsafe { alloc.free(_.dns_name); }
        if (_.http_endpoint.len > 0) unsafe { alloc.free(_.http_endpoint); }
        _.streams.deinit();
    }

    pub fn openStream(*_, alloc: std.mem.Allocator, msg: *const DnsMessage): DohRequest! {
        if (_.goaway_received) return DnsNetErr.ConnectionClosed;
        if (_.streams.items.len >= _.max_concurrent_streams) return DnsNetErr.MaxActiveRequests;

        const sid = _.next_stream_id;
        _.next_stream_id += 2; // RFC 9113 client-initiated stream IDs are odd
        if (_.streams.capacity() == 0) {
            _.streams.alloc = alloc;
        }
        _.streams.push(H2StreamSlot{
            stream_id: sid,
            state: .HalfClosedLocal,
            query_id_orig: msg.header.id,
        })?;
        _.total_requests += 1;
        return DohRequest.buildPost(alloc, .Http2, _.dns_name, _.http_endpoint, msg);
    }

    pub fn completeStream(*_, stream_id: u32): u16? {
        for (i of 0.._.streams.items.len) {
            if (_.streams.items[i].stream_id == stream_id) {
                const orig_id = _.streams.items[i].query_id_orig;
                * = _.streams.swapRemove(@intCast(i));
                return orig_id;
            }
        }
        return null;
    }

    pub fn onGoaway(*_, last_stream_id: u32) {
        _.goaway_received = true;
        _.last_goaway_stream_id = last_stream_id;
    }

    pub fn activeStreams(): usize { return _.streams.items.len; }
    pub fn isDraining(): bool { return _.goaway_received; }
}
