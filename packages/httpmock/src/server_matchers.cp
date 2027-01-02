// packages/httpmock/src/server_matchers.cp
// Complete suite of concrete HTTP request matchers, distance calculation,
// and mismatch collection across all RequestRequirements fields.
// Mirrors crates.io/httpmock@0.9.0 src/server/matchers.rs.
const std = @import("std");
import { ManagedVec } from "cap:col";
import { HttpMockRequest } from "./common_types.cp";
import { JsonValue } from "./common_util.cp";
import { RequestRequirements, Mismatch, MatchingStrategy, Tokenizer } from "./common_model.cp";
import {
    readRequestScheme,
    readRequestHost,
    readRequestPort,
    readRequestMethod,
    readRequestPath,
    readRequestBody,
    readRequestJsonBody,
    readRequestHeaders,
    readRequestQueryParams,
    readRequestCookies,
    readRequestFormTuples,
} from "./server_readers.cp";
import {
    StringOp,
    BytesOp,
    matchSingleString,
    matchStringList,
    distStringOp,
    distStringList,
    matchRegexList,
    distRegexList,
    matchSingleU16,
    matchBytesExpectation,
    distBytesOp,
    matchKvPairs,
    distKvPairs,
    matchKvKeyPresence,
    distKvKeyPresence,
    matchKvPatternPairs,
    distKvPatternPairs,
    matchKvPatternCounts,
    distKvPatternCounts,
    matchJsonExpectation,
    matchPredicates,
} from "./server_matchers_generic.cp";
import { u16Distance } from "./server_comparison.cp";
import { JsonEqualsComparator, JsonIncludesComparator, FunctionMatchesRequestComparator } from "./server_comparators.cp";

/// Evaluate whether `req` satisfies ALL constraints in `requirements`.
pub fn requestMatches(
    alloc: std.mem.Allocator,
    req: *const HttpMockRequest,
    requirements: *const RequestRequirements,
): bool! {
    return try evaluateRequest(alloc, req, requirements, null);
}

/// Collect all detailed `Mismatch` diagnostics explaining why `req` did not match `requirements`.
pub fn getRequestMismatches(
    alloc: std.mem.Allocator,
    req: *const HttpMockRequest,
    requirements: *const RequestRequirements,
): ManagedVec<Mismatch>! {
    let mismatches = ManagedVec<Mismatch>.init(alloc);
    errdefer {
        for (*m of mismatches.items) m.deinit(alloc);
        mismatches.deinit();
    }
    * = try evaluateRequest(alloc, req, requirements, &mismatches);
    return mismatches;
}

/// Compute aggregate edit/semantic distance between `req` and `requirements`
/// (0 means exact match; smaller distance means closer candidate for diagnostics).
pub fn getRequestDistance(
    alloc: std.mem.Allocator,
    req: *const HttpMockRequest,
    requirements: *const RequestRequirements,
): usize! {
    let total: usize = 0;

    // Scheme
    const act_scheme = readRequestScheme(req);
    if (s := requirements.scheme) {
        total += try distStringOp(alloc, StringOp.Equals, false, s, act_scheme);
    }
    if (s := requirements.scheme_not) {
        total += try distStringOp(alloc, StringOp.NotEquals, false, s, act_scheme);
    }

    // Host
    const act_host = readRequestHost(req);
    if (h := requirements.host) {
        total += try distStringOp(alloc, StringOp.HostEquals, false, h, act_host);
    }
    total += try distStringList(alloc, StringOp.HostNotEquals, false, requirements.host_not.items, act_host);
    total += try distStringList(alloc, StringOp.Includes, false, requirements.host_contains.items, act_host);
    total += try distStringList(alloc, StringOp.Excludes, false, requirements.host_excludes.items, act_host);
    total += try distStringList(alloc, StringOp.Prefix, false, requirements.host_prefix.items, act_host);
    total += try distStringList(alloc, StringOp.Suffix, false, requirements.host_suffix.items, act_host);
    total += try distStringList(alloc, StringOp.PrefixNot, false, requirements.host_prefix_not.items, act_host);
    total += try distStringList(alloc, StringOp.SuffixNot, false, requirements.host_suffix_not.items, act_host);
    total += distRegexList(requirements.host_matches.items, act_host);

    // Port
    const act_port = readRequestPort(req);
    if (p := requirements.port) {
        total += u16Distance(p, act_port);
    }
    for (pn of requirements.port_not.items) {
        if (act_port != null && act_port.? == pn) total += 1;
    }

    // Method
    const act_method = readRequestMethod(req);
    if (m := requirements.method) {
        total += try distStringOp(alloc, StringOp.Equals, false, m, act_method);
    }
    total += try distStringList(alloc, StringOp.NotEquals, false, requirements.method_not.items, act_method);

    // Path
    const act_path = readRequestPath(req);
    if (p := requirements.path) {
        total += try distStringOp(alloc, StringOp.Equals, true, p, act_path);
    }
    total += try distStringList(alloc, StringOp.NotEquals, true, requirements.path_not.items, act_path);
    total += try distStringList(alloc, StringOp.Includes, true, requirements.path_includes.items, act_path);
    total += try distStringList(alloc, StringOp.Excludes, true, requirements.path_excludes.items, act_path);
    total += try distStringList(alloc, StringOp.Prefix, true, requirements.path_prefix.items, act_path);
    total += try distStringList(alloc, StringOp.Suffix, true, requirements.path_suffix.items, act_path);
    total += try distStringList(alloc, StringOp.PrefixNot, true, requirements.path_prefix_not.items, act_path);
    total += try distStringList(alloc, StringOp.SuffixNot, true, requirements.path_suffix_not.items, act_path);
    total += distRegexList(requirements.path_matches.items, act_path);

    // Query params
    if (hasQueryRequirements(requirements)) {
        let qps = try readRequestQueryParams(alloc, req);
        defer qps.deinit(alloc);
        const s = qps.slice();
        total += try distKvPairs(alloc, true, StringOp.Equals, true, MatchingStrategy.Required, requirements.query_param.items, s);
        total += try distKvPairs(alloc, true, StringOp.Equals, true, MatchingStrategy.Forbidden, requirements.query_param_not.items, s);
        total += try distKvKeyPresence(alloc, true, true, requirements.query_param_exists.items, s);
        total += try distKvKeyPresence(alloc, true, false, requirements.query_param_missing.items, s);
        total += try distKvPairs(alloc, true, StringOp.Includes, true, MatchingStrategy.Required, requirements.query_param_includes.items, s);
        total += try distKvPairs(alloc, true, StringOp.Includes, true, MatchingStrategy.Forbidden, requirements.query_param_excludes.items, s);
        total += try distKvPairs(alloc, true, StringOp.Prefix, true, MatchingStrategy.Required, requirements.query_param_prefix.items, s);
        total += try distKvPairs(alloc, true, StringOp.Suffix, true, MatchingStrategy.Required, requirements.query_param_suffix.items, s);
        total += try distKvPairs(alloc, true, StringOp.Prefix, true, MatchingStrategy.Forbidden, requirements.query_param_prefix_not.items, s);
        total += try distKvPairs(alloc, true, StringOp.Suffix, true, MatchingStrategy.Forbidden, requirements.query_param_suffix_not.items, s);
        total += distKvPatternPairs(requirements.query_param_matches.items, s);
        total += distKvPatternCounts(requirements.query_param_count.items, s);
    }

    // Headers (header keys are case-insensitive per RFC 9110)
    if (hasHeaderRequirements(requirements)) {
        let hdrs = try readRequestHeaders(alloc, req);
        defer hdrs.deinit(alloc);
        const s = hdrs.slice();
        total += try distKvPairs(alloc, false, StringOp.Equals, true, MatchingStrategy.Required, requirements.header.items, s);
        total += try distKvPairs(alloc, false, StringOp.Equals, true, MatchingStrategy.Forbidden, requirements.header_not.items, s);
        total += try distKvKeyPresence(alloc, false, true, requirements.header_exists.items, s);
        total += try distKvKeyPresence(alloc, false, false, requirements.header_missing.items, s);
        total += try distKvPairs(alloc, false, StringOp.Includes, true, MatchingStrategy.Required, requirements.header_includes.items, s);
        total += try distKvPairs(alloc, false, StringOp.Includes, true, MatchingStrategy.Forbidden, requirements.header_excludes.items, s);
        total += try distKvPairs(alloc, false, StringOp.Prefix, true, MatchingStrategy.Required, requirements.header_prefix.items, s);
        total += try distKvPairs(alloc, false, StringOp.Suffix, true, MatchingStrategy.Required, requirements.header_suffix.items, s);
        total += try distKvPairs(alloc, false, StringOp.Prefix, true, MatchingStrategy.Forbidden, requirements.header_prefix_not.items, s);
        total += try distKvPairs(alloc, false, StringOp.Suffix, true, MatchingStrategy.Forbidden, requirements.header_suffix_not.items, s);
        total += distKvPatternPairs(requirements.header_matches.items, s);
        total += distKvPatternCounts(requirements.header_count.items, s);
    }

    // Cookies
    if (hasCookieRequirements(requirements)) {
        let cks = try readRequestCookies(alloc, req);
        defer cks.deinit(alloc);
        const s = cks.slice();
        total += try distKvPairs(alloc, true, StringOp.Equals, true, MatchingStrategy.Required, requirements.cookie.items, s);
        total += try distKvPairs(alloc, true, StringOp.Equals, true, MatchingStrategy.Forbidden, requirements.cookie_not.items, s);
        total += try distKvKeyPresence(alloc, true, true, requirements.cookie_exists.items, s);
        total += try distKvKeyPresence(alloc, true, false, requirements.cookie_missing.items, s);
        total += try distKvPairs(alloc, true, StringOp.Includes, true, MatchingStrategy.Required, requirements.cookie_includes.items, s);
        total += try distKvPairs(alloc, true, StringOp.Includes, true, MatchingStrategy.Forbidden, requirements.cookie_excludes.items, s);
        total += try distKvPairs(alloc, true, StringOp.Prefix, true, MatchingStrategy.Required, requirements.cookie_prefix.items, s);
        total += try distKvPairs(alloc, true, StringOp.Suffix, true, MatchingStrategy.Required, requirements.cookie_suffix.items, s);
        total += try distKvPairs(alloc, true, StringOp.Prefix, true, MatchingStrategy.Forbidden, requirements.cookie_prefix_not.items, s);
        total += try distKvPairs(alloc, true, StringOp.Suffix, true, MatchingStrategy.Forbidden, requirements.cookie_suffix_not.items, s);
        total += distKvPatternPairs(requirements.cookie_matches.items, s);
        total += distKvPatternCounts(requirements.cookie_count.items, s);
    }

    // Body bytes
    const act_body = readRequestBody(req);
    if (b := requirements.body) {
        total += try distBytesOp(alloc, BytesOp.Equals, &b, act_body);
    }
    for (b of requirements.body_not.items) total += try distBytesOp(alloc, BytesOp.NotEquals, &b, act_body);
    for (b of requirements.body_includes.items) total += try distBytesOp(alloc, BytesOp.Includes, &b, act_body);
    for (b of requirements.body_excludes.items) total += try distBytesOp(alloc, BytesOp.Excludes, &b, act_body);
    for (b of requirements.body_prefix.items) total += try distBytesOp(alloc, BytesOp.Prefix, &b, act_body);
    for (b of requirements.body_suffix.items) total += try distBytesOp(alloc, BytesOp.Suffix, &b, act_body);
    for (b of requirements.body_prefix_not.items) total += try distBytesOp(alloc, BytesOp.PrefixNot, &b, act_body);
    for (b of requirements.body_suffix_not.items) total += try distBytesOp(alloc, BytesOp.SuffixNot, &b, act_body);
    total += distRegexList(requirements.body_matches.items, act_body.asSlice());

    // JSON body
    if (hasJsonRequirements(requirements)) {
        let act_json = readRequestJsonBody(alloc, req);
        defer if (act_json != null) act_json.?.deinit(alloc);
        const act_ptr: (*const JsonValue)? = if (act_json != null) &act_json.? else null;
        if (jb := requirements.json_body) {
            total += try JsonEqualsComparator.init(false).distance(alloc, &jb, act_ptr);
        }
        if (jbn := requirements.json_body_not) {
            total += try JsonEqualsComparator.init(true).distance(alloc, &jbn, act_ptr);
        }
        for (ji of requirements.json_body_includes.items) {
            total += try JsonIncludesComparator.init(false).distance(alloc, &ji, act_ptr);
        }
        for (je of requirements.json_body_excludes.items) {
            total += try JsonIncludesComparator.init(true).distance(alloc, &je, act_ptr);
        }
    }

    // Form urlencoded tuples
    if (hasFormRequirements(requirements)) {
        let fts = try readRequestFormTuples(alloc, req);
        defer fts.deinit(alloc);
        const s = fts.slice();
        total += try distKvPairs(alloc, true, StringOp.Equals, true, MatchingStrategy.Required, requirements.form_urlencoded_tuple.items, s);
        total += try distKvPairs(alloc, true, StringOp.Equals, true, MatchingStrategy.Forbidden, requirements.form_urlencoded_tuple_not.items, s);
        total += try distKvKeyPresence(alloc, true, true, requirements.form_urlencoded_tuple_exists.items, s);
        total += try distKvKeyPresence(alloc, true, false, requirements.form_urlencoded_tuple_missing.items, s);
        total += try distKvPairs(alloc, true, StringOp.Includes, true, MatchingStrategy.Required, requirements.form_urlencoded_tuple_includes.items, s);
        total += try distKvPairs(alloc, true, StringOp.Includes, true, MatchingStrategy.Forbidden, requirements.form_urlencoded_tuple_excludes.items, s);
        total += try distKvPairs(alloc, true, StringOp.Prefix, true, MatchingStrategy.Required, requirements.form_urlencoded_tuple_prefix.items, s);
        total += try distKvPairs(alloc, true, StringOp.Suffix, true, MatchingStrategy.Required, requirements.form_urlencoded_tuple_suffix.items, s);
        total += try distKvPairs(alloc, true, StringOp.Prefix, true, MatchingStrategy.Forbidden, requirements.form_urlencoded_tuple_prefix_not.items, s);
        total += try distKvPairs(alloc, true, StringOp.Suffix, true, MatchingStrategy.Forbidden, requirements.form_urlencoded_tuple_suffix_not.items, s);
        total += distKvPatternPairs(requirements.form_urlencoded_tuple_matches.items, s);
        total += distKvPatternCounts(requirements.form_urlencoded_tuple_count.items, s);
    }

    // Custom predicates
    const cmp_true = FunctionMatchesRequestComparator.init(false);
    for (pred of requirements.is_true.items) total += cmp_true.distance(pred, req);
    const cmp_false = FunctionMatchesRequestComparator.init(true);
    for (pred of requirements.is_false.items) total += cmp_false.distance(pred, req);

    return total;
}

/// Unified evaluator that both checks all matchers and optionally collects every mismatch.
fn evaluateRequest(
    alloc: std.mem.Allocator,
    req: *const HttpMockRequest,
    requirements: *const RequestRequirements,
    mismatches: (*ManagedVec<Mismatch>)?,
): bool! {
    let ok = true;

    // 1. Scheme
    const act_scheme = readRequestScheme(req);
    if (!try matchSingleString(alloc, "scheme", "scheme", StringOp.Equals, false, requirements.scheme, act_scheme, false, Tokenizer.Character, mismatches)) ok = false;
    if (!try matchSingleString(alloc, "scheme", "scheme_not", StringOp.NotEquals, false, requirements.scheme_not, act_scheme, false, Tokenizer.Character, mismatches)) ok = false;

    // 2. Host
    const act_host = readRequestHost(req);
    if (!try matchSingleString(alloc, "host", "host", StringOp.HostEquals, false, requirements.host, act_host, true, Tokenizer.Character, mismatches)) ok = false;
    if (!try matchStringList(alloc, "host", "host_not", StringOp.HostNotEquals, false, requirements.host_not.items, act_host, false, Tokenizer.Character, mismatches)) ok = false;
    if (!try matchStringList(alloc, "host", "host_contains", StringOp.Includes, false, requirements.host_contains.items, act_host, false, Tokenizer.Character, mismatches)) ok = false;
    if (!try matchStringList(alloc, "host", "host_excludes", StringOp.Excludes, false, requirements.host_excludes.items, act_host, false, Tokenizer.Character, mismatches)) ok = false;
    if (!try matchStringList(alloc, "host", "host_prefix", StringOp.Prefix, false, requirements.host_prefix.items, act_host, false, Tokenizer.Character, mismatches)) ok = false;
    if (!try matchStringList(alloc, "host", "host_suffix", StringOp.Suffix, false, requirements.host_suffix.items, act_host, false, Tokenizer.Character, mismatches)) ok = false;
    if (!try matchStringList(alloc, "host", "host_prefix_not", StringOp.PrefixNot, false, requirements.host_prefix_not.items, act_host, false, Tokenizer.Character, mismatches)) ok = false;
    if (!try matchStringList(alloc, "host", "host_suffix_not", StringOp.SuffixNot, false, requirements.host_suffix_not.items, act_host, false, Tokenizer.Character, mismatches)) ok = false;
    if (!try matchRegexList(alloc, "host", "host_matches", requirements.host_matches.items, act_host, mismatches)) ok = false;

    // 3. Port
    const act_port = readRequestPort(req);
    if (!try matchSingleU16(alloc, "port", "port", false, requirements.port, act_port, mismatches)) ok = false;
    for (pn of requirements.port_not.items) {
        if (!try matchSingleU16(alloc, "port", "port_not", true, pn, act_port, mismatches)) ok = false;
    }

    // 4. Method
    const act_method = readRequestMethod(req);
    if (!try matchSingleString(alloc, "method", "method", StringOp.Equals, false, requirements.method, act_method, false, Tokenizer.Character, mismatches)) ok = false;
    if (!try matchStringList(alloc, "method", "method_not", StringOp.NotEquals, false, requirements.method_not.items, act_method, false, Tokenizer.Character, mismatches)) ok = false;

    // 5. Path
    const act_path = readRequestPath(req);
    if (!try matchSingleString(alloc, "path", "path", StringOp.Equals, true, requirements.path, act_path, true, Tokenizer.Character, mismatches)) ok = false;
    if (!try matchStringList(alloc, "path", "path_not", StringOp.NotEquals, true, requirements.path_not.items, act_path, false, Tokenizer.Character, mismatches)) ok = false;
    if (!try matchStringList(alloc, "path", "path_includes", StringOp.Includes, true, requirements.path_includes.items, act_path, false, Tokenizer.Character, mismatches)) ok = false;
    if (!try matchStringList(alloc, "path", "path_excludes", StringOp.Excludes, true, requirements.path_excludes.items, act_path, false, Tokenizer.Character, mismatches)) ok = false;
    if (!try matchStringList(alloc, "path", "path_prefix", StringOp.Prefix, true, requirements.path_prefix.items, act_path, false, Tokenizer.Character, mismatches)) ok = false;
    if (!try matchStringList(alloc, "path", "path_suffix", StringOp.Suffix, true, requirements.path_suffix.items, act_path, false, Tokenizer.Character, mismatches)) ok = false;
    if (!try matchStringList(alloc, "path", "path_prefix_not", StringOp.PrefixNot, true, requirements.path_prefix_not.items, act_path, false, Tokenizer.Character, mismatches)) ok = false;
    if (!try matchStringList(alloc, "path", "path_suffix_not", StringOp.SuffixNot, true, requirements.path_suffix_not.items, act_path, false, Tokenizer.Character, mismatches)) ok = false;
    if (!try matchRegexList(alloc, "path", "path_matches", requirements.path_matches.items, act_path, mismatches)) ok = false;

    // 6. Query Parameters
    if (hasQueryRequirements(requirements)) {
        let qps = try readRequestQueryParams(alloc, req);
        defer qps.deinit(alloc);
        const s = qps.slice();
        if (!try matchKvPairs(alloc, "query parameter", "query_param", true, StringOp.Equals, true, MatchingStrategy.Required, requirements.query_param.items, s, mismatches)) ok = false;
        if (!try matchKvPairs(alloc, "query parameter", "query_param_not", true, StringOp.Equals, true, MatchingStrategy.Forbidden, requirements.query_param_not.items, s, mismatches)) ok = false;
        if (!try matchKvKeyPresence(alloc, "query parameter", "query_param_exists", true, true, requirements.query_param_exists.items, s, mismatches)) ok = false;
        if (!try matchKvKeyPresence(alloc, "query parameter", "query_param_missing", true, false, requirements.query_param_missing.items, s, mismatches)) ok = false;
        if (!try matchKvPairs(alloc, "query parameter", "query_param_includes", true, StringOp.Includes, true, MatchingStrategy.Required, requirements.query_param_includes.items, s, mismatches)) ok = false;
        if (!try matchKvPairs(alloc, "query parameter", "query_param_excludes", true, StringOp.Includes, true, MatchingStrategy.Forbidden, requirements.query_param_excludes.items, s, mismatches)) ok = false;
        if (!try matchKvPairs(alloc, "query parameter", "query_param_prefix", true, StringOp.Prefix, true, MatchingStrategy.Required, requirements.query_param_prefix.items, s, mismatches)) ok = false;
        if (!try matchKvPairs(alloc, "query parameter", "query_param_suffix", true, StringOp.Suffix, true, MatchingStrategy.Required, requirements.query_param_suffix.items, s, mismatches)) ok = false;
        if (!try matchKvPairs(alloc, "query parameter", "query_param_prefix_not", true, StringOp.Prefix, true, MatchingStrategy.Forbidden, requirements.query_param_prefix_not.items, s, mismatches)) ok = false;
        if (!try matchKvPairs(alloc, "query parameter", "query_param_suffix_not", true, StringOp.Suffix, true, MatchingStrategy.Forbidden, requirements.query_param_suffix_not.items, s, mismatches)) ok = false;
        if (!try matchKvPatternPairs(alloc, "query parameter", "query_param_matches", requirements.query_param_matches.items, s, mismatches)) ok = false;
        if (!try matchKvPatternCounts(alloc, "query parameter", "query_param_count", requirements.query_param_count.items, s, mismatches)) ok = false;
    }

    // 7. Headers
    if (hasHeaderRequirements(requirements)) {
        let hdrs = try readRequestHeaders(alloc, req);
        defer hdrs.deinit(alloc);
        const s = hdrs.slice();
        if (!try matchKvPairs(alloc, "header", "header", false, StringOp.Equals, true, MatchingStrategy.Required, requirements.header.items, s, mismatches)) ok = false;
        if (!try matchKvPairs(alloc, "header", "header_not", false, StringOp.Equals, true, MatchingStrategy.Forbidden, requirements.header_not.items, s, mismatches)) ok = false;
        if (!try matchKvKeyPresence(alloc, "header", "header_exists", false, true, requirements.header_exists.items, s, mismatches)) ok = false;
        if (!try matchKvKeyPresence(alloc, "header", "header_missing", false, false, requirements.header_missing.items, s, mismatches)) ok = false;
        if (!try matchKvPairs(alloc, "header", "header_includes", false, StringOp.Includes, true, MatchingStrategy.Required, requirements.header_includes.items, s, mismatches)) ok = false;
        if (!try matchKvPairs(alloc, "header", "header_excludes", false, StringOp.Includes, true, MatchingStrategy.Forbidden, requirements.header_excludes.items, s, mismatches)) ok = false;
        if (!try matchKvPairs(alloc, "header", "header_prefix", false, StringOp.Prefix, true, MatchingStrategy.Required, requirements.header_prefix.items, s, mismatches)) ok = false;
        if (!try matchKvPairs(alloc, "header", "header_suffix", false, StringOp.Suffix, true, MatchingStrategy.Required, requirements.header_suffix.items, s, mismatches)) ok = false;
        if (!try matchKvPairs(alloc, "header", "header_prefix_not", false, StringOp.Prefix, true, MatchingStrategy.Forbidden, requirements.header_prefix_not.items, s, mismatches)) ok = false;
        if (!try matchKvPairs(alloc, "header", "header_suffix_not", false, StringOp.Suffix, true, MatchingStrategy.Forbidden, requirements.header_suffix_not.items, s, mismatches)) ok = false;
        if (!try matchKvPatternPairs(alloc, "header", "header_matches", requirements.header_matches.items, s, mismatches)) ok = false;
        if (!try matchKvPatternCounts(alloc, "header", "header_count", requirements.header_count.items, s, mismatches)) ok = false;
    }

    // 8. Cookies
    if (hasCookieRequirements(requirements)) {
        let cks = try readRequestCookies(alloc, req);
        defer cks.deinit(alloc);
        const s = cks.slice();
        if (!try matchKvPairs(alloc, "cookie", "cookie", true, StringOp.Equals, true, MatchingStrategy.Required, requirements.cookie.items, s, mismatches)) ok = false;
        if (!try matchKvPairs(alloc, "cookie", "cookie_not", true, StringOp.Equals, true, MatchingStrategy.Forbidden, requirements.cookie_not.items, s, mismatches)) ok = false;
        if (!try matchKvKeyPresence(alloc, "cookie", "cookie_exists", true, true, requirements.cookie_exists.items, s, mismatches)) ok = false;
        if (!try matchKvKeyPresence(alloc, "cookie", "cookie_missing", true, false, requirements.cookie_missing.items, s, mismatches)) ok = false;
        if (!try matchKvPairs(alloc, "cookie", "cookie_includes", true, StringOp.Includes, true, MatchingStrategy.Required, requirements.cookie_includes.items, s, mismatches)) ok = false;
        if (!try matchKvPairs(alloc, "cookie", "cookie_excludes", true, StringOp.Includes, true, MatchingStrategy.Forbidden, requirements.cookie_excludes.items, s, mismatches)) ok = false;
        if (!try matchKvPairs(alloc, "cookie", "cookie_prefix", true, StringOp.Prefix, true, MatchingStrategy.Required, requirements.cookie_prefix.items, s, mismatches)) ok = false;
        if (!try matchKvPairs(alloc, "cookie", "cookie_suffix", true, StringOp.Suffix, true, MatchingStrategy.Required, requirements.cookie_suffix.items, s, mismatches)) ok = false;
        if (!try matchKvPairs(alloc, "cookie", "cookie_prefix_not", true, StringOp.Prefix, true, MatchingStrategy.Forbidden, requirements.cookie_prefix_not.items, s, mismatches)) ok = false;
        if (!try matchKvPairs(alloc, "cookie", "cookie_suffix_not", true, StringOp.Suffix, true, MatchingStrategy.Forbidden, requirements.cookie_suffix_not.items, s, mismatches)) ok = false;
        if (!try matchKvPatternPairs(alloc, "cookie", "cookie_matches", requirements.cookie_matches.items, s, mismatches)) ok = false;
        if (!try matchKvPatternCounts(alloc, "cookie", "cookie_count", requirements.cookie_count.items, s, mismatches)) ok = false;
    }

    // 9. Body bytes
    const act_body = readRequestBody(req);
    if (b := requirements.body) {
        if (!try matchBytesExpectation(alloc, "body", "body", BytesOp.Equals, &b, act_body, true, mismatches)) ok = false;
    }
    for (b of requirements.body_not.items) {
        if (!try matchBytesExpectation(alloc, "body", "body_not", BytesOp.NotEquals, &b, act_body, false, mismatches)) ok = false;
    }
    for (b of requirements.body_includes.items) {
        if (!try matchBytesExpectation(alloc, "body", "body_includes", BytesOp.Includes, &b, act_body, false, mismatches)) ok = false;
    }
    for (b of requirements.body_excludes.items) {
        if (!try matchBytesExpectation(alloc, "body", "body_excludes", BytesOp.Excludes, &b, act_body, false, mismatches)) ok = false;
    }
    for (b of requirements.body_prefix.items) {
        if (!try matchBytesExpectation(alloc, "body", "body_prefix", BytesOp.Prefix, &b, act_body, false, mismatches)) ok = false;
    }
    for (b of requirements.body_suffix.items) {
        if (!try matchBytesExpectation(alloc, "body", "body_suffix", BytesOp.Suffix, &b, act_body, false, mismatches)) ok = false;
    }
    for (b of requirements.body_prefix_not.items) {
        if (!try matchBytesExpectation(alloc, "body", "body_prefix_not", BytesOp.PrefixNot, &b, act_body, false, mismatches)) ok = false;
    }
    for (b of requirements.body_suffix_not.items) {
        if (!try matchBytesExpectation(alloc, "body", "body_suffix_not", BytesOp.SuffixNot, &b, act_body, false, mismatches)) ok = false;
    }
    if (!try matchRegexList(alloc, "body", "body_matches", requirements.body_matches.items, act_body.asSlice(), mismatches)) ok = false;

    // 10. JSON body
    if (hasJsonRequirements(requirements)) {
        let act_json = readRequestJsonBody(alloc, req);
        defer if (act_json != null) act_json.?.deinit(alloc);
        const act_ptr: (*const JsonValue)? = if (act_json != null) &act_json.? else null;
        if (jb := requirements.json_body) {
            if (!try matchJsonExpectation(alloc, "body", "json_body", false, false, &jb, act_ptr, mismatches)) ok = false;
        }
        if (jbn := requirements.json_body_not) {
            if (!try matchJsonExpectation(alloc, "body", "json_body_not", false, true, &jbn, act_ptr, mismatches)) ok = false;
        }
        for (ji of requirements.json_body_includes.items) {
            if (!try matchJsonExpectation(alloc, "body", "json_body_includes", true, false, &ji, act_ptr, mismatches)) ok = false;
        }
        for (je of requirements.json_body_excludes.items) {
            if (!try matchJsonExpectation(alloc, "body", "json_body_excludes", true, true, &je, act_ptr, mismatches)) ok = false;
        }
    }

    // 11. x-www-form-urlencoded body tuples
    if (hasFormRequirements(requirements)) {
        let fts = try readRequestFormTuples(alloc, req);
        defer fts.deinit(alloc);
        const s = fts.slice();
        if (!try matchKvPairs(alloc, "form urlencoded tuple", "form_urlencoded_tuple", true, StringOp.Equals, true, MatchingStrategy.Required, requirements.form_urlencoded_tuple.items, s, mismatches)) ok = false;
        if (!try matchKvPairs(alloc, "form urlencoded tuple", "form_urlencoded_tuple_not", true, StringOp.Equals, true, MatchingStrategy.Forbidden, requirements.form_urlencoded_tuple_not.items, s, mismatches)) ok = false;
        if (!try matchKvKeyPresence(alloc, "form urlencoded tuple", "form_urlencoded_tuple_exists", true, true, requirements.form_urlencoded_tuple_exists.items, s, mismatches)) ok = false;
        if (!try matchKvKeyPresence(alloc, "form urlencoded tuple", "form_urlencoded_tuple_missing", true, false, requirements.form_urlencoded_tuple_missing.items, s, mismatches)) ok = false;
        if (!try matchKvPairs(alloc, "form urlencoded tuple", "form_urlencoded_tuple_includes", true, StringOp.Includes, true, MatchingStrategy.Required, requirements.form_urlencoded_tuple_includes.items, s, mismatches)) ok = false;
        if (!try matchKvPairs(alloc, "form urlencoded tuple", "form_urlencoded_tuple_excludes", true, StringOp.Includes, true, MatchingStrategy.Forbidden, requirements.form_urlencoded_tuple_excludes.items, s, mismatches)) ok = false;
        if (!try matchKvPairs(alloc, "form urlencoded tuple", "form_urlencoded_tuple_prefix", true, StringOp.Prefix, true, MatchingStrategy.Required, requirements.form_urlencoded_tuple_prefix.items, s, mismatches)) ok = false;
        if (!try matchKvPairs(alloc, "form urlencoded tuple", "form_urlencoded_tuple_suffix", true, StringOp.Suffix, true, MatchingStrategy.Required, requirements.form_urlencoded_tuple_suffix.items, s, mismatches)) ok = false;
        if (!try matchKvPairs(alloc, "form urlencoded tuple", "form_urlencoded_tuple_prefix_not", true, StringOp.Prefix, true, MatchingStrategy.Forbidden, requirements.form_urlencoded_tuple_prefix_not.items, s, mismatches)) ok = false;
        if (!try matchKvPairs(alloc, "form urlencoded tuple", "form_urlencoded_tuple_suffix_not", true, StringOp.Suffix, true, MatchingStrategy.Forbidden, requirements.form_urlencoded_tuple_suffix_not.items, s, mismatches)) ok = false;
        if (!try matchKvPatternPairs(alloc, "form urlencoded tuple", "form_urlencoded_tuple_matches", requirements.form_urlencoded_tuple_matches.items, s, mismatches)) ok = false;
        if (!try matchKvPatternCounts(alloc, "form urlencoded tuple", "form_urlencoded_tuple_count", requirements.form_urlencoded_tuple_count.items, s, mismatches)) ok = false;
    }

    // 12. Custom predicates
    if (!try matchPredicates(alloc, "is_true", false, requirements.is_true.items, req, mismatches)) ok = false;
    if (!try matchPredicates(alloc, "is_false", true, requirements.is_false.items, req, mismatches)) ok = false;

    return ok;
}

fn hasQueryRequirements(r: *const RequestRequirements): bool {
    return r.query_param.items.len > 0 || r.query_param_not.items.len > 0 ||
        r.query_param_exists.items.len > 0 || r.query_param_missing.items.len > 0 ||
        r.query_param_includes.items.len > 0 || r.query_param_excludes.items.len > 0 ||
        r.query_param_prefix.items.len > 0 || r.query_param_suffix.items.len > 0 ||
        r.query_param_prefix_not.items.len > 0 || r.query_param_suffix_not.items.len > 0 ||
        r.query_param_matches.items.len > 0 || r.query_param_count.items.len > 0;
}

fn hasHeaderRequirements(r: *const RequestRequirements): bool {
    return r.header.items.len > 0 || r.header_not.items.len > 0 ||
        r.header_exists.items.len > 0 || r.header_missing.items.len > 0 ||
        r.header_includes.items.len > 0 || r.header_excludes.items.len > 0 ||
        r.header_prefix.items.len > 0 || r.header_suffix.items.len > 0 ||
        r.header_prefix_not.items.len > 0 || r.header_suffix_not.items.len > 0 ||
        r.header_matches.items.len > 0 || r.header_count.items.len > 0;
}

fn hasCookieRequirements(r: *const RequestRequirements): bool {
    return r.cookie.items.len > 0 || r.cookie_not.items.len > 0 ||
        r.cookie_exists.items.len > 0 || r.cookie_missing.items.len > 0 ||
        r.cookie_includes.items.len > 0 || r.cookie_excludes.items.len > 0 ||
        r.cookie_prefix.items.len > 0 || r.cookie_suffix.items.len > 0 ||
        r.cookie_prefix_not.items.len > 0 || r.cookie_suffix_not.items.len > 0 ||
        r.cookie_matches.items.len > 0 || r.cookie_count.items.len > 0;
}

fn hasJsonRequirements(r: *const RequestRequirements): bool {
    return r.json_body != null || r.json_body_not != null ||
        r.json_body_includes.items.len > 0 || r.json_body_excludes.items.len > 0;
}

fn hasFormRequirements(r: *const RequestRequirements): bool {
    return r.form_urlencoded_tuple.items.len > 0 || r.form_urlencoded_tuple_not.items.len > 0 ||
        r.form_urlencoded_tuple_exists.items.len > 0 || r.form_urlencoded_tuple_missing.items.len > 0 ||
        r.form_urlencoded_tuple_includes.items.len > 0 || r.form_urlencoded_tuple_excludes.items.len > 0 ||
        r.form_urlencoded_tuple_prefix.items.len > 0 || r.form_urlencoded_tuple_suffix.items.len > 0 ||
        r.form_urlencoded_tuple_prefix_not.items.len > 0 || r.form_urlencoded_tuple_suffix_not.items.len > 0 ||
        r.form_urlencoded_tuple_matches.items.len > 0 || r.form_urlencoded_tuple_count.items.len > 0;
}
