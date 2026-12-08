// Type definitions for CP

import { isDigit, strEq, eqIgnoreCase, startsWith, endsWith, findByte } from "cap:ascii";
import { NameMatcher, CompileOptions, CompiledFunction, compile } from "../../degenerator/src/index.cp";
export fn isGMT(v: string): bool;
export class PacDateTime {
    year: i32,
    month: u8,
    day: u8,
    weekday: u8,
    hour: u8,
    minute: u8,
    second: u8,
    fn fromUnixSeconds(epoch_secs: i64): PacDateTime;
    fn now(): PacDateTime;
}

export fn valueInRange(start: i64, value: i64, finish: i64): bool;
export fn dnsDomainIs(host: string, domain: string): bool;
export fn dnsDomainLevels(host: string): usize;
export fn isPlainHostName(host: string): bool;
export fn localHostOrDomainIs(host: string, hostdom: string): bool;
export fn shExpMatch(str: string, shexp: string): bool;
export fn parseIpv4(addr: string): u32?;
export fn normalizeFamily(family: string): string;
export fn isLoopback(addr: string): bool;
export fn loopback(family: string): !string;
export fn myIpAddress(): string;
export class Netmask {
    network: u32,
    mask: u32,
    fn parse(pattern: string, mask_str: string): Netmask?;
    fn contains(ip_str: string): bool;
}

export class DnsEntry {
    host: string,
    ip: string,
}

export class DnsTable {
    entries: &[]DnsEntry,
    fn empty(): DnsTable;
    fn lookup(host: string): string?;
}

export fn dnsResolve(host: string, table: DnsTable): string?;
export fn isResolvable(host: string, table: DnsTable): bool;
export fn isInNet(host: string, pattern: string, mask: string, table: DnsTable): bool;
export fn weekdayIndex(name: string): i32;
export fn monthIndex(name: string): i32;
export fn weekdayRange(wd1: string, wd2: string?, gmt_opt: string?, dt: PacDateTime): bool;
export fn secondsElapsedToday(hh: i64, mm: i64, ss: i64): i64;
export fn timeRange(args: &[]i32, dt: PacDateTime): bool;
export enum DateArgKind {
    Day,
    Month,
    Year,
    Gmt
}

export class DateArg {
    kind: DateArgKind,
    value: i32,
    fn day(d: i32): DateArg;
    fn month(name: string): DateArg;
    fn year(y: i32): DateArg;
    fn gmt(): DateArg;
}

export fn packDateKey(y: i32, m: i32, d: i32): i64;
export fn dateRange(raw_args: &[]DateArg, dt: PacDateTime): bool;
export fn extractHostFromUrl(url: string): !string;
export class PacResolverOptions {
    filename: string,
    extra_async_names: &[]NameMatcher,
    dns_table: DnsTable,
}

export class PacResolver {
    compiled: CompiledFunction,
    dns_table: DnsTable,
    fn toString(): string;
    fn resolveHost(url: string, host_override: string?): !string;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export fn createPacResolver(alloc: std.mem.Allocator, script: string, opts: PacResolverOptions): !PacResolver;
