// Source: crates.io/trust-dns-proto@0.23.2 (src/serialize/txt/zone.rs, mod.rs)
// RFC 1035 §5 Master Zone File Parser, ParsedZone container, ZoneValidator, and BIND ZoneSerializer.

import { ProtoErr, ParseError, ParseErrorKind, fmtU64Into, fmtStrInto } from "./error.cp";
import { Name } from "./rr_domain.cp";
import { DNSClass, RecordType, RrKey } from "./rr_types.cp";
import { RData } from "./rr_record_data.cp";
import { Record, RecordSet, RrsetMap } from "./rr_resource.cp";
import {
    Lexer,
    Token,
    TokenKind,
    TokenStream,
    parseTtlDuration,
} from "./serialize_txt_lexer.cp";
import { parseRData } from "./serialize_txt_rdata.cp";

const std = @import("std");

import { OwnedBytes, ManagedVec } from "cap:col";

/// Result of parsing a DNS master zone file.
pub struct ParsedZone {
    origin: Name = Name.root();
    default_ttl: u32? = null;
    records: RrsetMap = RrsetMap.empty();

    pub static fn init(origin: Name): ParsedZone {
        return ParsedZone {
            origin: origin,
            default_ttl: null,
            records: RrsetMap.empty(),
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.records.deinit(alloc);
    }

    pub fn getOrigin(): Name { return _.origin; }
    pub fn getDefaultTtl(): u32? { return _.default_ttl; }
    pub fn rrsetCount(): usize { return _.records.len(); }
    pub fn totalRecordCount(): usize { return _.records.totalRecordCount(); }

    pub fn getRrset(*_, name: Name, rt: RecordType): (*const RecordSet)? {
        return _.records.getByNameAndType(name, rt);
    }

    pub fn getSoa(*_): (*const RecordSet)? {
        return _.records.getByNameAndType(_.origin, RecordType.SOA);
    }
}

/// Diagnostic summary returned by `ZoneValidator`.
@[Copy, Clone, Debug]
pub struct ZoneValidationReport {
    has_soa: bool = false;
    has_ns: bool = false;
    cname_conflict_count: usize = 0;
    out_of_bailiwick_count: usize = 0;
    total_rrsets: usize = 0;
    total_records: usize = 0;

    pub fn isValid(): bool {
        return _.has_soa && _.cname_conflict_count == 0;
    }
}

/// RFC 1035 §5 Master Zone File Parser supporting `$ORIGIN`, `$TTL`, `@`, owner inheritance,
/// flexible `[TTL] [CLASS]` / `[CLASS] [TTL]` ordering, and multiline `(...)` records.
pub struct ZoneParser {
    origin: Name? = null;
    default_ttl: u32? = null;
    current_owner: Name? = null;
    current_class: DNSClass = DNSClass.IN;
    serial: u32 = 0;
    last_error: ParseError? = null;

    pub static fn init(origin: Name?): ZoneParser {
        return ZoneParser {
            origin: origin,
            default_ttl: null,
            current_owner: origin,
            current_class: DNSClass.IN,
            serial: 0,
            last_error: null,
        };
    }

    pub fn withDefaultTtl(*_, ttl: u32) {
        _.default_ttl = ttl;
    }

    pub fn getLastError(): ParseError? {
        return _.last_error;
    }

    fn fail(*_, kind: ParseErrorKind, line: usize, col: usize, msg: []const u8): ProtoErr {
        _.last_error = ParseError.withMessage(kind, line, col, msg);
        return _.last_error.?.toProtoErr();
    }

    /// Parse a complete BIND master zone text into a `ParsedZone`.
    pub fn parse(*_, alloc: std.mem.Allocator, zone_text: []const u8): ProtoErr!ParsedZone {
        let lexer = Lexer.init(zone_text);
        let stream = lexer.tokenizeAll(alloc) catch |e| {
            if (lerr := lexer.getLastError()) {
                _.last_error = ParseError.fromLexer(lerr);
            }
            return e;
        };
        defer stream.deinit(alloc);

        let result = ParsedZone.init(_.origin ?? Name.root());
        errdefer result.deinit(alloc);

        while (true) {
            stream.skipEols();
            const tok_opt = stream.peek();
            if (tok_opt == null) { break; }
            const tok = tok_opt.?;
            if (tok.kind == TokenKind.Eof) { break; }

            if (tok.kind == TokenKind.Origin) {
                * = stream.next();
                const toks = stream.tokensSlice();
                const start_i = stream.cursor;
                while (stream.cursor < toks.len && toks[stream.cursor].kind != TokenKind.Eol && toks[stream.cursor].kind != TokenKind.Eof) { stream.cursor += 1; }
                const end_i = stream.cursor;
                if (stream.cursor < toks.len && toks[stream.cursor].kind == TokenKind.Eol) { stream.cursor += 1; }
                if (end_i - start_i != 1) {
                    return _.fail(ParseErrorKind.InvalidDirective, tok.line, tok.col, "$ORIGIN requires exactly one domain name");
                }
                const arg_tok = toks[start_i];
                const new_origin = Name.parse(arg_tok.asStr(), _.origin) catch {
                    return _.fail(ParseErrorKind.ParseName, arg_tok.line, arg_tok.col, "invalid $ORIGIN domain name");
                };
                _.origin = new_origin;
                if (result.records.isEmpty()) {
                    result.origin = new_origin;
                }
                continue;
            }

            if (tok.kind == TokenKind.Ttl) {
                * = stream.next();
                const toks = stream.tokensSlice();
                const start_i = stream.cursor;
                while (stream.cursor < toks.len && toks[stream.cursor].kind != TokenKind.Eol && toks[stream.cursor].kind != TokenKind.Eof) { stream.cursor += 1; }
                const end_i = stream.cursor;
                if (stream.cursor < toks.len && toks[stream.cursor].kind == TokenKind.Eol) { stream.cursor += 1; }
                if (end_i - start_i != 1) {
                    return _.fail(ParseErrorKind.InvalidDirective, tok.line, tok.col, "$TTL requires exactly one duration");
                }
                const arg_tok = toks[start_i];
                const new_ttl = parseTtlDuration(arg_tok.asStr()) catch {
                    return _.fail(ParseErrorKind.InvalidTtl, arg_tok.line, arg_tok.col, "invalid $TTL duration");
                };
                _.default_ttl = new_ttl;
                result.default_ttl = new_ttl;
                continue;
            }

            if (tok.kind == TokenKind.Include) {
                * = stream.next();
                * = stream.consumeLineRest();
                // $INCLUDE file resolution is external to in-memory parser; skip gracefully or error if strict.
                continue;
            }

            // Parse a Resource Record line
            let rec = _.parseRecordLine(alloc, *stream)?;
            defer rec.deinit(alloc);

            // Capture SOA serial & default TTL fallback per RFC 1035 / RFC 2308
            if (rec.getRecordType().isSoa()) {
                if (rd := rec.data()) {
                    if (soa := rd.asSoa()) {
                        _.serial = soa.getSerial();
                        if (_.default_ttl == null) {
                            _.default_ttl = soa.getMinimum();
                            result.default_ttl = soa.getMinimum();
                        }
                    }
                }
                if (_.origin == null) {
                    _.origin = rec.getName();
                    result.origin = rec.getName();
                }
            }

            * = result.records.insertRecord(alloc, rec, _.serial)?;
        }

        if (orig := _.origin) {
            if (result.origin.isRoot() && !orig.isRoot()) {
                result.origin = orig;
            }
        }
        return result;
    }

    /// Parse a single resource record line from `stream`.
    fn parseRecordLine(*_, alloc: std.mem.Allocator, stream: *TokenStream): ProtoErr!Record {
        const line_toks = stream.consumeLineRest();
        if (line_toks.len == 0) {
            return _.fail(ParseErrorKind.MissingToken, 1, 1, "empty record line");
        }

        let idx: usize = 0;
        let owner: Name = Name.root();

        if (line_toks[0].kind == TokenKind.Blank) {
            owner = _.current_owner ?? return _.fail(
                ParseErrorKind.MissingOrigin,
                line_toks[0].line,
                line_toks[0].col,
                "leading whitespace without prior owner name",
            );
            idx = 1;
        } else {
            const owner_tok = line_toks[0];
            owner = Name.parse(owner_tok.asStr(), _.origin) catch {
                return _.fail(ParseErrorKind.ParseName, owner_tok.line, owner_tok.col, "invalid owner domain name");
            };
            _.current_owner = owner;
            idx = 1;
        }

        let rec_ttl: u32? = null;
        let rec_class: DNSClass? = null;
        let rec_type: RecordType? = null;

        // Parse optional [TTL] and [CLASS] in either order, followed by mandatory TYPE
        while (idx < line_toks.len) {
            const t = line_toks[idx];
            const s = t.asStr();

            if (rec_ttl == null) {
                if (parsed_ttl := parseTtlDuration(s) catch null) {
                    rec_ttl = parsed_ttl;
                    idx += 1;
                    continue;
                }
            }
            if (rec_class == null) {
                if (parsed_cls := DNSClass.fromStr(s) catch null) {
                    rec_class = parsed_cls;
                    _.current_class = parsed_cls;
                    idx += 1;
                    continue;
                }
            }
            if (parsed_rt := RecordType.fromStr(s) catch null) {
                rec_type = parsed_rt;
                idx += 1;
                break;
            }
            return _.fail(ParseErrorKind.UnexpectedToken, t.line, t.col, s);
        }

        const rt = rec_type ?? return _.fail(ParseErrorKind.MissingToken, line_toks[0].line, line_toks[0].col, "missing record type");
        const final_ttl = rec_ttl ?? (_.default_ttl ?? 0);
        const final_class = rec_class ?? _.current_class;
        const rdata_toks = line_toks[idx..line_toks.len];

        const rdata = parseRData(alloc, rt, rdata_toks, _.origin) catch |e| {
            _.last_error = ParseError.withMessage(ParseErrorKind.ParseRecordType, line_toks[0].line, line_toks[0].col, rt.asStr());
            return e;
        };

        let rec = Record.fromRdata(owner, final_ttl, rdata);
        rec.setDnsClass(final_class);
        return rec;
    }
}

/// Convenience function to parse a single presentation-format resource record line.
pub fn parseSingleRecord(alloc: std.mem.Allocator, line: []const u8, origin: Name?, default_ttl: u32?): ProtoErr!Record {
    let parser = ZoneParser.init(origin);
    if (ttl := default_ttl) {
        parser.withDefaultTtl(ttl);
    }
    let zone = parser.parse(alloc, line)?;
    defer zone.deinit(alloc);
    if (zone.records.len() == 0) {
        return error.ParseError;
    }
    const first_rrset = zone.records.entries.items[0].rrset;
    if (first_rrset.len() == 0) {
        return error.ParseError;
    }
    return first_rrset.records.items[0].clone(alloc);
}

/// Validate a `ParsedZone` against RFC 1034/1035 structural invariants (SOA presence, CNAME exclusivity, bailiwick).
pub fn validateZone(zone: *const ParsedZone): ZoneValidationReport {
    let report = ZoneValidationReport {
        total_rrsets: zone.records.len(),
        total_records: zone.records.totalRecordCount(),
    };

    const entries = zone.records.items();
    let i: usize = 0;
    while (i < entries.len) {
        const rrset = entries[i].rrset;
        const name = rrset.getName();
        const rt = rrset.getRecordType();

        if (!zone.origin.zoneOf(name)) {
            report.out_of_bailiwick_count += 1;
        }
        if (rt.isSoa() && name.eqIgnoreCase(zone.origin)) {
            report.has_soa = true;
        }
        if (rt.isNs() && name.eqIgnoreCase(zone.origin)) {
            report.has_ns = true;
        }
        // RFC 1034 §3.6.2: A CNAME owner must not coexist with other non-DNSSEC RR types.
        if (rt.isCname()) {
            let j: usize = 0;
            while (j < entries.len) {
                if (j != i) {
                    const other_rrset = entries[j].rrset;
                    if (other_rrset.getName().eqIgnoreCase(name)) {
                        const ort = other_rrset.getRecordType();
                        if (!ort.isDnssec() && !ort.isCname()) {
                            report.cname_conflict_count += 1;
                        }
                    }
                }
                j += 1;
            }
        }
        i += 1;
    }
    return report;
}

/// Serialize a `ParsedZone` back into canonical BIND master zone file text.
pub fn serializeZoneAlloc(alloc: std.mem.Allocator, zone: *const ParsedZone): ProtoErr![]u8 {
    let out = OwnedBytes.init(alloc);

    let line_buf: [4096]u8 = [0; 4096];

    // Emit $ORIGIN header
    let pos = fmtStrInto(line_buf[0..4096], 0, "$ORIGIN ");
    const orig_s = zone.origin.formatInto(line_buf[pos..4096])?;
    pos += orig_s.len;
    pos = fmtStrInto(line_buf[0..4096], pos, "\n");
    out.appendSlice(line_buf[0..pos]) catch return error.OutOfMemory;

    // Emit $TTL header if present
    if (ttl := zone.default_ttl) {
        pos = fmtStrInto(line_buf[0..4096], 0, "$TTL ");
        pos = fmtU64Into(line_buf[0..4096], pos, ttl as u64);
        pos = fmtStrInto(line_buf[0..4096], pos, "\n");
        out.appendSlice(line_buf[0..pos]) catch return error.OutOfMemory;
    }

    // Emit all records and their RRSIGs
    const entries = zone.records.items();
    let i: usize = 0;
    while (i < entries.len) {
        const rrset = entries[i].rrset;
        const recs = rrset.recordsSlice();
        let j: usize = 0;
        while (j < recs.len) {
            const formatted = recs[j].formatInto(line_buf[0..4095])?;
            out.appendSlice(formatted) catch return error.OutOfMemory;
            out.appendByte('\n') catch return error.OutOfMemory;
            j += 1;
        }
        const sigs = rrset.rrsigsSlice();
        j = 0;
        while (j < sigs.len) {
            const formatted = sigs[j].formatInto(line_buf[0..4095])?;
            out.appendSlice(formatted) catch return error.OutOfMemory;
            out.appendByte('\n') catch return error.OutOfMemory;
            j += 1;
        }
        i += 1;
    }

    return out.toOwnedSlice() catch return error.OutOfMemory;
}

// ============================================================================
// RFC 1995 Zone Diff (IXFR Delta Computation) & Top-Level Zone Convenience API
// ============================================================================

/// Incremental difference between two `ParsedZone` snapshots (added & deleted records).
pub struct ZoneDiff {
    old_serial: u32 = 0;
    new_serial: u32 = 0;
    added: ManagedVec<Record>? = null;
    deleted: ManagedVec<Record>? = null;

    pub static fn empty(): ZoneDiff {
        return ZoneDiff {};
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.added != null) {
            let i: usize = 0;
            while (i < _.added.?.items.len) { _.added.?.items[i].deinit(alloc); i += 1; }
            _.added.?.deinit();
            _.added = null;
        }
        if (_.deleted != null) {
            let i: usize = 0;
            while (i < _.deleted.?.items.len) { _.deleted.?.items[i].deinit(alloc); i += 1; }
            _.deleted.?.deinit();
            _.deleted = null;
        }
    }

    pub fn isEmpty(): bool {
        return _.addedCount() == 0 && _.deletedCount() == 0;
    }

    pub fn addedCount(): usize {
        if (_.added == null) { return 0; }
        return _.added.?.items.len;
    }
    pub fn deletedCount(): usize {
        if (_.deleted == null) { return 0; }
        return _.deleted.?.items.len;
    }
}

fn zoneContainsRecord(zone: *const ParsedZone, target: Record): bool {
    const entries = zone.records.items();
    let i: usize = 0;
    while (i < entries.len) {
        const rrset = entries[i].rrset;
        if (rrset.getName().eqIgnoreCase(target.getName()) && rrset.getRecordType().equals(target.getRecordType())) {
            const recs = rrset.recordsSlice();
            let j: usize = 0;
            while (j < recs.len) {
                if (recs[j].rdataEquals(target)) {
                    return true;
                }
                j += 1;
            }
        }
        i += 1;
    }
    return false;
}

/// Compute the RFC 1995 IXFR-style delta between `old_zone` and `new_zone`.
pub fn diffZones(alloc: std.mem.Allocator, old_zone: *const ParsedZone, new_zone: *const ParsedZone): ProtoErr!ZoneDiff {
    let diff = ZoneDiff.empty();
    errdefer diff.deinit(alloc);

    // Find deleted records (in old_zone, absent from new_zone)
    const old_entries = old_zone.records.items();
    let i: usize = 0;
    while (i < old_entries.len) {
        const recs = old_entries[i].rrset.recordsSlice();
        let j: usize = 0;
        while (j < recs.len) {
            if (!zoneContainsRecord(new_zone, recs[j])) {
                const c = recs[j].clone(alloc)?;
                if (diff.deleted == null) {
                    diff.deleted = ManagedVec<Record>.init(alloc);
                }
                diff.deleted.?.push(c) catch {
                    let tmp = c;
                    tmp.deinit(alloc);
                    return error.OutOfMemory;
                };
            }
            j += 1;
        }
        i += 1;
    }

    // Find added records (in new_zone, absent from old_zone)
    const new_entries = new_zone.records.items();
    i = 0;
    while (i < new_entries.len) {
        const recs = new_entries[i].rrset.recordsSlice();
        let j: usize = 0;
        while (j < recs.len) {
            if (!zoneContainsRecord(old_zone, recs[j])) {
                const c = recs[j].clone(alloc)?;
                if (diff.added == null) {
                    diff.added = ManagedVec<Record>.init(alloc);
                }
                diff.added.?.push(c) catch {
                    let tmp = c;
                    tmp.deinit(alloc);
                    return error.OutOfMemory;
                };
            }
            j += 1;
        }
        i += 1;
    }

    return diff;
}

/// Top-level convenience function to parse a BIND master zone file string.
pub fn parseZone(alloc: std.mem.Allocator, zone_text: []const u8, origin: Name?): ProtoErr!ParsedZone {
    let parser = ZoneParser.init(origin);
    return parser.parse(alloc, zone_text);
}

// ============================================================================
// $INCLUDE Resolver Table, Zone Statistics & Pretty Zone Serializer
// ============================================================================

pub const MAX_INCLUDE_DEPTH: usize = 16;

/// Virtual file entry for in-memory `$INCLUDE` resolution during zone parsing.
@[Copy, Clone, Debug]
pub struct IncludeEntry {
    filename: []const u8 = "";
    content: []const u8 = "";

    pub static fn init(filename: []const u8, content: []const u8): IncludeEntry {
        return IncludeEntry { filename: filename, content: content };
    }
}

/// In-memory lookup table for `$INCLUDE` directives.
pub struct IncludeTable {
    entries: ManagedVec<IncludeEntry>? = null;

    pub static fn empty(): IncludeTable {
        return IncludeTable {};
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        * = alloc;
        if (_.entries != null) {
            _.entries.?.deinit();
            _.entries = null;
        }
    }

    pub fn add(*_, alloc: std.mem.Allocator, filename: []const u8, content: []const u8): ProtoErr!void {
        if (_.entries == null) {
            _.entries = ManagedVec<IncludeEntry>.init(alloc);
        }
        _.entries.?.push(IncludeEntry.init(filename, content)) catch return error.OutOfMemory;
    }

    pub fn lookup(filename: []const u8): ([]const u8)? {
        if (_.entries == null) { return null; }
        let i: usize = 0;
        while (i < _.entries.?.items.len) {
            const name = _.entries.?.items[i].filename;
            if (name.len == filename.len) {
                let eq = true;
                let j: usize = 0;
                while (j < name.len) {
                    if (name[j] != filename[j]) { eq = false; break; }
                    j += 1;
                }
                if (eq) { return _.entries.?.items[i].content; }
            }
            i += 1;
        }
        return null;
    }
}

/// Summary statistics for a `ParsedZone`.
@[Copy, Clone, Debug]
pub struct ZoneStats {
    rrset_count: usize = 0;
    record_count: usize = 0;
    rrsig_count: usize = 0;
    dnssec_rrset_count: usize = 0;
    min_ttl: u32 = 0;
    max_ttl: u32 = 0;

    pub fn isSigned(): bool {
        return _.rrsig_count > 0 || _.dnssec_rrset_count > 0;
    }
}

/// Compute aggregate statistics across all RRsets in a `ParsedZone`.
pub fn computeZoneStats(zone: *const ParsedZone): ZoneStats {
    let stats = ZoneStats {
        rrset_count: zone.records.len(),
        record_count: 0,
        rrsig_count: 0,
        dnssec_rrset_count: 0,
        min_ttl: 0xFFFFFFFF,
        max_ttl: 0,
    };
    const entries = zone.records.items();
    if (entries.len == 0) {
        stats.min_ttl = 0;
        return stats;
    }
    let i: usize = 0;
    while (i < entries.len) {
        const rrset = entries[i].rrset;
        stats.record_count += rrset.len();
        stats.rrsig_count += rrset.rrsigCount();
        if (rrset.getRecordType().isDnssec()) {
            stats.dnssec_rrset_count += 1;
        }
        const ttl = rrset.getTtl();
        if (ttl < stats.min_ttl) { stats.min_ttl = ttl; }
        if (ttl > stats.max_ttl) { stats.max_ttl = ttl; }
        i += 1;
    }
    return stats;
}

/// Parse a BIND master zone file resolving `$INCLUDE <file> [origin]` directives from `includes`.
pub fn parseZoneWithIncludes(
    alloc: std.mem.Allocator,
    zone_text: []const u8,
    origin: Name?,
    includes: *const IncludeTable,
    depth: usize,
): ProtoErr!ParsedZone {
    if (depth > MAX_INCLUDE_DEPTH) {
        return error.InvalidDirective;
    }
    let parser = ZoneParser.init(origin);
    let zone = parser.parse(alloc, zone_text)?;
    errdefer zone.deinit(alloc);

    // Scan for $INCLUDE lines and merge included zones
    let lexer = Lexer.init(zone_text);
    let stream = lexer.tokenizeAll(alloc)?;
    defer stream.deinit(alloc);

    let cur_origin = origin ?? zone.origin;
    while (true) {
        stream.skipEols();
        const tok_opt = stream.peek();
        if (tok_opt == null) { break; }
        const tok = tok_opt.?;
        if (tok.kind == TokenKind.Eof) { break; }
        if (tok.kind == TokenKind.Origin) {
            * = stream.next();
            const toks = stream.tokensSlice();
            const start_i = stream.cursor;
            while (stream.cursor < toks.len && toks[stream.cursor].kind != TokenKind.Eol && toks[stream.cursor].kind != TokenKind.Eof) { stream.cursor += 1; }
            const end_i = stream.cursor;
            if (stream.cursor < toks.len && toks[stream.cursor].kind == TokenKind.Eol) { stream.cursor += 1; }
            if (end_i - start_i == 1) {
                cur_origin = Name.parse(toks[start_i].asStr(), cur_origin) catch cur_origin;
            }
            continue;
        }
        if (tok.kind == TokenKind.Include) {
            * = stream.next();
            const toks = stream.tokensSlice();
            const start_i = stream.cursor;
            while (stream.cursor < toks.len && toks[stream.cursor].kind != TokenKind.Eol && toks[stream.cursor].kind != TokenKind.Eof) { stream.cursor += 1; }
            const end_i = stream.cursor;
            if (stream.cursor < toks.len && toks[stream.cursor].kind == TokenKind.Eol) { stream.cursor += 1; }
            const rlen = end_i - start_i;
            if (rlen < 1 || rlen > 2) {
                return error.InvalidDirective;
            }
            const inc_file = toks[start_i].asStr();
            const inc_origin = if (rlen == 2)
                Name.parse(toks[start_i + 1].asStr(), cur_origin)?
            else
                cur_origin;
            const inc_text = includes.lookup(inc_file) ?? return error.InvalidDirective;
            let sub = parseZoneWithIncludes(alloc, inc_text, inc_origin, includes, depth + 1)?;
            defer sub.deinit(alloc);
            const sub_entries = sub.records.items();
            let i: usize = 0;
            while (i < sub_entries.len) {
                const recs = sub_entries[i].rrset.recordsSlice();
                let j: usize = 0;
                while (j < recs.len) {
                    * = zone.records.insertRecord(alloc, recs[j], 0)?;
                    j += 1;
                }
                i += 1;
            }
            continue;
        }
        * = stream.consumeLineRest();
    }
    return zone;
}
