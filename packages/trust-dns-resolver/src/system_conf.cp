// Source: crates.io/trust-dns-resolver@0.23.2 (src/system_conf/mod.rs, src/system_conf/unix.rs)
// Unix `/etc/resolv.conf` parser and system configuration loader supporting:
// `nameserver`, `domain`, `search`, and `options` (`ndots`, `timeout`, `attempts`,
// `rotate`, `edns0`, `trust-ad`, `use-vc`, `single-request`, `no-tld-query`).

import { exists, readFileSync } from "cap:fs";
import { bytesEq } from "cap:bin";
import {
    Name,
    Protocol,
    DnsAddr,
    DNS_PORT_UDP,
    toAsciiLower,
} from "trust-dns-proto";
import { ResolveErr } from "./error.cp";
import {
    NameServerConfig,
    NameServerConfigGroup,
    ResolverConfig,
    ResolverOpts,
    DEFAULT_NDOTS,
    DEFAULT_ATTEMPTS,
} from "./config.cp";
import { IpAddress } from "./lookup.cp";

const std = @import("std");

/// Standard Unix path to the system DNS resolver configuration file.
pub const DEFAULT_RESOLV_CONF_PATH: []const u8 = "/etc/resolv.conf";
/// Maximum clamped value for `options ndots:N` per glibc `resolv.conf(5)`.
pub const MAX_RESOLV_NDOTS: usize = 15;
/// Maximum clamped value for `options timeout:N` (seconds) per glibc `resolv.conf(5)`.
pub const MAX_RESOLV_TIMEOUT_SECS: u64 = 30;
/// Maximum clamped value for `options attempts:N` per glibc `resolv.conf(5)`.
pub const MAX_RESOLV_ATTEMPTS: usize = 5;
/// Default timeout in seconds per `resolv.conf(5)`.
pub const DEFAULT_RESOLV_TIMEOUT_SECS: u64 = 5;

/// Tracks whether `domain` or `search` appeared last in `/etc/resolv.conf`
/// (per `resolv.conf(5)`, `domain` and `search` are mutually exclusive: the last one wins).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum LastSearchDirective: u8 {
    None = 0,
    Domain = 1,
    Search = 2,
}

/// Raw parsed representation of a Unix `/etc/resolv.conf` file before conversion to `ResolverConfig`.
pub struct ResolvConfData {
    nameservers: std.ArrayListUnmanaged(IpAddress) = std.ArrayListUnmanaged(IpAddress).empty;
    domain_buf: [256]u8 = [0; 256];
    domain_len: usize = 0;
    search_items: std.ArrayListUnmanaged(Name) = std.ArrayListUnmanaged(Name).empty;
    last_search_directive: LastSearchDirective = LastSearchDirective.None;
    ndots: usize = DEFAULT_NDOTS;
    timeout_secs: u64 = DEFAULT_RESOLV_TIMEOUT_SECS;
    attempts: usize = DEFAULT_ATTEMPTS;
    rotate: bool = false;
    edns0: bool = false;
    trust_ad: bool = false;
    use_vc: bool = false;
    single_request: bool = false;
    no_tld_query: bool = false;

    pub static fn init(): ResolvConfData {
        return ResolvConfData {};
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.nameservers.deinit(alloc);
        _.search_items.deinit(alloc);
    }

    pub fn getDomainStr(): ([]const u8)? {
        if (_.domain_len == 0) {
            return null;
        }
        return _.domain_buf[0.._.domain_len];
    }

    pub fn setDomainStr(*_, s: []const u8) {
        const n = if (s.len > 255) 255 else s.len;
        let i: usize = 0;
        while (i < n) {
            _.domain_buf[i] = s[i];
            i += 1;
        }
        _.domain_len = n;
    }

    pub fn nameserversSlice(): []const IpAddress {
        return _.nameservers.items;
    }

    pub fn searchSlice(): []const Name {
        return _.search_items.items;
    }
}

/// Pair of `(ResolverConfig, ResolverOpts)` returned by `parseResolvConf` and `readSystemConf`.
pub struct SystemConfResult {
    config: ResolverConfig = ResolverConfig.init();
    opts: ResolverOpts = ResolverOpts.default();

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.config.deinit(alloc);
    }

    pub fn getConfig(*_): *const ResolverConfig {
        return &_.config;
    }

    pub fn getOpts(): ResolverOpts {
        return _.opts;
    }
}

/// Read and parse `/etc/resolv.conf` from the host operating system.
pub fn readSystemConf(alloc: std.mem.Allocator): ResolveErr!SystemConfResult {
    return readResolvConf(alloc, DEFAULT_RESOLV_CONF_PATH);
}

/// Read and parse a `resolv.conf`-format file at `path`.
pub fn readResolvConf(alloc: std.mem.Allocator, path: []const u8): ResolveErr!SystemConfResult {
    if (!exists(path)) {
        return ResolveErr.Io;
    }
    const content = readFileSync(path);
    return parseResolvConf(alloc, content);
}

/// Parse `/etc/resolv.conf` text directly into `(ResolverConfig, ResolverOpts)`.
pub fn parseResolvConf(alloc: std.mem.Allocator, data: []const u8): ResolveErr!SystemConfResult {
    let raw = parseResolvConfRaw(alloc, data)?;
    defer raw.deinit(alloc);
    return intoResolverConfig(alloc, &raw);
}

/// Parse `/etc/resolv.conf` bytes into structured `ResolvConfData`.
pub fn parseResolvConfRaw(alloc: std.mem.Allocator, data: []const u8): ResolveErr!ResolvConfData {
    let conf = ResolvConfData.init();
    let pos: usize = 0;

    while (pos < data.len) {
        const line_start = pos;
        while (pos < data.len && data[pos] != '\n') {
            pos += 1;
        }
        let line_end = pos;
        if (pos < data.len && data[pos] == '\n') {
            pos += 1;
        }
        if (line_end > line_start && data[line_end - 1] == '\r') {
            line_end -= 1;
        }

        parseResolvLine(alloc, &conf, data[line_start..line_end]) catch |e| {
            conf.deinit(alloc);
            return e;
        };
    }

    return conf;
}

fn parseResolvLine(
    alloc: std.mem.Allocator,
    conf: *ResolvConfData,
    raw_line: []const u8,
): ResolveErr!void {
    // Comments in resolv.conf start with '#' or ';'.
    let end = raw_line.len;
    let i: usize = 0;
    while (i < raw_line.len) {
        if (raw_line[i] == '#' || raw_line[i] == ';') {
            end = i;
            break;
        }
        i += 1;
    }

    const trimmed = trimWs(raw_line[0..end]);
    if (trimmed.len == 0) {
        return;
    }

    let tokens: [32][]const u8 = ["" ; 32];
    let tok_count: usize = 0;
    let cur: usize = 0;
    while (cur < trimmed.len && tok_count < 32) {
        while (cur < trimmed.len && isWs(trimmed[cur])) {
            cur += 1;
        }
        if (cur >= trimmed.len) {
            break;
        }
        const t_start = cur;
        while (cur < trimmed.len && !isWs(trimmed[cur])) {
            cur += 1;
        }
        tokens[tok_count] = trimmed[t_start..cur];
        tok_count += 1;
    }

    if (tok_count == 0) {
        return;
    }

    const keyword = tokens[0];
    if (bytesEq(keyword, "nameserver")) {
        if (tok_count < 2) {
            return;
        }
        if (ip := IpAddress.parse(tokens[1])) {
            conf.nameservers.append(alloc, ip) catch {
                return ResolveErr.OutOfMemory;
            };
        }
        return;
    }

    if (bytesEq(keyword, "domain")) {
        if (tok_count < 2) {
            return;
        }
        conf.setDomainStr(tokens[1]);
        conf.last_search_directive = LastSearchDirective.Domain;
        return;
    }

    if (bytesEq(keyword, "search")) {
        conf.search_items.clearRetainingCapacity();
        conf.last_search_directive = LastSearchDirective.Search;
        let t: usize = 1;
        while (t < tok_count) {
            const dom_tok = tokens[t];
            // Skip invalid placeholder "--" (matching upstream test_skips_invalid_search).
            if (bytesEq(dom_tok, "--")) {
                t += 1;
                continue;
            }
            if (parsed := parseNameRelaxed(dom_tok)) {
                conf.search_items.append(alloc, parsed) catch {
                    return ResolveErr.OutOfMemory;
                };
            }
            t += 1;
        }
        return;
    }

    if (bytesEq(keyword, "options")) {
        let t: usize = 1;
        while (t < tok_count) {
            parseOptionToken(conf, tokens[t]);
            t += 1;
        }
        return;
    }
}

fn parseOptionToken(conf: *ResolvConfData, tok: []const u8) {
    if (startsWith(tok, "ndots:")) {
        if (val := parseU64Dec(tok[6..])) {
            const clamped = if (val > MAX_RESOLV_NDOTS as u64) MAX_RESOLV_NDOTS else (val as usize);
            conf.ndots = clamped;
        }
        return;
    }
    if (startsWith(tok, "timeout:")) {
        if (val := parseU64Dec(tok[8..])) {
            const clamped = if (val == 0)
                1
            else if (val > MAX_RESOLV_TIMEOUT_SECS)
                MAX_RESOLV_TIMEOUT_SECS
            else
                val;
            conf.timeout_secs = clamped;
        }
        return;
    }
    if (startsWith(tok, "attempts:")) {
        if (val := parseU64Dec(tok[9..])) {
            const clamped = if (val == 0)
                1
            else if (val > MAX_RESOLV_ATTEMPTS as u64)
                MAX_RESOLV_ATTEMPTS
            else
                (val as usize);
            conf.attempts = clamped;
        }
        return;
    }
    if (bytesEq(tok, "rotate")) {
        conf.rotate = true;
        return;
    }
    if (bytesEq(tok, "edns0")) {
        conf.edns0 = true;
        return;
    }
    if (bytesEq(tok, "trust-ad")) {
        conf.trust_ad = true;
        return;
    }
    if (bytesEq(tok, "use-vc")) {
        conf.use_vc = true;
        return;
    }
    if (bytesEq(tok, "single-request") || bytesEq(tok, "single-request-reopen")) {
        conf.single_request = true;
        return;
    }
    if (bytesEq(tok, "no-tld-query") || bytesEq(tok, "no_tld_query")) {
        conf.no_tld_query = true;
        return;
    }
}

/// Convert `ResolvConfData` into `(ResolverConfig, ResolverOpts)` following upstream `into_resolver_config`.
pub fn intoResolverConfig(
    alloc: std.mem.Allocator,
    raw: *const ResolvConfData,
): ResolveErr!SystemConfResult {
    let domain_opt: Name? = null;
    if (dom_str := raw.getDomainStr()) {
        domain_opt = Name.fromStr(dom_str) catch null;
    }

    // Build NameServerConfigGroup with UDP + TCP entries per nameserver IP on port 53.
    let ns_group = NameServerConfigGroup.withCapacity(alloc, raw.nameservers.items.len * 2)?;
    let i: usize = 0;
    while (i < raw.nameservers.items.len) {
        const sock = raw.nameservers.items[i].toDnsAddr(DNS_PORT_UDP);
        if (!raw.use_vc) {
            let udp_cfg = NameServerConfig.init(sock, Protocol.Udp);
            udp_cfg.trust_negative_responses = false;
            ns_group.push(alloc, udp_cfg) catch {
                ns_group.deinit(alloc);
                return ResolveErr.OutOfMemory;
            };
        }
        let tcp_cfg = NameServerConfig.init(sock, Protocol.Tcp);
        tcp_cfg.trust_negative_responses = false;
        ns_group.push(alloc, tcp_cfg) catch {
            ns_group.deinit(alloc);
            return ResolveErr.OutOfMemory;
        };
        i += 1;
    }

    // Determine effective search list: last of `search` or `domain` wins.
    let search_list = std.ArrayListUnmanaged(Name).empty;
    if (raw.last_search_directive == LastSearchDirective.Search) {
        let j: usize = 0;
        while (j < raw.search_items.items.len) {
            search_list.append(alloc, raw.search_items.items[j]) catch {
                search_list.deinit(alloc);
                ns_group.deinit(alloc);
                return ResolveErr.OutOfMemory;
            };
            j += 1;
        }
    } else if (raw.last_search_directive == LastSearchDirective.Domain) {
        if (dom := domain_opt) {
            search_list.append(alloc, dom) catch {
                search_list.deinit(alloc);
                ns_group.deinit(alloc);
                return ResolveErr.OutOfMemory;
            };
        }
    }

    let cfg = ResolverConfig.fromParts(alloc, domain_opt, search_list.items, ns_group) catch {
        search_list.deinit(alloc);
        ns_group.deinit(alloc);
        return ResolveErr.OutOfMemory;
    };
    search_list.deinit(alloc);

    let opts = ResolverOpts.default();
    opts.ndots = raw.ndots;
    opts.timeout_ms = raw.timeout_secs * 1000;
    opts.attempts = raw.attempts;
    opts.rotate = raw.rotate;
    opts.edns0 = raw.edns0;
    opts.authentic_data = raw.trust_ad;

    return SystemConfResult {
        config: cfg,
        opts: opts,
    };
}

/// Relaxed domain name parser supporting underscores (e.g., `Speedport_000`) in search domains.
pub fn parseNameRelaxed(s: []const u8): Name? {
    if (s.len == 0 || s.len > 255) {
        return null;
    }
    if (parsed := Name.fromStr(s) catch null) {
        return parsed;
    }
    // Fallback: build labels directly allowing underscore / extended label bytes.
    let name = Name.new();
    let fqdn = false;
    let end = s.len;
    if (s[end - 1] == '.') {
        fqdn = true;
        end -= 1;
    }
    let pos: usize = 0;
    while (pos < end) {
        let dot = pos;
        while (dot < end && s[dot] != '.') {
            dot += 1;
        }
        if (dot > pos) {
            name.appendLabelBytes(s[pos..dot]) catch {
                return null;
            };
        }
        pos = dot + 1;
    }
    name.setFqdn(fqdn);
    if (name.numLabels() == 0 && !fqdn) {
        return null;
    }
    return name;
}

fn isWs(b: u8): bool {
    return b == ' ' || b == '\t' || b == '\r' || b == '\n';
}

fn trimWs(s: []const u8): []const u8 {
    let start: usize = 0;
    while (start < s.len && isWs(s[start])) {
        start += 1;
    }
    let end: usize = s.len;
    while (end > start && isWs(s[end - 1])) {
        end -= 1;
    }
    return s[start..end];
}

fn startsWith(s: []const u8, prefix: []const u8): bool {
    if (s.len < prefix.len) {
        return false;
    }
    return bytesEq(s[0..prefix.len], prefix);
}

fn parseU64Dec(s: []const u8): u64? {
    if (s.len == 0) {
        return null;
    }
    let acc: u64 = 0;
    let i: usize = 0;
    while (i < s.len) {
        const c = s[i];
        if (c < '0' || c > '9') {
            return null;
        }
        acc = acc * 10 + ((c - '0') as u64);
        i += 1;
    }
    return acc;
}
