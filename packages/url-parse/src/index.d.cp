// Type definitions for CP

import { eqIgnoreCase } from "cap:ascii";
import { requiresPort } from "requires-port";
import { percentEncode, percentDecode, parseFormPairs, FormPair } from "querystringify";
export enum UrlPart {
    Protocol,
    Auth,
    Username,
    Password,
    Host,
    Hostname,
    Port,
    Pathname,
    Query,
    Hash
}

export fn trimLeft(str: &[]u8): &[]u8;
export fn stripCrHtLf(allocator: std.mem.Allocator, str: &[]u8): !&[]u8;
export fn isSpecial(scheme: &[]u8): bool;
export fn isAlpha(c: u8): bool;
export fn isSchemeChar(c: u8): bool;
export fn isWindowsDriveLetter(s: &[]u8): bool;
export fn hasSlashesPrefix(href: &[]u8): bool;
export fn toLowerAlloc(allocator: std.mem.Allocator, s: &[]u8): !&[]u8;
export fn replaceBackslashes(allocator: std.mem.Allocator, s: &[]u8): !&[]u8;
export fn encodeComponentAlloc(allocator: std.mem.Allocator, s: &[]u8): !&[]u8;
export fn decodeThenEncodeAlloc(allocator: std.mem.Allocator, s: &[]u8): !&[]u8;
export fn parsePortU16(port_str: &[]u8): u16;
export fn isPortRequiredStr(port_str: &[]u8, protocol: &[]u8): bool;
export fn hasTrailingPort(s: &[]u8): usize?;
export fn hasNonEmptyTrailingPort(s: &[]u8): usize?;
export class ProtocolExtract {
    allocator: std.mem.Allocator,
    protocol: &[]u8,
    slashes: bool,
    slashes_count: usize,
    rest: &[]u8,
    fn deinit(_: auto);
}

export fn extractProtocol(allocator: std.mem.Allocator, raw_address: &[]u8, base_protocol: &[]u8): !ProtocolExtract;
export fn resolvePath(allocator: std.mem.Allocator, relative: &[]u8, base: &[]u8): !&[]u8;
export class Url {
    allocator: std.mem.Allocator,
    slashes: bool,
    protocol: &[]u8,
    hash: &[]u8,
    query: &[]u8,
    pathname: &[]u8,
    auth: &[]u8,
    host: &[]u8,
    port: &[]u8,
    hostname: &[]u8,
    username: &[]u8,
    password: &[]u8,
    origin: &[]u8,
    href: &[]u8,
    fn deinit(_: auto);
    fn setField(_: auto, target: &mut &[]u8, val: &[]u8): !void;
    fn setOwned(_: auto, target: &mut &[]u8, owned: &[]u8);
    fn parse(allocator: std.mem.Allocator, address: &[]u8): !Url;
    fn parseWithBase(allocator: std.mem.Allocator, raw_address: &[]u8, base_opt: (&Url)?): !Url;
    fn rebuildAuth(_: auto): !void;
    fn rebuildOriginAndHref(_: auto): !void;
    fn set(_: auto, part: UrlPart, value: &[]u8, no_slashes: bool): !void;
    fn toString(allocator: std.mem.Allocator): !&[]u8;
    fn parseQuery(out: []FormPair): usize;
}

export fn parse(allocator: std.mem.Allocator, address: &[]u8): !Url;
export fn parseWithBase(allocator: std.mem.Allocator, address: &[]u8, base: &Url): !Url;
