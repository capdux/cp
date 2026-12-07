// Type definitions for CP

import { UrlPatternErr } from "./error.cp";
import { PatternOptions, identityEncode } from "./parser.cp";
import { ParsedUrl, parseUrlString, canonicalizeProtocol, canonicalizeUsername, canonicalizePassword, canonicalizeHostname, canonicalizePort, canonicalizePathname, canonicalizeOpaquePathname, canonicalizeSearch, canonicalizeHash } from "./quirks.cp";
import { UrlPatternInit, parseConstructorString } from "./constructor_parser.cp";
import { ProcessType, processUrlPatternInit } from "./canonicalize.cp";
import { Component } from "./component.cp";
export class UrlPatternOptions {
    ignore_case: bool,
    fn defaultOpts(): UrlPatternOptions;
}

export class GroupEntry {
    name: []u8,
    value: ([]u8)?,
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export class UrlPatternComponentResult {
    input: []u8,
    groups: []GroupEntry,
    fn getGroup(name: &[]u8): (&[]u8)?;
    fn hasGroup(name: &[]u8): bool;
    fn groupCount(): usize;
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export class UrlPatternResult {
    protocol: UrlPatternComponentResult,
    username: UrlPatternComponentResult,
    password: UrlPatternComponentResult,
    hostname: UrlPatternComponentResult,
    port: UrlPatternComponentResult,
    pathname: UrlPatternComponentResult,
    search: UrlPatternComponentResult,
    hash: UrlPatternComponentResult,
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export fn buildComponentResult(allocator: std.mem.Allocator, comp: Component, input: &[]u8): !UrlPatternComponentResult?;
export class UrlPattern {
    protocol_comp: Component,
    username_comp: Component,
    password_comp: Component,
    hostname_comp: Component,
    port_comp: Component,
    pathname_comp: Component,
    search_comp: Component,
    hash_comp: Component,
    fn fromString(allocator: std.mem.Allocator, input: &[]u8, base_url: (&[]u8)?, options: UrlPatternOptions): !UrlPattern;
    fn fromInit(allocator: std.mem.Allocator, init: UrlPatternInit, options: UrlPatternOptions): !UrlPattern;
    fn protocol(): &[]u8;
    fn username(): &[]u8;
    fn password(): &[]u8;
    fn hostname(): &[]u8;
    fn port(): &[]u8;
    fn pathname(): &[]u8;
    fn search(): &[]u8;
    fn hash(): &[]u8;
    fn hasRegExpGroups(): bool;
    fn execComponents(allocator: std.mem.Allocator, proto: &[]u8, user: &[]u8, pass: &[]u8, host: &[]u8, port_s: &[]u8, path: &[]u8, srch: &[]u8, hsh: &[]u8): !UrlPatternResult?;
    fn execUrl(allocator: std.mem.Allocator, url_str: &[]u8, base_url: (&[]u8)?): !UrlPatternResult?;
    fn execInit(allocator: std.mem.Allocator, init: UrlPatternInit): !UrlPatternResult?;
    fn testUrl(allocator: std.mem.Allocator, url_str: &[]u8, base_url: (&[]u8)?): !bool;
    fn testInit(allocator: std.mem.Allocator, init: UrlPatternInit): !bool;
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

