// packages/httpmock/src/common_yaml_extended.cp
// Extended YAML & JSON serialization/deserialization for StaticMockDefinition
// covering all 70+ RequestRequirements matcher fields (host_*, port_not, method_not,
// path_*, query_param_*, header_*, cookie_*, form_urlencoded_tuple_*, body_*, json_body_*).
// Mirrors crates.io/httpmock@0.9.0 src/common/static_mock.rs full field coverage.
const std = @import("std");
import { isSpace } from "cap:ascii";
import { JsonValue, JsonTag } from "./common_util.cp";
import { MockDefinition } from "./common_model.cp";
import {
    StaticMockDefinition,
    StaticRequestRequirements,
    StaticHTTPResponse,
    NameValueStringPair,
    NameValuePatternPair,
    StaticKeyValuePatternCountTriple,
    encodeBase64Alloc,
} from "./common_static_mock.cp";
import { mockDefinitionToJson, mockDefinitionFromJson } from "./api_json_codec.cp";

/// Serialize a `StaticMockDefinition` into full-fidelity YAML emitting every populated
/// `when:` and `then:` constraint (including negated, prefix/suffix, regex, count, and JSON fields).
pub fn serializeStaticMockFullYaml(
    alloc: std.mem.Allocator,
    sd: *const StaticMockDefinition,
): []u8! {
    let out: std.ArrayListUnmanaged(u8) = .empty;
    errdefer out.deinit(alloc);

    try out.appendSlice(alloc, "when:\n");
    const w = &sd.when;

    // Scheme
    if (s := w.scheme) try writeYamlField(alloc, &out, "  scheme", s);
    if (s := w.scheme_not) try writeYamlField(alloc, &out, "  scheme_not", s);

    // Host
    if (s := w.host) try writeYamlField(alloc, &out, "  host", s);
    try writeYamlStrSeq(alloc, &out, "  host_not", w.host_not.items);
    try writeYamlStrSeq(alloc, &out, "  host_contains", w.host_contains.items);
    try writeYamlStrSeq(alloc, &out, "  host_excludes", w.host_excludes.items);
    try writeYamlStrSeq(alloc, &out, "  host_prefix", w.host_prefix.items);
    try writeYamlStrSeq(alloc, &out, "  host_suffix", w.host_suffix.items);
    try writeYamlStrSeq(alloc, &out, "  host_prefix_not", w.host_prefix_not.items);
    try writeYamlStrSeq(alloc, &out, "  host_suffix_not", w.host_suffix_not.items);
    try writeYamlStrSeq(alloc, &out, "  host_matches", w.host_matches.items);

    // Port
    if (p := w.port) {
        const s = try std.fmt.allocPrint(alloc, "  port: {d}\n", .{p});
        defer { unsafe { alloc.free(s); } }
        try out.appendSlice(alloc, s);
    }
    if (w.port_not.items.len > 0) {
        try out.appendSlice(alloc, "  port_not:\n");
        for (pn of w.port_not.items) {
            const s = try std.fmt.allocPrint(alloc, "    - {d}\n", .{pn});
            defer { unsafe { alloc.free(s); } }
            try out.appendSlice(alloc, s);
        }
    }

    // Method
    if (s := w.method) try writeYamlField(alloc, &out, "  method", s);
    try writeYamlStrSeq(alloc, &out, "  method_not", w.method_not.items);

    // Path
    if (s := w.path) try writeYamlField(alloc, &out, "  path", s);
    try writeYamlStrSeq(alloc, &out, "  path_not", w.path_not.items);
    try writeYamlStrSeq(alloc, &out, "  path_includes", w.path_includes.items);
    try writeYamlStrSeq(alloc, &out, "  path_excludes", w.path_excludes.items);
    try writeYamlStrSeq(alloc, &out, "  path_prefix", w.path_prefix.items);
    try writeYamlStrSeq(alloc, &out, "  path_suffix", w.path_suffix.items);
    try writeYamlStrSeq(alloc, &out, "  path_prefix_not", w.path_prefix_not.items);
    try writeYamlStrSeq(alloc, &out, "  path_suffix_not", w.path_suffix_not.items);
    try writeYamlStrSeq(alloc, &out, "  path_matches", w.path_matches.items);

    // Query params
    try writeYamlPairSeq(alloc, &out, "  query_param", w.query_param.items);
    try writeYamlPairSeq(alloc, &out, "  query_param_not", w.query_param_not.items);
    try writeYamlStrSeq(alloc, &out, "  query_param_exists", w.query_param_exists.items);
    try writeYamlStrSeq(alloc, &out, "  query_param_missing", w.query_param_missing.items);
    try writeYamlPairSeq(alloc, &out, "  query_param_includes", w.query_param_includes.items);
    try writeYamlPairSeq(alloc, &out, "  query_param_excludes", w.query_param_excludes.items);
    try writeYamlPairSeq(alloc, &out, "  query_param_prefix", w.query_param_prefix.items);
    try writeYamlPairSeq(alloc, &out, "  query_param_suffix", w.query_param_suffix.items);
    try writeYamlPairSeq(alloc, &out, "  query_param_prefix_not", w.query_param_prefix_not.items);
    try writeYamlPairSeq(alloc, &out, "  query_param_suffix_not", w.query_param_suffix_not.items);
    try writeYamlPatPairSeq(alloc, &out, "  query_param_matches", w.query_param_matches.items);
    try writeYamlTripleSeq(alloc, &out, "  query_param_count", w.query_param_count.items);

    // Headers
    try writeYamlPairSeq(alloc, &out, "  header", w.header.items);
    try writeYamlPairSeq(alloc, &out, "  header_not", w.header_not.items);
    try writeYamlStrSeq(alloc, &out, "  header_exists", w.header_exists.items);
    try writeYamlStrSeq(alloc, &out, "  header_missing", w.header_missing.items);
    try writeYamlPairSeq(alloc, &out, "  header_includes", w.header_includes.items);
    try writeYamlPairSeq(alloc, &out, "  header_excludes", w.header_excludes.items);
    try writeYamlPairSeq(alloc, &out, "  header_prefix", w.header_prefix.items);
    try writeYamlPairSeq(alloc, &out, "  header_suffix", w.header_suffix.items);
    try writeYamlPairSeq(alloc, &out, "  header_prefix_not", w.header_prefix_not.items);
    try writeYamlPairSeq(alloc, &out, "  header_suffix_not", w.header_suffix_not.items);
    try writeYamlPatPairSeq(alloc, &out, "  header_matches", w.header_matches.items);
    try writeYamlTripleSeq(alloc, &out, "  header_count", w.header_count.items);

    // Cookies
    try writeYamlPairSeq(alloc, &out, "  cookie", w.cookie.items);
    try writeYamlPairSeq(alloc, &out, "  cookie_not", w.cookie_not.items);
    try writeYamlStrSeq(alloc, &out, "  cookie_exists", w.cookie_exists.items);
    try writeYamlStrSeq(alloc, &out, "  cookie_missing", w.cookie_missing.items);
    try writeYamlPairSeq(alloc, &out, "  cookie_includes", w.cookie_includes.items);
    try writeYamlPairSeq(alloc, &out, "  cookie_excludes", w.cookie_excludes.items);
    try writeYamlPairSeq(alloc, &out, "  cookie_prefix", w.cookie_prefix.items);
    try writeYamlPairSeq(alloc, &out, "  cookie_suffix", w.cookie_suffix.items);
    try writeYamlPairSeq(alloc, &out, "  cookie_prefix_not", w.cookie_prefix_not.items);
    try writeYamlPairSeq(alloc, &out, "  cookie_suffix_not", w.cookie_suffix_not.items);
    try writeYamlPatPairSeq(alloc, &out, "  cookie_matches", w.cookie_matches.items);
    try writeYamlTripleSeq(alloc, &out, "  cookie_count", w.cookie_count.items);

    // Body & JSON
    if (b := w.body) try writeYamlField(alloc, &out, "  body", b);
    if (b64 := w.body_base64) try writeYamlField(alloc, &out, "  body_base64", b64);
    try writeYamlStrSeq(alloc, &out, "  body_not", w.body_not.items);
    try writeYamlStrSeq(alloc, &out, "  body_includes", w.body_includes.items);
    try writeYamlStrSeq(alloc, &out, "  body_excludes", w.body_excludes.items);
    try writeYamlStrSeq(alloc, &out, "  body_prefix", w.body_prefix.items);
    try writeYamlStrSeq(alloc, &out, "  body_suffix", w.body_suffix.items);
    try writeYamlStrSeq(alloc, &out, "  body_prefix_not", w.body_prefix_not.items);
    try writeYamlStrSeq(alloc, &out, "  body_suffix_not", w.body_suffix_not.items);
    try writeYamlStrSeq(alloc, &out, "  body_matches", w.body_matches.items);

    if (jb := w.json_body) {
        const js = try jb.stringify(alloc);
        defer { unsafe { alloc.free(js); } }
        try writeYamlField(alloc, &out, "  json_body", js);
    }
    if (jbn := w.json_body_not) {
        const js = try jbn.stringify(alloc);
        defer { unsafe { alloc.free(js); } }
        try writeYamlField(alloc, &out, "  json_body_not", js);
    }
    if (w.json_body_includes.items.len > 0) {
        try out.appendSlice(alloc, "  json_body_includes:\n");
        for (j of w.json_body_includes.items) {
            const js = try j.stringify(alloc);
            defer { unsafe { alloc.free(js); } }
            try writeYamlSeqItem(alloc, &out, js);
        }
    }
    if (w.json_body_excludes.items.len > 0) {
        try out.appendSlice(alloc, "  json_body_excludes:\n");
        for (j of w.json_body_excludes.items) {
            const js = try j.stringify(alloc);
            defer { unsafe { alloc.free(js); } }
            try writeYamlSeqItem(alloc, &out, js);
        }
    }

    // Form-urlencoded tuples
    try writeYamlPairSeq(alloc, &out, "  form_urlencoded_tuple", w.form_urlencoded_tuple.items);
    try writeYamlPairSeq(alloc, &out, "  form_urlencoded_tuple_not", w.form_urlencoded_tuple_not.items);
    try writeYamlStrSeq(alloc, &out, "  form_urlencoded_tuple_exists", w.form_urlencoded_tuple_exists.items);
    try writeYamlStrSeq(alloc, &out, "  form_urlencoded_tuple_missing", w.form_urlencoded_tuple_missing.items);
    try writeYamlPairSeq(alloc, &out, "  form_urlencoded_tuple_includes", w.form_urlencoded_tuple_includes.items);
    try writeYamlPairSeq(alloc, &out, "  form_urlencoded_tuple_excludes", w.form_urlencoded_tuple_excludes.items);
    try writeYamlPairSeq(alloc, &out, "  form_urlencoded_tuple_prefix", w.form_urlencoded_tuple_prefix.items);
    try writeYamlPairSeq(alloc, &out, "  form_urlencoded_tuple_suffix", w.form_urlencoded_tuple_suffix.items);
    try writeYamlPairSeq(alloc, &out, "  form_urlencoded_tuple_prefix_not", w.form_urlencoded_tuple_prefix_not.items);
    try writeYamlPairSeq(alloc, &out, "  form_urlencoded_tuple_suffix_not", w.form_urlencoded_tuple_suffix_not.items);
    try writeYamlPatPairSeq(alloc, &out, "  form_urlencoded_tuple_matches", w.form_urlencoded_tuple_matches.items);
    try writeYamlTripleSeq(alloc, &out, "  form_urlencoded_tuple_count", w.form_urlencoded_tuple_count.items);

    // Response (`then:`)
    try out.appendSlice(alloc, "then:\n");
    if (st := sd.then.status) {
        const s = try std.fmt.allocPrint(alloc, "  status: {d}\n", .{st});
        defer { unsafe { alloc.free(s); } }
        try out.appendSlice(alloc, s);
    }
    try writeYamlPairSeq(alloc, &out, "  header", sd.then.header.items);
    if (b := sd.then.body) try writeYamlField(alloc, &out, "  body", b);
    if (b64 := sd.then.body_base64) try writeYamlField(alloc, &out, "  body_base64", b64);
    if (bf := sd.then.body_file) try writeYamlField(alloc, &out, "  body_file", bf);
    if (d := sd.then.delay_ms) {
        const s = try std.fmt.allocPrint(alloc, "  delay: {d}\n", .{d});
        defer { unsafe { alloc.free(s); } }
        try out.appendSlice(alloc, s);
    }
    if (n := sd.up_to_n_times) {
        const s = try std.fmt.allocPrint(alloc, "up_to_n_times: {d}\n", .{n});
        defer { unsafe { alloc.free(s); } }
        try out.appendSlice(alloc, s);
    }

    return try out.toOwnedSlice(alloc);
}

/// Convert a `StaticMockDefinition` to JSON via `MockDefinition` wire codec.
pub fn staticMockToJson(alloc: std.mem.Allocator, sd: *const StaticMockDefinition): []u8! {
    let def = try sd.toMockDefinition(alloc);
    defer def.deinit(alloc);
    return try mockDefinitionToJson(alloc, &def);
}

/// Parse a JSON mock definition string into a `StaticMockDefinition`.
pub fn staticMockFromJson(alloc: std.mem.Allocator, json_str: []const u8): StaticMockDefinition! {
    let def = try mockDefinitionFromJson(alloc, json_str);
    defer def.deinit(alloc);
    return try StaticMockDefinition.fromMockDefinition(alloc, &def);
}

// ============================================================================
// Private YAML formatting helpers
// ============================================================================

fn writeYamlField(
    alloc: std.mem.Allocator,
    out: *std.ArrayListUnmanaged(u8),
    key: []const u8,
    val: []const u8,
): void! {
    try out.appendSlice(alloc, key);
    try out.appendSlice(alloc, ": \"");
    try appendYamlEscaped(alloc, out, val);
    try out.appendSlice(alloc, "\"\n");
}

fn writeYamlSeqItem(
    alloc: std.mem.Allocator,
    out: *std.ArrayListUnmanaged(u8),
    val: []const u8,
): void! {
    try out.appendSlice(alloc, "    - \"");
    try appendYamlEscaped(alloc, out, val);
    try out.appendSlice(alloc, "\"\n");
}

fn writeYamlStrSeq(
    alloc: std.mem.Allocator,
    out: *std.ArrayListUnmanaged(u8),
    key: []const u8,
    items: []const []u8,
): void! {
    if (items.len == 0) return;
    try out.appendSlice(alloc, key);
    try out.appendSlice(alloc, ":\n");
    for (s of items) {
        try writeYamlSeqItem(alloc, out, s);
    }
}

fn writeYamlPairSeq(
    alloc: std.mem.Allocator,
    out: *std.ArrayListUnmanaged(u8),
    key: []const u8,
    items: []const NameValueStringPair,
): void! {
    if (items.len == 0) return;
    try out.appendSlice(alloc, key);
    try out.appendSlice(alloc, ":\n");
    for (p of items) {
        try writeYamlField(alloc, out, "    - name", p.name);
        try writeYamlField(alloc, out, "      value", p.value);
    }
}

fn writeYamlPatPairSeq(
    alloc: std.mem.Allocator,
    out: *std.ArrayListUnmanaged(u8),
    key: []const u8,
    items: []const NameValuePatternPair,
): void! {
    if (items.len == 0) return;
    try out.appendSlice(alloc, key);
    try out.appendSlice(alloc, ":\n");
    for (p of items) {
        try writeYamlField(alloc, out, "    - name", p.name);
        try writeYamlField(alloc, out, "      value", p.value);
    }
}

fn writeYamlTripleSeq(
    alloc: std.mem.Allocator,
    out: *std.ArrayListUnmanaged(u8),
    key: []const u8,
    items: []const StaticKeyValuePatternCountTriple,
): void! {
    if (items.len == 0) return;
    try out.appendSlice(alloc, key);
    try out.appendSlice(alloc, ":\n");
    for (t of items) {
        try writeYamlField(alloc, out, "    - name", t.name);
        try writeYamlField(alloc, out, "      value", t.value);
        const cs = try std.fmt.allocPrint(alloc, "      count: {d}\n", .{t.count});
        defer { unsafe { alloc.free(cs); } }
        try out.appendSlice(alloc, cs);
    }
}

fn appendYamlEscaped(
    alloc: std.mem.Allocator,
    out: *std.ArrayListUnmanaged(u8),
    val: []const u8,
): void! {
    for (c of val) {
        switch (c) {
            '"' => try out.appendSlice(alloc, "\\\""),
            '\\' => try out.appendSlice(alloc, "\\\\"),
            '\n' => try out.appendSlice(alloc, "\\n"),
            '\r' => try out.appendSlice(alloc, "\\r"),
            '\t' => try out.appendSlice(alloc, "\\t"),
            else => try out.append(alloc, c),
        }
    }
}
