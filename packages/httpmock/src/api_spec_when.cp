// packages/httpmock/src/api_spec_when.cp
// Complete fluent `When` request-matching specification builder.
// Mirrors crates.io/httpmock@0.9.0 src/api/spec.rs (`When`).
const std = @import("std");
import {
    Method,
    HttpMockRegex,
    RequestPredicateFn,
} from "./common_types.cp";
import { JsonValue } from "./common_util.cp";
import { RequestRequirements } from "./common_model.cp";
import {
    addHeader,
    addHeaderNot,
    addHeaderExists,
    addHeaderMissing,
    addHeaderIncludes,
    addHeaderExcludes,
    addHeaderPrefix,
    addHeaderSuffix,
    addHeaderPrefixNot,
    addHeaderSuffixNot,
    addHeaderMatches,
    addHeaderCount,
    addQueryParam,
    addQueryParamNot,
    addQueryParamExists,
    addQueryParamMissing,
    addQueryParamIncludes,
    addQueryParamExcludes,
    addQueryParamPrefix,
    addQueryParamSuffix,
    addQueryParamPrefixNot,
    addQueryParamSuffixNot,
    addQueryParamMatches,
    addQueryParamCount,
    addCookie,
    addCookieNot,
    addCookieExists,
    addCookieMissing,
    addCookieIncludes,
    addCookieExcludes,
    addCookiePrefix,
    addCookieSuffix,
    addCookiePrefixNot,
    addCookieSuffixNot,
    addCookieMatches,
    addCookieCount,
    addFormTuple,
    addFormTupleNot,
    addFormTupleExists,
    addFormTupleMissing,
    addFormTupleIncludes,
    addFormTupleExcludes,
    addFormTuplePrefix,
    addFormTupleSuffix,
    addFormTuplePrefixNot,
    addFormTupleSuffixNot,
    addFormTupleMatches,
    addFormTupleCount,
    HeaderWhen,
    QueryParamWhen,
    CookieWhen,
    FormWhen,
} from "./api_spec_when_kv.cp";
import {
    setBody,
    addBodyNot,
    addBodyIncludes,
    addBodyExcludes,
    addBodyPrefix,
    addBodySuffix,
    addBodyPrefixNot,
    addBodySuffixNot,
    addBodyMatches,
    setJsonBodyStr,
    setJsonBodyValue,
    setJsonBodyNotStr,
    setJsonBodyNotValue,
    addJsonBodyIncludesStr,
    addJsonBodyIncludesValue,
    addJsonBodyExcludesStr,
    addJsonBodyExcludesValue,
    addIsTrue,
    addIsFalse,
} from "./api_spec_when_body.cp";

/// Fluent HTTP request expectation builder mirroring `httpmock::When`.
pub struct When {
    alloc: std.mem.Allocator,
    requirements: RequestRequirements,

    pub static fn init(alloc: std.mem.Allocator): When {
        return When {
            alloc: alloc,
            requirements: RequestRequirements.init(),
        };
    }

    pub fn deinit(*_) {
        _.requirements.deinit(_.alloc);
    }

    /// Match any HTTP request without adding constraints (explicit no-op).
    pub fn anyRequest(*_): *When {
        return _;
    }

    // ------------------------------------------------------------------------
    // Scheme Matchers
    // ------------------------------------------------------------------------

    pub fn scheme(*_, s: []const u8): (*When)! {
        const copy = try unsafe { _.alloc.dupe(u8, s) };
        if (old := _.requirements.scheme) unsafe { _.alloc.free(old); }
        _.requirements.scheme = copy;
        return _;
    }

    pub fn schemeNot(*_, s: []const u8): (*When)! {
        const copy = try unsafe { _.alloc.dupe(u8, s) };
        if (old := _.requirements.scheme_not) unsafe { _.alloc.free(old); }
        _.requirements.scheme_not = copy;
        return _;
    }

    pub fn https(*_): (*When)! {
        return try _.scheme("https");
    }

    pub fn http(*_): (*When)! {
        return try _.scheme("http");
    }

    // ------------------------------------------------------------------------
    // Host Matchers
    // ------------------------------------------------------------------------

    pub fn host(*_, h: []const u8): (*When)! {
        const copy = try unsafe { _.alloc.dupe(u8, h) };
        if (old := _.requirements.host) unsafe { _.alloc.free(old); }
        _.requirements.host = copy;
        return _;
    }

    pub fn hostNot(*_, h: []const u8): (*When)! {
        try _.requirements.host_not.append(_.alloc, try unsafe { _.alloc.dupe(u8, h) });
        return _;
    }

    pub fn hostContains(*_, sub: []const u8): (*When)! {
        try _.requirements.host_contains.append(_.alloc, try unsafe { _.alloc.dupe(u8, sub) });
        return _;
    }

    pub fn hostExcludes(*_, sub: []const u8): (*When)! {
        try _.requirements.host_excludes.append(_.alloc, try unsafe { _.alloc.dupe(u8, sub) });
        return _;
    }

    pub fn hostPrefix(*_, pfx: []const u8): (*When)! {
        try _.requirements.host_prefix.append(_.alloc, try unsafe { _.alloc.dupe(u8, pfx) });
        return _;
    }

    pub fn hostSuffix(*_, sfx: []const u8): (*When)! {
        try _.requirements.host_suffix.append(_.alloc, try unsafe { _.alloc.dupe(u8, sfx) });
        return _;
    }

    pub fn hostPrefixNot(*_, pfx: []const u8): (*When)! {
        try _.requirements.host_prefix_not.append(_.alloc, try unsafe { _.alloc.dupe(u8, pfx) });
        return _;
    }

    pub fn hostSuffixNot(*_, sfx: []const u8): (*When)! {
        try _.requirements.host_suffix_not.append(_.alloc, try unsafe { _.alloc.dupe(u8, sfx) });
        return _;
    }

    pub fn hostMatches(*_, pattern: []const u8): (*When)! {
        try _.requirements.host_matches.append(_.alloc, try HttpMockRegex.init(_.alloc, pattern));
        return _;
    }

    // ------------------------------------------------------------------------
    // Port Matchers
    // ------------------------------------------------------------------------

    pub fn port(*_, p: u16): *When {
        _.requirements.port = p;
        return _;
    }

    pub fn portNot(*_, p: u16): (*When)! {
        try _.requirements.port_not.append(_.alloc, p);
        return _;
    }

    // ------------------------------------------------------------------------
    // Method Matchers
    // ------------------------------------------------------------------------

    pub fn method(*_, m: Method): (*When)! {
        return try _.methodStr(m.asStr());
    }

    pub fn methodStr(*_, m: []const u8): (*When)! {
        const copy = try unsafe { _.alloc.dupe(u8, m) };
        if (old := _.requirements.method) unsafe { _.alloc.free(old); }
        _.requirements.method = copy;
        return _;
    }

    pub fn methodNot(*_, m: Method): (*When)! {
        return try _.methodNotStr(m.asStr());
    }

    pub fn methodNotStr(*_, m: []const u8): (*When)! {
        try _.requirements.method_not.append(_.alloc, try unsafe { _.alloc.dupe(u8, m) });
        return _;
    }

    pub fn get(*_): (*When)! {
        return try _.method(Method.GET);
    }

    pub fn post(*_): (*When)! {
        return try _.method(Method.POST);
    }

    pub fn put(*_): (*When)! {
        return try _.method(Method.PUT);
    }

    pub fn delete(*_): (*When)! {
        return try _.method(Method.DELETE);
    }

    pub fn patch(*_): (*When)! {
        return try _.method(Method.PATCH);
    }

    pub fn head(*_): (*When)! {
        return try _.method(Method.HEAD);
    }

    pub fn options(*_): (*When)! {
        return try _.method(Method.OPTIONS);
    }

    // ------------------------------------------------------------------------
    // Path Matchers
    // ------------------------------------------------------------------------

    pub fn path(*_, p: []const u8): (*When)! {
        const copy = try unsafe { _.alloc.dupe(u8, p) };
        if (old := _.requirements.path) unsafe { _.alloc.free(old); }
        _.requirements.path = copy;
        return _;
    }

    pub fn pathNot(*_, p: []const u8): (*When)! {
        try _.requirements.path_not.append(_.alloc, try unsafe { _.alloc.dupe(u8, p) });
        return _;
    }

    pub fn pathIncludes(*_, sub: []const u8): (*When)! {
        try _.requirements.path_includes.append(_.alloc, try unsafe { _.alloc.dupe(u8, sub) });
        return _;
    }

    pub fn pathExcludes(*_, sub: []const u8): (*When)! {
        try _.requirements.path_excludes.append(_.alloc, try unsafe { _.alloc.dupe(u8, sub) });
        return _;
    }

    pub fn pathPrefix(*_, pfx: []const u8): (*When)! {
        try _.requirements.path_prefix.append(_.alloc, try unsafe { _.alloc.dupe(u8, pfx) });
        return _;
    }

    pub fn pathSuffix(*_, sfx: []const u8): (*When)! {
        try _.requirements.path_suffix.append(_.alloc, try unsafe { _.alloc.dupe(u8, sfx) });
        return _;
    }

    pub fn pathPrefixNot(*_, pfx: []const u8): (*When)! {
        try _.requirements.path_prefix_not.append(_.alloc, try unsafe { _.alloc.dupe(u8, pfx) });
        return _;
    }

    pub fn pathSuffixNot(*_, sfx: []const u8): (*When)! {
        try _.requirements.path_suffix_not.append(_.alloc, try unsafe { _.alloc.dupe(u8, sfx) });
        return _;
    }

    pub fn pathMatches(*_, pattern: []const u8): (*When)! {
        try _.requirements.path_matches.append(_.alloc, try HttpMockRegex.init(_.alloc, pattern));
        return _;
    }

    // ------------------------------------------------------------------------
    // Header Matchers
    // ------------------------------------------------------------------------

    pub fn headers(*_): HeaderWhen {
        return HeaderWhen { alloc: _.alloc, req: &_.requirements };
    }

    pub fn header(*_, name: []const u8, value: []const u8): (*When)! {
        try addHeader(_.alloc, &_.requirements, name, value);
        return _;
    }

    pub fn headerNot(*_, name: []const u8, value: []const u8): (*When)! {
        try addHeaderNot(_.alloc, &_.requirements, name, value);
        return _;
    }

    pub fn headerExists(*_, name: []const u8): (*When)! {
        try addHeaderExists(_.alloc, &_.requirements, name);
        return _;
    }

    pub fn headerMissing(*_, name: []const u8): (*When)! {
        try addHeaderMissing(_.alloc, &_.requirements, name);
        return _;
    }

    pub fn headerIncludes(*_, name: []const u8, sub: []const u8): (*When)! {
        try addHeaderIncludes(_.alloc, &_.requirements, name, sub);
        return _;
    }

    pub fn headerExcludes(*_, name: []const u8, sub: []const u8): (*When)! {
        try addHeaderExcludes(_.alloc, &_.requirements, name, sub);
        return _;
    }

    pub fn headerPrefix(*_, name: []const u8, pfx: []const u8): (*When)! {
        try addHeaderPrefix(_.alloc, &_.requirements, name, pfx);
        return _;
    }

    pub fn headerSuffix(*_, name: []const u8, sfx: []const u8): (*When)! {
        try addHeaderSuffix(_.alloc, &_.requirements, name, sfx);
        return _;
    }

    pub fn headerPrefixNot(*_, name: []const u8, pfx: []const u8): (*When)! {
        try addHeaderPrefixNot(_.alloc, &_.requirements, name, pfx);
        return _;
    }

    pub fn headerSuffixNot(*_, name: []const u8, sfx: []const u8): (*When)! {
        try addHeaderSuffixNot(_.alloc, &_.requirements, name, sfx);
        return _;
    }

    pub fn headerMatches(*_, name_pat: []const u8, val_pat: []const u8): (*When)! {
        try addHeaderMatches(_.alloc, &_.requirements, name_pat, val_pat);
        return _;
    }

    pub fn headerCount(*_, name_pat: []const u8, val_pat: []const u8, count: usize): (*When)! {
        try addHeaderCount(_.alloc, &_.requirements, name_pat, val_pat, count);
        return _;
    }

    pub fn authorizationBearer(*_, token: []const u8): (*When)! {
        const val = try std.fmt.allocPrint(_.alloc, "Bearer {s}", .{token});
        defer { unsafe { _.alloc.free(val); } }
        return try _.header("authorization", val);
    }

    // ------------------------------------------------------------------------
    // Query Parameter Matchers
    // ------------------------------------------------------------------------

    pub fn queryParams(*_): QueryParamWhen {
        return QueryParamWhen { alloc: _.alloc, req: &_.requirements };
    }

    pub fn queryParam(*_, name: []const u8, value: []const u8): (*When)! {
        try addQueryParam(_.alloc, &_.requirements, name, value);
        return _;
    }

    pub fn queryParamNot(*_, name: []const u8, value: []const u8): (*When)! {
        try addQueryParamNot(_.alloc, &_.requirements, name, value);
        return _;
    }

    pub fn queryParamExists(*_, name: []const u8): (*When)! {
        try addQueryParamExists(_.alloc, &_.requirements, name);
        return _;
    }

    pub fn queryParamMissing(*_, name: []const u8): (*When)! {
        try addQueryParamMissing(_.alloc, &_.requirements, name);
        return _;
    }

    pub fn queryParamIncludes(*_, name: []const u8, sub: []const u8): (*When)! {
        try addQueryParamIncludes(_.alloc, &_.requirements, name, sub);
        return _;
    }

    pub fn queryParamExcludes(*_, name: []const u8, sub: []const u8): (*When)! {
        try addQueryParamExcludes(_.alloc, &_.requirements, name, sub);
        return _;
    }

    pub fn queryParamPrefix(*_, name: []const u8, pfx: []const u8): (*When)! {
        try addQueryParamPrefix(_.alloc, &_.requirements, name, pfx);
        return _;
    }

    pub fn queryParamSuffix(*_, name: []const u8, sfx: []const u8): (*When)! {
        try addQueryParamSuffix(_.alloc, &_.requirements, name, sfx);
        return _;
    }

    pub fn queryParamPrefixNot(*_, name: []const u8, pfx: []const u8): (*When)! {
        try addQueryParamPrefixNot(_.alloc, &_.requirements, name, pfx);
        return _;
    }

    pub fn queryParamSuffixNot(*_, name: []const u8, sfx: []const u8): (*When)! {
        try addQueryParamSuffixNot(_.alloc, &_.requirements, name, sfx);
        return _;
    }

    pub fn queryParamMatches(*_, name_pat: []const u8, val_pat: []const u8): (*When)! {
        try addQueryParamMatches(_.alloc, &_.requirements, name_pat, val_pat);
        return _;
    }

    pub fn queryParamCount(*_, name_pat: []const u8, val_pat: []const u8, count: usize): (*When)! {
        try addQueryParamCount(_.alloc, &_.requirements, name_pat, val_pat, count);
        return _;
    }

    // ------------------------------------------------------------------------
    // Cookie Matchers
    // ------------------------------------------------------------------------

    pub fn cookies(*_): CookieWhen {
        return CookieWhen { alloc: _.alloc, req: &_.requirements };
    }

    pub fn cookie(*_, name: []const u8, value: []const u8): (*When)! {
        try addCookie(_.alloc, &_.requirements, name, value);
        return _;
    }

    pub fn cookieNot(*_, name: []const u8, value: []const u8): (*When)! {
        try addCookieNot(_.alloc, &_.requirements, name, value);
        return _;
    }

    pub fn cookieExists(*_, name: []const u8): (*When)! {
        try addCookieExists(_.alloc, &_.requirements, name);
        return _;
    }

    pub fn cookieMissing(*_, name: []const u8): (*When)! {
        try addCookieMissing(_.alloc, &_.requirements, name);
        return _;
    }

    pub fn cookieIncludes(*_, name: []const u8, sub: []const u8): (*When)! {
        try addCookieIncludes(_.alloc, &_.requirements, name, sub);
        return _;
    }

    pub fn cookieExcludes(*_, name: []const u8, sub: []const u8): (*When)! {
        try addCookieExcludes(_.alloc, &_.requirements, name, sub);
        return _;
    }

    pub fn cookiePrefix(*_, name: []const u8, pfx: []const u8): (*When)! {
        try addCookiePrefix(_.alloc, &_.requirements, name, pfx);
        return _;
    }

    pub fn cookieSuffix(*_, name: []const u8, sfx: []const u8): (*When)! {
        try addCookieSuffix(_.alloc, &_.requirements, name, sfx);
        return _;
    }

    pub fn cookiePrefixNot(*_, name: []const u8, pfx: []const u8): (*When)! {
        try addCookiePrefixNot(_.alloc, &_.requirements, name, pfx);
        return _;
    }

    pub fn cookieSuffixNot(*_, name: []const u8, sfx: []const u8): (*When)! {
        try addCookieSuffixNot(_.alloc, &_.requirements, name, sfx);
        return _;
    }

    pub fn cookieMatches(*_, name_pat: []const u8, val_pat: []const u8): (*When)! {
        try addCookieMatches(_.alloc, &_.requirements, name_pat, val_pat);
        return _;
    }

    pub fn cookieCount(*_, name_pat: []const u8, val_pat: []const u8, count: usize): (*When)! {
        try addCookieCount(_.alloc, &_.requirements, name_pat, val_pat, count);
        return _;
    }

    // ------------------------------------------------------------------------
    // Form-Urlencoded Tuple Matchers
    // ------------------------------------------------------------------------

    pub fn form(*_): FormWhen {
        return FormWhen { alloc: _.alloc, req: &_.requirements };
    }

    pub fn formUrlencodedTuple(*_, name: []const u8, value: []const u8): (*When)! {
        try addFormTuple(_.alloc, &_.requirements, name, value);
        return _;
    }

    pub fn formUrlencodedTupleNot(*_, name: []const u8, value: []const u8): (*When)! {
        try addFormTupleNot(_.alloc, &_.requirements, name, value);
        return _;
    }

    pub fn formUrlencodedTupleExists(*_, name: []const u8): (*When)! {
        try addFormTupleExists(_.alloc, &_.requirements, name);
        return _;
    }

    pub fn formUrlencodedTupleMissing(*_, name: []const u8): (*When)! {
        try addFormTupleMissing(_.alloc, &_.requirements, name);
        return _;
    }

    pub fn formUrlencodedTupleIncludes(*_, name: []const u8, sub: []const u8): (*When)! {
        try addFormTupleIncludes(_.alloc, &_.requirements, name, sub);
        return _;
    }

    pub fn formUrlencodedTupleExcludes(*_, name: []const u8, sub: []const u8): (*When)! {
        try addFormTupleExcludes(_.alloc, &_.requirements, name, sub);
        return _;
    }

    pub fn formUrlencodedTuplePrefix(*_, name: []const u8, pfx: []const u8): (*When)! {
        try addFormTuplePrefix(_.alloc, &_.requirements, name, pfx);
        return _;
    }

    pub fn formUrlencodedTupleSuffix(*_, name: []const u8, sfx: []const u8): (*When)! {
        try addFormTupleSuffix(_.alloc, &_.requirements, name, sfx);
        return _;
    }

    pub fn formUrlencodedTuplePrefixNot(*_, name: []const u8, pfx: []const u8): (*When)! {
        try addFormTuplePrefixNot(_.alloc, &_.requirements, name, pfx);
        return _;
    }

    pub fn formUrlencodedTupleSuffixNot(*_, name: []const u8, sfx: []const u8): (*When)! {
        try addFormTupleSuffixNot(_.alloc, &_.requirements, name, sfx);
        return _;
    }

    pub fn formUrlencodedTupleMatches(*_, name_pat: []const u8, val_pat: []const u8): (*When)! {
        try addFormTupleMatches(_.alloc, &_.requirements, name_pat, val_pat);
        return _;
    }

    pub fn formUrlencodedTupleCount(*_, name_pat: []const u8, val_pat: []const u8, count: usize): (*When)! {
        try addFormTupleCount(_.alloc, &_.requirements, name_pat, val_pat, count);
        return _;
    }

    // ------------------------------------------------------------------------
    // Body & JSON Matchers
    // ------------------------------------------------------------------------

    pub fn body(*_, data: []const u8): (*When)! {
        try setBody(_.alloc, &_.requirements, data);
        return _;
    }

    pub fn bodyNot(*_, data: []const u8): (*When)! {
        try addBodyNot(_.alloc, &_.requirements, data);
        return _;
    }

    pub fn bodyIncludes(*_, sub: []const u8): (*When)! {
        try addBodyIncludes(_.alloc, &_.requirements, sub);
        return _;
    }

    pub fn bodyExcludes(*_, sub: []const u8): (*When)! {
        try addBodyExcludes(_.alloc, &_.requirements, sub);
        return _;
    }

    pub fn bodyPrefix(*_, pfx: []const u8): (*When)! {
        try addBodyPrefix(_.alloc, &_.requirements, pfx);
        return _;
    }

    pub fn bodySuffix(*_, sfx: []const u8): (*When)! {
        try addBodySuffix(_.alloc, &_.requirements, sfx);
        return _;
    }

    pub fn bodyPrefixNot(*_, pfx: []const u8): (*When)! {
        try addBodyPrefixNot(_.alloc, &_.requirements, pfx);
        return _;
    }

    pub fn bodySuffixNot(*_, sfx: []const u8): (*When)! {
        try addBodySuffixNot(_.alloc, &_.requirements, sfx);
        return _;
    }

    pub fn bodyMatches(*_, pattern: []const u8): (*When)! {
        try addBodyMatches(_.alloc, &_.requirements, pattern);
        return _;
    }

    pub fn jsonBodyStr(*_, json_str: []const u8): (*When)! {
        try setJsonBodyStr(_.alloc, &_.requirements, json_str);
        return _;
    }

    pub fn jsonBody(*_, val: *const JsonValue): (*When)! {
        try setJsonBodyValue(_.alloc, &_.requirements, val);
        return _;
    }

    pub fn jsonBodyNotStr(*_, json_str: []const u8): (*When)! {
        try setJsonBodyNotStr(_.alloc, &_.requirements, json_str);
        return _;
    }

    pub fn jsonBodyNot(*_, val: *const JsonValue): (*When)! {
        try setJsonBodyNotValue(_.alloc, &_.requirements, val);
        return _;
    }

    pub fn jsonBodyIncludesStr(*_, json_str: []const u8): (*When)! {
        try addJsonBodyIncludesStr(_.alloc, &_.requirements, json_str);
        return _;
    }

    pub fn jsonBodyIncludes(*_, val: *const JsonValue): (*When)! {
        try addJsonBodyIncludesValue(_.alloc, &_.requirements, val);
        return _;
    }

    pub fn jsonBodyExcludesStr(*_, json_str: []const u8): (*When)! {
        try addJsonBodyExcludesStr(_.alloc, &_.requirements, json_str);
        return _;
    }

    pub fn jsonBodyExcludes(*_, val: *const JsonValue): (*When)! {
        try addJsonBodyExcludesValue(_.alloc, &_.requirements, val);
        return _;
    }

    // ------------------------------------------------------------------------
    // Custom Request Predicates
    // ------------------------------------------------------------------------

    pub fn isTrue(*_, pred: RequestPredicateFn): (*When)! {
        try addIsTrue(_.alloc, &_.requirements, pred);
        return _;
    }

    pub fn isFalse(*_, pred: RequestPredicateFn): (*When)! {
        try addIsFalse(_.alloc, &_.requirements, pred);
        return _;
    }

    /// Consume the builder and return the owned `RequestRequirements`.
    pub fn build(*_): RequestRequirements {
        const out = _.requirements;
        _.requirements = RequestRequirements.init();
        return out;
    }
}
