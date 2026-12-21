// packages/httpmock/src/api_spec_when_kv.cp
// Key-value expectation helpers and scoped fluent builders for headers,
// query parameters, cookies, and x-www-form-urlencoded tuples on RequestRequirements.
// Mirrors crates.io/httpmock@0.9.0 src/api/spec.rs (KV matchers section).
const std = @import("std");
import {
    KeyValuePair,
    KeyValuePatternPair,
    KeyValuePatternCountTriple,
} from "./common_types.cp";
import { RequestRequirements } from "./common_model.cp";

// ============================================================================
// Header Expectation Helpers
// ============================================================================

pub fn addHeader(alloc: std.mem.Allocator, req: *RequestRequirements, name: []const u8, value: []const u8): void! {
    try req.header.append(alloc, try KeyValuePair.init(alloc, name, value));
}

pub fn addHeaderNot(alloc: std.mem.Allocator, req: *RequestRequirements, name: []const u8, value: []const u8): void! {
    try req.header_not.append(alloc, try KeyValuePair.init(alloc, name, value));
}

pub fn addHeaderExists(alloc: std.mem.Allocator, req: *RequestRequirements, name: []const u8): void! {
    try req.header_exists.append(alloc, try unsafe { alloc.dupe(u8, name) });
}

pub fn addHeaderMissing(alloc: std.mem.Allocator, req: *RequestRequirements, name: []const u8): void! {
    try req.header_missing.append(alloc, try unsafe { alloc.dupe(u8, name) });
}

pub fn addHeaderIncludes(alloc: std.mem.Allocator, req: *RequestRequirements, name: []const u8, value: []const u8): void! {
    try req.header_includes.append(alloc, try KeyValuePair.init(alloc, name, value));
}

pub fn addHeaderExcludes(alloc: std.mem.Allocator, req: *RequestRequirements, name: []const u8, value: []const u8): void! {
    try req.header_excludes.append(alloc, try KeyValuePair.init(alloc, name, value));
}

pub fn addHeaderPrefix(alloc: std.mem.Allocator, req: *RequestRequirements, name: []const u8, prefix: []const u8): void! {
    try req.header_prefix.append(alloc, try KeyValuePair.init(alloc, name, prefix));
}

pub fn addHeaderSuffix(alloc: std.mem.Allocator, req: *RequestRequirements, name: []const u8, suffix: []const u8): void! {
    try req.header_suffix.append(alloc, try KeyValuePair.init(alloc, name, suffix));
}

pub fn addHeaderPrefixNot(alloc: std.mem.Allocator, req: *RequestRequirements, name: []const u8, prefix: []const u8): void! {
    try req.header_prefix_not.append(alloc, try KeyValuePair.init(alloc, name, prefix));
}

pub fn addHeaderSuffixNot(alloc: std.mem.Allocator, req: *RequestRequirements, name: []const u8, suffix: []const u8): void! {
    try req.header_suffix_not.append(alloc, try KeyValuePair.init(alloc, name, suffix));
}

pub fn addHeaderMatches(alloc: std.mem.Allocator, req: *RequestRequirements, name_pat: []const u8, val_pat: []const u8): void! {
    try req.header_matches.append(alloc, try KeyValuePatternPair.init(alloc, name_pat, val_pat));
}

pub fn addHeaderCount(alloc: std.mem.Allocator, req: *RequestRequirements, name_pat: []const u8, val_pat: []const u8, count: usize): void! {
    try req.header_count.append(alloc, try KeyValuePatternCountTriple.init(alloc, name_pat, val_pat, count));
}

// ============================================================================
// Query Parameter Expectation Helpers
// ============================================================================

pub fn addQueryParam(alloc: std.mem.Allocator, req: *RequestRequirements, name: []const u8, value: []const u8): void! {
    try req.query_param.append(alloc, try KeyValuePair.init(alloc, name, value));
}

pub fn addQueryParamNot(alloc: std.mem.Allocator, req: *RequestRequirements, name: []const u8, value: []const u8): void! {
    try req.query_param_not.append(alloc, try KeyValuePair.init(alloc, name, value));
}

pub fn addQueryParamExists(alloc: std.mem.Allocator, req: *RequestRequirements, name: []const u8): void! {
    try req.query_param_exists.append(alloc, try unsafe { alloc.dupe(u8, name) });
}

pub fn addQueryParamMissing(alloc: std.mem.Allocator, req: *RequestRequirements, name: []const u8): void! {
    try req.query_param_missing.append(alloc, try unsafe { alloc.dupe(u8, name) });
}

pub fn addQueryParamIncludes(alloc: std.mem.Allocator, req: *RequestRequirements, name: []const u8, value: []const u8): void! {
    try req.query_param_includes.append(alloc, try KeyValuePair.init(alloc, name, value));
}

pub fn addQueryParamExcludes(alloc: std.mem.Allocator, req: *RequestRequirements, name: []const u8, value: []const u8): void! {
    try req.query_param_excludes.append(alloc, try KeyValuePair.init(alloc, name, value));
}

pub fn addQueryParamPrefix(alloc: std.mem.Allocator, req: *RequestRequirements, name: []const u8, prefix: []const u8): void! {
    try req.query_param_prefix.append(alloc, try KeyValuePair.init(alloc, name, prefix));
}

pub fn addQueryParamSuffix(alloc: std.mem.Allocator, req: *RequestRequirements, name: []const u8, suffix: []const u8): void! {
    try req.query_param_suffix.append(alloc, try KeyValuePair.init(alloc, name, suffix));
}

pub fn addQueryParamPrefixNot(alloc: std.mem.Allocator, req: *RequestRequirements, name: []const u8, prefix: []const u8): void! {
    try req.query_param_prefix_not.append(alloc, try KeyValuePair.init(alloc, name, prefix));
}

pub fn addQueryParamSuffixNot(alloc: std.mem.Allocator, req: *RequestRequirements, name: []const u8, suffix: []const u8): void! {
    try req.query_param_suffix_not.append(alloc, try KeyValuePair.init(alloc, name, suffix));
}

pub fn addQueryParamMatches(alloc: std.mem.Allocator, req: *RequestRequirements, name_pat: []const u8, val_pat: []const u8): void! {
    try req.query_param_matches.append(alloc, try KeyValuePatternPair.init(alloc, name_pat, val_pat));
}

pub fn addQueryParamCount(alloc: std.mem.Allocator, req: *RequestRequirements, name_pat: []const u8, val_pat: []const u8, count: usize): void! {
    try req.query_param_count.append(alloc, try KeyValuePatternCountTriple.init(alloc, name_pat, val_pat, count));
}

// ============================================================================
// Cookie Expectation Helpers
// ============================================================================

pub fn addCookie(alloc: std.mem.Allocator, req: *RequestRequirements, name: []const u8, value: []const u8): void! {
    try req.cookie.append(alloc, try KeyValuePair.init(alloc, name, value));
}

pub fn addCookieNot(alloc: std.mem.Allocator, req: *RequestRequirements, name: []const u8, value: []const u8): void! {
    try req.cookie_not.append(alloc, try KeyValuePair.init(alloc, name, value));
}

pub fn addCookieExists(alloc: std.mem.Allocator, req: *RequestRequirements, name: []const u8): void! {
    try req.cookie_exists.append(alloc, try unsafe { alloc.dupe(u8, name) });
}

pub fn addCookieMissing(alloc: std.mem.Allocator, req: *RequestRequirements, name: []const u8): void! {
    try req.cookie_missing.append(alloc, try unsafe { alloc.dupe(u8, name) });
}

pub fn addCookieIncludes(alloc: std.mem.Allocator, req: *RequestRequirements, name: []const u8, value: []const u8): void! {
    try req.cookie_includes.append(alloc, try KeyValuePair.init(alloc, name, value));
}

pub fn addCookieExcludes(alloc: std.mem.Allocator, req: *RequestRequirements, name: []const u8, value: []const u8): void! {
    try req.cookie_excludes.append(alloc, try KeyValuePair.init(alloc, name, value));
}

pub fn addCookiePrefix(alloc: std.mem.Allocator, req: *RequestRequirements, name: []const u8, prefix: []const u8): void! {
    try req.cookie_prefix.append(alloc, try KeyValuePair.init(alloc, name, prefix));
}

pub fn addCookieSuffix(alloc: std.mem.Allocator, req: *RequestRequirements, name: []const u8, suffix: []const u8): void! {
    try req.cookie_suffix.append(alloc, try KeyValuePair.init(alloc, name, suffix));
}

pub fn addCookiePrefixNot(alloc: std.mem.Allocator, req: *RequestRequirements, name: []const u8, prefix: []const u8): void! {
    try req.cookie_prefix_not.append(alloc, try KeyValuePair.init(alloc, name, prefix));
}

pub fn addCookieSuffixNot(alloc: std.mem.Allocator, req: *RequestRequirements, name: []const u8, suffix: []const u8): void! {
    try req.cookie_suffix_not.append(alloc, try KeyValuePair.init(alloc, name, suffix));
}

pub fn addCookieMatches(alloc: std.mem.Allocator, req: *RequestRequirements, name_pat: []const u8, val_pat: []const u8): void! {
    try req.cookie_matches.append(alloc, try KeyValuePatternPair.init(alloc, name_pat, val_pat));
}

pub fn addCookieCount(alloc: std.mem.Allocator, req: *RequestRequirements, name_pat: []const u8, val_pat: []const u8, count: usize): void! {
    try req.cookie_count.append(alloc, try KeyValuePatternCountTriple.init(alloc, name_pat, val_pat, count));
}

// ============================================================================
// Form-Urlencoded Tuple Expectation Helpers
// ============================================================================

pub fn addFormTuple(alloc: std.mem.Allocator, req: *RequestRequirements, name: []const u8, value: []const u8): void! {
    try req.form_urlencoded_tuple.append(alloc, try KeyValuePair.init(alloc, name, value));
}

pub fn addFormTupleNot(alloc: std.mem.Allocator, req: *RequestRequirements, name: []const u8, value: []const u8): void! {
    try req.form_urlencoded_tuple_not.append(alloc, try KeyValuePair.init(alloc, name, value));
}

pub fn addFormTupleExists(alloc: std.mem.Allocator, req: *RequestRequirements, name: []const u8): void! {
    try req.form_urlencoded_tuple_exists.append(alloc, try unsafe { alloc.dupe(u8, name) });
}

pub fn addFormTupleMissing(alloc: std.mem.Allocator, req: *RequestRequirements, name: []const u8): void! {
    try req.form_urlencoded_tuple_missing.append(alloc, try unsafe { alloc.dupe(u8, name) });
}

pub fn addFormTupleIncludes(alloc: std.mem.Allocator, req: *RequestRequirements, name: []const u8, value: []const u8): void! {
    try req.form_urlencoded_tuple_includes.append(alloc, try KeyValuePair.init(alloc, name, value));
}

pub fn addFormTupleExcludes(alloc: std.mem.Allocator, req: *RequestRequirements, name: []const u8, value: []const u8): void! {
    try req.form_urlencoded_tuple_excludes.append(alloc, try KeyValuePair.init(alloc, name, value));
}

pub fn addFormTuplePrefix(alloc: std.mem.Allocator, req: *RequestRequirements, name: []const u8, prefix: []const u8): void! {
    try req.form_urlencoded_tuple_prefix.append(alloc, try KeyValuePair.init(alloc, name, prefix));
}

pub fn addFormTupleSuffix(alloc: std.mem.Allocator, req: *RequestRequirements, name: []const u8, suffix: []const u8): void! {
    try req.form_urlencoded_tuple_suffix.append(alloc, try KeyValuePair.init(alloc, name, suffix));
}

pub fn addFormTuplePrefixNot(alloc: std.mem.Allocator, req: *RequestRequirements, name: []const u8, prefix: []const u8): void! {
    try req.form_urlencoded_tuple_prefix_not.append(alloc, try KeyValuePair.init(alloc, name, prefix));
}

pub fn addFormTupleSuffixNot(alloc: std.mem.Allocator, req: *RequestRequirements, name: []const u8, suffix: []const u8): void! {
    try req.form_urlencoded_tuple_suffix_not.append(alloc, try KeyValuePair.init(alloc, name, suffix));
}

pub fn addFormTupleMatches(alloc: std.mem.Allocator, req: *RequestRequirements, name_pat: []const u8, val_pat: []const u8): void! {
    try req.form_urlencoded_tuple_matches.append(alloc, try KeyValuePatternPair.init(alloc, name_pat, val_pat));
}

pub fn addFormTupleCount(alloc: std.mem.Allocator, req: *RequestRequirements, name_pat: []const u8, val_pat: []const u8, count: usize): void! {
    try req.form_urlencoded_tuple_count.append(alloc, try KeyValuePatternCountTriple.init(alloc, name_pat, val_pat, count));
}

// ============================================================================
// Scoped Fluent Sub-Builders (HeaderWhen, QueryParamWhen, CookieWhen, FormWhen)
// ============================================================================

pub struct HeaderWhen {
    alloc: std.mem.Allocator,
    req: *RequestRequirements,

    pub fn equals(*_, name: []const u8, value: []const u8): (*HeaderWhen)! {
        try addHeader(_.alloc, _.req, name, value);
        return _;
    }

    pub fn notEquals(*_, name: []const u8, value: []const u8): (*HeaderWhen)! {
        try addHeaderNot(_.alloc, _.req, name, value);
        return _;
    }

    pub fn exists(*_, name: []const u8): (*HeaderWhen)! {
        try addHeaderExists(_.alloc, _.req, name);
        return _;
    }

    pub fn missing(*_, name: []const u8): (*HeaderWhen)! {
        try addHeaderMissing(_.alloc, _.req, name);
        return _;
    }

    pub fn includes(*_, name: []const u8, sub: []const u8): (*HeaderWhen)! {
        try addHeaderIncludes(_.alloc, _.req, name, sub);
        return _;
    }

    pub fn excludes(*_, name: []const u8, sub: []const u8): (*HeaderWhen)! {
        try addHeaderExcludes(_.alloc, _.req, name, sub);
        return _;
    }

    pub fn prefix(*_, name: []const u8, pfx: []const u8): (*HeaderWhen)! {
        try addHeaderPrefix(_.alloc, _.req, name, pfx);
        return _;
    }

    pub fn suffix(*_, name: []const u8, sfx: []const u8): (*HeaderWhen)! {
        try addHeaderSuffix(_.alloc, _.req, name, sfx);
        return _;
    }

    pub fn prefixNot(*_, name: []const u8, pfx: []const u8): (*HeaderWhen)! {
        try addHeaderPrefixNot(_.alloc, _.req, name, pfx);
        return _;
    }

    pub fn suffixNot(*_, name: []const u8, sfx: []const u8): (*HeaderWhen)! {
        try addHeaderSuffixNot(_.alloc, _.req, name, sfx);
        return _;
    }

    pub fn matches(*_, name_pat: []const u8, val_pat: []const u8): (*HeaderWhen)! {
        try addHeaderMatches(_.alloc, _.req, name_pat, val_pat);
        return _;
    }

    pub fn count(*_, name_pat: []const u8, val_pat: []const u8, n: usize): (*HeaderWhen)! {
        try addHeaderCount(_.alloc, _.req, name_pat, val_pat, n);
        return _;
    }
}

pub struct QueryParamWhen {
    alloc: std.mem.Allocator,
    req: *RequestRequirements,

    pub fn equals(*_, name: []const u8, value: []const u8): (*QueryParamWhen)! {
        try addQueryParam(_.alloc, _.req, name, value);
        return _;
    }

    pub fn notEquals(*_, name: []const u8, value: []const u8): (*QueryParamWhen)! {
        try addQueryParamNot(_.alloc, _.req, name, value);
        return _;
    }

    pub fn exists(*_, name: []const u8): (*QueryParamWhen)! {
        try addQueryParamExists(_.alloc, _.req, name);
        return _;
    }

    pub fn missing(*_, name: []const u8): (*QueryParamWhen)! {
        try addQueryParamMissing(_.alloc, _.req, name);
        return _;
    }

    pub fn includes(*_, name: []const u8, sub: []const u8): (*QueryParamWhen)! {
        try addQueryParamIncludes(_.alloc, _.req, name, sub);
        return _;
    }

    pub fn excludes(*_, name: []const u8, sub: []const u8): (*QueryParamWhen)! {
        try addQueryParamExcludes(_.alloc, _.req, name, sub);
        return _;
    }

    pub fn prefix(*_, name: []const u8, pfx: []const u8): (*QueryParamWhen)! {
        try addQueryParamPrefix(_.alloc, _.req, name, pfx);
        return _;
    }

    pub fn suffix(*_, name: []const u8, sfx: []const u8): (*QueryParamWhen)! {
        try addQueryParamSuffix(_.alloc, _.req, name, sfx);
        return _;
    }

    pub fn matches(*_, name_pat: []const u8, val_pat: []const u8): (*QueryParamWhen)! {
        try addQueryParamMatches(_.alloc, _.req, name_pat, val_pat);
        return _;
    }

    pub fn count(*_, name_pat: []const u8, val_pat: []const u8, n: usize): (*QueryParamWhen)! {
        try addQueryParamCount(_.alloc, _.req, name_pat, val_pat, n);
        return _;
    }
}

pub struct CookieWhen {
    alloc: std.mem.Allocator,
    req: *RequestRequirements,

    pub fn equals(*_, name: []const u8, value: []const u8): (*CookieWhen)! {
        try addCookie(_.alloc, _.req, name, value);
        return _;
    }

    pub fn notEquals(*_, name: []const u8, value: []const u8): (*CookieWhen)! {
        try addCookieNot(_.alloc, _.req, name, value);
        return _;
    }

    pub fn exists(*_, name: []const u8): (*CookieWhen)! {
        try addCookieExists(_.alloc, _.req, name);
        return _;
    }

    pub fn missing(*_, name: []const u8): (*CookieWhen)! {
        try addCookieMissing(_.alloc, _.req, name);
        return _;
    }

    pub fn includes(*_, name: []const u8, sub: []const u8): (*CookieWhen)! {
        try addCookieIncludes(_.alloc, _.req, name, sub);
        return _;
    }

    pub fn excludes(*_, name: []const u8, sub: []const u8): (*CookieWhen)! {
        try addCookieExcludes(_.alloc, _.req, name, sub);
        return _;
    }

    pub fn matches(*_, name_pat: []const u8, val_pat: []const u8): (*CookieWhen)! {
        try addCookieMatches(_.alloc, _.req, name_pat, val_pat);
        return _;
    }

    pub fn count(*_, name_pat: []const u8, val_pat: []const u8, n: usize): (*CookieWhen)! {
        try addCookieCount(_.alloc, _.req, name_pat, val_pat, n);
        return _;
    }
}

pub struct FormWhen {
    alloc: std.mem.Allocator,
    req: *RequestRequirements,

    pub fn equals(*_, name: []const u8, value: []const u8): (*FormWhen)! {
        try addFormTuple(_.alloc, _.req, name, value);
        return _;
    }

    pub fn notEquals(*_, name: []const u8, value: []const u8): (*FormWhen)! {
        try addFormTupleNot(_.alloc, _.req, name, value);
        return _;
    }

    pub fn exists(*_, name: []const u8): (*FormWhen)! {
        try addFormTupleExists(_.alloc, _.req, name);
        return _;
    }

    pub fn missing(*_, name: []const u8): (*FormWhen)! {
        try addFormTupleMissing(_.alloc, _.req, name);
        return _;
    }

    pub fn includes(*_, name: []const u8, sub: []const u8): (*FormWhen)! {
        try addFormTupleIncludes(_.alloc, _.req, name, sub);
        return _;
    }

    pub fn excludes(*_, name: []const u8, sub: []const u8): (*FormWhen)! {
        try addFormTupleExcludes(_.alloc, _.req, name, sub);
        return _;
    }

    pub fn matches(*_, name_pat: []const u8, val_pat: []const u8): (*FormWhen)! {
        try addFormTupleMatches(_.alloc, _.req, name_pat, val_pat);
        return _;
    }

    pub fn count(*_, name_pat: []const u8, val_pat: []const u8, n: usize): (*FormWhen)! {
        try addFormTupleCount(_.alloc, _.req, name_pat, val_pat, n);
        return _;
    }
}
