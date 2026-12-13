// Type definitions for CP

import { MemorySocket } from "./sys.cp";
import { UnboundedChannel, ConnectionHandle } from "./handle.cp";
import { Connection, UnsolicitedItem } from "./connection.cp";
import { Request } from "./protocol.cp";
import { NetlinkMessage } from "netlink-packet-core";
export fn ConnectionBundle(comptime I: type, comptime S: type): type;
export fn fromSocket(comptime I: type, comptime S: type, allocator: std.mem.Allocator, socket: S): !ConnectionBundle(I, S);
export fn newConnection(comptime I: type, allocator: std.mem.Allocator, protocol: i32): !ConnectionBundle(I, MemorySocket);
