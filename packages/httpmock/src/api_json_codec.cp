// packages/httpmock/src/api_json_codec.cp
// Complete JSON wire serializer and deserializer for httpmock admin REST API DTOs:
// RequestRequirements, MockServerHttpResponse, MockDefinition, ActiveMock,
// ClosestMatch, Mismatch, DiffResult, ForwardingRuleConfig, ProxyRuleConfig,
// and RecordingRuleConfig.
// Mirrors the serde JSON protocol in crates.io/httpmock@0.9.0 src/common/data.rs.
const std = @import("std");
import { OwnedBytes } from "cap:col";

import {
    HttpMockBytes,
    HttpMockRegex,
    KeyValuePair,
    KeyValuePatternPair,
    KeyValuePatternCountTriple,
    MockServerHttpResponse,
} from "./common_types.cp";
import { JsonValue, JsonTag, writeJsonEscapedString } from "./common_util.cp";
import {
    RequestRequirements,
    MockDefinition,
    ActiveMock,
    ForwardingRuleConfig,
    ProxyRuleConfig,
    RecordingRuleConfig,
    ClosestMatch,
    Mismatch,
    SingleValueComparison,
    KeyValueComparison,
    KeyValueComparisonAttribute,
    KeyValueComparisonKeyValuePair,
    FunctionComparison,
    MatchingStrategy,
    DiffResult,
    Diff,
    DiffKind,
    Tokenizer,
} from "./common_model.cp";
import { encodeBase64Alloc, decodeBase64Alloc } from "./common_static_mock.cp";

// ============================================================================
// JSON Serialization of MockDefinition & RequestRequirements
// ============================================================================

/// Serialize a `MockDefinition` to JSON for the `POST /__httpmock__/mocks` protocol.
pub fn mockDefinitionToJson(alloc: std.mem.Allocator, def: *const MockDefinition): []u8! {
    let out: std.ArrayListUnmanaged(u8) = .empty;
    errdefer out.deinit(alloc);

    try out.appendSlice(alloc, "{\"request\":");
    try writeRequestRequirementsJson(alloc, &out, &def.request);
    try out.appendSlice(alloc, ",\"response\":");
    try writeMockResponseJson(alloc, &out, &def.response);
    if (n := def.up_to_n_times) {
        const s = try std.fmt.allocPrint(alloc, ",\"up_to_n_times\":{d}", .{n});
        defer { unsafe { alloc.free(s); } }
        try out.appendSlice(alloc, s);
    }
    try out.append(alloc, '}');
    return try out.toOwnedSlice(alloc);
}

/// Deserialize a `MockDefinition` from JSON.
pub fn mockDefinitionFromJson(alloc: std.mem.Allocator, json_str: []const u8): MockDefinition! {
    let root = try JsonValue.parse(alloc, json_str);
    defer root.deinit(alloc);
    return try mockDefinitionFromJsonValue(alloc, &root);
}

pub fn mockDefinitionFromJsonValue(alloc: std.mem.Allocator, root: *const JsonValue): MockDefinition! {
    if (root.tag != JsonTag.Object) return error.DeserializationError;

    let def = MockDefinition.init();
    errdefer def.deinit(alloc);

    if (req_v := root.objectGet("request")) {
        def.request = try requestRequirementsFromJsonValue(alloc, req_v);
    }
    if (resp_v := root.objectGet("response")) {
        def.response = try mockResponseFromJsonValue(alloc, resp_v);
    }
    if (n_v := root.objectGet("up_to_n_times")) {
        if (n_v.tag == JsonTag.Int && n_v.int_val >= 0) {
            def.up_to_n_times = @as(usize, @intCast(n_v.int_val));
        }
    }
    return def;
}

/// Serialize `ActiveMock` metadata & definition to JSON.
pub fn activeMockToJson(alloc: std.mem.Allocator, active: *const ActiveMock): []u8! {
    let out = OwnedBytes.init(alloc);

    const head = try std.fmt.allocPrint(
        alloc,
        "{{\"id\":{d},\"call_counter\":{d},\"is_static\":{s},\"definition\":",
        .{ active.id, active.call_counter, if (active.is_static) "true" else "false" },
    );
    defer { unsafe { alloc.free(head); } }
    try out.appendSlice(head);

    const def_json = try mockDefinitionToJson(alloc, &active.definition);
    defer { unsafe { alloc.free(def_json); } }
    try out.appendSlice(def_json);

    if (n := active.up_to_n_times) {
        const s = try std.fmt.allocPrint(alloc, ",\"up_to_n_times\":{d}", .{n});
        defer { unsafe { alloc.free(s); } }
        try out.appendSlice(s);
    }
    try out.appendByte('}');
    return try out.toOwnedSlice(alloc);
}

/// Serialize `RequestRequirements` into an existing byte buffer.
pub fn writeRequestRequirementsJson(
    alloc: std.mem.Allocator,
    out: *std.ArrayListUnmanaged(u8),
    req: *const RequestRequirements,
): void! {
    try out.append(alloc, '{');
    let first = true;

    try writeOptStrField(alloc, out, &first, "scheme", req.scheme);
    try writeOptStrField(alloc, out, &first, "scheme_not", req.scheme_not);
    try writeOptStrField(alloc, out, &first, "host", req.host);
    try writeStrListField(alloc, out, &first, "host_not", req.host_not.items);
    try writeStrListField(alloc, out, &first, "host_contains", req.host_contains.items);
    try writeStrListField(alloc, out, &first, "host_excludes", req.host_excludes.items);
    try writeStrListField(alloc, out, &first, "host_prefix", req.host_prefix.items);
    try writeStrListField(alloc, out, &first, "host_suffix", req.host_suffix.items);
    try writeStrListField(alloc, out, &first, "host_prefix_not", req.host_prefix_not.items);
    try writeStrListField(alloc, out, &first, "host_suffix_not", req.host_suffix_not.items);
    try writeRegexListField(alloc, out, &first, "host_matches", req.host_matches.items);

    if (p := req.port) {
        try writeComma(alloc, out, &first);
        const s = try std.fmt.allocPrint(alloc, "\"port\":{d}", .{p});
        defer { unsafe { alloc.free(s); } }
        try out.appendSlice(alloc, s);
    }
    if (req.port_not.items.len > 0) {
        try writeComma(alloc, out, &first);
        try out.appendSlice(alloc, "\"port_not\":[");
        for (i of 0..req.port_not.items.len) {
            if (i > 0) try out.append(alloc, ',');
            const s = try std.fmt.allocPrint(alloc, "{d}", .{req.port_not.items[i]});
            defer { unsafe { alloc.free(s); } }
            try out.appendSlice(alloc, s);
        }
        try out.append(alloc, ']');
    }

    try writeOptStrField(alloc, out, &first, "method", req.method);
    try writeStrListField(alloc, out, &first, "method_not", req.method_not.items);

    try writeOptStrField(alloc, out, &first, "path", req.path);
    try writeStrListField(alloc, out, &first, "path_not", req.path_not.items);
    try writeStrListField(alloc, out, &first, "path_includes", req.path_includes.items);
    try writeStrListField(alloc, out, &first, "path_excludes", req.path_excludes.items);
    try writeStrListField(alloc, out, &first, "path_prefix", req.path_prefix.items);
    try writeStrListField(alloc, out, &first, "path_suffix", req.path_suffix.items);
    try writeStrListField(alloc, out, &first, "path_prefix_not", req.path_prefix_not.items);
    try writeStrListField(alloc, out, &first, "path_suffix_not", req.path_suffix_not.items);
    try writeRegexListField(alloc, out, &first, "path_matches", req.path_matches.items);

    try writeKvListField(alloc, out, &first, "query_param", req.query_param.items);
    try writeKvListField(alloc, out, &first, "query_param_not", req.query_param_not.items);
    try writeStrListField(alloc, out, &first, "query_param_exists", req.query_param_exists.items);
    try writeStrListField(alloc, out, &first, "query_param_missing", req.query_param_missing.items);
    try writeKvListField(alloc, out, &first, "query_param_includes", req.query_param_includes.items);
    try writeKvListField(alloc, out, &first, "query_param_excludes", req.query_param_excludes.items);
    try writeKvListField(alloc, out, &first, "query_param_prefix", req.query_param_prefix.items);
    try writeKvListField(alloc, out, &first, "query_param_suffix", req.query_param_suffix.items);
    try writeKvListField(alloc, out, &first, "query_param_prefix_not", req.query_param_prefix_not.items);
    try writeKvListField(alloc, out, &first, "query_param_suffix_not", req.query_param_suffix_not.items);
    try writeKvPatListField(alloc, out, &first, "query_param_matches", req.query_param_matches.items);
    try writeKvCountListField(alloc, out, &first, "query_param_count", req.query_param_count.items);

    try writeKvListField(alloc, out, &first, "header", req.header.items);
    try writeKvListField(alloc, out, &first, "header_not", req.header_not.items);
    try writeStrListField(alloc, out, &first, "header_exists", req.header_exists.items);
    try writeStrListField(alloc, out, &first, "header_missing", req.header_missing.items);
    try writeKvListField(alloc, out, &first, "header_includes", req.header_includes.items);
    try writeKvListField(alloc, out, &first, "header_excludes", req.header_excludes.items);
    try writeKvListField(alloc, out, &first, "header_prefix", req.header_prefix.items);
    try writeKvListField(alloc, out, &first, "header_suffix", req.header_suffix.items);
    try writeKvListField(alloc, out, &first, "header_prefix_not", req.header_prefix_not.items);
    try writeKvListField(alloc, out, &first, "header_suffix_not", req.header_suffix_not.items);
    try writeKvPatListField(alloc, out, &first, "header_matches", req.header_matches.items);
    try writeKvCountListField(alloc, out, &first, "header_count", req.header_count.items);

    try writeKvListField(alloc, out, &first, "cookie", req.cookie.items);
    try writeKvListField(alloc, out, &first, "cookie_not", req.cookie_not.items);
    try writeStrListField(alloc, out, &first, "cookie_exists", req.cookie_exists.items);
    try writeStrListField(alloc, out, &first, "cookie_missing", req.cookie_missing.items);
    try writeKvListField(alloc, out, &first, "cookie_includes", req.cookie_includes.items);
    try writeKvListField(alloc, out, &first, "cookie_excludes", req.cookie_excludes.items);
    try writeKvListField(alloc, out, &first, "cookie_prefix", req.cookie_prefix.items);
    try writeKvListField(alloc, out, &first, "cookie_suffix", req.cookie_suffix.items);
    try writeKvListField(alloc, out, &first, "cookie_prefix_not", req.cookie_prefix_not.items);
    try writeKvListField(alloc, out, &first, "cookie_suffix_not", req.cookie_suffix_not.items);
    try writeKvPatListField(alloc, out, &first, "cookie_matches", req.cookie_matches.items);
    try writeKvCountListField(alloc, out, &first, "cookie_count", req.cookie_count.items);

    if (b := req.body) {
        const b64 = try encodeBase64Alloc(alloc, b.asSlice());
        defer { unsafe { alloc.free(b64); } }
        try writeComma(alloc, out, &first);
        try out.appendSlice(alloc, "\"body_base64\":");
        try writeJsonEscapedString(alloc, out, b64);
    }
    try writeBytesListField(alloc, out, &first, "body_not", req.body_not.items);
    try writeBytesListField(alloc, out, &first, "body_includes", req.body_includes.items);
    try writeBytesListField(alloc, out, &first, "body_excludes", req.body_excludes.items);
    try writeBytesListField(alloc, out, &first, "body_prefix", req.body_prefix.items);
    try writeBytesListField(alloc, out, &first, "body_suffix", req.body_suffix.items);
    try writeBytesListField(alloc, out, &first, "body_prefix_not", req.body_prefix_not.items);
    try writeBytesListField(alloc, out, &first, "body_suffix_not", req.body_suffix_not.items);
    try writeRegexListField(alloc, out, &first, "body_matches", req.body_matches.items);

    if (jb := req.json_body) {
        const js = try jb.stringify(alloc);
        defer { unsafe { alloc.free(js); } }
        try writeComma(alloc, out, &first);
        try out.appendSlice(alloc, "\"json_body\":");
        try out.appendSlice(alloc, js);
    }
    if (jbn := req.json_body_not) {
        const js = try jbn.stringify(alloc);
        defer { unsafe { alloc.free(js); } }
        try writeComma(alloc, out, &first);
        try out.appendSlice(alloc, "\"json_body_not\":");
        try out.appendSlice(alloc, js);
    }
    if (req.json_body_includes.items.len > 0) {
        try writeComma(alloc, out, &first);
        try out.appendSlice(alloc, "\"json_body_includes\":[");
        for (i of 0..req.json_body_includes.items.len) {
            if (i > 0) try out.append(alloc, ',');
            const js = try req.json_body_includes.items[i].stringify(alloc);
            defer { unsafe { alloc.free(js); } }
            try out.appendSlice(alloc, js);
        }
        try out.append(alloc, ']');
    }
    if (req.json_body_excludes.items.len > 0) {
        try writeComma(alloc, out, &first);
        try out.appendSlice(alloc, "\"json_body_excludes\":[");
        for (i of 0..req.json_body_excludes.items.len) {
            if (i > 0) try out.append(alloc, ',');
            const js = try req.json_body_excludes.items[i].stringify(alloc);
            defer { unsafe { alloc.free(js); } }
            try out.appendSlice(alloc, js);
        }
        try out.append(alloc, ']');
    }

    try writeKvListField(alloc, out, &first, "form_urlencoded_tuple", req.form_urlencoded_tuple.items);
    try writeKvListField(alloc, out, &first, "form_urlencoded_tuple_not", req.form_urlencoded_tuple_not.items);
    try writeStrListField(alloc, out, &first, "form_urlencoded_tuple_exists", req.form_urlencoded_tuple_exists.items);
    try writeStrListField(alloc, out, &first, "form_urlencoded_tuple_missing", req.form_urlencoded_tuple_missing.items);
    try writeKvListField(alloc, out, &first, "form_urlencoded_tuple_includes", req.form_urlencoded_tuple_includes.items);
    try writeKvListField(alloc, out, &first, "form_urlencoded_tuple_excludes", req.form_urlencoded_tuple_excludes.items);
    try writeKvListField(alloc, out, &first, "form_urlencoded_tuple_prefix", req.form_urlencoded_tuple_prefix.items);
    try writeKvListField(alloc, out, &first, "form_urlencoded_tuple_suffix", req.form_urlencoded_tuple_suffix.items);
    try writeKvListField(alloc, out, &first, "form_urlencoded_tuple_prefix_not", req.form_urlencoded_tuple_prefix_not.items);
    try writeKvListField(alloc, out, &first, "form_urlencoded_tuple_suffix_not", req.form_urlencoded_tuple_suffix_not.items);
    try writeKvPatListField(alloc, out, &first, "form_urlencoded_tuple_matches", req.form_urlencoded_tuple_matches.items);
    try writeKvCountListField(alloc, out, &first, "form_urlencoded_tuple_count", req.form_urlencoded_tuple_count.items);

    try out.append(alloc, '}');
}

/// Deserialize `RequestRequirements` from a parsed `JsonValue` object.
pub fn requestRequirementsFromJsonValue(
    alloc: std.mem.Allocator,
    obj: *const JsonValue,
): RequestRequirements! {
    if (obj.tag != JsonTag.Object) return error.DeserializationError;
    let req = RequestRequirements.init();
    errdefer req.deinit(alloc);

    req.scheme = try readOptStr(alloc, obj, "scheme");
    req.scheme_not = try readOptStr(alloc, obj, "scheme_not");
    req.host = try readOptStr(alloc, obj, "host");
    try readStrList(alloc, obj, "host_not", &req.host_not);
    try readStrList(alloc, obj, "host_contains", &req.host_contains);
    try readStrList(alloc, obj, "host_excludes", &req.host_excludes);
    try readStrList(alloc, obj, "host_prefix", &req.host_prefix);
    try readStrList(alloc, obj, "host_suffix", &req.host_suffix);
    try readStrList(alloc, obj, "host_prefix_not", &req.host_prefix_not);
    try readStrList(alloc, obj, "host_suffix_not", &req.host_suffix_not);
    try readRegexList(alloc, obj, "host_matches", &req.host_matches);

    if (pv := obj.objectGet("port")) {
        if (pv.tag == JsonTag.Int && pv.int_val >= 0 && pv.int_val <= 65535) {
            req.port = @as(u16, @intCast(pv.int_val));
        }
    }
    if (pnv := obj.objectGet("port_not")) {
        if (pnv.tag == JsonTag.Array) {
            for (el of pnv.arr_val.items) {
                if (el.tag == JsonTag.Int && el.int_val >= 0 && el.int_val <= 65535) {
                    try req.port_not.append(alloc, @as(u16, @intCast(el.int_val)));
                }
            }
        }
    }

    req.method = try readOptStr(alloc, obj, "method");
    try readStrList(alloc, obj, "method_not", &req.method_not);

    req.path = try readOptStr(alloc, obj, "path");
    try readStrList(alloc, obj, "path_not", &req.path_not);
    try readStrList(alloc, obj, "path_includes", &req.path_includes);
    try readStrList(alloc, obj, "path_excludes", &req.path_excludes);
    try readStrList(alloc, obj, "path_prefix", &req.path_prefix);
    try readStrList(alloc, obj, "path_suffix", &req.path_suffix);
    try readStrList(alloc, obj, "path_prefix_not", &req.path_prefix_not);
    try readStrList(alloc, obj, "path_suffix_not", &req.path_suffix_not);
    try readRegexList(alloc, obj, "path_matches", &req.path_matches);

    try readKvList(alloc, obj, "query_param", &req.query_param);
    try readKvList(alloc, obj, "query_param_not", &req.query_param_not);
    try readStrList(alloc, obj, "query_param_exists", &req.query_param_exists);
    try readStrList(alloc, obj, "query_param_missing", &req.query_param_missing);
    try readKvList(alloc, obj, "query_param_includes", &req.query_param_includes);
    try readKvList(alloc, obj, "query_param_excludes", &req.query_param_excludes);
    try readKvList(alloc, obj, "query_param_prefix", &req.query_param_prefix);
    try readKvList(alloc, obj, "query_param_suffix", &req.query_param_suffix);
    try readKvList(alloc, obj, "query_param_prefix_not", &req.query_param_prefix_not);
    try readKvList(alloc, obj, "query_param_suffix_not", &req.query_param_suffix_not);
    try readKvPatList(alloc, obj, "query_param_matches", &req.query_param_matches);
    try readKvCountList(alloc, obj, "query_param_count", &req.query_param_count);

    try readKvList(alloc, obj, "header", &req.header);
    try readKvList(alloc, obj, "header_not", &req.header_not);
    try readStrList(alloc, obj, "header_exists", &req.header_exists);
    try readStrList(alloc, obj, "header_missing", &req.header_missing);
    try readKvList(alloc, obj, "header_includes", &req.header_includes);
    try readKvList(alloc, obj, "header_excludes", &req.header_excludes);
    try readKvList(alloc, obj, "header_prefix", &req.header_prefix);
    try readKvList(alloc, obj, "header_suffix", &req.header_suffix);
    try readKvList(alloc, obj, "header_prefix_not", &req.header_prefix_not);
    try readKvList(alloc, obj, "header_suffix_not", &req.header_suffix_not);
    try readKvPatList(alloc, obj, "header_matches", &req.header_matches);
    try readKvCountList(alloc, obj, "header_count", &req.header_count);

    try readKvList(alloc, obj, "cookie", &req.cookie);
    try readKvList(alloc, obj, "cookie_not", &req.cookie_not);
    try readStrList(alloc, obj, "cookie_exists", &req.cookie_exists);
    try readStrList(alloc, obj, "cookie_missing", &req.cookie_missing);
    try readKvList(alloc, obj, "cookie_includes", &req.cookie_includes);
    try readKvList(alloc, obj, "cookie_excludes", &req.cookie_excludes);
    try readKvList(alloc, obj, "cookie_prefix", &req.cookie_prefix);
    try readKvList(alloc, obj, "cookie_suffix", &req.cookie_suffix);
    try readKvList(alloc, obj, "cookie_prefix_not", &req.cookie_prefix_not);
    try readKvList(alloc, obj, "cookie_suffix_not", &req.cookie_suffix_not);
    try readKvPatList(alloc, obj, "cookie_matches", &req.cookie_matches);
    try readKvCountList(alloc, obj, "cookie_count", &req.cookie_count);

    if (b64v := obj.objectGet("body_base64")) {
        if (b64v.tag == JsonTag.String) {
            req.body = HttpMockBytes.fromOwned(try decodeBase64Alloc(alloc, b64v.str_val));
        }
    } else if (bv := obj.objectGet("body")) {
        if (bv.tag == JsonTag.String) {
            req.body = try HttpMockBytes.fromSlice(alloc, bv.str_val);
        }
    }
    try readBytesList(alloc, obj, "body_not", &req.body_not);
    try readBytesList(alloc, obj, "body_includes", &req.body_includes);
    try readBytesList(alloc, obj, "body_excludes", &req.body_excludes);
    try readBytesList(alloc, obj, "body_prefix", &req.body_prefix);
    try readBytesList(alloc, obj, "body_suffix", &req.body_suffix);
    try readBytesList(alloc, obj, "body_prefix_not", &req.body_prefix_not);
    try readBytesList(alloc, obj, "body_suffix_not", &req.body_suffix_not);
    try readRegexList(alloc, obj, "body_matches", &req.body_matches);

    if (jb := obj.objectGet("json_body")) {
        req.json_body = try jb.clone(alloc);
    }
    if (jbn := obj.objectGet("json_body_not")) {
        req.json_body_not = try jbn.clone(alloc);
    }
    if (jbi := obj.objectGet("json_body_includes")) {
        if (jbi.tag == JsonTag.Array) {
            for (el of jbi.arr_val.items) {
                try req.json_body_includes.append(alloc, try el.clone(alloc));
            }
        }
    }
    if (jbe := obj.objectGet("json_body_excludes")) {
        if (jbe.tag == JsonTag.Array) {
            for (el of jbe.arr_val.items) {
                try req.json_body_excludes.append(alloc, try el.clone(alloc));
            }
        }
    }

    try readKvList(alloc, obj, "form_urlencoded_tuple", &req.form_urlencoded_tuple);
    try readKvList(alloc, obj, "form_urlencoded_tuple_not", &req.form_urlencoded_tuple_not);
    try readStrList(alloc, obj, "form_urlencoded_tuple_exists", &req.form_urlencoded_tuple_exists);
    try readStrList(alloc, obj, "form_urlencoded_tuple_missing", &req.form_urlencoded_tuple_missing);
    try readKvList(alloc, obj, "form_urlencoded_tuple_includes", &req.form_urlencoded_tuple_includes);
    try readKvList(alloc, obj, "form_urlencoded_tuple_excludes", &req.form_urlencoded_tuple_excludes);
    try readKvList(alloc, obj, "form_urlencoded_tuple_prefix", &req.form_urlencoded_tuple_prefix);
    try readKvList(alloc, obj, "form_urlencoded_tuple_suffix", &req.form_urlencoded_tuple_suffix);
    try readKvList(alloc, obj, "form_urlencoded_tuple_prefix_not", &req.form_urlencoded_tuple_prefix_not);
    try readKvList(alloc, obj, "form_urlencoded_tuple_suffix_not", &req.form_urlencoded_tuple_suffix_not);
    try readKvPatList(alloc, obj, "form_urlencoded_tuple_matches", &req.form_urlencoded_tuple_matches);
    try readKvCountList(alloc, obj, "form_urlencoded_tuple_count", &req.form_urlencoded_tuple_count);

    return req;
}

/// Serialize `MockServerHttpResponse` into an existing byte buffer.
pub fn writeMockResponseJson(
    alloc: std.mem.Allocator,
    out: *std.ArrayListUnmanaged(u8),
    resp: *const MockServerHttpResponse,
): void! {
    try out.append(alloc, '{');
    let first = true;

    if (st := resp.status) {
        try writeComma(alloc, out, &first);
        const s = try std.fmt.allocPrint(alloc, "\"status\":{d}", .{st});
        defer { unsafe { alloc.free(s); } }
        try out.appendSlice(alloc, s);
    }
    try writeKvListField(alloc, out, &first, "headers", resp.headers.items);
    if (b := resp.body) {
        const b64 = try encodeBase64Alloc(alloc, b.asSlice());
        defer { unsafe { alloc.free(b64); } }
        try writeComma(alloc, out, &first);
        try out.appendSlice(alloc, "\"body_base64\":");
        try writeJsonEscapedString(alloc, out, b64);
    }
    if (d := resp.delay_ms) {
        try writeComma(alloc, out, &first);
        const s = try std.fmt.allocPrint(alloc, "\"delay_ms\":{d}", .{d});
        defer { unsafe { alloc.free(s); } }
        try out.appendSlice(alloc, s);
    }
    try out.append(alloc, '}');
}

/// Deserialize `MockServerHttpResponse` from a `JsonValue` object.
pub fn mockResponseFromJsonValue(
    alloc: std.mem.Allocator,
    obj: *const JsonValue,
): MockServerHttpResponse! {
    if (obj.tag != JsonTag.Object) return error.DeserializationError;
    let resp = MockServerHttpResponse.init();
    errdefer resp.deinit(alloc);

    if (sv := obj.objectGet("status")) {
        if (sv.tag == JsonTag.Int && sv.int_val >= 100 && sv.int_val <= 599) {
            resp.status = @as(u16, @intCast(sv.int_val));
        }
    }
    try readKvList(alloc, obj, "headers", &resp.headers);
    if (b64v := obj.objectGet("body_base64")) {
        if (b64v.tag == JsonTag.String) {
            resp.body = HttpMockBytes.fromOwned(try decodeBase64Alloc(alloc, b64v.str_val));
        }
    } else if (bv := obj.objectGet("body")) {
        if (bv.tag == JsonTag.String) {
            resp.body = try HttpMockBytes.fromSlice(alloc, bv.str_val);
        }
    }
    if (dv := obj.objectGet("delay_ms")) {
        if (dv.tag == JsonTag.Int && dv.int_val >= 0) {
            resp.delay_ms = @as(u64, @intCast(dv.int_val));
        }
    }
    return resp;
}

// ============================================================================
// JSON Serialization of ClosestMatch, Mismatch, DiffResult, and Rule Configs
// ============================================================================

/// Serialize `ClosestMatch` to JSON (used by `POST /__httpmock__/verify`).
pub fn closestMatchToJson(alloc: std.mem.Allocator, cm: *const ClosestMatch): []u8! {
    let out: std.ArrayListUnmanaged(u8) = .empty;
    errdefer out.deinit(alloc);

    const head = try std.fmt.allocPrint(alloc, "{{\"request_index\":{d},\"mismatches\":[", .{cm.request_index});
    defer { unsafe { alloc.free(head); } }
    try out.appendSlice(alloc, head);

    for (i of 0..cm.mismatches.items.len) {
        if (i > 0) try out.append(alloc, ',');
        try writeMismatchJson(alloc, &out, &cm.mismatches.items[i]);
    }
    try out.appendSlice(alloc, "]}");
    return try out.toOwnedSlice(alloc);
}

fn writeMismatchJson(
    alloc: std.mem.Allocator,
    out: *std.ArrayListUnmanaged(u8),
    mm: *const Mismatch,
): void! {
    try out.appendSlice(alloc, "{\"entity\":");
    try writeJsonEscapedString(alloc, out, mm.entity);
    try out.appendSlice(alloc, ",\"matcher_method\":");
    try writeJsonEscapedString(alloc, out, mm.matcher_method);
    try out.appendSlice(alloc, ",\"best_match\":");
    try out.appendSlice(alloc, if (mm.best_match) "true" else "false");

    if (cmp := mm.comparison) {
        try out.appendSlice(alloc, ",\"comparison\":{\"operator\":");
        try writeJsonEscapedString(alloc, out, cmp.operator);
        try out.appendSlice(alloc, ",\"expected\":");
        try writeJsonEscapedString(alloc, out, cmp.expected);
        try out.appendSlice(alloc, ",\"actual\":");
        try writeJsonEscapedString(alloc, out, cmp.actual);
        try out.append(alloc, '}');
    }
    if (fc := mm.function_comparison) {
        const s = try std.fmt.allocPrint(alloc, ",\"function_comparison\":{{\"index\":{d}}}", .{fc.index});
        defer { unsafe { alloc.free(s); } }
        try out.appendSlice(alloc, s);
    }
    if (kvc := mm.key_value_comparison) {
        try out.appendSlice(alloc, ",\"key_value_comparison\":{");
        let first = true;
        if (k := kvc.key) {
            try writeComma(alloc, out, &first);
            try out.appendSlice(alloc, "\"key\":");
            try writeKvAttrJson(alloc, out, &k);
        }
        if (v := kvc.value) {
            try writeComma(alloc, out, &first);
            try out.appendSlice(alloc, "\"value\":");
            try writeKvAttrJson(alloc, out, &v);
        }
        if (ec := kvc.expected_count) {
            try writeComma(alloc, out, &first);
            const s = try std.fmt.allocPrint(alloc, "\"expected_count\":{d}", .{ec});
            defer { unsafe { alloc.free(s); } }
            try out.appendSlice(alloc, s);
        }
        if (ac := kvc.actual_count) {
            try writeComma(alloc, out, &first);
            const s = try std.fmt.allocPrint(alloc, "\"actual_count\":{d}", .{ac});
            defer { unsafe { alloc.free(s); } }
            try out.appendSlice(alloc, s);
        }
        try writeComma(alloc, out, &first);
        try out.appendSlice(alloc, "\"all\":[");
        for (i of 0..kvc.all.items.len) {
            if (i > 0) try out.append(alloc, ',');
            try out.appendSlice(alloc, "{\"key\":");
            try writeJsonEscapedString(alloc, out, kvc.all.items[i].key);
            if (val := kvc.all.items[i].value) {
                try out.appendSlice(alloc, ",\"value\":");
                try writeJsonEscapedString(alloc, out, val);
            }
            try out.append(alloc, '}');
        }
        try out.appendSlice(alloc, "]}");
    }
    if (d := mm.diff) {
        try out.appendSlice(alloc, ",\"diff\":{\"differences\":[");
        for (i of 0..d.differences.items.len) {
            if (i > 0) try out.append(alloc, ',');
            const kind_s: []const u8 = switch (d.differences.items[i].kind) {
                DiffKind.Same => "Same",
                DiffKind.Add => "Add",
                DiffKind.Rem => "Rem",
            };
            try out.appendSlice(alloc, "{\"kind\":");
            try writeJsonEscapedString(alloc, out, kind_s);
            try out.appendSlice(alloc, ",\"text\":");
            try writeJsonEscapedString(alloc, out, d.differences.items[i].text);
            try out.append(alloc, '}');
        }
        const tail = try std.fmt.allocPrint(alloc, "],\"distance\":{d}}}", .{d.distance});
        defer { unsafe { alloc.free(tail); } }
        try out.appendSlice(alloc, tail);
    }
    try out.append(alloc, '}');
}

fn writeKvAttrJson(
    alloc: std.mem.Allocator,
    out: *std.ArrayListUnmanaged(u8),
    attr: *const KeyValueComparisonAttribute,
): void! {
    try out.appendSlice(alloc, "{\"operator\":");
    try writeJsonEscapedString(alloc, out, attr.operator);
    try out.appendSlice(alloc, ",\"expected\":");
    try writeJsonEscapedString(alloc, out, attr.expected);
    if (act := attr.actual) {
        try out.appendSlice(alloc, ",\"actual\":");
        try writeJsonEscapedString(alloc, out, act);
    }
    try out.append(alloc, '}');
}

/// Serialize `ForwardingRuleConfig` to JSON.
pub fn forwardingRuleConfigToJson(alloc: std.mem.Allocator, cfg: *const ForwardingRuleConfig): []u8! {
    let out: std.ArrayListUnmanaged(u8) = .empty;
    errdefer out.deinit(alloc);
    try out.appendSlice(alloc, "{\"target_base_url\":");
    try writeJsonEscapedString(alloc, &out, cfg.target_base_url);
    try out.appendSlice(alloc, ",\"request_requirements\":");
    try writeRequestRequirementsJson(alloc, &out, &cfg.request_requirements);
    let first = false;
    try writeKvListField(alloc, &out, &first, "request_header", cfg.request_header.items);
    try out.append(alloc, '}');
    return try out.toOwnedSlice(alloc);
}

/// Serialize `ProxyRuleConfig` to JSON.
pub fn proxyRuleConfigToJson(alloc: std.mem.Allocator, cfg: *const ProxyRuleConfig): []u8! {
    let out: std.ArrayListUnmanaged(u8) = .empty;
    errdefer out.deinit(alloc);
    try out.appendSlice(alloc, "{\"request_requirements\":");
    try writeRequestRequirementsJson(alloc, &out, &cfg.request_requirements);
    let first = false;
    try writeKvListField(alloc, &out, &first, "request_header", cfg.request_header.items);
    try out.append(alloc, '}');
    return try out.toOwnedSlice(alloc);
}

/// Serialize `RecordingRuleConfig` to JSON.
pub fn recordingRuleConfigToJson(alloc: std.mem.Allocator, cfg: *const RecordingRuleConfig): []u8! {
    let out: std.ArrayListUnmanaged(u8) = .empty;
    errdefer out.deinit(alloc);
    try out.appendSlice(alloc, "{\"request_requirements\":");
    try writeRequestRequirementsJson(alloc, &out, &cfg.request_requirements);
    let first = false;
    try writeStrListField(alloc, &out, &first, "record_headers", cfg.record_headers.items);
    try out.appendSlice(alloc, ",\"record_response_delays\":");
    try out.appendSlice(alloc, if (cfg.record_response_delays) "true" else "false");
    try out.append(alloc, '}');
    return try out.toOwnedSlice(alloc);
}

// ============================================================================
// Private JSON Field Read/Write Helpers
// ============================================================================

fn writeComma(alloc: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8), first: *bool): void! {
    if (!first.*) try out.append(alloc, ',');
    first.* = false;
}

fn writeOptStrField(
    alloc: std.mem.Allocator,
    out: *std.ArrayListUnmanaged(u8),
    first: *bool,
    key: []const u8,
    val: ([]u8)?,
): void! {
    if (s := val) {
        try writeComma(alloc, out, first);
        try writeJsonEscapedString(alloc, out, key);
        try out.append(alloc, ':');
        try writeJsonEscapedString(alloc, out, s);
    }
}

fn writeStrListField(
    alloc: std.mem.Allocator,
    out: *std.ArrayListUnmanaged(u8),
    first: *bool,
    key: []const u8,
    items: []const []u8,
): void! {
    if (items.len == 0) return;
    try writeComma(alloc, out, first);
    try writeJsonEscapedString(alloc, out, key);
    try out.appendSlice(alloc, ":[");
    for (i of 0..items.len) {
        if (i > 0) try out.append(alloc, ',');
        try writeJsonEscapedString(alloc, out, items[i]);
    }
    try out.append(alloc, ']');
}

fn writeRegexListField(
    alloc: std.mem.Allocator,
    out: *std.ArrayListUnmanaged(u8),
    first: *bool,
    key: []const u8,
    items: []const HttpMockRegex,
): void! {
    if (items.len == 0) return;
    try writeComma(alloc, out, first);
    try writeJsonEscapedString(alloc, out, key);
    try out.appendSlice(alloc, ":[");
    for (i of 0..items.len) {
        if (i > 0) try out.append(alloc, ',');
        try writeJsonEscapedString(alloc, out, items[i].asStr());
    }
    try out.append(alloc, ']');
}

fn writeBytesListField(
    alloc: std.mem.Allocator,
    out: *std.ArrayListUnmanaged(u8),
    first: *bool,
    key: []const u8,
    items: []const HttpMockBytes,
): void! {
    if (items.len == 0) return;
    try writeComma(alloc, out, first);
    try writeJsonEscapedString(alloc, out, key);
    try out.appendSlice(alloc, ":[");
    for (i of 0..items.len) {
        if (i > 0) try out.append(alloc, ',');
        const b64 = try encodeBase64Alloc(alloc, items[i].asSlice());
        defer { unsafe { alloc.free(b64); } }
        try writeJsonEscapedString(alloc, out, b64);
    }
    try out.append(alloc, ']');
}

fn writeKvListField(
    alloc: std.mem.Allocator,
    out: *std.ArrayListUnmanaged(u8),
    first: *bool,
    key: []const u8,
    items: []const KeyValuePair,
): void! {
    if (items.len == 0) return;
    try writeComma(alloc, out, first);
    try writeJsonEscapedString(alloc, out, key);
    try out.appendSlice(alloc, ":[");
    for (i of 0..items.len) {
        if (i > 0) try out.append(alloc, ',');
        try out.append(alloc, '[');
        try writeJsonEscapedString(alloc, out, items[i].key);
        try out.append(alloc, ',');
        try writeJsonEscapedString(alloc, out, items[i].value);
        try out.append(alloc, ']');
    }
    try out.append(alloc, ']');
}

fn writeKvPatListField(
    alloc: std.mem.Allocator,
    out: *std.ArrayListUnmanaged(u8),
    first: *bool,
    key: []const u8,
    items: []const KeyValuePatternPair,
): void! {
    if (items.len == 0) return;
    try writeComma(alloc, out, first);
    try writeJsonEscapedString(alloc, out, key);
    try out.appendSlice(alloc, ":[");
    for (i of 0..items.len) {
        if (i > 0) try out.append(alloc, ',');
        try out.append(alloc, '[');
        try writeJsonEscapedString(alloc, out, items[i].key.asStr());
        try out.append(alloc, ',');
        try writeJsonEscapedString(alloc, out, items[i].value.asStr());
        try out.append(alloc, ']');
    }
    try out.append(alloc, ']');
}

fn writeKvCountListField(
    alloc: std.mem.Allocator,
    out: *std.ArrayListUnmanaged(u8),
    first: *bool,
    key: []const u8,
    items: []const KeyValuePatternCountTriple,
): void! {
    if (items.len == 0) return;
    try writeComma(alloc, out, first);
    try writeJsonEscapedString(alloc, out, key);
    try out.appendSlice(alloc, ":[");
    for (i of 0..items.len) {
        if (i > 0) try out.append(alloc, ',');
        try out.append(alloc, '[');
        try writeJsonEscapedString(alloc, out, items[i].key.asStr());
        try out.append(alloc, ',');
        try writeJsonEscapedString(alloc, out, items[i].value.asStr());
        const ns = try std.fmt.allocPrint(alloc, ",{d}]", .{items[i].count});
        defer { unsafe { alloc.free(ns); } }
        try out.appendSlice(alloc, ns);
    }
    try out.append(alloc, ']');
}

fn readOptStr(alloc: std.mem.Allocator, obj: *const JsonValue, key: []const u8): ([]u8)?! {
    if (v := obj.objectGet(key)) {
        if (v.tag == JsonTag.String) {
            return try unsafe { alloc.dupe(u8, v.str_val) };
        }
    }
    return null;
}

fn readStrList(
    alloc: std.mem.Allocator,
    obj: *const JsonValue,
    key: []const u8,
    dst: *std.ArrayListUnmanaged([]u8),
): void! {
    const v = obj.objectGet(key) ?? return;
    if (v.tag != JsonTag.Array) return;
    for (el of v.arr_val.items) {
        if (el.tag == JsonTag.String) {
            try dst.append(alloc, try unsafe { alloc.dupe(u8, el.str_val) });
        }
    }
}

fn readRegexList(
    alloc: std.mem.Allocator,
    obj: *const JsonValue,
    key: []const u8,
    dst: *std.ArrayListUnmanaged(HttpMockRegex),
): void! {
    const v = obj.objectGet(key) ?? return;
    if (v.tag != JsonTag.Array) return;
    for (el of v.arr_val.items) {
        if (el.tag == JsonTag.String) {
            try dst.append(alloc, try HttpMockRegex.init(alloc, el.str_val));
        }
    }
}

fn readBytesList(
    alloc: std.mem.Allocator,
    obj: *const JsonValue,
    key: []const u8,
    dst: *std.ArrayListUnmanaged(HttpMockBytes),
): void! {
    const v = obj.objectGet(key) ?? return;
    if (v.tag != JsonTag.Array) return;
    for (el of v.arr_val.items) {
        if (el.tag == JsonTag.String) {
            const raw = decodeBase64Alloc(alloc, el.str_val) catch try unsafe { alloc.dupe(u8, el.str_val) };
            try dst.append(alloc, HttpMockBytes.fromOwned(raw));
        }
    }
}

fn readKvList(
    alloc: std.mem.Allocator,
    obj: *const JsonValue,
    key: []const u8,
    dst: *std.ArrayListUnmanaged(KeyValuePair),
): void! {
    const v = obj.objectGet(key) ?? return;
    if (v.tag != JsonTag.Array) return;
    for (el of v.arr_val.items) {
        if (el.tag == JsonTag.Array && el.arr_val.items.len >= 2) {
            if (el.arr_val.items[0].tag == JsonTag.String && el.arr_val.items[1].tag == JsonTag.String) {
                try dst.append(alloc, try KeyValuePair.init(alloc, el.arr_val.items[0].str_val, el.arr_val.items[1].str_val));
            }
        }
    }
}

fn readKvPatList(
    alloc: std.mem.Allocator,
    obj: *const JsonValue,
    key: []const u8,
    dst: *std.ArrayListUnmanaged(KeyValuePatternPair),
): void! {
    const v = obj.objectGet(key) ?? return;
    if (v.tag != JsonTag.Array) return;
    for (el of v.arr_val.items) {
        if (el.tag == JsonTag.Array && el.arr_val.items.len >= 2) {
            if (el.arr_val.items[0].tag == JsonTag.String && el.arr_val.items[1].tag == JsonTag.String) {
                try dst.append(alloc, try KeyValuePatternPair.init(alloc, el.arr_val.items[0].str_val, el.arr_val.items[1].str_val));
            }
        }
    }
}

fn readKvCountList(
    alloc: std.mem.Allocator,
    obj: *const JsonValue,
    key: []const u8,
    dst: *std.ArrayListUnmanaged(KeyValuePatternCountTriple),
): void! {
    const v = obj.objectGet(key) ?? return;
    if (v.tag != JsonTag.Array) return;
    for (el of v.arr_val.items) {
        if (el.tag == JsonTag.Array && el.arr_val.items.len >= 3) {
            if (el.arr_val.items[0].tag == JsonTag.String &&
                el.arr_val.items[1].tag == JsonTag.String &&
                el.arr_val.items[2].tag == JsonTag.Int &&
                el.arr_val.items[2].int_val >= 0)
            {
                try dst.append(
                    alloc,
                    try KeyValuePatternCountTriple.init(
                        alloc,
                        el.arr_val.items[0].str_val,
                        el.arr_val.items[1].str_val,
                        @as(usize, @intCast(el.arr_val.items[2].int_val)),
                    ),
                );
            }
        }
    }
}
