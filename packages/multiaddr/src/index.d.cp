// Type definitions for CP

import {  } from "./errors.cp";
import {  } from "./ip.cp";
import {  } from "./onion_addr.cp";
import {  } from "./protocol.cp";
import {  } from "./from_url.cp";
export class ProtocolIter {
    slice: &[]u8,
    fn init(bytes: &[]u8): ProtocolIter;
    fn next(_: auto): Protocol?;
}

export class Multiaddr {
    bytes: std.ArrayList(u8),
    fn empty(): Multiaddr;
    fn withCapacity(alloc: std.mem.Allocator, cap: usize): Multiaddr ! MultiaddrError;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn clone(alloc: std.mem.Allocator): Multiaddr ! MultiaddrError;
    fn fromStr(alloc: std.mem.Allocator, s: &[]u8): Multiaddr ! MultiaddrError;
    fn fromBytes(alloc: std.mem.Allocator, raw: &[]u8): Multiaddr ! MultiaddrError;
    fn len(): usize;
    fn isEmpty(): bool;
    fn asBytes(): &[]u8;
    fn toBytes(alloc: std.mem.Allocator): ![]u8;
    fn push(_: auto, alloc: std.mem.Allocator, p: Protocol): void ! MultiaddrError;
    fn pop(_: auto): Protocol?;
    fn iter(): ProtocolIter;
    fn protocolCount(): usize;
    fn endsWith(other: Multiaddr): bool;
    fn withP2p(_: auto, alloc: std.mem.Allocator, peer: PeerId): void ! MultiaddrError;
    fn toString(alloc: std.mem.Allocator): ![]u8;
    fn eql(other: Multiaddr): bool;
}

export fn fromUrl(alloc: std.mem.Allocator, url_str: &[]u8): Multiaddr ! FromUrlError;
export fn fromUrlLossy(alloc: std.mem.Allocator, url_str: &[]u8): Multiaddr ! FromUrlError;
