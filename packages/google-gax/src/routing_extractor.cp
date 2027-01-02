// packages/google-gax/src/routing_extractor.cp
// AIP-4222 Dynamic Routing Header extraction (`google.api.routing` / `x-goog-request-params`):
// field path extraction, pathTemplate sub-segment matching, multi-parameter precedence, and header encoding.

const std = @import("std");
import { OwnedBytes, ManagedVec } from "cap:col";

import { trim } from "cap:ascii";
import { KeyValueParam, buildRoutingHeader, percentEncode } from "./routing_header.cp";

/// Single `google.api.RoutingParameter` rule (AIP-4222).
pub struct RoutingParameterRule {
    pub field: string = "";          // e.g. "table_name"
    pub pathTemplate: string = "";   // e.g. "{table_location=projects/*/instances/*}/**"
    pub headerKey: string = "";      // extracted key name (defaults to `field` if empty)
}

/// Extracted dynamic routing parameter result.
pub struct RoutingExtractionResult {
    pub params: ManagedVec<KeyValueParam>? = null;
    pub encodedHeader: []u8 = "";

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.params != null) {
            const v = &_.params.?;
            v.deinit();
            _.params = null;
        }
        if (_.encodedHeader.len > 0) unsafe { alloc.free(_.encodedHeader); }
    }
}

/// Match a single AIP-4222 routing pathTemplate like `"{routing_id=projects/*/instances/*}/**"`
/// against `fieldValue` and return the matched substring for the named capture.
pub fn matchRoutingTemplate(fieldValue: string, pathTemplate: string): KeyValueParam? {
    if (pathTemplate.len == 0) {
        return KeyValueParam{ key: "", value: fieldValue };
    }
    const open = std.mem.indexOfScalar(u8, pathTemplate, '{') orelse return null;
    const close = std.mem.indexOfScalarPos(u8, pathTemplate, open, '}') orelse return null;
    const prefix = pathTemplate[0..open];
    const suffix = pathTemplate[close + 1 ..];
    const inner = pathTemplate[open + 1 .. close];

    let capName = inner;
    let capPattern: string = "*";
    if (eqPos := std.mem.indexOfScalar(u8, inner, '=')) {
        capName = inner[0..eqPos];
        capPattern = inner[eqPos + 1 ..];
    }

    // Verify prefix literal segments
    if (prefix.len > 0 && !std.mem.startsWith(u8, fieldValue, prefix)) {
        return null;
    }
    const afterPrefix = fieldValue[prefix.len..];

    // Count required segments in capPattern
    if (std.mem.eql(u8, capPattern, "**")) {
        const cleanSuffix = trimSlash(suffix);
        if (cleanSuffix.len == 0 || std.mem.eql(u8, cleanSuffix, "**")) {
            return KeyValueParam{ key: capName, value: afterPrefix };
        }
        if (sIdx := std.mem.indexOf(u8, afterPrefix, cleanSuffix)) {
            return KeyValueParam{ key: capName, value: trimTrailingSlash(afterPrefix[0..sIdx]) };
        }
        return null;
    }

    // Match segment-by-segment against `capPattern`
    let valIt = std.mem.splitScalar(u8, afterPrefix, '/');
    let patIt = std.mem.splitScalar(u8, capPattern, '/');
    let matchedEnd: usize = 0;
    let segIdx: usize = 0;

    while (patSeg := patIt.next()) {
        const valSeg = valIt.next() orelse return null;
        if (!std.mem.eql(u8, patSeg, "*") && !std.mem.eql(u8, patSeg, "**")) {
            if (!std.mem.eql(u8, patSeg, valSeg)) return null;
        }
        if (segIdx > 0) matchedEnd += 1; // '/'
        matchedEnd += valSeg.len;
        segIdx += 1;
    }

    const captured = afterPrefix[0..matchedEnd];
    return KeyValueParam{ key: capName, value: captured };
}

fn trimSlash(s: string): string {
    let out = s;
    while (out.len > 0 && out[0] == '/') out = out[1..];
    while (out.len > 0 && out[out.len - 1] == '/') out = out[0 .. out.len - 1];
    return out;
}

fn trimTrailingSlash(s: string): string {
    let out = s;
    while (out.len > 0 && out[out.len - 1] == '/') out = out[0 .. out.len - 1];
    return out;
}

/// AIP-4222 Dynamic Routing Rule evaluator (`last-match-wins` per routing header key).
pub struct DynamicRoutingExtractor {
    pub rules: ManagedVec<RoutingParameterRule>? = null;

    pub static fn init(): DynamicRoutingExtractor {
        return DynamicRoutingExtractor{ rules: null };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        * = alloc;
        if (_.rules != null) {
            const v = &_.rules.?;
            v.deinit();
            _.rules = null;
        }
    }

    pub fn addRule(*_, alloc: std.mem.Allocator, rule: RoutingParameterRule): void! {
        if (_.rules == null) {
            _.rules = ManagedVec<RoutingParameterRule>.init(alloc);
        }
        const v = &_.rules.?;
        try v.push(rule);
    }

    /// Evaluate all rules against request fields and produce `x-goog-request-params`.
    pub fn extract(alloc: std.mem.Allocator, requestFields: []const KeyValueParam): RoutingExtractionResult! {
        let res = RoutingExtractionResult{
            params: ManagedVec<KeyValueParam>.init(alloc),
        };
        errdefer res.deinit(alloc);

        if (_.rules != null) {
            const rv = &_.rules.?;
            const rslice = rv.asSlice();
            const pv = &res.params.?;
            let ri: usize = 0;
            while (ri < rslice.len) {
                const rule = rslice[ri];
                if (fieldVal := lookupField(requestFields, rule.field)) {
                    if (m := matchRoutingTemplate(fieldVal, rule.pathTemplate)) {
                        const keyName = if (m.key.len > 0) m.key else (if (rule.headerKey.len > 0) rule.headerKey else rule.field);
                        if (m.value.len > 0) {
                            try upsertParam(alloc, pv, keyName, m.value);
                        }
                    }
                }
                ri += 1;
            }
        }

        const pv2 = &res.params.?;
        res.encodedHeader = try buildRoutingHeader(alloc, pv2.asSlice());
        return res;
    }
}

fn lookupField(fields: []const KeyValueParam, name: string): string? {
    let i: usize = 0;
    while (i < fields.len) {
        if (std.mem.eql(u8, fields[i].key, name)) return fields[i].value;
        i += 1;
    }
    return null;
}

fn upsertParam(alloc: std.mem.Allocator, list: *ManagedVec<KeyValueParam>, key: string, value: string): void! {
    * = alloc;
    const slice = list.asMutSlice();
    let i: usize = 0;
    while (i < slice.len) {
        if (std.mem.eql(u8, slice[i].key, key)) {
            slice[i].value = value; // AIP-4222: last matching rule wins
            return;
        }
        i += 1;
    }
    try list.push(KeyValueParam{ key: key, value: value });
}

/// Parse query string `?a=1&b=2` into `KeyValueParam` entries.
pub fn parseQueryString(alloc: std.mem.Allocator, qsIn: string): ManagedVec<KeyValueParam>! {
    let out = ManagedVec<KeyValueParam>.init(alloc);
    errdefer out.deinit();
    let qs = trim(qsIn);
    if (qs.len > 0 && qs[0] == '?') qs = qs[1..];
    if (qs.len == 0) return out;

    let it = std.mem.splitScalar(u8, qs, '&');
    while (pair := it.next()) {
        if (pair.len == 0) continue;
        if (eq := std.mem.indexOfScalar(u8, pair, '=')) {
            try out.push(KeyValueParam{ key: pair[0..eq], value: pair[eq + 1 ..] });
        } else {
            try out.push(KeyValueParam{ key: pair, value: "" });
        }
    }
    return out;
}

/// Encode `KeyValueParam` slice into an HTTP query string (`a=1&b=2`).
pub fn encodeQueryString(alloc: std.mem.Allocator, params: []const KeyValueParam): []u8! {
    let out = OwnedBytes.init(alloc);
    let i: usize = 0;
    while (i < params.len) {
        if (i > 0) try out.appendByte('&');
        const ek = try percentEncode(alloc, params[i].key);
        defer { unsafe { alloc.free(ek); } }
        const ev = try percentEncode(alloc, params[i].value);
        defer { unsafe { alloc.free(ev); } }
        try out.appendSlice(ek);
        try out.appendByte('=');
        try out.appendSlice(ev);
        i += 1;
    }
    return out.toOwnedSlice();
}
