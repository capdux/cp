// Source: crates.io/trust-dns-resolver@0.23.2 (src/hosts.rs)
// System `/etc/hosts` parser and static host lookup table supporting IPv4, IPv6,
// canonical names, aliases, reverse PTR mappings, comments, and whitespace handling.

import { exists, readFileSync } from "cap:fs";
import {
    Name,
    LowerName,
    Query,
    Record,
    RecordType,
    RData,
    PTR,
    toAsciiLower,
} from "trust-dns-proto";
import { ResolveErr } from "./error.cp";
import { Lookup, IpAddress, MAX_TTL, MAX_TTL_MS } from "./lookup.cp";

const std = @import("std");

import { ManagedVec } from "cap:col";

/// Default Unix hosts file path.
pub const DEFAULT_HOSTS_PATH: []const u8 = "/etc/hosts";

/// Per-hostname entry storing static `A` (IPv4) and `AAAA` (IPv6) lookup results.
pub struct HostsLookupEntry {
    key: LowerName = LowerName.root();
    a_lookup: Lookup? = null;
    aaaa_lookup: Lookup? = null;
    canonical: Name? = null;

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.a_lookup != null) {
            _.a_lookup.?.deinit(alloc);
            _.a_lookup = null;
        }
        if (_.aaaa_lookup != null) {
            _.aaaa_lookup.?.deinit(alloc);
            _.aaaa_lookup = null;
        }
    }

    pub fn clone(alloc: std.mem.Allocator): ResolveErr!HostsLookupEntry {
        let a_cloned: Lookup? = null;
        if (a := _.a_lookup) {
            a_cloned = a.clone(alloc)?;
        }
        let aaaa_cloned: Lookup? = null;
        if (aaaa := _.aaaa_lookup) {
            aaaa_cloned = aaaa.clone(alloc) catch {
                if (a_cloned != null) {
                    a_cloned.?.deinit(alloc);
                }
                return ResolveErr.OutOfMemory;
            };
        }
        return HostsLookupEntry {
            key: _.key,
            a_lookup: a_cloned,
            aaaa_lookup: aaaa_cloned,
            canonical: _.canonical,
        };
    }
}

/// Reverse IP -> canonical hostname mapping extracted from `/etc/hosts`.
pub struct HostsReverseEntry {
    ip: IpAddress = IpAddress.localhostV4();
    canonical: Name = Name.root();
}

/// In-memory representation of `/etc/hosts` for fast static host resolution.
pub struct Hosts {
    entries: std.ArrayListUnmanaged(HostsLookupEntry) = std.ArrayListUnmanaged(HostsLookupEntry).empty;
    reverse_entries: std.ArrayListUnmanaged(HostsReverseEntry) = std.ArrayListUnmanaged(HostsReverseEntry).empty;
    parsed_lines: usize = 0;
    skipped_lines: usize = 0;

    /// Construct an empty `Hosts` table.
    pub static fn init(): Hosts {
        return Hosts {};
    }

    /// Load the system hosts file (`/etc/hosts`), returning an empty `Hosts` if unreadable.
    pub static fn fromSystemFile(alloc: std.mem.Allocator): Hosts {
        return Hosts.fromFile(alloc, DEFAULT_HOSTS_PATH) catch Hosts.init();
    }

    /// Read and parse a hosts file at `path`.
    pub static fn fromFile(alloc: std.mem.Allocator, path: []const u8): ResolveErr!Hosts {
        if (!exists(path)) {
            return ResolveErr.Io;
        }
        const content = readFileSync(path);
        return Hosts.parseHostsConf(alloc, content);
    }

    /// Parse `/etc/hosts`-formatted text into a `Hosts` lookup table.
    /// Format: `<ip_addr> <canonical_hostname> [alias1 alias2 ...]`
    /// Comments start with `#` and extend to end-of-line; blank lines and single-token lines are skipped.
    pub static fn parseHostsConf(alloc: std.mem.Allocator, content: []const u8): ResolveErr!Hosts {
        let hosts = Hosts.init();
        hosts.readHostsConf(alloc, content) catch |e| {
            hosts.deinit(alloc);
            return e;
        };
        return hosts;
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        let i: usize = 0;
        while (i < _.entries.items.len) {
            _.entries.items[i].deinit(alloc);
            i += 1;
        }
        _.entries.deinit(alloc);
        _.reverse_entries.deinit(alloc);
    }

    pub fn clone(alloc: std.mem.Allocator): ResolveErr!Hosts {
        let out = Hosts.init();
        out.parsed_lines = _.parsed_lines;
        out.skipped_lines = _.skipped_lines;
        let i: usize = 0;
        while (i < _.entries.items.len) {
            let entry = _.entries.items[i].clone(alloc) catch {
                out.deinit(alloc);
                return ResolveErr.OutOfMemory;
            };
            out.entries.append(alloc, entry) catch {
                entry.deinit(alloc);
                out.deinit(alloc);
                return ResolveErr.OutOfMemory;
            };
            i += 1;
        }
        let j: usize = 0;
        while (j < _.reverse_entries.items.len) {
            out.reverse_entries.append(alloc, _.reverse_entries.items[j]) catch {
                out.deinit(alloc);
                return ResolveErr.OutOfMemory;
            };
            j += 1;
        }
        return out;
    }

    pub fn len(): usize {
        return _.entries.items.len;
    }

    pub fn isEmpty(): bool {
        return _.entries.items.len == 0;
    }

    pub fn reverseLen(): usize {
        return _.reverse_entries.items.len;
    }

    pub fn getParsedLines(): usize {
        return _.parsed_lines;
    }

    pub fn getSkippedLines(): usize {
        return _.skipped_lines;
    }

    /// Parse additional `/etc/hosts` lines into this `Hosts` table.
    pub fn readHostsConf(*_, alloc: std.mem.Allocator, content: []const u8): ResolveErr!void {
        let pos: usize = 0;
        while (pos < content.len) {
            // Find end of line.
            const line_start = pos;
            while (pos < content.len && content[pos] != '\n') {
                pos += 1;
            }
            let line_end = pos;
            if (pos < content.len && content[pos] == '\n') {
                pos += 1;
            }
            if (line_end > line_start && content[line_end - 1] == '\r') {
                line_end -= 1;
            }
            _.parseLine(alloc, content[line_start..line_end])?;
        }
    }

    fn parseLine(*_, alloc: std.mem.Allocator, raw_line: []const u8): ResolveErr!void {
        // Strip `#` comments.
        let end = raw_line.len;
        let i: usize = 0;
        while (i < raw_line.len) {
            if (raw_line[i] == '#') {
                end = i;
                break;
            }
            i += 1;
        }
        const trimmed = trimAsciiWhitespace(raw_line[0..end]);
        if (trimmed.len == 0) {
            return;
        }

        // Tokenize by ASCII whitespace.
        let tokens: [32][]const u8 = ["" ; 32];
        let tok_count: usize = 0;
        let cur: usize = 0;
        while (cur < trimmed.len && tok_count < 32) {
            while (cur < trimmed.len && isAsciiSpace(trimmed[cur])) {
                cur += 1;
            }
            if (cur >= trimmed.len) {
                break;
            }
            const t_start = cur;
            while (cur < trimmed.len && !isAsciiSpace(trimmed[cur])) {
                cur += 1;
            }
            tokens[tok_count] = trimmed[t_start..cur];
            tok_count += 1;
        }

        if (tok_count < 2) {
            _.skipped_lines += 1;
            return;
        }

        const ip_opt = IpAddress.parse(tokens[0]);
        if (ip_opt == null) {
            _.skipped_lines += 1;
            return;
        }
        const ip = ip_opt.?;

        let canonical_opt: Name? = null;
        let any_valid = false;

        let t: usize = 1;
        while (t < tok_count) {
            let lower_buf: [256]u8 = [0; 256];
            const raw_host = tokens[t];
            if (raw_host.len == 0 || raw_host.len > 255) {
                t += 1;
                continue;
            }
            let k: usize = 0;
            while (k < raw_host.len) {
                lower_buf[k] = toAsciiLower(raw_host[k]);
                k += 1;
            }
            if (parsed_name := Name.fromStr(lower_buf[0..raw_host.len]) catch null) {
                if (canonical_opt == null) {
                    canonical_opt = parsed_name;
                }
                _.insertIpWithCanonical(alloc, parsed_name, ip, canonical_opt)?;
                any_valid = true;
            }
            t += 1;
        }

        if (any_valid) {
            _.parsed_lines += 1;
            if (canon := canonical_opt) {
                _.insertReverse(alloc, ip, canon)?;
            }
        } else {
            _.skipped_lines += 1;
        }
    }

    fn findEntryIndex(key: LowerName): usize? {
        let i: usize = 0;
        while (i < _.entries.items.len) {
            if (_.entries.items[i].key.equals(key)) {
                return i;
            }
            i += 1;
        }
        return null;
    }

    fn insertReverse(*_, alloc: std.mem.Allocator, ip: IpAddress, canonical: Name): ResolveErr!void {
        // Avoid duplicating identical (ip, canonical) reverse mappings.
        let i: usize = 0;
        while (i < _.reverse_entries.items.len) {
            if (_.reverse_entries.items[i].ip.equals(ip)
                && _.reverse_entries.items[i].canonical.eqIgnoreCase(canonical))
            {
                return;
            }
            i += 1;
        }
        _.reverse_entries.append(alloc, HostsReverseEntry {
            ip: ip,
            canonical: canonical,
        }) catch {
            return ResolveErr.OutOfMemory;
        };
    }

    /// Insert a single IP address for `name` (supporting both IPv4 `A` and IPv6 `AAAA`).
    pub fn insertIp(*_, alloc: std.mem.Allocator, name: Name, ip: IpAddress): ResolveErr!void {
        return _.insertIpWithCanonical(alloc, name, ip, name);
    }

    fn insertIpWithCanonical(
        *_,
        alloc: std.mem.Allocator,
        name: Name,
        ip: IpAddress,
        canonical: Name?,
    ): ResolveErr!void {
        const rdata = ip.toRData();
        const rtype = ip.toRecordType();
        const query = Query.query(name, rtype);
        let lookup = Lookup.fromRdata(alloc, query, rdata, 0)?;
        defer lookup.deinit(alloc);
        _.insertWithCanonical(alloc, name, rtype, &lookup, canonical)?;
    }

    /// Insert (or append to) a static `Lookup` for `(name, record_type)` where `record_type` is `A` or `AAAA`.
    pub fn insert(
        *_,
        alloc: std.mem.Allocator,
        name: Name,
        record_type: RecordType,
        lookup: *const Lookup,
    ): ResolveErr!void {
        return _.insertWithCanonical(alloc, name, record_type, lookup, null);
    }

    fn insertWithCanonical(
        *_,
        alloc: std.mem.Allocator,
        name: Name,
        record_type: RecordType,
        lookup: *const Lookup,
        canonical: Name?,
    ): ResolveErr!void {
        const is_a = record_type.equals(RecordType.A);
        const is_aaaa = record_type.equals(RecordType.AAAA);
        if (!is_a && !is_aaaa) {
            return ResolveErr.UnsupportedRecordType;
        }

        // Normalize lookup key without trailing dot distinction (store both FQDN-normalized form).
        let normalized = name;
        normalized.setFqdn(false);
        const key = LowerName.from(normalized);

        let idx: usize = 0;
        if (existing_idx := _.findEntryIndex(key)) {
            idx = existing_idx;
        } else {
            idx = _.entries.items.len;
            _.entries.append(alloc, HostsLookupEntry {
                key: key,
                a_lookup: null,
                aaaa_lookup: null,
                canonical: canonical,
            }) catch {
                return ResolveErr.OutOfMemory;
            };
        }

        if (_.entries.items[idx].canonical == null && canonical != null) {
            _.entries.items[idx].canonical = canonical;
        }

        if (is_a) {
            if (_.entries.items[idx].a_lookup != null) {
                const merged = _.entries.items[idx].a_lookup.?.append(alloc, lookup)?;
                _.entries.items[idx].a_lookup.?.deinit(alloc);
                _.entries.items[idx].a_lookup = merged;
            } else {
                _.entries.items[idx].a_lookup = lookup.clone(alloc)?;
            }
        } else {
            if (_.entries.items[idx].aaaa_lookup != null) {
                const merged = _.entries.items[idx].aaaa_lookup.?.append(alloc, lookup)?;
                _.entries.items[idx].aaaa_lookup.?.deinit(alloc);
                _.entries.items[idx].aaaa_lookup = merged;
            } else {
                _.entries.items[idx].aaaa_lookup = lookup.clone(alloc)?;
            }
        }
    }

    /// Look up static host records matching `query` (`A`, `AAAA`, or reverse `PTR`).
    pub fn lookupStaticHost(alloc: std.mem.Allocator, query: Query): ResolveErr!Lookup? {
        if (_.entries.items.len == 0 && _.reverse_entries.items.len == 0) {
            return null;
        }

        const qtype = query.getQueryType();
        if (qtype.equals(RecordType.PTR)) {
            return _.lookupReverseQuery(alloc, query);
        }

        let normalized = query.getName();
        normalized.setFqdn(false);
        const key = LowerName.from(normalized);

        if (idx := _.findEntryIndex(key)) {
            if (qtype.equals(RecordType.A)) {
                if (a := _.entries.items[idx].a_lookup) {
                    return a.clone(alloc)?;
                }
                return null;
            }
            if (qtype.equals(RecordType.AAAA)) {
                if (aaaa := _.entries.items[idx].aaaa_lookup) {
                    return aaaa.clone(alloc)?;
                }
                return null;
            }
        }
        return null;
    }

    fn lookupReverseQuery(alloc: std.mem.Allocator, query: Query): ResolveErr!Lookup? {
        const qname = query.getName();
        let recs = ManagedVec<Record>.init(alloc);
        let i: usize = 0;
        while (i < _.reverse_entries.items.len) {
            const rev_name = _.reverse_entries.items[i].ip.toReverseName();
            if (rev_name.eqIgnoreCase(qname)) {
                const ptr_rdata = RData { PTR: PTR.init(_.reverse_entries.items[i].canonical) };
                const rec = Record.fromRdata(qname, MAX_TTL, ptr_rdata);
                recs.push(rec) catch {
                    recs.deinit();
                    return ResolveErr.OutOfMemory;
                };
            }
            i += 1;
        }
        if (recs.items.len == 0) {
            recs.deinit();
            return null;
        }
        return Lookup.fromOwnedRecords(query, recs, MAX_TTL_MS);
    }

    /// Look up the canonical hostname associated with `alias_name`, if present.
    pub fn canonicalName(alias_name: Name): Name? {
        let normalized = alias_name;
        normalized.setFqdn(false);
        const key = LowerName.from(normalized);
        if (idx := _.findEntryIndex(key)) {
            return _.entries.items[idx].canonical;
        }
        return null;
    }

    /// Check whether `name` has any static A or AAAA entry in this `Hosts` table.
    pub fn contains(name: Name): bool {
        let normalized = name;
        normalized.setFqdn(false);
        const key = LowerName.from(normalized);
        return _.findEntryIndex(key) != null;
    }
}

fn isAsciiSpace(b: u8): bool {
    return b == ' ' || b == '\t' || b == '\r' || b == '\n' || b == 0x0b || b == 0x0c;
}

fn trimAsciiWhitespace(s: []const u8): []const u8 {
    let start: usize = 0;
    while (start < s.len && isAsciiSpace(s[start])) {
        start += 1;
    }
    let end: usize = s.len;
    while (end > start && isAsciiSpace(s[end - 1])) {
        end -= 1;
    }
    return s[start..end];
}
