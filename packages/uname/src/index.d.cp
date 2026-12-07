// Type definitions for CP

import { uname as sysUname, UnameInfo } from "cap:sys";
export class Info {
    sysname: &[]u8,
    nodename: &[]u8,
    release: &[]u8,
    version: &[]u8,
    machine: &[]u8,
    allocator: std.mem.Allocator,
    fn new(allocator: std.mem.Allocator): !Info;
    fn fromUnameInfo(allocator: std.mem.Allocator, raw: &mut UnameInfo): !Info;
    fn deinit(_: auto);
}

export fn uname(allocator: std.mem.Allocator): !Info;
