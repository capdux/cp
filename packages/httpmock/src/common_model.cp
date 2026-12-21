// packages/httpmock/src/common_model.cp
// Complete httpmock request requirements, mock definitions, active mocks,
// proxy/forwarding/recording rules, and diff/mismatch diagnostic models.
// Mirrors crates.io/httpmock@0.9.0 src/common/data.rs.
const std = @import("std");
import {
    HttpMockBytes,
    HttpMockRegex,
    KeyValuePair,
    KeyValuePatternPair,
    KeyValuePatternCountTriple,
    MockServerHttpResponse,
    RequestPredicateFn,
} from "./common_types.cp";
import { JsonValue } from "./common_util.cp";

// ============================================================================
// RequestRequirements (all 70+ upstream expectation fields)
// ============================================================================

pub struct RequestRequirements {
    // Scheme
    scheme: ([]u8)? = null,
    scheme_not: ([]u8)? = null,

    // Host
    host: ([]u8)? = null,
    host_not: std.ArrayListUnmanaged([]u8) = .empty,
    host_contains: std.ArrayListUnmanaged([]u8) = .empty,
    host_excludes: std.ArrayListUnmanaged([]u8) = .empty,
    host_prefix: std.ArrayListUnmanaged([]u8) = .empty,
    host_suffix: std.ArrayListUnmanaged([]u8) = .empty,
    host_prefix_not: std.ArrayListUnmanaged([]u8) = .empty,
    host_suffix_not: std.ArrayListUnmanaged([]u8) = .empty,
    host_matches: std.ArrayListUnmanaged(HttpMockRegex) = .empty,

    // Port
    port: u16? = null,
    port_not: std.ArrayListUnmanaged(u16) = .empty,

    // Method
    method: ([]u8)? = null,
    method_not: std.ArrayListUnmanaged([]u8) = .empty,

    // Path
    path: ([]u8)? = null,
    path_not: std.ArrayListUnmanaged([]u8) = .empty,
    path_includes: std.ArrayListUnmanaged([]u8) = .empty,
    path_excludes: std.ArrayListUnmanaged([]u8) = .empty,
    path_prefix: std.ArrayListUnmanaged([]u8) = .empty,
    path_suffix: std.ArrayListUnmanaged([]u8) = .empty,
    path_prefix_not: std.ArrayListUnmanaged([]u8) = .empty,
    path_suffix_not: std.ArrayListUnmanaged([]u8) = .empty,
    path_matches: std.ArrayListUnmanaged(HttpMockRegex) = .empty,

    // Query parameters
    query_param: std.ArrayListUnmanaged(KeyValuePair) = .empty,
    query_param_not: std.ArrayListUnmanaged(KeyValuePair) = .empty,
    query_param_exists: std.ArrayListUnmanaged([]u8) = .empty,
    query_param_missing: std.ArrayListUnmanaged([]u8) = .empty,
    query_param_includes: std.ArrayListUnmanaged(KeyValuePair) = .empty,
    query_param_excludes: std.ArrayListUnmanaged(KeyValuePair) = .empty,
    query_param_prefix: std.ArrayListUnmanaged(KeyValuePair) = .empty,
    query_param_suffix: std.ArrayListUnmanaged(KeyValuePair) = .empty,
    query_param_prefix_not: std.ArrayListUnmanaged(KeyValuePair) = .empty,
    query_param_suffix_not: std.ArrayListUnmanaged(KeyValuePair) = .empty,
    query_param_matches: std.ArrayListUnmanaged(KeyValuePatternPair) = .empty,
    query_param_count: std.ArrayListUnmanaged(KeyValuePatternCountTriple) = .empty,

    // Headers
    header: std.ArrayListUnmanaged(KeyValuePair) = .empty,
    header_not: std.ArrayListUnmanaged(KeyValuePair) = .empty,
    header_exists: std.ArrayListUnmanaged([]u8) = .empty,
    header_missing: std.ArrayListUnmanaged([]u8) = .empty,
    header_includes: std.ArrayListUnmanaged(KeyValuePair) = .empty,
    header_excludes: std.ArrayListUnmanaged(KeyValuePair) = .empty,
    header_prefix: std.ArrayListUnmanaged(KeyValuePair) = .empty,
    header_suffix: std.ArrayListUnmanaged(KeyValuePair) = .empty,
    header_prefix_not: std.ArrayListUnmanaged(KeyValuePair) = .empty,
    header_suffix_not: std.ArrayListUnmanaged(KeyValuePair) = .empty,
    header_matches: std.ArrayListUnmanaged(KeyValuePatternPair) = .empty,
    header_count: std.ArrayListUnmanaged(KeyValuePatternCountTriple) = .empty,

    // Cookies
    cookie: std.ArrayListUnmanaged(KeyValuePair) = .empty,
    cookie_not: std.ArrayListUnmanaged(KeyValuePair) = .empty,
    cookie_exists: std.ArrayListUnmanaged([]u8) = .empty,
    cookie_missing: std.ArrayListUnmanaged([]u8) = .empty,
    cookie_includes: std.ArrayListUnmanaged(KeyValuePair) = .empty,
    cookie_excludes: std.ArrayListUnmanaged(KeyValuePair) = .empty,
    cookie_prefix: std.ArrayListUnmanaged(KeyValuePair) = .empty,
    cookie_suffix: std.ArrayListUnmanaged(KeyValuePair) = .empty,
    cookie_prefix_not: std.ArrayListUnmanaged(KeyValuePair) = .empty,
    cookie_suffix_not: std.ArrayListUnmanaged(KeyValuePair) = .empty,
    cookie_matches: std.ArrayListUnmanaged(KeyValuePatternPair) = .empty,
    cookie_count: std.ArrayListUnmanaged(KeyValuePatternCountTriple) = .empty,

    // Raw & text body
    body: HttpMockBytes? = null,
    body_not: std.ArrayListUnmanaged(HttpMockBytes) = .empty,
    body_includes: std.ArrayListUnmanaged(HttpMockBytes) = .empty,
    body_excludes: std.ArrayListUnmanaged(HttpMockBytes) = .empty,
    body_prefix: std.ArrayListUnmanaged(HttpMockBytes) = .empty,
    body_suffix: std.ArrayListUnmanaged(HttpMockBytes) = .empty,
    body_prefix_not: std.ArrayListUnmanaged(HttpMockBytes) = .empty,
    body_suffix_not: std.ArrayListUnmanaged(HttpMockBytes) = .empty,
    body_matches: std.ArrayListUnmanaged(HttpMockRegex) = .empty,

    // JSON body
    json_body: JsonValue? = null,
    json_body_not: JsonValue? = null,
    json_body_includes: std.ArrayListUnmanaged(JsonValue) = .empty,
    json_body_excludes: std.ArrayListUnmanaged(JsonValue) = .empty,

    // x-www-form-urlencoded body tuples
    form_urlencoded_tuple: std.ArrayListUnmanaged(KeyValuePair) = .empty,
    form_urlencoded_tuple_not: std.ArrayListUnmanaged(KeyValuePair) = .empty,
    form_urlencoded_tuple_exists: std.ArrayListUnmanaged([]u8) = .empty,
    form_urlencoded_tuple_missing: std.ArrayListUnmanaged([]u8) = .empty,
    form_urlencoded_tuple_includes: std.ArrayListUnmanaged(KeyValuePair) = .empty,
    form_urlencoded_tuple_excludes: std.ArrayListUnmanaged(KeyValuePair) = .empty,
    form_urlencoded_tuple_prefix: std.ArrayListUnmanaged(KeyValuePair) = .empty,
    form_urlencoded_tuple_suffix: std.ArrayListUnmanaged(KeyValuePair) = .empty,
    form_urlencoded_tuple_prefix_not: std.ArrayListUnmanaged(KeyValuePair) = .empty,
    form_urlencoded_tuple_suffix_not: std.ArrayListUnmanaged(KeyValuePair) = .empty,
    form_urlencoded_tuple_matches: std.ArrayListUnmanaged(KeyValuePatternPair) = .empty,
    form_urlencoded_tuple_count: std.ArrayListUnmanaged(KeyValuePatternCountTriple) = .empty,

    // Custom predicates
    is_true: std.ArrayListUnmanaged(RequestPredicateFn) = .empty,
    is_false: std.ArrayListUnmanaged(RequestPredicateFn) = .empty,

    pub static fn init(): RequestRequirements {
        return RequestRequirements {};
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        freeOptStr(alloc, &_.scheme);
        freeOptStr(alloc, &_.scheme_not);
        freeOptStr(alloc, &_.host);
        freeStrList(alloc, &_.host_not);
        freeStrList(alloc, &_.host_contains);
        freeStrList(alloc, &_.host_excludes);
        freeStrList(alloc, &_.host_prefix);
        freeStrList(alloc, &_.host_suffix);
        freeStrList(alloc, &_.host_prefix_not);
        freeStrList(alloc, &_.host_suffix_not);
        freeRegexList(alloc, &_.host_matches);

        _.port = null;
        _.port_not.deinit(alloc);

        freeOptStr(alloc, &_.method);
        freeStrList(alloc, &_.method_not);

        freeOptStr(alloc, &_.path);
        freeStrList(alloc, &_.path_not);
        freeStrList(alloc, &_.path_includes);
        freeStrList(alloc, &_.path_excludes);
        freeStrList(alloc, &_.path_prefix);
        freeStrList(alloc, &_.path_suffix);
        freeStrList(alloc, &_.path_prefix_not);
        freeStrList(alloc, &_.path_suffix_not);
        freeRegexList(alloc, &_.path_matches);

        freeKvList(alloc, &_.query_param);
        freeKvList(alloc, &_.query_param_not);
        freeStrList(alloc, &_.query_param_exists);
        freeStrList(alloc, &_.query_param_missing);
        freeKvList(alloc, &_.query_param_includes);
        freeKvList(alloc, &_.query_param_excludes);
        freeKvList(alloc, &_.query_param_prefix);
        freeKvList(alloc, &_.query_param_suffix);
        freeKvList(alloc, &_.query_param_prefix_not);
        freeKvList(alloc, &_.query_param_suffix_not);
        freeKvPatList(alloc, &_.query_param_matches);
        freeKvCountList(alloc, &_.query_param_count);

        freeKvList(alloc, &_.header);
        freeKvList(alloc, &_.header_not);
        freeStrList(alloc, &_.header_exists);
        freeStrList(alloc, &_.header_missing);
        freeKvList(alloc, &_.header_includes);
        freeKvList(alloc, &_.header_excludes);
        freeKvList(alloc, &_.header_prefix);
        freeKvList(alloc, &_.header_suffix);
        freeKvList(alloc, &_.header_prefix_not);
        freeKvList(alloc, &_.header_suffix_not);
        freeKvPatList(alloc, &_.header_matches);
        freeKvCountList(alloc, &_.header_count);

        freeKvList(alloc, &_.cookie);
        freeKvList(alloc, &_.cookie_not);
        freeStrList(alloc, &_.cookie_exists);
        freeStrList(alloc, &_.cookie_missing);
        freeKvList(alloc, &_.cookie_includes);
        freeKvList(alloc, &_.cookie_excludes);
        freeKvList(alloc, &_.cookie_prefix);
        freeKvList(alloc, &_.cookie_suffix);
        freeKvList(alloc, &_.cookie_prefix_not);
        freeKvList(alloc, &_.cookie_suffix_not);
        freeKvPatList(alloc, &_.cookie_matches);
        freeKvCountList(alloc, &_.cookie_count);

        if (_.body != null) {
            _.body.?.deinit(alloc);
            _.body = null;
        }
        freeBytesList(alloc, &_.body_not);
        freeBytesList(alloc, &_.body_includes);
        freeBytesList(alloc, &_.body_excludes);
        freeBytesList(alloc, &_.body_prefix);
        freeBytesList(alloc, &_.body_suffix);
        freeBytesList(alloc, &_.body_prefix_not);
        freeBytesList(alloc, &_.body_suffix_not);
        freeRegexList(alloc, &_.body_matches);

        if (_.json_body != null) {
            _.json_body.?.deinit(alloc);
            _.json_body = null;
        }
        if (_.json_body_not != null) {
            _.json_body_not.?.deinit(alloc);
            _.json_body_not = null;
        }
        freeJsonList(alloc, &_.json_body_includes);
        freeJsonList(alloc, &_.json_body_excludes);

        freeKvList(alloc, &_.form_urlencoded_tuple);
        freeKvList(alloc, &_.form_urlencoded_tuple_not);
        freeStrList(alloc, &_.form_urlencoded_tuple_exists);
        freeStrList(alloc, &_.form_urlencoded_tuple_missing);
        freeKvList(alloc, &_.form_urlencoded_tuple_includes);
        freeKvList(alloc, &_.form_urlencoded_tuple_excludes);
        freeKvList(alloc, &_.form_urlencoded_tuple_prefix);
        freeKvList(alloc, &_.form_urlencoded_tuple_suffix);
        freeKvList(alloc, &_.form_urlencoded_tuple_prefix_not);
        freeKvList(alloc, &_.form_urlencoded_tuple_suffix_not);
        freeKvPatList(alloc, &_.form_urlencoded_tuple_matches);
        freeKvCountList(alloc, &_.form_urlencoded_tuple_count);

        _.is_true.deinit(alloc);
        _.is_false.deinit(alloc);
    }

    pub fn clone(alloc: std.mem.Allocator): RequestRequirements! {
        let out = RequestRequirements.init();
        errdefer out.deinit(alloc);

        if (s := _.scheme) out.scheme = try unsafe { alloc.dupe(u8, s) };
        if (s := _.scheme_not) out.scheme_not = try unsafe { alloc.dupe(u8, s) };
        if (s := _.host) out.host = try unsafe { alloc.dupe(u8, s) };
        try cloneStrList(alloc, &_.host_not, &out.host_not);
        try cloneStrList(alloc, &_.host_contains, &out.host_contains);
        try cloneStrList(alloc, &_.host_excludes, &out.host_excludes);
        try cloneStrList(alloc, &_.host_prefix, &out.host_prefix);
        try cloneStrList(alloc, &_.host_suffix, &out.host_suffix);
        try cloneStrList(alloc, &_.host_prefix_not, &out.host_prefix_not);
        try cloneStrList(alloc, &_.host_suffix_not, &out.host_suffix_not);
        try cloneRegexList(alloc, &_.host_matches, &out.host_matches);

        out.port = _.port;
        try out.port_not.appendSlice(alloc, _.port_not.items);

        if (s := _.method) out.method = try unsafe { alloc.dupe(u8, s) };
        try cloneStrList(alloc, &_.method_not, &out.method_not);

        if (s := _.path) out.path = try unsafe { alloc.dupe(u8, s) };
        try cloneStrList(alloc, &_.path_not, &out.path_not);
        try cloneStrList(alloc, &_.path_includes, &out.path_includes);
        try cloneStrList(alloc, &_.path_excludes, &out.path_excludes);
        try cloneStrList(alloc, &_.path_prefix, &out.path_prefix);
        try cloneStrList(alloc, &_.path_suffix, &out.path_suffix);
        try cloneStrList(alloc, &_.path_prefix_not, &out.path_prefix_not);
        try cloneStrList(alloc, &_.path_suffix_not, &out.path_suffix_not);
        try cloneRegexList(alloc, &_.path_matches, &out.path_matches);

        try cloneKvList(alloc, &_.query_param, &out.query_param);
        try cloneKvList(alloc, &_.query_param_not, &out.query_param_not);
        try cloneStrList(alloc, &_.query_param_exists, &out.query_param_exists);
        try cloneStrList(alloc, &_.query_param_missing, &out.query_param_missing);
        try cloneKvList(alloc, &_.query_param_includes, &out.query_param_includes);
        try cloneKvList(alloc, &_.query_param_excludes, &out.query_param_excludes);
        try cloneKvList(alloc, &_.query_param_prefix, &out.query_param_prefix);
        try cloneKvList(alloc, &_.query_param_suffix, &out.query_param_suffix);
        try cloneKvList(alloc, &_.query_param_prefix_not, &out.query_param_prefix_not);
        try cloneKvList(alloc, &_.query_param_suffix_not, &out.query_param_suffix_not);
        try cloneKvPatList(alloc, &_.query_param_matches, &out.query_param_matches);
        try cloneKvCountList(alloc, &_.query_param_count, &out.query_param_count);

        try cloneKvList(alloc, &_.header, &out.header);
        try cloneKvList(alloc, &_.header_not, &out.header_not);
        try cloneStrList(alloc, &_.header_exists, &out.header_exists);
        try cloneStrList(alloc, &_.header_missing, &out.header_missing);
        try cloneKvList(alloc, &_.header_includes, &out.header_includes);
        try cloneKvList(alloc, &_.header_excludes, &out.header_excludes);
        try cloneKvList(alloc, &_.header_prefix, &out.header_prefix);
        try cloneKvList(alloc, &_.header_suffix, &out.header_suffix);
        try cloneKvList(alloc, &_.header_prefix_not, &out.header_prefix_not);
        try cloneKvList(alloc, &_.header_suffix_not, &out.header_suffix_not);
        try cloneKvPatList(alloc, &_.header_matches, &out.header_matches);
        try cloneKvCountList(alloc, &_.header_count, &out.header_count);

        try cloneKvList(alloc, &_.cookie, &out.cookie);
        try cloneKvList(alloc, &_.cookie_not, &out.cookie_not);
        try cloneStrList(alloc, &_.cookie_exists, &out.cookie_exists);
        try cloneStrList(alloc, &_.cookie_missing, &out.cookie_missing);
        try cloneKvList(alloc, &_.cookie_includes, &out.cookie_includes);
        try cloneKvList(alloc, &_.cookie_excludes, &out.cookie_excludes);
        try cloneKvList(alloc, &_.cookie_prefix, &out.cookie_prefix);
        try cloneKvList(alloc, &_.cookie_suffix, &out.cookie_suffix);
        try cloneKvList(alloc, &_.cookie_prefix_not, &out.cookie_prefix_not);
        try cloneKvList(alloc, &_.cookie_suffix_not, &out.cookie_suffix_not);
        try cloneKvPatList(alloc, &_.cookie_matches, &out.cookie_matches);
        try cloneKvCountList(alloc, &_.cookie_count, &out.cookie_count);

        if (b := _.body) out.body = try b.clone(alloc);
        try cloneBytesList(alloc, &_.body_not, &out.body_not);
        try cloneBytesList(alloc, &_.body_includes, &out.body_includes);
        try cloneBytesList(alloc, &_.body_excludes, &out.body_excludes);
        try cloneBytesList(alloc, &_.body_prefix, &out.body_prefix);
        try cloneBytesList(alloc, &_.body_suffix, &out.body_suffix);
        try cloneBytesList(alloc, &_.body_prefix_not, &out.body_prefix_not);
        try cloneBytesList(alloc, &_.body_suffix_not, &out.body_suffix_not);
        try cloneRegexList(alloc, &_.body_matches, &out.body_matches);

        if (jb := _.json_body) out.json_body = try jb.clone(alloc);
        if (jbn := _.json_body_not) out.json_body_not = try jbn.clone(alloc);
        try cloneJsonList(alloc, &_.json_body_includes, &out.json_body_includes);
        try cloneJsonList(alloc, &_.json_body_excludes, &out.json_body_excludes);

        try cloneKvList(alloc, &_.form_urlencoded_tuple, &out.form_urlencoded_tuple);
        try cloneKvList(alloc, &_.form_urlencoded_tuple_not, &out.form_urlencoded_tuple_not);
        try cloneStrList(alloc, &_.form_urlencoded_tuple_exists, &out.form_urlencoded_tuple_exists);
        try cloneStrList(alloc, &_.form_urlencoded_tuple_missing, &out.form_urlencoded_tuple_missing);
        try cloneKvList(alloc, &_.form_urlencoded_tuple_includes, &out.form_urlencoded_tuple_includes);
        try cloneKvList(alloc, &_.form_urlencoded_tuple_excludes, &out.form_urlencoded_tuple_excludes);
        try cloneKvList(alloc, &_.form_urlencoded_tuple_prefix, &out.form_urlencoded_tuple_prefix);
        try cloneKvList(alloc, &_.form_urlencoded_tuple_suffix, &out.form_urlencoded_tuple_suffix);
        try cloneKvList(alloc, &_.form_urlencoded_tuple_prefix_not, &out.form_urlencoded_tuple_prefix_not);
        try cloneKvList(alloc, &_.form_urlencoded_tuple_suffix_not, &out.form_urlencoded_tuple_suffix_not);
        try cloneKvPatList(alloc, &_.form_urlencoded_tuple_matches, &out.form_urlencoded_tuple_matches);
        try cloneKvCountList(alloc, &_.form_urlencoded_tuple_count, &out.form_urlencoded_tuple_count);

        try out.is_true.appendSlice(alloc, _.is_true.items);
        try out.is_false.appendSlice(alloc, _.is_false.items);
        return out;
    }

    /// Returns true if no constraints are set (matches any request).
    pub fn isEmpty(): bool {
        return _.scheme == null && _.scheme_not == null &&
            _.host == null && _.host_not.items.len == 0 &&
            _.host_contains.items.len == 0 && _.host_excludes.items.len == 0 &&
            _.host_prefix.items.len == 0 && _.host_suffix.items.len == 0 &&
            _.host_prefix_not.items.len == 0 && _.host_suffix_not.items.len == 0 &&
            _.host_matches.items.len == 0 &&
            _.port == null && _.port_not.items.len == 0 &&
            _.method == null && _.method_not.items.len == 0 &&
            _.path == null && _.path_not.items.len == 0 &&
            _.path_includes.items.len == 0 && _.path_excludes.items.len == 0 &&
            _.path_prefix.items.len == 0 && _.path_suffix.items.len == 0 &&
            _.path_prefix_not.items.len == 0 && _.path_suffix_not.items.len == 0 &&
            _.path_matches.items.len == 0 &&
            _.query_param.items.len == 0 && _.query_param_not.items.len == 0 &&
            _.query_param_exists.items.len == 0 && _.query_param_missing.items.len == 0 &&
            _.query_param_includes.items.len == 0 && _.query_param_excludes.items.len == 0 &&
            _.query_param_prefix.items.len == 0 && _.query_param_suffix.items.len == 0 &&
            _.query_param_prefix_not.items.len == 0 && _.query_param_suffix_not.items.len == 0 &&
            _.query_param_matches.items.len == 0 && _.query_param_count.items.len == 0 &&
            _.header.items.len == 0 && _.header_not.items.len == 0 &&
            _.header_exists.items.len == 0 && _.header_missing.items.len == 0 &&
            _.header_includes.items.len == 0 && _.header_excludes.items.len == 0 &&
            _.header_prefix.items.len == 0 && _.header_suffix.items.len == 0 &&
            _.header_prefix_not.items.len == 0 && _.header_suffix_not.items.len == 0 &&
            _.header_matches.items.len == 0 && _.header_count.items.len == 0 &&
            _.cookie.items.len == 0 && _.cookie_not.items.len == 0 &&
            _.cookie_exists.items.len == 0 && _.cookie_missing.items.len == 0 &&
            _.cookie_includes.items.len == 0 && _.cookie_excludes.items.len == 0 &&
            _.cookie_prefix.items.len == 0 && _.cookie_suffix.items.len == 0 &&
            _.cookie_prefix_not.items.len == 0 && _.cookie_suffix_not.items.len == 0 &&
            _.cookie_matches.items.len == 0 && _.cookie_count.items.len == 0 &&
            _.body == null && _.body_not.items.len == 0 &&
            _.body_includes.items.len == 0 && _.body_excludes.items.len == 0 &&
            _.body_prefix.items.len == 0 && _.body_suffix.items.len == 0 &&
            _.body_prefix_not.items.len == 0 && _.body_suffix_not.items.len == 0 &&
            _.body_matches.items.len == 0 &&
            _.json_body == null && _.json_body_not == null &&
            _.json_body_includes.items.len == 0 && _.json_body_excludes.items.len == 0 &&
            _.form_urlencoded_tuple.items.len == 0 && _.form_urlencoded_tuple_not.items.len == 0 &&
            _.form_urlencoded_tuple_exists.items.len == 0 && _.form_urlencoded_tuple_missing.items.len == 0 &&
            _.form_urlencoded_tuple_includes.items.len == 0 && _.form_urlencoded_tuple_excludes.items.len == 0 &&
            _.form_urlencoded_tuple_prefix.items.len == 0 && _.form_urlencoded_tuple_suffix.items.len == 0 &&
            _.form_urlencoded_tuple_prefix_not.items.len == 0 && _.form_urlencoded_tuple_suffix_not.items.len == 0 &&
            _.form_urlencoded_tuple_matches.items.len == 0 && _.form_urlencoded_tuple_count.items.len == 0 &&
            _.is_true.items.len == 0 && _.is_false.items.len == 0;
    }
}

// ============================================================================
// Mock, Proxy, Forwarding, and Recording Definitions
// ============================================================================

pub struct UpToNTimesConfig {
    up_to_n_times: usize,
}

pub struct MockDefinition {
    request: RequestRequirements,
    response: MockServerHttpResponse,
    up_to_n_times: usize? = null,

    pub static fn init(): MockDefinition {
        return MockDefinition {
            request: RequestRequirements.init(),
            response: MockServerHttpResponse.init(),
            up_to_n_times: null,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.request.deinit(alloc);
        _.response.deinit(alloc);
    }

    pub fn clone(alloc: std.mem.Allocator): MockDefinition! {
        let req = try _.request.clone(alloc);
        errdefer req.deinit(alloc);
        const resp = try _.response.clone(alloc);
        return MockDefinition {
            request: req,
            response: resp,
            up_to_n_times: _.up_to_n_times,
        };
    }
}

pub struct ActiveMock {
    id: usize,
    call_counter: usize = 0,
    definition: MockDefinition,
    is_static: bool = false,
    up_to_n_times: usize? = null,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.definition.deinit(alloc);
    }

    pub fn clone(alloc: std.mem.Allocator): ActiveMock! {
        return ActiveMock {
            id: _.id,
            call_counter: _.call_counter,
            definition: try _.definition.clone(alloc),
            is_static: _.is_static,
            up_to_n_times: _.up_to_n_times,
        };
    }

    pub fn isExhausted(): bool {
        if (limit := _.up_to_n_times) {
            return _.call_counter >= limit;
        }
        return false;
    }
}

pub struct ForwardingRuleConfig {
    target_base_url: []u8 = "",
    request_requirements: RequestRequirements = RequestRequirements.init(),
    request_header: std.ArrayListUnmanaged(KeyValuePair) = .empty,

    pub static fn init(alloc: std.mem.Allocator, target_base_url: []const u8): ForwardingRuleConfig! {
        return ForwardingRuleConfig {
            target_base_url: try unsafe { alloc.dupe(u8, target_base_url) },
            request_requirements: RequestRequirements.init(),
            request_header: .empty,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.target_base_url.len > 0) unsafe { alloc.free(_.target_base_url); }
        _.target_base_url = "";
        _.request_requirements.deinit(alloc);
        freeKvList(alloc, &_.request_header);
    }

    pub fn clone(alloc: std.mem.Allocator): ForwardingRuleConfig! {
        let out = ForwardingRuleConfig {
            target_base_url: try unsafe { alloc.dupe(u8, _.target_base_url) },
            request_requirements: RequestRequirements.init(),
            request_header: .empty,
        };
        errdefer out.deinit(alloc);
        out.request_requirements = try _.request_requirements.clone(alloc);
        try cloneKvList(alloc, &_.request_header, &out.request_header);
        return out;
    }
}

pub struct ActiveForwardingRule {
    id: usize,
    config: ForwardingRuleConfig,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.config.deinit(alloc);
    }

    pub fn clone(alloc: std.mem.Allocator): ActiveForwardingRule! {
        return ActiveForwardingRule {
            id: _.id,
            config: try _.config.clone(alloc),
        };
    }
}

pub struct ProxyRuleConfig {
    request_requirements: RequestRequirements = RequestRequirements.init(),
    request_header: std.ArrayListUnmanaged(KeyValuePair) = .empty,

    pub static fn init(): ProxyRuleConfig {
        return ProxyRuleConfig {};
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.request_requirements.deinit(alloc);
        freeKvList(alloc, &_.request_header);
    }

    pub fn clone(alloc: std.mem.Allocator): ProxyRuleConfig! {
        let out = ProxyRuleConfig.init();
        errdefer out.deinit(alloc);
        out.request_requirements = try _.request_requirements.clone(alloc);
        try cloneKvList(alloc, &_.request_header, &out.request_header);
        return out;
    }
}

pub struct ActiveProxyRule {
    id: usize,
    config: ProxyRuleConfig,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.config.deinit(alloc);
    }

    pub fn clone(alloc: std.mem.Allocator): ActiveProxyRule! {
        return ActiveProxyRule {
            id: _.id,
            config: try _.config.clone(alloc),
        };
    }
}

pub struct RecordingRuleConfig {
    request_requirements: RequestRequirements = RequestRequirements.init(),
    record_headers: std.ArrayListUnmanaged([]u8) = .empty,
    record_response_delays: bool = false,

    pub static fn init(): RecordingRuleConfig {
        return RecordingRuleConfig {};
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.request_requirements.deinit(alloc);
        freeStrList(alloc, &_.record_headers);
    }

    pub fn clone(alloc: std.mem.Allocator): RecordingRuleConfig! {
        let out = RecordingRuleConfig {
            request_requirements: RequestRequirements.init(),
            record_headers: .empty,
            record_response_delays: _.record_response_delays,
        };
        errdefer out.deinit(alloc);
        out.request_requirements = try _.request_requirements.clone(alloc);
        try cloneStrList(alloc, &_.record_headers, &out.record_headers);
        return out;
    }
}

pub struct ActiveRecording {
    id: usize,
    config: RecordingRuleConfig,
    mocks: std.ArrayListUnmanaged(MockDefinition) = .empty,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.config.deinit(alloc);
        for (*m of _.mocks.items) m.deinit(alloc);
        _.mocks.deinit(alloc);
    }

    pub fn clone(alloc: std.mem.Allocator): ActiveRecording! {
        let out = ActiveRecording {
            id: _.id,
            config: try _.config.clone(alloc),
            mocks: .empty,
        };
        errdefer out.deinit(alloc);
        for (m of _.mocks.items) {
            try out.mocks.append(alloc, try m.clone(alloc));
        }
        return out;
    }
}

// ============================================================================
// Diff, Mismatch, and ClosestMatch Diagnostics
// ============================================================================

pub enum DiffKind: u8 {
    Same,
    Add,
    Rem,
}

pub struct Diff {
    kind: DiffKind,
    text: []u8,

    pub static fn init(alloc: std.mem.Allocator, kind: DiffKind, text: []const u8): Diff! {
        return Diff {
            kind: kind,
            text: try unsafe { alloc.dupe(u8, text) },
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.text.len > 0) unsafe { alloc.free(_.text); }
        _.text = "";
    }

    pub fn clone(alloc: std.mem.Allocator): Diff! {
        return try Diff.init(alloc, _.kind, _.text);
    }
}

pub enum Tokenizer: u8 {
    Line,
    Word,
    Character,

    pub fn separator(): []const u8 {
        return switch (_) {
            Tokenizer.Line => "\n",
            Tokenizer.Word => " ",
            Tokenizer.Character => "",
        };
    }
}

pub struct DiffResult {
    differences: std.ArrayListUnmanaged(Diff) = .empty,
    distance: f32 = 0.0,
    tokenizer: Tokenizer = Tokenizer.Line,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        for (*d of _.differences.items) d.deinit(alloc);
        _.differences.deinit(alloc);
    }

    pub fn clone(alloc: std.mem.Allocator): DiffResult! {
        let out = DiffResult {
            differences: .empty,
            distance: _.distance,
            tokenizer: _.tokenizer,
        };
        errdefer out.deinit(alloc);
        for (d of _.differences.items) {
            try out.differences.append(alloc, try d.clone(alloc));
        }
        return out;
    }
}

pub enum KeyValueOperator: u8 {
    Equals,
    NotEquals,
    Contains,
    NotContains,
    Prefix,
    NotPrefix,
    Suffix,
    NotSuffix,
    Matches,
    Any,

    pub fn label(): []const u8 {
        return switch (_) {
            KeyValueOperator.Equals => "equals",
            KeyValueOperator.NotEquals => "not equals",
            KeyValueOperator.Contains => "contains",
            KeyValueOperator.NotContains => "does not contain",
            KeyValueOperator.Prefix => "starts with",
            KeyValueOperator.NotPrefix => "does not start with",
            KeyValueOperator.Suffix => "ends with",
            KeyValueOperator.NotSuffix => "does not end with",
            KeyValueOperator.Matches => "matches regex",
            KeyValueOperator.Any => "any",
        };
    }
}

pub enum MatchingStrategy: u8 {
    Required,
    Forbidden,
    ExactCount,
}

pub struct KeyValueComparisonKeyValuePair {
    key: []u8,
    value: ([]u8)? = null,

    pub static fn init(alloc: std.mem.Allocator, k: []const u8, v: ([]const u8)?): KeyValueComparisonKeyValuePair! {
        const kd = try unsafe { alloc.dupe(u8, k) };
        errdefer { unsafe { alloc.free(kd); } }
        const vd: ([]u8)? = if (vs := v) try unsafe { alloc.dupe(u8, vs) } else null;
        return KeyValueComparisonKeyValuePair { key: kd, value: vd };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.key.len > 0) unsafe { alloc.free(_.key); }
        if (v := _.value) unsafe { alloc.free(v); }
        _.key = "";
        _.value = null;
    }

    pub fn clone(alloc: std.mem.Allocator): KeyValueComparisonKeyValuePair! {
        return try KeyValueComparisonKeyValuePair.init(alloc, _.key, _.value);
    }
}

pub struct KeyValueComparisonAttribute {
    operator: []u8,
    expected: []u8,
    actual: ([]u8)? = null,

    pub static fn init(
        alloc: std.mem.Allocator,
        op: []const u8,
        expected: []const u8,
        actual: ([]const u8)?,
    ): KeyValueComparisonAttribute! {
        const op_d = try unsafe { alloc.dupe(u8, op) };
        errdefer { unsafe { alloc.free(op_d); } }
        const exp_d = try unsafe { alloc.dupe(u8, expected) };
        errdefer { unsafe { alloc.free(exp_d); } }
        const act_d: ([]u8)? = if (a := actual) try unsafe { alloc.dupe(u8, a) } else null;
        return KeyValueComparisonAttribute {
            operator: op_d,
            expected: exp_d,
            actual: act_d,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.operator.len > 0) unsafe { alloc.free(_.operator); }
        if (_.expected.len > 0) unsafe { alloc.free(_.expected); }
        if (a := _.actual) unsafe { alloc.free(a); }
        _.operator = "";
        _.expected = "";
        _.actual = null;
    }

    pub fn clone(alloc: std.mem.Allocator): KeyValueComparisonAttribute! {
        return try KeyValueComparisonAttribute.init(alloc, _.operator, _.expected, _.actual);
    }
}

pub struct KeyValueComparison {
    key: KeyValueComparisonAttribute? = null,
    value: KeyValueComparisonAttribute? = null,
    expected_count: usize? = null,
    actual_count: usize? = null,
    all: std.ArrayListUnmanaged(KeyValueComparisonKeyValuePair) = .empty,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.key != null) {
            _.key.?.deinit(alloc);
            _.key = null;
        }
        if (_.value != null) {
            _.value.?.deinit(alloc);
            _.value = null;
        }
        for (*item of _.all.items) item.deinit(alloc);
        _.all.deinit(alloc);
    }

    pub fn clone(alloc: std.mem.Allocator): KeyValueComparison! {
        let out = KeyValueComparison {
            key: null,
            value: null,
            expected_count: _.expected_count,
            actual_count: _.actual_count,
            all: .empty,
        };
        errdefer out.deinit(alloc);
        if (k := _.key) out.key = try k.clone(alloc);
        if (v := _.value) out.value = try v.clone(alloc);
        for (item of _.all.items) {
            try out.all.append(alloc, try item.clone(alloc));
        }
        return out;
    }
}

pub struct FunctionComparison {
    index: usize,
}

pub struct SingleValueComparison {
    operator: []u8,
    expected: []u8,
    actual: []u8,

    pub static fn init(
        alloc: std.mem.Allocator,
        op: []const u8,
        expected: []const u8,
        actual: []const u8,
    ): SingleValueComparison! {
        const op_d = try unsafe { alloc.dupe(u8, op) };
        errdefer { unsafe { alloc.free(op_d); } }
        const exp_d = try unsafe { alloc.dupe(u8, expected) };
        errdefer { unsafe { alloc.free(exp_d); } }
        const act_d = try unsafe { alloc.dupe(u8, actual) };
        return SingleValueComparison {
            operator: op_d,
            expected: exp_d,
            actual: act_d,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.operator.len > 0) unsafe { alloc.free(_.operator); }
        if (_.expected.len > 0) unsafe { alloc.free(_.expected); }
        if (_.actual.len > 0) unsafe { alloc.free(_.actual); }
        _.operator = "";
        _.expected = "";
        _.actual = "";
    }

    pub fn clone(alloc: std.mem.Allocator): SingleValueComparison! {
        return try SingleValueComparison.init(alloc, _.operator, _.expected, _.actual);
    }
}

pub struct Mismatch {
    entity: []u8,
    matcher_method: []u8,
    comparison: SingleValueComparison? = null,
    key_value_comparison: KeyValueComparison? = null,
    function_comparison: FunctionComparison? = null,
    matching_strategy: MatchingStrategy? = null,
    best_match: bool = false,
    diff: DiffResult? = null,

    pub static fn init(alloc: std.mem.Allocator, entity: []const u8, matcher_method: []const u8): Mismatch! {
        const e = try unsafe { alloc.dupe(u8, entity) };
        errdefer { unsafe { alloc.free(e); } }
        const m = try unsafe { alloc.dupe(u8, matcher_method) };
        return Mismatch { entity: e, matcher_method: m };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.entity.len > 0) unsafe { alloc.free(_.entity); }
        if (_.matcher_method.len > 0) unsafe { alloc.free(_.matcher_method); }
        if (_.comparison != null) {
            _.comparison.?.deinit(alloc);
            _.comparison = null;
        }
        if (_.key_value_comparison != null) {
            _.key_value_comparison.?.deinit(alloc);
            _.key_value_comparison = null;
        }
        if (_.diff != null) {
            _.diff.?.deinit(alloc);
            _.diff = null;
        }
        _.entity = "";
        _.matcher_method = "";
    }

    pub fn clone(alloc: std.mem.Allocator): Mismatch! {
        let out = try Mismatch.init(alloc, _.entity, _.matcher_method);
        errdefer out.deinit(alloc);
        out.function_comparison = _.function_comparison;
        out.matching_strategy = _.matching_strategy;
        out.best_match = _.best_match;
        if (c := _.comparison) out.comparison = try c.clone(alloc);
        if (kv := _.key_value_comparison) out.key_value_comparison = try kv.clone(alloc);
        if (d := _.diff) out.diff = try d.clone(alloc);
        return out;
    }
}

pub struct ClosestMatch {
    request_index: usize,
    mismatches: std.ArrayListUnmanaged(Mismatch) = .empty,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        for (*m of _.mismatches.items) m.deinit(alloc);
        _.mismatches.deinit(alloc);
    }

    pub fn clone(alloc: std.mem.Allocator): ClosestMatch! {
        let out = ClosestMatch {
            request_index: _.request_index,
            mismatches: .empty,
        };
        errdefer out.deinit(alloc);
        for (m of _.mismatches.items) {
            try out.mismatches.append(alloc, try m.clone(alloc));
        }
        return out;
    }
}

// ============================================================================
// Internal collection memory helpers
// ============================================================================

fn freeOptStr(alloc: std.mem.Allocator, opt: *([]u8)?) {
    if (s := opt.*) {
        unsafe { alloc.free(s); }
        opt.* = null;
    }
}

fn freeStrList(alloc: std.mem.Allocator, list: *std.ArrayListUnmanaged([]u8)) {
    for (s of list.items) {
        if (s.len > 0) unsafe { alloc.free(s); }
    }
    list.deinit(alloc);
}

fn freeRegexList(alloc: std.mem.Allocator, list: *std.ArrayListUnmanaged(HttpMockRegex)) {
    for (*r of list.items) r.deinit();
    list.deinit(alloc);
}

fn freeKvList(alloc: std.mem.Allocator, list: *std.ArrayListUnmanaged(KeyValuePair)) {
    for (*kv of list.items) kv.deinit(alloc);
    list.deinit(alloc);
}

fn freeKvPatList(alloc: std.mem.Allocator, list: *std.ArrayListUnmanaged(KeyValuePatternPair)) {
    for (*kv of list.items) kv.deinit();
    list.deinit(alloc);
}

fn freeKvCountList(alloc: std.mem.Allocator, list: *std.ArrayListUnmanaged(KeyValuePatternCountTriple)) {
    for (*kv of list.items) kv.deinit();
    list.deinit(alloc);
}

fn freeBytesList(alloc: std.mem.Allocator, list: *std.ArrayListUnmanaged(HttpMockBytes)) {
    for (*b of list.items) b.deinit(alloc);
    list.deinit(alloc);
}

fn freeJsonList(alloc: std.mem.Allocator, list: *std.ArrayListUnmanaged(JsonValue)) {
    for (*j of list.items) j.deinit(alloc);
    list.deinit(alloc);
}

fn cloneStrList(
    alloc: std.mem.Allocator,
    src: *const std.ArrayListUnmanaged([]u8),
    dst: *std.ArrayListUnmanaged([]u8),
): void! {
    for (s of src.items) {
        try dst.append(alloc, try unsafe { alloc.dupe(u8, s) });
    }
}

fn cloneRegexList(
    alloc: std.mem.Allocator,
    src: *const std.ArrayListUnmanaged(HttpMockRegex),
    dst: *std.ArrayListUnmanaged(HttpMockRegex),
): void! {
    for (r of src.items) {
        try dst.append(alloc, try r.clone(alloc));
    }
}

fn cloneKvList(
    alloc: std.mem.Allocator,
    src: *const std.ArrayListUnmanaged(KeyValuePair),
    dst: *std.ArrayListUnmanaged(KeyValuePair),
): void! {
    for (kv of src.items) {
        try dst.append(alloc, try kv.clone(alloc));
    }
}

fn cloneKvPatList(
    alloc: std.mem.Allocator,
    src: *const std.ArrayListUnmanaged(KeyValuePatternPair),
    dst: *std.ArrayListUnmanaged(KeyValuePatternPair),
): void! {
    for (kv of src.items) {
        try dst.append(alloc, try kv.clone(alloc));
    }
}

fn cloneKvCountList(
    alloc: std.mem.Allocator,
    src: *const std.ArrayListUnmanaged(KeyValuePatternCountTriple),
    dst: *std.ArrayListUnmanaged(KeyValuePatternCountTriple),
): void! {
    for (kv of src.items) {
        try dst.append(alloc, try kv.clone(alloc));
    }
}

fn cloneBytesList(
    alloc: std.mem.Allocator,
    src: *const std.ArrayListUnmanaged(HttpMockBytes),
    dst: *std.ArrayListUnmanaged(HttpMockBytes),
): void! {
    for (b of src.items) {
        try dst.append(alloc, try b.clone(alloc));
    }
}

fn cloneJsonList(
    alloc: std.mem.Allocator,
    src: *const std.ArrayListUnmanaged(JsonValue),
    dst: *std.ArrayListUnmanaged(JsonValue),
): void! {
    for (j of src.items) {
        try dst.append(alloc, try j.clone(alloc));
    }
}
