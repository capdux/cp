// packages/httpmock/src/common_static_mock.cp
// Static YAML/JSON mock definition schema, bidirectional conversion with
// MockDefinition, base64 body encoding/decoding, and multi-document YAML codec.
// Mirrors crates.io/httpmock@0.9.0 src/common/static_mock.rs.
const std = @import("std");
import { OwnedBytes, ManagedVec } from "cap:col";
import { isValidUtf8 } from "cap:utf8";
import { isSpace } from "cap:ascii";
import {
    HttpMockBytes,
    HttpMockRegex,
    KeyValuePair,
    KeyValuePatternPair,
    KeyValuePatternCountTriple,
    MockServerHttpResponse,
} from "./common_types.cp";
import { JsonValue } from "./common_util.cp";
import { RequestRequirements, MockDefinition } from "./common_model.cp";

pub struct NameValueStringPair {
    name: []u8,
    value: []u8,

    pub static fn init(alloc: std.mem.Allocator, name: []const u8, value: []const u8): NameValueStringPair! {
        const n = try unsafe { alloc.dupe(u8, name) };
        errdefer { unsafe { alloc.free(n); } }
        const v = try unsafe { alloc.dupe(u8, value) };
        return NameValueStringPair { name: n, value: v };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.name.len > 0) unsafe { alloc.free(_.name); }
        if (_.value.len > 0) unsafe { alloc.free(_.value); }
        _.name = "";
        _.value = "";
    }
}

pub struct NameValuePatternPair {
    name: []u8,
    value: []u8,

    pub static fn init(alloc: std.mem.Allocator, name: []const u8, value: []const u8): NameValuePatternPair! {
        const n = try unsafe { alloc.dupe(u8, name) };
        errdefer { unsafe { alloc.free(n); } }
        const v = try unsafe { alloc.dupe(u8, value) };
        return NameValuePatternPair { name: n, value: v };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.name.len > 0) unsafe { alloc.free(_.name); }
        if (_.value.len > 0) unsafe { alloc.free(_.value); }
        _.name = "";
        _.value = "";
    }
}

pub struct StaticKeyValuePatternCountTriple {
    name: []u8,
    value: []u8,
    count: usize,

    pub static fn init(
        alloc: std.mem.Allocator,
        name: []const u8,
        value: []const u8,
        count: usize,
    ): StaticKeyValuePatternCountTriple! {
        const n = try unsafe { alloc.dupe(u8, name) };
        errdefer { unsafe { alloc.free(n); } }
        const v = try unsafe { alloc.dupe(u8, value) };
        return StaticKeyValuePatternCountTriple { name: n, value: v, count: count };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.name.len > 0) unsafe { alloc.free(_.name); }
        if (_.value.len > 0) unsafe { alloc.free(_.value); }
        _.name = "";
        _.value = "";
    }
}

/// Static declarative `when:` specification mirroring `StaticRequestRequirements`.
pub struct StaticRequestRequirements {
    scheme: ([]u8)? = null,
    scheme_not: ([]u8)? = null,
    host: ([]u8)? = null,
    host_not: ManagedVec<[]u8> = ManagedVec<[]u8>.init(std.heap.page_allocator),
    host_contains: ManagedVec<[]u8> = ManagedVec<[]u8>.init(std.heap.page_allocator),
    host_excludes: ManagedVec<[]u8> = ManagedVec<[]u8>.init(std.heap.page_allocator),
    host_prefix: ManagedVec<[]u8> = ManagedVec<[]u8>.init(std.heap.page_allocator),
    host_suffix: ManagedVec<[]u8> = ManagedVec<[]u8>.init(std.heap.page_allocator),
    host_prefix_not: ManagedVec<[]u8> = ManagedVec<[]u8>.init(std.heap.page_allocator),
    host_suffix_not: ManagedVec<[]u8> = ManagedVec<[]u8>.init(std.heap.page_allocator),
    host_matches: ManagedVec<[]u8> = ManagedVec<[]u8>.init(std.heap.page_allocator),
    port: u16? = null,
    port_not: ManagedVec<u16> = ManagedVec<u16>.init(std.heap.page_allocator),
    method: ([]u8)? = null,
    method_not: ManagedVec<[]u8> = ManagedVec<[]u8>.init(std.heap.page_allocator),
    path: ([]u8)? = null,
    path_not: ManagedVec<[]u8> = ManagedVec<[]u8>.init(std.heap.page_allocator),
    path_includes: ManagedVec<[]u8> = ManagedVec<[]u8>.init(std.heap.page_allocator),
    path_excludes: ManagedVec<[]u8> = ManagedVec<[]u8>.init(std.heap.page_allocator),
    path_prefix: ManagedVec<[]u8> = ManagedVec<[]u8>.init(std.heap.page_allocator),
    path_suffix: ManagedVec<[]u8> = ManagedVec<[]u8>.init(std.heap.page_allocator),
    path_prefix_not: ManagedVec<[]u8> = ManagedVec<[]u8>.init(std.heap.page_allocator),
    path_suffix_not: ManagedVec<[]u8> = ManagedVec<[]u8>.init(std.heap.page_allocator),
    path_matches: ManagedVec<[]u8> = ManagedVec<[]u8>.init(std.heap.page_allocator),

    query_param: ManagedVec<NameValueStringPair> = ManagedVec<NameValueStringPair>.init(std.heap.page_allocator),
    query_param_not: ManagedVec<NameValueStringPair> = ManagedVec<NameValueStringPair>.init(std.heap.page_allocator),
    query_param_exists: ManagedVec<[]u8> = ManagedVec<[]u8>.init(std.heap.page_allocator),
    query_param_missing: ManagedVec<[]u8> = ManagedVec<[]u8>.init(std.heap.page_allocator),
    query_param_includes: ManagedVec<NameValueStringPair> = ManagedVec<NameValueStringPair>.init(std.heap.page_allocator),
    query_param_excludes: ManagedVec<NameValueStringPair> = ManagedVec<NameValueStringPair>.init(std.heap.page_allocator),
    query_param_prefix: ManagedVec<NameValueStringPair> = ManagedVec<NameValueStringPair>.init(std.heap.page_allocator),
    query_param_suffix: ManagedVec<NameValueStringPair> = ManagedVec<NameValueStringPair>.init(std.heap.page_allocator),
    query_param_prefix_not: ManagedVec<NameValueStringPair> = ManagedVec<NameValueStringPair>.init(std.heap.page_allocator),
    query_param_suffix_not: ManagedVec<NameValueStringPair> = ManagedVec<NameValueStringPair>.init(std.heap.page_allocator),
    query_param_matches: ManagedVec<NameValuePatternPair> = ManagedVec<NameValuePatternPair>.init(std.heap.page_allocator),
    query_param_count: ManagedVec<StaticKeyValuePatternCountTriple> = ManagedVec<StaticKeyValuePatternCountTriple>.init(std.heap.page_allocator),

    header: ManagedVec<NameValueStringPair> = ManagedVec<NameValueStringPair>.init(std.heap.page_allocator),
    header_not: ManagedVec<NameValueStringPair> = ManagedVec<NameValueStringPair>.init(std.heap.page_allocator),
    header_exists: ManagedVec<[]u8> = ManagedVec<[]u8>.init(std.heap.page_allocator),
    header_missing: ManagedVec<[]u8> = ManagedVec<[]u8>.init(std.heap.page_allocator),
    header_includes: ManagedVec<NameValueStringPair> = ManagedVec<NameValueStringPair>.init(std.heap.page_allocator),
    header_excludes: ManagedVec<NameValueStringPair> = ManagedVec<NameValueStringPair>.init(std.heap.page_allocator),
    header_prefix: ManagedVec<NameValueStringPair> = ManagedVec<NameValueStringPair>.init(std.heap.page_allocator),
    header_suffix: ManagedVec<NameValueStringPair> = ManagedVec<NameValueStringPair>.init(std.heap.page_allocator),
    header_prefix_not: ManagedVec<NameValueStringPair> = ManagedVec<NameValueStringPair>.init(std.heap.page_allocator),
    header_suffix_not: ManagedVec<NameValueStringPair> = ManagedVec<NameValueStringPair>.init(std.heap.page_allocator),
    header_matches: ManagedVec<NameValuePatternPair> = ManagedVec<NameValuePatternPair>.init(std.heap.page_allocator),
    header_count: ManagedVec<StaticKeyValuePatternCountTriple> = ManagedVec<StaticKeyValuePatternCountTriple>.init(std.heap.page_allocator),

    cookie: ManagedVec<NameValueStringPair> = ManagedVec<NameValueStringPair>.init(std.heap.page_allocator),
    cookie_not: ManagedVec<NameValueStringPair> = ManagedVec<NameValueStringPair>.init(std.heap.page_allocator),
    cookie_exists: ManagedVec<[]u8> = ManagedVec<[]u8>.init(std.heap.page_allocator),
    cookie_missing: ManagedVec<[]u8> = ManagedVec<[]u8>.init(std.heap.page_allocator),
    cookie_includes: ManagedVec<NameValueStringPair> = ManagedVec<NameValueStringPair>.init(std.heap.page_allocator),
    cookie_excludes: ManagedVec<NameValueStringPair> = ManagedVec<NameValueStringPair>.init(std.heap.page_allocator),
    cookie_prefix: ManagedVec<NameValueStringPair> = ManagedVec<NameValueStringPair>.init(std.heap.page_allocator),
    cookie_suffix: ManagedVec<NameValueStringPair> = ManagedVec<NameValueStringPair>.init(std.heap.page_allocator),
    cookie_prefix_not: ManagedVec<NameValueStringPair> = ManagedVec<NameValueStringPair>.init(std.heap.page_allocator),
    cookie_suffix_not: ManagedVec<NameValueStringPair> = ManagedVec<NameValueStringPair>.init(std.heap.page_allocator),
    cookie_matches: ManagedVec<NameValuePatternPair> = ManagedVec<NameValuePatternPair>.init(std.heap.page_allocator),
    cookie_count: ManagedVec<StaticKeyValuePatternCountTriple> = ManagedVec<StaticKeyValuePatternCountTriple>.init(std.heap.page_allocator),

    body: ([]u8)? = null,
    body_base64: ([]u8)? = null,
    body_not: ManagedVec<[]u8> = ManagedVec<[]u8>.init(std.heap.page_allocator),
    body_includes: ManagedVec<[]u8> = ManagedVec<[]u8>.init(std.heap.page_allocator),
    body_excludes: ManagedVec<[]u8> = ManagedVec<[]u8>.init(std.heap.page_allocator),
    body_prefix: ManagedVec<[]u8> = ManagedVec<[]u8>.init(std.heap.page_allocator),
    body_suffix: ManagedVec<[]u8> = ManagedVec<[]u8>.init(std.heap.page_allocator),
    body_prefix_not: ManagedVec<[]u8> = ManagedVec<[]u8>.init(std.heap.page_allocator),
    body_suffix_not: ManagedVec<[]u8> = ManagedVec<[]u8>.init(std.heap.page_allocator),
    body_matches: ManagedVec<[]u8> = ManagedVec<[]u8>.init(std.heap.page_allocator),

    json_body: JsonValue? = null,
    json_body_not: JsonValue? = null,
    json_body_includes: ManagedVec<JsonValue> = ManagedVec<JsonValue>.init(std.heap.page_allocator),
    json_body_excludes: ManagedVec<JsonValue> = ManagedVec<JsonValue>.init(std.heap.page_allocator),

    form_urlencoded_tuple: ManagedVec<NameValueStringPair> = ManagedVec<NameValueStringPair>.init(std.heap.page_allocator),
    form_urlencoded_tuple_not: ManagedVec<NameValueStringPair> = ManagedVec<NameValueStringPair>.init(std.heap.page_allocator),
    form_urlencoded_tuple_exists: ManagedVec<[]u8> = ManagedVec<[]u8>.init(std.heap.page_allocator),
    form_urlencoded_tuple_missing: ManagedVec<[]u8> = ManagedVec<[]u8>.init(std.heap.page_allocator),
    form_urlencoded_tuple_includes: ManagedVec<NameValueStringPair> = ManagedVec<NameValueStringPair>.init(std.heap.page_allocator),
    form_urlencoded_tuple_excludes: ManagedVec<NameValueStringPair> = ManagedVec<NameValueStringPair>.init(std.heap.page_allocator),
    form_urlencoded_tuple_prefix: ManagedVec<NameValueStringPair> = ManagedVec<NameValueStringPair>.init(std.heap.page_allocator),
    form_urlencoded_tuple_suffix: ManagedVec<NameValueStringPair> = ManagedVec<NameValueStringPair>.init(std.heap.page_allocator),
    form_urlencoded_tuple_prefix_not: ManagedVec<NameValueStringPair> = ManagedVec<NameValueStringPair>.init(std.heap.page_allocator),
    form_urlencoded_tuple_suffix_not: ManagedVec<NameValueStringPair> = ManagedVec<NameValueStringPair>.init(std.heap.page_allocator),
    form_urlencoded_tuple_matches: ManagedVec<NameValuePatternPair> = ManagedVec<NameValuePatternPair>.init(std.heap.page_allocator),
    form_urlencoded_tuple_count: ManagedVec<StaticKeyValuePatternCountTriple> = ManagedVec<StaticKeyValuePatternCountTriple>.init(std.heap.page_allocator),

    pub static fn init(): StaticRequestRequirements {
        return StaticRequestRequirements {};
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        freeOpt(alloc, &_.scheme);
        freeOpt(alloc, &_.scheme_not);
        freeOpt(alloc, &_.host);
        freeStrings(alloc, &_.host_not);
        freeStrings(alloc, &_.host_contains);
        freeStrings(alloc, &_.host_excludes);
        freeStrings(alloc, &_.host_prefix);
        freeStrings(alloc, &_.host_suffix);
        freeStrings(alloc, &_.host_prefix_not);
        freeStrings(alloc, &_.host_suffix_not);
        freeStrings(alloc, &_.host_matches);
        _.port_not.deinit();
        freeOpt(alloc, &_.method);
        freeStrings(alloc, &_.method_not);
        freeOpt(alloc, &_.path);
        freeStrings(alloc, &_.path_not);
        freeStrings(alloc, &_.path_includes);
        freeStrings(alloc, &_.path_excludes);
        freeStrings(alloc, &_.path_prefix);
        freeStrings(alloc, &_.path_suffix);
        freeStrings(alloc, &_.path_prefix_not);
        freeStrings(alloc, &_.path_suffix_not);
        freeStrings(alloc, &_.path_matches);

        freePairs(alloc, &_.query_param);
        freePairs(alloc, &_.query_param_not);
        freeStrings(alloc, &_.query_param_exists);
        freeStrings(alloc, &_.query_param_missing);
        freePairs(alloc, &_.query_param_includes);
        freePairs(alloc, &_.query_param_excludes);
        freePairs(alloc, &_.query_param_prefix);
        freePairs(alloc, &_.query_param_suffix);
        freePairs(alloc, &_.query_param_prefix_not);
        freePairs(alloc, &_.query_param_suffix_not);
        freePatPairs(alloc, &_.query_param_matches);
        freeTriples(alloc, &_.query_param_count);

        freePairs(alloc, &_.header);
        freePairs(alloc, &_.header_not);
        freeStrings(alloc, &_.header_exists);
        freeStrings(alloc, &_.header_missing);
        freePairs(alloc, &_.header_includes);
        freePairs(alloc, &_.header_excludes);
        freePairs(alloc, &_.header_prefix);
        freePairs(alloc, &_.header_suffix);
        freePairs(alloc, &_.header_prefix_not);
        freePairs(alloc, &_.header_suffix_not);
        freePatPairs(alloc, &_.header_matches);
        freeTriples(alloc, &_.header_count);

        freePairs(alloc, &_.cookie);
        freePairs(alloc, &_.cookie_not);
        freeStrings(alloc, &_.cookie_exists);
        freeStrings(alloc, &_.cookie_missing);
        freePairs(alloc, &_.cookie_includes);
        freePairs(alloc, &_.cookie_excludes);
        freePairs(alloc, &_.cookie_prefix);
        freePairs(alloc, &_.cookie_suffix);
        freePairs(alloc, &_.cookie_prefix_not);
        freePairs(alloc, &_.cookie_suffix_not);
        freePatPairs(alloc, &_.cookie_matches);
        freeTriples(alloc, &_.cookie_count);

        freeOpt(alloc, &_.body);
        freeOpt(alloc, &_.body_base64);
        freeStrings(alloc, &_.body_not);
        freeStrings(alloc, &_.body_includes);
        freeStrings(alloc, &_.body_excludes);
        freeStrings(alloc, &_.body_prefix);
        freeStrings(alloc, &_.body_suffix);
        freeStrings(alloc, &_.body_prefix_not);
        freeStrings(alloc, &_.body_suffix_not);
        freeStrings(alloc, &_.body_matches);

        if (_.json_body != null) {
            _.json_body.?.deinit(alloc);
            _.json_body = null;
        }
        if (_.json_body_not != null) {
            _.json_body_not.?.deinit(alloc);
            _.json_body_not = null;
        }
        for (*j of _.json_body_includes.items) j.deinit(alloc);
        _.json_body_includes.deinit();
        for (*j of _.json_body_excludes.items) j.deinit(alloc);
        _.json_body_excludes.deinit();

        freePairs(alloc, &_.form_urlencoded_tuple);
        freePairs(alloc, &_.form_urlencoded_tuple_not);
        freeStrings(alloc, &_.form_urlencoded_tuple_exists);
        freeStrings(alloc, &_.form_urlencoded_tuple_missing);
        freePairs(alloc, &_.form_urlencoded_tuple_includes);
        freePairs(alloc, &_.form_urlencoded_tuple_excludes);
        freePairs(alloc, &_.form_urlencoded_tuple_prefix);
        freePairs(alloc, &_.form_urlencoded_tuple_suffix);
        freePairs(alloc, &_.form_urlencoded_tuple_prefix_not);
        freePairs(alloc, &_.form_urlencoded_tuple_suffix_not);
        freePatPairs(alloc, &_.form_urlencoded_tuple_matches);
        freeTriples(alloc, &_.form_urlencoded_tuple_count);
    }
}

/// Static declarative `then:` response mirroring `StaticHTTPResponse`.
pub struct StaticHTTPResponse {
    status: u16? = null,
    header: ManagedVec<NameValueStringPair> = ManagedVec<NameValueStringPair>.init(std.heap.page_allocator),
    body: ([]u8)? = null,
    body_base64: ([]u8)? = null,
    body_file: ([]u8)? = null,
    delay_ms: u64? = null,

    pub static fn init(): StaticHTTPResponse {
        return StaticHTTPResponse {};
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        freePairs(alloc, &_.header);
        freeOpt(alloc, &_.body);
        freeOpt(alloc, &_.body_base64);
        freeOpt(alloc, &_.body_file);
    }
}

/// Complete static YAML/JSON mock definition mirroring `StaticMockDefinition`.
pub struct StaticMockDefinition {
    when: StaticRequestRequirements = StaticRequestRequirements.init(),
    then: StaticHTTPResponse = StaticHTTPResponse.init(),
    up_to_n_times: usize? = null,

    pub static fn init(): StaticMockDefinition {
        return StaticMockDefinition {};
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.when.deinit(alloc);
        _.then.deinit(alloc);
    }

    /// Convert `StaticMockDefinition` into runtime `MockDefinition`.
    pub fn toMockDefinition(alloc: std.mem.Allocator): MockDefinition! {
        let def = MockDefinition.init();
        errdefer def.deinit(alloc);
        def.up_to_n_times = _.up_to_n_times;

        if (s := _.when.scheme) def.request.scheme = try unsafe { alloc.dupe(u8, s) };
        if (s := _.when.scheme_not) def.request.scheme_not = try unsafe { alloc.dupe(u8, s) };
        if (s := _.when.host) def.request.host = try unsafe { alloc.dupe(u8, s) };
        try copyStrings(alloc, &_.when.host_not, &def.request.host_not);
        try copyStrings(alloc, &_.when.host_contains, &def.request.host_contains);
        try copyStrings(alloc, &_.when.host_excludes, &def.request.host_excludes);
        try copyStrings(alloc, &_.when.host_prefix, &def.request.host_prefix);
        try copyStrings(alloc, &_.when.host_suffix, &def.request.host_suffix);
        try copyStrings(alloc, &_.when.host_prefix_not, &def.request.host_prefix_not);
        try copyStrings(alloc, &_.when.host_suffix_not, &def.request.host_suffix_not);
        try compileRegexList(alloc, &_.when.host_matches, &def.request.host_matches);

        def.request.port = _.when.port;
        try def.request.port_not.appendSlice(_.when.port_not.items);
        if (s := _.when.method) def.request.method = try unsafe { alloc.dupe(u8, s) };
        try copyStrings(alloc, &_.when.method_not, &def.request.method_not);

        if (s := _.when.path) def.request.path = try unsafe { alloc.dupe(u8, s) };
        try copyStrings(alloc, &_.when.path_not, &def.request.path_not);
        try copyStrings(alloc, &_.when.path_includes, &def.request.path_includes);
        try copyStrings(alloc, &_.when.path_excludes, &def.request.path_excludes);
        try copyStrings(alloc, &_.when.path_prefix, &def.request.path_prefix);
        try copyStrings(alloc, &_.when.path_suffix, &def.request.path_suffix);
        try copyStrings(alloc, &_.when.path_prefix_not, &def.request.path_prefix_not);
        try copyStrings(alloc, &_.when.path_suffix_not, &def.request.path_suffix_not);
        try compileRegexList(alloc, &_.when.path_matches, &def.request.path_matches);

        try copyPairsToKv(alloc, &_.when.query_param, &def.request.query_param);
        try copyPairsToKv(alloc, &_.when.query_param_not, &def.request.query_param_not);
        try copyStrings(alloc, &_.when.query_param_exists, &def.request.query_param_exists);
        try copyStrings(alloc, &_.when.query_param_missing, &def.request.query_param_missing);
        try copyPairsToKv(alloc, &_.when.query_param_includes, &def.request.query_param_includes);
        try copyPairsToKv(alloc, &_.when.query_param_excludes, &def.request.query_param_excludes);
        try copyPairsToKv(alloc, &_.when.query_param_prefix, &def.request.query_param_prefix);
        try copyPairsToKv(alloc, &_.when.query_param_suffix, &def.request.query_param_suffix);
        try copyPairsToKv(alloc, &_.when.query_param_prefix_not, &def.request.query_param_prefix_not);
        try copyPairsToKv(alloc, &_.when.query_param_suffix_not, &def.request.query_param_suffix_not);
        try compilePatPairs(alloc, &_.when.query_param_matches, &def.request.query_param_matches);
        try compileTriples(alloc, &_.when.query_param_count, &def.request.query_param_count);

        try copyPairsToKv(alloc, &_.when.header, &def.request.header);
        try copyPairsToKv(alloc, &_.when.header_not, &def.request.header_not);
        try copyStrings(alloc, &_.when.header_exists, &def.request.header_exists);
        try copyStrings(alloc, &_.when.header_missing, &def.request.header_missing);
        try copyPairsToKv(alloc, &_.when.header_includes, &def.request.header_includes);
        try copyPairsToKv(alloc, &_.when.header_excludes, &def.request.header_excludes);
        try copyPairsToKv(alloc, &_.when.header_prefix, &def.request.header_prefix);
        try copyPairsToKv(alloc, &_.when.header_suffix, &def.request.header_suffix);
        try copyPairsToKv(alloc, &_.when.header_prefix_not, &def.request.header_prefix_not);
        try copyPairsToKv(alloc, &_.when.header_suffix_not, &def.request.header_suffix_not);
        try compilePatPairs(alloc, &_.when.header_matches, &def.request.header_matches);
        try compileTriples(alloc, &_.when.header_count, &def.request.header_count);

        try copyPairsToKv(alloc, &_.when.cookie, &def.request.cookie);
        try copyPairsToKv(alloc, &_.when.cookie_not, &def.request.cookie_not);
        try copyStrings(alloc, &_.when.cookie_exists, &def.request.cookie_exists);
        try copyStrings(alloc, &_.when.cookie_missing, &def.request.cookie_missing);
        try copyPairsToKv(alloc, &_.when.cookie_includes, &def.request.cookie_includes);
        try copyPairsToKv(alloc, &_.when.cookie_excludes, &def.request.cookie_excludes);
        try copyPairsToKv(alloc, &_.when.cookie_prefix, &def.request.cookie_prefix);
        try copyPairsToKv(alloc, &_.when.cookie_suffix, &def.request.cookie_suffix);
        try copyPairsToKv(alloc, &_.when.cookie_prefix_not, &def.request.cookie_prefix_not);
        try copyPairsToKv(alloc, &_.when.cookie_suffix_not, &def.request.cookie_suffix_not);
        try compilePatPairs(alloc, &_.when.cookie_matches, &def.request.cookie_matches);
        try compileTriples(alloc, &_.when.cookie_count, &def.request.cookie_count);

        if (b64 := _.when.body_base64) {
            const decoded = try decodeBase64Alloc(alloc, b64);
            def.request.body = HttpMockBytes.fromOwned(decoded);
        } else if (b := _.when.body) {
            def.request.body = try HttpMockBytes.fromSlice(alloc, b);
        }

        try copyStringsToBytes(alloc, &_.when.body_not, &def.request.body_not);
        try copyStringsToBytes(alloc, &_.when.body_includes, &def.request.body_includes);
        try copyStringsToBytes(alloc, &_.when.body_excludes, &def.request.body_excludes);
        try copyStringsToBytes(alloc, &_.when.body_prefix, &def.request.body_prefix);
        try copyStringsToBytes(alloc, &_.when.body_suffix, &def.request.body_suffix);
        try copyStringsToBytes(alloc, &_.when.body_prefix_not, &def.request.body_prefix_not);
        try copyStringsToBytes(alloc, &_.when.body_suffix_not, &def.request.body_suffix_not);
        try compileRegexList(alloc, &_.when.body_matches, &def.request.body_matches);

        if (jb := _.when.json_body) def.request.json_body = try jb.clone(alloc);
        if (jbn := _.when.json_body_not) def.request.json_body_not = try jbn.clone(alloc);
        for (j of _.when.json_body_includes.items) {
            try def.request.json_body_includes.push(try j.clone(alloc));
        }
        for (j of _.when.json_body_excludes.items) {
            try def.request.json_body_excludes.push(try j.clone(alloc));
        }

        try copyPairsToKv(alloc, &_.when.form_urlencoded_tuple, &def.request.form_urlencoded_tuple);
        try copyPairsToKv(alloc, &_.when.form_urlencoded_tuple_not, &def.request.form_urlencoded_tuple_not);
        try copyStrings(alloc, &_.when.form_urlencoded_tuple_exists, &def.request.form_urlencoded_tuple_exists);
        try copyStrings(alloc, &_.when.form_urlencoded_tuple_missing, &def.request.form_urlencoded_tuple_missing);
        try copyPairsToKv(alloc, &_.when.form_urlencoded_tuple_includes, &def.request.form_urlencoded_tuple_includes);
        try copyPairsToKv(alloc, &_.when.form_urlencoded_tuple_excludes, &def.request.form_urlencoded_tuple_excludes);
        try copyPairsToKv(alloc, &_.when.form_urlencoded_tuple_prefix, &def.request.form_urlencoded_tuple_prefix);
        try copyPairsToKv(alloc, &_.when.form_urlencoded_tuple_suffix, &def.request.form_urlencoded_tuple_suffix);
        try copyPairsToKv(alloc, &_.when.form_urlencoded_tuple_prefix_not, &def.request.form_urlencoded_tuple_prefix_not);
        try copyPairsToKv(alloc, &_.when.form_urlencoded_tuple_suffix_not, &def.request.form_urlencoded_tuple_suffix_not);
        try compilePatPairs(alloc, &_.when.form_urlencoded_tuple_matches, &def.request.form_urlencoded_tuple_matches);
        try compileTriples(alloc, &_.when.form_urlencoded_tuple_count, &def.request.form_urlencoded_tuple_count);

        // Response
        def.response.status = _.then.status;
        def.response.delay_ms = _.then.delay_ms;
        try copyPairsToKv(alloc, &_.then.header, &def.response.headers);
        if (b64 := _.then.body_base64) {
            const decoded = try decodeBase64Alloc(alloc, b64);
            def.response.body = HttpMockBytes.fromOwned(decoded);
        } else if (b := _.then.body) {
            def.response.body = try HttpMockBytes.fromSlice(alloc, b);
        }

        return def;
    }

    /// Convert runtime `MockDefinition` into `StaticMockDefinition` for YAML export.
    pub static fn fromMockDefinition(alloc: std.mem.Allocator, def: *const MockDefinition): StaticMockDefinition! {
        let out = StaticMockDefinition.init();
        errdefer out.deinit(alloc);
        out.up_to_n_times = def.up_to_n_times;

        if (s := def.request.scheme) out.when.scheme = try unsafe { alloc.dupe(u8, s) };
        if (s := def.request.scheme_not) out.when.scheme_not = try unsafe { alloc.dupe(u8, s) };
        if (s := def.request.host) out.when.host = try unsafe { alloc.dupe(u8, s) };
        try copyStrings(alloc, &def.request.host_not, &out.when.host_not);
        try copyStrings(alloc, &def.request.host_contains, &out.when.host_contains);
        try copyStrings(alloc, &def.request.host_excludes, &out.when.host_excludes);
        try copyStrings(alloc, &def.request.host_prefix, &out.when.host_prefix);
        try copyStrings(alloc, &def.request.host_suffix, &out.when.host_suffix);
        try copyStrings(alloc, &def.request.host_prefix_not, &out.when.host_prefix_not);
        try copyStrings(alloc, &def.request.host_suffix_not, &out.when.host_suffix_not);
        for (r of def.request.host_matches.items) {
            try out.when.host_matches.push(try unsafe { alloc.dupe(u8, r.asStr()) });
        }

        out.when.port = def.request.port;
        try out.when.port_not.appendSlice(def.request.port_not.items);
        if (s := def.request.method) out.when.method = try unsafe { alloc.dupe(u8, s) };
        try copyStrings(alloc, &def.request.method_not, &out.when.method_not);

        if (s := def.request.path) out.when.path = try unsafe { alloc.dupe(u8, s) };
        try copyStrings(alloc, &def.request.path_not, &out.when.path_not);
        try copyStrings(alloc, &def.request.path_includes, &out.when.path_includes);
        try copyStrings(alloc, &def.request.path_excludes, &out.when.path_excludes);
        try copyStrings(alloc, &def.request.path_prefix, &out.when.path_prefix);
        try copyStrings(alloc, &def.request.path_suffix, &out.when.path_suffix);
        try copyStrings(alloc, &def.request.path_prefix_not, &out.when.path_prefix_not);
        try copyStrings(alloc, &def.request.path_suffix_not, &out.when.path_suffix_not);
        for (r of def.request.path_matches.items) {
            try out.when.path_matches.push(try unsafe { alloc.dupe(u8, r.asStr()) });
        }

        try copyKvToPairs(alloc, &def.request.query_param, &out.when.query_param);
        try copyKvToPairs(alloc, &def.request.query_param_not, &out.when.query_param_not);
        try copyStrings(alloc, &def.request.query_param_exists, &out.when.query_param_exists);
        try copyStrings(alloc, &def.request.query_param_missing, &out.when.query_param_missing);
        try copyKvToPairs(alloc, &def.request.header, &out.when.header);
        try copyKvToPairs(alloc, &def.request.header_not, &out.when.header_not);
        try copyStrings(alloc, &def.request.header_exists, &out.when.header_exists);
        try copyStrings(alloc, &def.request.header_missing, &out.when.header_missing);
        try copyKvToPairs(alloc, &def.request.cookie, &out.when.cookie);
        try copyKvToPairs(alloc, &def.request.cookie_not, &out.when.cookie_not);
        try copyStrings(alloc, &def.request.cookie_exists, &out.when.cookie_exists);
        try copyStrings(alloc, &def.request.cookie_missing, &out.when.cookie_missing);

        if (b := def.request.body) {
            const slice = b.asSlice();
            if (isValidUtf8(slice)) {
                out.when.body = try unsafe { alloc.dupe(u8, slice) };
            } else {
                out.when.body_base64 = try encodeBase64Alloc(alloc, slice);
            }
        }
        if (jb := def.request.json_body) out.when.json_body = try jb.clone(alloc);
        if (jbn := def.request.json_body_not) out.when.json_body_not = try jbn.clone(alloc);

        out.then.status = def.response.status;
        out.then.delay_ms = def.response.delay_ms;
        try copyKvToPairs(alloc, &def.response.headers, &out.then.header);
        if (b := def.response.body) {
            const slice = b.asSlice();
            if (isValidUtf8(slice)) {
                out.then.body = try unsafe { alloc.dupe(u8, slice) };
            } else {
                out.then.body_base64 = try encodeBase64Alloc(alloc, slice);
            }
        }
        return out;
    }

    /// Serialize this static mock definition into YAML format.
    pub fn toYaml(alloc: std.mem.Allocator): []u8! {
        let out = OwnedBytes.init(alloc);

        try out.appendSlice("when:\n");
        if (s := _.when.scheme) try writeYamlScalar(alloc, &out, "  scheme", s);
        if (s := _.when.host) try writeYamlScalar(alloc, &out, "  host", s);
        if (p := _.when.port) {
            const ps = try std.fmt.allocPrint(alloc, "  port: {d}\n", .{p});
            defer { unsafe { alloc.free(ps); } }
            try out.appendSlice(ps);
        }
        if (s := _.when.method) try writeYamlScalar(alloc, &out, "  method", s);
        if (s := _.when.path) try writeYamlScalar(alloc, &out, "  path", s);
        if (_.when.query_param.items.len > 0) {
            try writeYamlPairs(alloc, &out, "  query_param", _.when.query_param.items);
        }
        if (_.when.header.items.len > 0) {
            try writeYamlPairs(alloc, &out, "  header", _.when.header.items);
        }
        if (_.when.cookie.items.len > 0) {
            try writeYamlPairs(alloc, &out, "  cookie", _.when.cookie.items);
        }
        if (b := _.when.body) try writeYamlScalar(alloc, &out, "  body", b);
        if (b64 := _.when.body_base64) try writeYamlScalar(alloc, &out, "  body_base64", b64);
        if (jb := _.when.json_body) {
            const js = try jb.stringify(alloc);
            defer { unsafe { alloc.free(js); } }
            try writeYamlScalar(alloc, &out, "  json_body", js);
        }

        try out.appendSlice("then:\n");
        if (st := _.then.status) {
            const ss = try std.fmt.allocPrint(alloc, "  status: {d}\n", .{st});
            defer { unsafe { alloc.free(ss); } }
            try out.appendSlice(ss);
        }
        if (_.then.header.items.len > 0) {
            try writeYamlPairs(alloc, &out, "  header", _.then.header.items);
        }
        if (b := _.then.body) try writeYamlScalar(alloc, &out, "  body", b);
        if (b64 := _.then.body_base64) try writeYamlScalar(alloc, &out, "  body_base64", b64);
        if (d := _.then.delay_ms) {
            const ds = try std.fmt.allocPrint(alloc, "  delay: {d}\n", .{d});
            defer { unsafe { alloc.free(ds); } }
            try out.appendSlice(ds);
        }
        if (n := _.up_to_n_times) {
            const ns = try std.fmt.allocPrint(alloc, "up_to_n_times: {d}\n", .{n});
            defer { unsafe { alloc.free(ns); } }
            try out.appendSlice(ns);
        }

        return try out.toOwnedSlice();
    }
}

/// Parse one or more `---`-separated YAML mock documents into `StaticMockDefinition`s.
pub fn parseStaticMocksYaml(
    alloc: std.mem.Allocator,
    yaml_content: []const u8,
): ManagedVec<StaticMockDefinition>! {
    let out = ManagedVec<StaticMockDefinition>.init(alloc);
    errdefer {
        for (*d of out.items) d.deinit(alloc);
        out.deinit();
    }

    // Split by document separator lines `---`
    let doc_start: usize = 0;
    let pos: usize = 0;
    while (pos <= yaml_content.len) {
        const line_end = std.mem.indexOfScalarPos(u8, yaml_content, pos, '\n') ?? yaml_content.len;
        const line = trimYamlSpace(yaml_content[pos..line_end]);
        const is_sep = std.mem.eql(u8, line, "---");
        if (is_sep || line_end == yaml_content.len) {
            const chunk_end = if (is_sep) pos else yaml_content.len;
            const chunk = trimYamlSpace(yaml_content[doc_start..chunk_end]);
            if (chunk.len > 0) {
                const def = try parseSingleStaticMockYaml(alloc, chunk);
                try out.push(def);
            }
            doc_start = if (line_end < yaml_content.len) line_end + 1 else yaml_content.len;
        }
        if (line_end >= yaml_content.len) break;
        pos = line_end + 1;
    }

    return out;
}

fn parseSingleStaticMockYaml(alloc: std.mem.Allocator, src: []const u8): StaticMockDefinition! {
    let def = StaticMockDefinition.init();
    errdefer def.deinit(alloc);

    // Track active section: 0 = root, 1 = when, 2 = then
    let section: u8 = 0;
    // Active list key inside when/then
    let active_list: []const u8 = "";
    let pending_name: ([]u8)? = null;
    defer if (pn := pending_name) unsafe { alloc.free(pn); }

    let pos: usize = 0;
    while (pos < src.len) {
        const line_end = std.mem.indexOfScalarPos(u8, src, pos, '\n') ?? src.len;
        const raw_line = src[pos..line_end];
        pos = if (line_end < src.len) line_end + 1 else src.len;

        const trimmed = trimYamlSpace(raw_line);
        if (trimmed.len == 0 || trimmed[0] == '#') continue;

        let indent: usize = 0;
        while (indent < raw_line.len && raw_line[indent] == ' ') indent += 1;

        if (indent == 0) {
            active_list = "";
            if (std.mem.eql(u8, trimmed, "when:")) {
                section = 1;
                continue;
            }
            if (std.mem.eql(u8, trimmed, "then:")) {
                section = 2;
                continue;
            }
            if (colon := std.mem.indexOfScalar(u8, trimmed, ':')) {
                const k = trimYamlSpace(trimmed[0..colon]);
                const v = unquoteYamlScalar(trimYamlSpace(trimmed[colon + 1 ..]));
                if (std.mem.eql(u8, k, "up_to_n_times")) {
                    def.up_to_n_times = std.fmt.parseInt(usize, v, 10) catch return error.InvalidYaml;
                }
            }
            continue;
        }

        // List item line (`- ...`)
        if (trimmed[0] == '-') {
            const after_dash = trimYamlSpace(trimmed[1..]);
            if (colon := std.mem.indexOfScalar(u8, after_dash, ':')) {
                const lk = trimYamlSpace(after_dash[0..colon]);
                const lv = unquoteYamlScalar(trimYamlSpace(after_dash[colon + 1 ..]));
                if (std.mem.eql(u8, lk, "name")) {
                    if (pn := pending_name) unsafe { alloc.free(pn); }
                    pending_name = try unsafe { alloc.dupe(u8, lv) };
                } else if (std.mem.eql(u8, lk, "value")) {
                    const nm = pending_name ?? "";
                    try pushYamlPair(alloc, &def, section, active_list, nm, lv);
                    if (pn := pending_name) {
                        unsafe { alloc.free(pn); }
                        pending_name = null;
                    }
                } else {
                    try pushYamlPair(alloc, &def, section, active_list, lk, lv);
                }
            } else {
                const val = unquoteYamlScalar(after_dash);
                try pushYamlStringList(alloc, &def, section, active_list, val);
            }
            continue;
        }

        // Indented key: value line
        if (colon := std.mem.indexOfScalar(u8, trimmed, ':')) {
            const k = trimYamlSpace(trimmed[0..colon]);
            const raw_v = trimYamlSpace(trimmed[colon + 1 ..]);
            if (raw_v.len == 0) {
                active_list = k;
                continue;
            }
            const v = unquoteYamlScalar(raw_v);

            // Check if this is `value:` continuation of a `- name: ...` pair
            if (std.mem.eql(u8, k, "value") && pending_name != null) {
                try pushYamlPair(alloc, &def, section, active_list, pending_name.?, v);
                unsafe { alloc.free(pending_name.?); }
                pending_name = null;
                continue;
            }

            active_list = "";
            if (section == 1) {
                try applyWhenScalar(alloc, &def.when, k, v);
            } else if (section == 2) {
                try applyThenScalar(alloc, &def.then, k, v);
            }
        }
    }

    return def;
}

fn applyWhenScalar(
    alloc: std.mem.Allocator,
    w: *StaticRequestRequirements,
    k: []const u8,
    v: []const u8,
): void! {
    if (std.mem.eql(u8, k, "scheme")) {
        freeOpt(alloc, &w.scheme);
        w.scheme = try unsafe { alloc.dupe(u8, v) };
    } else if (std.mem.eql(u8, k, "scheme_not")) {
        freeOpt(alloc, &w.scheme_not);
        w.scheme_not = try unsafe { alloc.dupe(u8, v) };
    } else if (std.mem.eql(u8, k, "host")) {
        freeOpt(alloc, &w.host);
        w.host = try unsafe { alloc.dupe(u8, v) };
    } else if (std.mem.eql(u8, k, "port")) {
        w.port = std.fmt.parseInt(u16, v, 10) catch return error.InvalidYaml;
    } else if (std.mem.eql(u8, k, "method")) {
        freeOpt(alloc, &w.method);
        w.method = try unsafe { alloc.dupe(u8, v) };
    } else if (std.mem.eql(u8, k, "path")) {
        freeOpt(alloc, &w.path);
        w.path = try unsafe { alloc.dupe(u8, v) };
    } else if (std.mem.eql(u8, k, "body")) {
        freeOpt(alloc, &w.body);
        w.body = try unsafe { alloc.dupe(u8, v) };
    } else if (std.mem.eql(u8, k, "body_base64")) {
        freeOpt(alloc, &w.body_base64);
        w.body_base64 = try unsafe { alloc.dupe(u8, v) };
    } else if (std.mem.eql(u8, k, "json_body")) {
        if (w.json_body != null) w.json_body.?.deinit(alloc);
        w.json_body = try JsonValue.parse(alloc, v);
    } else if (std.mem.eql(u8, k, "json_body_not")) {
        if (w.json_body_not != null) w.json_body_not.?.deinit(alloc);
        w.json_body_not = try JsonValue.parse(alloc, v);
    }
}

fn applyThenScalar(
    alloc: std.mem.Allocator,
    t: *StaticHTTPResponse,
    k: []const u8,
    v: []const u8,
): void! {
    if (std.mem.eql(u8, k, "status")) {
        t.status = std.fmt.parseInt(u16, v, 10) catch return error.InvalidYaml;
    } else if (std.mem.eql(u8, k, "body")) {
        freeOpt(alloc, &t.body);
        t.body = try unsafe { alloc.dupe(u8, v) };
    } else if (std.mem.eql(u8, k, "body_base64")) {
        freeOpt(alloc, &t.body_base64);
        t.body_base64 = try unsafe { alloc.dupe(u8, v) };
    } else if (std.mem.eql(u8, k, "body_file")) {
        freeOpt(alloc, &t.body_file);
        t.body_file = try unsafe { alloc.dupe(u8, v) };
    } else if (std.mem.eql(u8, k, "delay") || std.mem.eql(u8, k, "delay_ms")) {
        t.delay_ms = std.fmt.parseInt(u64, v, 10) catch return error.InvalidYaml;
    }
}

fn pushYamlPair(
    alloc: std.mem.Allocator,
    def: *StaticMockDefinition,
    section: u8,
    list_name: []const u8,
    k: []const u8,
    v: []const u8,
): void! {
    const pair = try NameValueStringPair.init(alloc, k, v);
    if (section == 2) {
        if (std.mem.eql(u8, list_name, "header") || std.mem.eql(u8, list_name, "headers")) {
            try def.then.header.push(pair);
            return;
        }
        let p = pair;
        p.deinit(alloc);
        return;
    }
    if (std.mem.eql(u8, list_name, "header") || std.mem.eql(u8, list_name, "headers")) {
        try def.when.header.push(pair);
    } else if (std.mem.eql(u8, list_name, "header_not")) {
        try def.when.header_not.push(pair);
    } else if (std.mem.eql(u8, list_name, "query_param")) {
        try def.when.query_param.push(pair);
    } else if (std.mem.eql(u8, list_name, "query_param_not")) {
        try def.when.query_param_not.push(pair);
    } else if (std.mem.eql(u8, list_name, "cookie")) {
        try def.when.cookie.push(pair);
    } else if (std.mem.eql(u8, list_name, "cookie_not")) {
        try def.when.cookie_not.push(pair);
    } else if (std.mem.eql(u8, list_name, "form_urlencoded_tuple")) {
        try def.when.form_urlencoded_tuple.push(pair);
    } else {
        let p = pair;
        p.deinit(alloc);
    }
}

fn pushYamlStringList(
    alloc: std.mem.Allocator,
    def: *StaticMockDefinition,
    section: u8,
    list_name: []const u8,
    val: []const u8,
): void! {
    if (section != 1) return;
    if (std.mem.eql(u8, list_name, "path_includes")) {
        try def.when.path_includes.push(try unsafe { alloc.dupe(u8, val) });
    } else if (std.mem.eql(u8, list_name, "path_matches")) {
        try def.when.path_matches.push(try unsafe { alloc.dupe(u8, val) });
    } else if (std.mem.eql(u8, list_name, "header_exists")) {
        try def.when.header_exists.push(try unsafe { alloc.dupe(u8, val) });
    } else if (std.mem.eql(u8, list_name, "query_param_exists")) {
        try def.when.query_param_exists.push(try unsafe { alloc.dupe(u8, val) });
    } else if (std.mem.eql(u8, list_name, "cookie_exists")) {
        try def.when.cookie_exists.push(try unsafe { alloc.dupe(u8, val) });
    } else if (std.mem.eql(u8, list_name, "body_includes")) {
        try def.when.body_includes.push(try unsafe { alloc.dupe(u8, val) });
    }
}

// ============================================================================
// Base64 & YAML Formatting Helpers
// ============================================================================

pub fn encodeBase64Alloc(alloc: std.mem.Allocator, data: []const u8): []u8! {
    const enc = std.base64.standard.Encoder;
    const out_len = enc.calcSize(data.len);
    const out = try unsafe { alloc.alloc(u8, out_len) };
    * = enc.encode(out, data);
    return out;
}

pub fn decodeBase64Alloc(alloc: std.mem.Allocator, encoded: []const u8): []u8! {
    const decoder = std.base64.standard.Decoder;
    const out_len = decoder.calcSizeForSlice(encoded) catch return error.InvalidBase64;
    const out = try unsafe { alloc.alloc(u8, out_len) };
    errdefer { unsafe { alloc.free(out); } }
    decoder.decode(out, encoded) catch return error.InvalidBase64;
    return out;
}

fn writeYamlScalar(
    alloc: std.mem.Allocator,
    out: *OwnedBytes,
    key: []const u8,
    val: []const u8,
): void! {
    * = alloc;
    try out.appendSlice(key);
    try out.appendSlice(": \"");
    for (c of val) {
        switch (c) {
            '"' => try out.appendSlice("\\\""),
            '\\' => try out.appendSlice("\\\\"),
            '\n' => try out.appendSlice("\\n"),
            '\r' => try out.appendSlice("\\r"),
            else => try out.appendByte(c),
        }
    }
    try out.appendSlice("\"\n");
}

fn writeYamlPairs(
    alloc: std.mem.Allocator,
    out: *OwnedBytes,
    key: []const u8,
    pairs: []const NameValueStringPair,
): void! {
    try out.appendSlice(key);
    try out.appendSlice(":\n");
    for (p of pairs) {
        try writeYamlScalar(alloc, out, "    - name", p.name);
        try writeYamlScalar(alloc, out, "      value", p.value);
    }
}

fn trimYamlSpace(s: []const u8): []const u8 {
    let a: usize = 0;
    let b: usize = s.len;
    while (a < b && isSpace(s[a])) a += 1;
    while (b > a && isSpace(s[b - 1])) b -= 1;
    return s[a..b];
}

fn unquoteYamlScalar(s: []const u8): []const u8 {
    if (s.len >= 2 && ((s[0] == '"' && s[s.len - 1] == '"') || (s[0] == '\'' && s[s.len - 1] == '\''))) {
        return s[1 .. s.len - 1];
    }
    return s;
}

// ============================================================================
// Private memory & conversion helpers
// ============================================================================

fn freeOpt(alloc: std.mem.Allocator, opt: *([]u8)?) {
    if (s := opt.*) {
        unsafe { alloc.free(s); }
        opt.* = null;
    }
}

fn freeStrings(alloc: std.mem.Allocator, list: *ManagedVec<[]u8>) {
    for (s of list.items) if (s.len > 0) unsafe { alloc.free(s); }
    list.deinit();
}

fn freePairs(alloc: std.mem.Allocator, list: *ManagedVec<NameValueStringPair>) {
    for (*p of list.items) p.deinit(alloc);
    list.deinit();
}

fn freePatPairs(alloc: std.mem.Allocator, list: *ManagedVec<NameValuePatternPair>) {
    for (*p of list.items) p.deinit(alloc);
    list.deinit();
}

fn freeTriples(alloc: std.mem.Allocator, list: *ManagedVec<StaticKeyValuePatternCountTriple>) {
    for (*p of list.items) p.deinit(alloc);
    list.deinit();
}

fn copyStrings(
    alloc: std.mem.Allocator,
    src: *const ManagedVec<[]u8>,
    dst: *ManagedVec<[]u8>,
): void! {
    for (s of src.items) try dst.push(try unsafe { alloc.dupe(u8, s) });
}

fn copyStringsToBytes(
    alloc: std.mem.Allocator,
    src: *const ManagedVec<[]u8>,
    dst: *ManagedVec<HttpMockBytes>,
): void! {
    for (s of src.items) try dst.push(try HttpMockBytes.fromSlice(alloc, s));
}

fn copyPairsToKv(
    alloc: std.mem.Allocator,
    src: *const ManagedVec<NameValueStringPair>,
    dst: *ManagedVec<KeyValuePair>,
): void! {
    for (p of src.items) try dst.push(try KeyValuePair.init(alloc, p.name, p.value));
}

fn copyKvToPairs(
    alloc: std.mem.Allocator,
    src: *const ManagedVec<KeyValuePair>,
    dst: *ManagedVec<NameValueStringPair>,
): void! {
    for (p of src.items) try dst.push(try NameValueStringPair.init(alloc, p.key, p.value));
}

fn compileRegexList(
    alloc: std.mem.Allocator,
    src: *const ManagedVec<[]u8>,
    dst: *ManagedVec<HttpMockRegex>,
): void! {
    for (pat of src.items) {
        try dst.push(try HttpMockRegex.init(alloc, pat));
    }
}

fn compilePatPairs(
    alloc: std.mem.Allocator,
    src: *const ManagedVec<NameValuePatternPair>,
    dst: *ManagedVec<KeyValuePatternPair>,
): void! {
    for (p of src.items) {
        try dst.push(try KeyValuePatternPair.init(alloc, p.name, p.value));
    }
}

fn compileTriples(
    alloc: std.mem.Allocator,
    src: *const ManagedVec<StaticKeyValuePatternCountTriple>,
    dst: *ManagedVec<KeyValuePatternCountTriple>,
): void! {
    for (t of src.items) {
        try dst.push(try KeyValuePatternCountTriple.init(alloc, t.name, t.value, t.count));
    }
}
