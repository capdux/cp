// HTTP Content Negotiation & Representation headers:
// Encoding, EncodingProposal, AcceptEncoding, ContentEncoding,
// MediaTypeProposal, Accept, ContentLength, ContentLocation, ContentType.
// Ported 1:1 from crates.io/http-types@2.12.0 src/content/*.rs.

import { eqIgnoreCase } from "cap:ascii";
import {
    Headers,
    ACCEPT,
    ACCEPT_ENCODING,
    CONTENT_ENCODING,
    CONTENT_LENGTH,
    CONTENT_LOCATION,
    CONTENT_TYPE,
} from "./headers.cp";
import { Mime } from "./mime.cp";
import {
    trimOws,
    parseWeightedItem,
    appendQualityParam,
    parseU64,
    appendU64,
} from "./parse_utils.cp";

const std = @import("std");

// ============================================================================
// Encoding & EncodingProposal (from src/content/encoding.rs & encoding_proposal.rs)
// ============================================================================

/// Content coding algorithms per RFC 7231 / IANA HTTP Content Coding Registry.
pub enum Encoding {
    Gzip,
    Deflate,
    Brotli,
    Zstd,
    Identity,
    Compress,
    Any,

    pub fn asStr(): []const u8 {
        switch (_) {
            Encoding.Gzip => return "gzip",
            Encoding.Deflate => return "deflate",
            Encoding.Brotli => return "br",
            Encoding.Zstd => return "zstd",
            Encoding.Identity => return "identity",
            Encoding.Compress => return "compress",
            Encoding.Any => return "*",
        }
    }

    pub static fn fromStr(raw: []const u8): Encoding? {
        const s = trimOws(raw);
        if (eqIgnoreCase(s, "gzip") || eqIgnoreCase(s, "x-gzip")) return Encoding.Gzip;
        if (eqIgnoreCase(s, "deflate")) return Encoding.Deflate;
        if (eqIgnoreCase(s, "br")) return Encoding.Brotli;
        if (eqIgnoreCase(s, "zstd")) return Encoding.Zstd;
        if (eqIgnoreCase(s, "identity")) return Encoding.Identity;
        if (eqIgnoreCase(s, "compress") || eqIgnoreCase(s, "x-compress")) return Encoding.Compress;
        if (std.mem.eql(u8, s, "*")) return Encoding.Any;
        return null;
    }
}

/// A weighted content encoding proposal (e.g. `br;q=0.9`).
pub struct EncodingProposal {
    pub encoding: Encoding,
    pub quality: f32?,

    pub static fn init(encoding: Encoding, quality: f32?): EncodingProposal {
        return EncodingProposal { encoding: encoding, quality: quality };
    }

    pub fn weight(): f32 {
        return _.quality ?? 1.0;
    }

    pub static fn parse(raw: []const u8): EncodingProposal? {
        const wi = parseWeightedItem(raw) orelse return null;
        const enc = Encoding.fromStr(wi.item) orelse return null;
        return EncodingProposal { encoding: enc, quality: wi.quality };
    }

    pub fn writeTo(allocator: std.mem.Allocator, out: *std.ArrayList(u8)): !void {
        try out.appendSlice(allocator, _.encoding.asStr());
        try appendQualityParam(allocator, out, _.quality);
    }
}

// ============================================================================
// AcceptEncoding (from src/content/accept_encoding.rs)
// ============================================================================

/// The `Accept-Encoding` HTTP request header with quality-weighted negotiation.
pub struct AcceptEncoding {
    pub entries: std.ArrayList(EncodingProposal),
    pub allocator: std.mem.Allocator,

    pub static fn init(allocator: std.mem.Allocator): AcceptEncoding {
        return AcceptEncoding {
            entries: std.ArrayList(EncodingProposal).empty,
            allocator: allocator,
        };
    }

    pub fn deinit(*_) {
        _.entries.deinit(_.allocator);
    }

    pub fn push(*_, proposal: EncodingProposal): !void {
        try _.entries.append(_.allocator, proposal);
    }

    /// Sort proposals in descending order of quality weight.
    pub fn sort(*_) {
        const n = _.entries.items.len;
        if (n < 2) return;
        let i: usize = 1;
        while (i < n) {
            const key = _.entries.items[i];
            let j: usize = i;
            while (j > 0 && _.entries.items[j - 1].weight() < key.weight()) {
                _.entries.items[j] = _.entries.items[j - 1];
                j -= 1;
            }
            _.entries.items[j] = key;
            i += 1;
        }
    }

    /// Negotiate the highest-priority encoding supported by `available`.
    pub fn negotiate(available: []const Encoding): Encoding? {
        let best: Encoding? = null;
        let best_q: f32 = 0.0;
        let i: usize = 0;
        while (i < _.entries.items.len) {
            const prop = _.entries.items[i];
            const q = prop.weight();
            if (q > best_q) {
                if (prop.encoding == Encoding.Any) {
                    if (available.len > 0) {
                        best = available[0];
                        best_q = q;
                    }
                } else {
                    let j: usize = 0;
                    while (j < available.len) {
                        if (available[j] == prop.encoding) {
                            best = available[j];
                            best_q = q;
                            break;
                        }
                        j += 1;
                    }
                }
            }
            i += 1;
        }
        return best;
    }

    pub static fn parse(allocator: std.mem.Allocator, raw: []const u8): AcceptEncoding? {
        let ae = AcceptEncoding.init(allocator);
        let start: usize = 0;
        while (start <= raw.len) {
            let end = start;
            while (end < raw.len && raw[end] != ',') end += 1;
            const part = trimOws(raw[start..end]);
            if (part.len > 0) {
                const prop = EncodingProposal.parse(part) orelse {
                    ae.deinit();
                    return null;
                };
                ae.push(prop) catch {
                    ae.deinit();
                    return null;
                };
            }
            if (end >= raw.len) break;
            start = end + 1;
        }
        return ae;
    }

    pub static fn fromHeaders(allocator: std.mem.Allocator, headers: *const Headers): AcceptEncoding? {
        const val = headers.getStr(ACCEPT_ENCODING) orelse return null;
        return AcceptEncoding.parse(allocator, val);
    }

    pub fn toHeaderValue(allocator: std.mem.Allocator): ![]u8 {
        let out = std.ArrayList(u8).empty;
        errdefer out.deinit(allocator);
        let i: usize = 0;
        while (i < _.entries.items.len) {
            if (i > 0) try out.appendSlice(allocator, ", ");
            try _.entries.items[i].writeTo(allocator, &out);
            i += 1;
        }
        return out.toOwnedSlice(allocator);
    }

    pub fn apply(headers: *Headers): !void {
        const val = try _.toHeaderValue(headers.allocator);
        defer { unsafe { headers.allocator.free(val); } }
        * = try headers.insert(ACCEPT_ENCODING, val);
    }
}

// ============================================================================
// ContentEncoding (from src/content/content_encoding.rs)
// ============================================================================

/// The `Content-Encoding` HTTP header.
pub struct ContentEncoding {
    pub encoding: Encoding,

    pub static fn init(encoding: Encoding): ContentEncoding {
        return ContentEncoding { encoding: encoding };
    }

    pub static fn parse(raw: []const u8): ContentEncoding? {
        const enc = Encoding.fromStr(raw) orelse return null;
        return ContentEncoding { encoding: enc };
    }

    pub static fn fromHeaders(headers: *const Headers): ContentEncoding? {
        const val = headers.getStr(CONTENT_ENCODING) orelse return null;
        return ContentEncoding.parse(val);
    }

    pub fn apply(headers: *Headers): !void {
        * = try headers.insert(CONTENT_ENCODING, _.encoding.asStr());
    }
}

// ============================================================================
// MediaTypeProposal & Accept (from src/content/media_type_proposal.rs & accept.rs)
// ============================================================================

/// A weighted media type proposal in an `Accept` header (e.g. `application/json;q=0.9`).
pub struct MediaTypeProposal {
    pub mime: Mime,
    pub quality: f32?,

    pub static fn init(mime: Mime, quality: f32?): MediaTypeProposal {
        return MediaTypeProposal { mime: mime, quality: quality };
    }

    pub fn deinit(*_) {
        _.mime.deinit();
    }

    pub fn weight(): f32 {
        return _.quality ?? 1.0;
    }

    pub static fn parse(allocator: std.mem.Allocator, raw: []const u8): MediaTypeProposal? {
        const wi = parseWeightedItem(raw) orelse return null;
        const m = Mime.parse(allocator, wi.item) orelse return null;
        return MediaTypeProposal { mime: m, quality: wi.quality };
    }

    pub fn writeTo(allocator: std.mem.Allocator, out: *std.ArrayList(u8)): !void {
        const ms = try _.mime.toString(allocator);
        defer { unsafe { allocator.free(ms); } }
        try out.appendSlice(allocator, ms);
        try appendQualityParam(allocator, out, _.quality);
    }
}

/// The `Accept` HTTP request header with quality-weighted MIME negotiation.
pub struct Accept {
    pub entries: std.ArrayList(MediaTypeProposal),
    pub wildcard: bool,
    pub allocator: std.mem.Allocator,

    pub static fn init(allocator: std.mem.Allocator): Accept {
        return Accept {
            entries: std.ArrayList(MediaTypeProposal).empty,
            wildcard: false,
            allocator: allocator,
        };
    }

    pub fn deinit(*_) {
        let i: usize = 0;
        while (i < _.entries.items.len) {
            _.entries.items[i].deinit();
            i += 1;
        }
        _.entries.deinit(_.allocator);
    }

    pub fn push(*_, proposal: MediaTypeProposal): !void {
        if (std.mem.eql(u8, proposal.mime.essence(), "*/*")) {
            _.wildcard = true;
        }
        try _.entries.append(_.allocator, proposal);
    }

    pub fn setWildcard(*_, enabled: bool) {
        _.wildcard = enabled;
    }

    /// Sort media type proposals in descending order of quality weight.
    pub fn sort(*_) {
        const n = _.entries.items.len;
        if (n < 2) return;
        let i: usize = 1;
        while (i < n) {
            const key = _.entries.items[i];
            let j: usize = i;
            while (j > 0 && _.entries.items[j - 1].weight() < key.weight()) {
                _.entries.items[j] = _.entries.items[j - 1];
                j -= 1;
            }
            _.entries.items[j] = key;
            i += 1;
        }
    }

    /// Negotiate the best matching MIME essence from `available` (e.g. `&["application/json", "text/html"]`).
    pub fn negotiate(available: []const []const u8): ([]const u8)? {
        let best: ([]const u8)? = null;
        let best_q: f32 = 0.0;
        let i: usize = 0;
        while (i < _.entries.items.len) {
            const prop = _.entries.items[i];
            const q = prop.weight();
            if (q > best_q) {
                let j: usize = 0;
                while (j < available.len) {
                    let cand = Mime.parse(_.allocator, available[j]) orelse {
                        j += 1;
                        continue;
                    };
                    defer cand.deinit();
                    if (prop.mime.matches(cand)) {
                        best = available[j];
                        best_q = q;
                        break;
                    }
                    j += 1;
                }
            }
            i += 1;
        }
        if (best == null && _.wildcard && available.len > 0) {
            return available[0];
        }
        return best;
    }

    pub static fn parse(allocator: std.mem.Allocator, raw: []const u8): Accept? {
        let acc = Accept.init(allocator);
        let start: usize = 0;
        while (start <= raw.len) {
            let end = start;
            while (end < raw.len && raw[end] != ',') end += 1;
            const part = trimOws(raw[start..end]);
            if (part.len > 0) {
                const prop = MediaTypeProposal.parse(allocator, part) orelse {
                    acc.deinit();
                    return null;
                };
                acc.push(prop) catch {
                    let tmp = prop;
                    tmp.deinit();
                    acc.deinit();
                    return null;
                };
            }
            if (end >= raw.len) break;
            start = end + 1;
        }
        return acc;
    }

    pub static fn fromHeaders(allocator: std.mem.Allocator, headers: *const Headers): Accept? {
        const val = headers.getStr(ACCEPT) orelse return null;
        return Accept.parse(allocator, val);
    }

    pub fn toHeaderValue(allocator: std.mem.Allocator): ![]u8 {
        let out = std.ArrayList(u8).empty;
        errdefer out.deinit(allocator);
        let i: usize = 0;
        while (i < _.entries.items.len) {
            if (i > 0) try out.appendSlice(allocator, ", ");
            try _.entries.items[i].writeTo(allocator, &out);
            i += 1;
        }
        return out.toOwnedSlice(allocator);
    }

    pub fn apply(headers: *Headers): !void {
        const val = try _.toHeaderValue(headers.allocator);
        defer { unsafe { headers.allocator.free(val); } }
        * = try headers.insert(ACCEPT, val);
    }
}

// ============================================================================
// ContentLength, ContentLocation, ContentType
// ============================================================================

/// The `Content-Length` HTTP header.
pub struct ContentLength {
    pub length: u64,

    pub static fn init(length: u64): ContentLength {
        return ContentLength { length: length };
    }

    pub static fn parse(raw: []const u8): ContentLength? {
        const v = parseU64(raw) orelse return null;
        return ContentLength { length: v };
    }

    pub static fn fromHeaders(headers: *const Headers): ContentLength? {
        const val = headers.getStr(CONTENT_LENGTH) orelse return null;
        return ContentLength.parse(val);
    }

    pub fn len(): u64 {
        return _.length;
    }

    pub fn isEmpty(): bool {
        return _.length == 0;
    }

    pub fn toHeaderValue(allocator: std.mem.Allocator): ![]u8 {
        let out = std.ArrayList(u8).empty;
        errdefer out.deinit(allocator);
        try appendU64(allocator, &out, _.length);
        return out.toOwnedSlice(allocator);
    }

    pub fn apply(headers: *Headers): !void {
        const val = try _.toHeaderValue(headers.allocator);
        defer { unsafe { headers.allocator.free(val); } }
        * = try headers.insert(CONTENT_LENGTH, val);
    }
}

/// The `Content-Location` HTTP header.
pub struct ContentLocation {
    pub location_str: []u8,
    pub allocator: std.mem.Allocator,

    pub static fn init(allocator: std.mem.Allocator, loc: []const u8): !ContentLocation {
        const dup = try unsafe { allocator.dupe(u8, loc) };
        return ContentLocation { location_str: dup, allocator: allocator };
    }

    pub static fn fromHeaders(allocator: std.mem.Allocator, headers: *const Headers): ContentLocation? {
        const val = headers.getStr(CONTENT_LOCATION) orelse return null;
        return ContentLocation.init(allocator, trimOws(val)) catch null;
    }

    pub fn deinit(*_) {
        unsafe { _.allocator.free(_.location_str); }
    }

    pub fn location(): []const u8 {
        return _.location_str;
    }

    pub fn apply(headers: *Headers): !void {
        * = try headers.insert(CONTENT_LOCATION, _.location_str);
    }
}

/// The `Content-Type` HTTP header.
pub struct ContentType {
    pub mime: Mime,

    pub static fn init(mime: Mime): ContentType {
        return ContentType { mime: mime };
    }

    pub static fn parse(allocator: std.mem.Allocator, raw: []const u8): ContentType? {
        const m = Mime.parse(allocator, raw) orelse return null;
        return ContentType { mime: m };
    }

    pub static fn fromHeaders(allocator: std.mem.Allocator, headers: *const Headers): ContentType? {
        const val = headers.getStr(CONTENT_TYPE) orelse return null;
        return ContentType.parse(allocator, val);
    }

    pub fn deinit(*_) {
        _.mime.deinit();
    }

    pub fn apply(headers: *Headers): !void {
        const val = try _.mime.toString(headers.allocator);
        defer { unsafe { headers.allocator.free(val); } }
        * = try headers.insert(CONTENT_TYPE, val);
    }
}
