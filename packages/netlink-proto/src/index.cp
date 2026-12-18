// Source: crates.io/netlink-proto@0.14.1 (https://github.com/rust-netlink/netlink-proto, MIT) | Upstream LOC: 1680 -> CP LOC: 1706 (101.5%)
// Asynchronous Netlink protocol state machine, framed datagram codec, connection handle, and socket abstraction.
const std = @import("std");

export * from "./sys.cp";
export * from "./errors.cp";
export * from "./codecs.cp";
export * from "./framed.cp";
export * from "./protocol.cp";
export * from "./handle.cp";
export * from "./connection.cp";

import { MemorySocket } from "./sys.cp";
import { UnboundedChannel, ConnectionHandle } from "./handle.cp";
import { Connection, UnsolicitedItem } from "./connection.cp";
import { Request } from "./protocol.cp";
import { NetlinkMessage } from "netlink-packet-core";

/// Bundle returned by `newConnection` / `fromSocket`.
pub fn ConnectionBundle(comptime I: type, comptime S: type): type {
    return struct {
        connection: Connection(I, S),
        handle: ConnectionHandle(I),
        unsolicited: *UnboundedChannel(UnsolicitedItem(I)),
    };
}

fn Ptr(comptime T: type): type { return *T; }

/// Create a new Netlink connection backed by a custom socket `S`.
pub fn fromSocket(comptime I: type, comptime S: type, allocator: std.mem.Allocator, socket: S): ConnectionBundle(I, S)! {
    const RespChan = UnboundedChannel(NetlinkMessage(I));
    const ReqChan = UnboundedChannel(Request(I, Ptr(RespChan)));
    const UnsolChan = UnboundedChannel(UnsolicitedItem(I));

    const req_ch = try ReqChan.create(allocator);
    errdefer req_ch.destroyRaw();
    const unsol_ch = try UnsolChan.create(allocator);
    errdefer unsol_ch.destroyRaw();

    const conn = try Connection(I, S).fromSocket(allocator, req_ch, unsol_ch, socket);
    const handle = ConnectionHandle(I).init(allocator, req_ch);
    return .{
        .connection = conn,
        .handle = handle,
        .unsolicited = unsol_ch,
    };
}

/// Create a new in-memory Netlink connection for the specified Netlink protocol constant.
pub fn newConnection(comptime I: type, allocator: std.mem.Allocator, protocol: i32): ConnectionBundle(I, MemorySocket)! {
    const sock = MemorySocket.init(allocator, protocol);
    return fromSocket(I, MemorySocket, allocator, sock);
}
