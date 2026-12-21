// HTTP Headers: HeaderName, HeaderValue, HeaderValues, Headers multi-map, and all IANA constants.
// Ported 1:1 from crates.io/http-types@2.12.0 src/headers/*.rs.

import { eqIgnoreCase, toLowerByte } from "cap:ascii";
import { isValidToken, isValidHeaderValue } from "./parse_utils.cp";

const std = @import("std");

import { OwnedBytes } from "cap:col";

// ============================================================================
// Standard HTTP Header Name Constants (from src/headers/constants.rs)
// ============================================================================

pub const ACCEPT: []const u8 = "accept";
pub const ACCEPT_CH: []const u8 = "accept-ch";
pub const ACCEPT_CHARSET: []const u8 = "accept-charset";
pub const ACCEPT_ENCODING: []const u8 = "accept-encoding";
pub const ACCEPT_LANGUAGE: []const u8 = "accept-language";
pub const ACCEPT_PATCH: []const u8 = "accept-patch";
pub const ACCEPT_RANGES: []const u8 = "accept-ranges";
pub const ACCESS_CONTROL_ALLOW_CREDENTIALS: []const u8 = "access-control-allow-credentials";
pub const ACCESS_CONTROL_ALLOW_HEADERS: []const u8 = "access-control-allow-headers";
pub const ACCESS_CONTROL_ALLOW_METHODS: []const u8 = "access-control-allow-methods";
pub const ACCESS_CONTROL_ALLOW_ORIGIN: []const u8 = "access-control-allow-origin";
pub const ACCESS_CONTROL_EXPOSE_HEADERS: []const u8 = "access-control-expose-headers";
pub const ACCESS_CONTROL_MAX_AGE: []const u8 = "access-control-max-age";
pub const ACCESS_CONTROL_REQUEST_HEADERS: []const u8 = "access-control-request-headers";
pub const ACCESS_CONTROL_REQUEST_METHOD: []const u8 = "access-control-request-method";
pub const AGE: []const u8 = "age";
pub const ALLOW: []const u8 = "allow";
pub const ALT_SVC: []const u8 = "alt-svc";
pub const AUTHORIZATION: []const u8 = "authorization";
pub const CACHE_CONTROL: []const u8 = "cache-control";
pub const CLEAR_SITE_DATA: []const u8 = "clear-site-data";
pub const CONNECTION: []const u8 = "connection";
pub const CONTENT_DISPOSITION: []const u8 = "content-disposition";
pub const CONTENT_DPR: []const u8 = "content-dpr";
pub const CONTENT_ENCODING: []const u8 = "content-encoding";
pub const CONTENT_LANGUAGE: []const u8 = "content-language";
pub const CONTENT_LENGTH: []const u8 = "content-length";
pub const CONTENT_LOCATION: []const u8 = "content-location";
pub const CONTENT_RANGE: []const u8 = "content-range";
pub const CONTENT_SECURITY_POLICY: []const u8 = "content-security-policy";
pub const CONTENT_SECURITY_POLICY_REPORT_ONLY: []const u8 = "content-security-policy-report-only";
pub const CONTENT_TYPE: []const u8 = "content-type";
pub const COOKIE: []const u8 = "cookie";
pub const CROSS_ORIGIN_EMBEDDER_POLICY: []const u8 = "cross-origin-embedder-policy";
pub const CROSS_ORIGIN_OPENER_POLICY: []const u8 = "cross-origin-opener-policy";
pub const CROSS_ORIGIN_RESOURCE_POLICY: []const u8 = "cross-origin-resource-policy";
pub const DATE: []const u8 = "date";
pub const DEVICE_MEMORY: []const u8 = "device-memory";
pub const DIGEST: []const u8 = "digest";
pub const DNT: []const u8 = "dnt";
pub const DOWNLINK: []const u8 = "downlink";
pub const DPR: []const u8 = "dpr";
pub const EARLY_DATA: []const u8 = "early-data";
pub const ECT: []const u8 = "ect";
pub const ETAG: []const u8 = "etag";
pub const EXPECT: []const u8 = "expect";
pub const EXPECT_CT: []const u8 = "expect-ct";
pub const EXPIRES: []const u8 = "expires";
pub const FEATURE_POLICY: []const u8 = "feature-policy";
pub const FORWARDED: []const u8 = "forwarded";
pub const FROM_HEADER: []const u8 = "from";
pub const HOST: []const u8 = "host";
pub const IF_MATCH: []const u8 = "if-match";
pub const IF_MODIFIED_SINCE: []const u8 = "if-modified-since";
pub const IF_NONE_MATCH: []const u8 = "if-none-match";
pub const IF_RANGE: []const u8 = "if-range";
pub const IF_UNMODIFIED_SINCE: []const u8 = "if-unmodified-since";
pub const INDEX: []const u8 = "index";
pub const KEEP_ALIVE: []const u8 = "keep-alive";
pub const LARGE_ALLOCATION: []const u8 = "large-allocation";
pub const LAST_EVENT_ID: []const u8 = "last-event-id";
pub const LAST_MODIFIED: []const u8 = "last-modified";
pub const LINK: []const u8 = "link";
pub const LOCATION: []const u8 = "location";
pub const MAX_FORWARDS: []const u8 = "max-forwards";
pub const NEL: []const u8 = "nel";
pub const ORIGIN: []const u8 = "origin";
pub const PRAGMA: []const u8 = "pragma";
pub const PROXY_AUTHENTICATE: []const u8 = "proxy-authenticate";
pub const PROXY_AUTHORIZATION: []const u8 = "proxy-authorization";
pub const PUBLIC_KEY_PINS: []const u8 = "public-key-pins";
pub const PUBLIC_KEY_PINS_REPORT_ONLY: []const u8 = "public-key-pins-report-only";
pub const RANGE: []const u8 = "range";
pub const REFERER: []const u8 = "referer";
pub const REFERRER_POLICY: []const u8 = "referrer-policy";
pub const RETRY_AFTER: []const u8 = "retry-after";
pub const RTT: []const u8 = "rtt";
pub const SAVE_DATA: []const u8 = "save-data";
pub const SEC_FETCH_DEST: []const u8 = "sec-fetch-dest";
pub const SEC_FETCH_MODE: []const u8 = "sec-fetch-mode";
pub const SEC_FETCH_SITE: []const u8 = "sec-fetch-site";
pub const SEC_FETCH_USER: []const u8 = "sec-fetch-user";
pub const SEC_WEBSOCKET_ACCEPT: []const u8 = "sec-websocket-accept";
pub const SEC_WEBSOCKET_EXTENSIONS: []const u8 = "sec-websocket-extensions";
pub const SEC_WEBSOCKET_KEY: []const u8 = "sec-websocket-key";
pub const SEC_WEBSOCKET_PROTOCOL: []const u8 = "sec-websocket-protocol";
pub const SEC_WEBSOCKET_VERSION: []const u8 = "sec-websocket-version";
pub const SERVER: []const u8 = "server";
pub const SERVER_TIMING: []const u8 = "server-timing";
pub const SET_COOKIE: []const u8 = "set-cookie";
pub const SOURCE_MAP: []const u8 = "sourcemap";
pub const STRICT_TRANSPORT_SECURITY: []const u8 = "strict-transport-security";
pub const TE: []const u8 = "te";
pub const TIMING_ALLOW_ORIGIN: []const u8 = "timing-allow-origin";
pub const TK: []const u8 = "tk";
pub const TRACEPARENT: []const u8 = "traceparent";
pub const TRACESTATE: []const u8 = "tracestate";
pub const TRAILER: []const u8 = "trailer";
pub const TRANSFER_ENCODING: []const u8 = "transfer-encoding";
pub const UPGRADE: []const u8 = "upgrade";
pub const UPGRADE_INSECURE_REQUESTS: []const u8 = "upgrade-insecure-requests";
pub const USER_AGENT: []const u8 = "user-agent";
pub const VARY: []const u8 = "vary";
pub const VIA: []const u8 = "via";
pub const VIEWPORT_WIDTH: []const u8 = "viewport-width";
pub const WANT_DIGEST: []const u8 = "want-digest";
pub const WARNING: []const u8 = "warning";
pub const WIDTH: []const u8 = "width";
pub const WWW_AUTHENTICATE: []const u8 = "www-authenticate";
pub const X_CONTENT_TYPE_OPTIONS: []const u8 = "x-content-type-options";
pub const X_DNS_PREFETCH_CONTROL: []const u8 = "x-dns-prefetch-control";
pub const X_DOWNLOAD_OPTIONS: []const u8 = "x-download-options";
pub const X_FORWARDED_FOR: []const u8 = "x-forwarded-for";
pub const X_FORWARDED_HOST: []const u8 = "x-forwarded-host";
pub const X_FORWARDED_PROTO: []const u8 = "x-forwarded-proto";
pub const X_FRAME_OPTIONS: []const u8 = "x-frame-options";
pub const X_PERMITTED_CROSS_DOMAIN_POLICIES: []const u8 = "x-permitted-cross-domain-policies";
pub const X_POWERED_BY: []const u8 = "x-powered-by";
pub const X_REQUESTED_WITH: []const u8 = "x-requested-with";
pub const X_ROBOTS_TAG: []const u8 = "x-robots-tag";
pub const X_UA_COMPATIBLE: []const u8 = "x-ua-compatible";
pub const X_XSS_PROTECTION: []const u8 = "x-xss-protection";

// ============================================================================
// HeaderName
// ============================================================================

/// A validated, lowercase-normalized HTTP header name (`http_types::headers::HeaderName`).
pub struct HeaderName {
    pub data: []u8,
    pub owned: bool,
    pub allocator: std.mem.Allocator?,

    /// Create a validated, lowercase `HeaderName` by allocating a copy.
    /// Returns `null` if `raw` is not a valid RFC 7230 token.
    pub static fn fromStr(allocator: std.mem.Allocator, raw: []const u8): HeaderName? {
        if (!isValidToken(raw)) return null;
        let buf = unsafe { allocator.alloc(u8, raw.len) } catch return null;
        let i: usize = 0;
        while (i < raw.len) {
            buf[i] = toLowerByte(raw[i]);
            i += 1;
        }
        return HeaderName {
            data: buf,
            owned: true,
            allocator: allocator,
        };
    }

    /// Create a borrowed `HeaderName` from a known-valid lowercase static literal.
    pub static fn fromStatic(literal: []const u8): HeaderName {
        return HeaderName {
            data: unsafe { @constCast(literal) },
            owned: false,
            allocator: null,
        };
    }

    /// Free owned memory, if any.
    pub fn deinit(*_) {
        if (_.owned && _.allocator != null) {
            _.allocator.?.free(_.data);
            _.owned = false;
        }
    }

    /// Return the lowercase ASCII slice of this header name.
    pub fn asStr(): []const u8 {
        return _.data;
    }

    /// Case-insensitive comparison against another `HeaderName`.
    pub fn eql(other: HeaderName): bool {
        return eqIgnoreCase(_.data, other.data);
    }

    /// Case-insensitive comparison against a raw string slice.
    pub fn eqlStr(other: []const u8): bool {
        return eqIgnoreCase(_.data, other);
    }

    /// Clone this `HeaderName` with an owned allocation.
    pub fn clone(allocator: std.mem.Allocator): !HeaderName {
        const dup = try unsafe { allocator.dupe(u8, _.data) };
        return HeaderName {
            data: dup,
            owned: true,
            allocator: allocator,
        };
    }
}

// ============================================================================
// HeaderValue
// ============================================================================

/// A validated HTTP header value (`http_types::headers::HeaderValue`).
pub struct HeaderValue {
    pub data: []u8,
    pub owned: bool,
    pub allocator: std.mem.Allocator?,

    /// Create a validated, owned `HeaderValue` from `raw`.
    /// Returns `null` if `raw` contains invalid control characters (CR/LF/NUL/etc.).
    pub static fn fromStr(allocator: std.mem.Allocator, raw: []const u8): HeaderValue? {
        if (!isValidHeaderValue(raw)) return null;
        const dup = unsafe { allocator.dupe(u8, raw) } catch return null;
        return HeaderValue {
            data: dup,
            owned: true,
            allocator: allocator,
        };
    }

    /// Create a borrowed `HeaderValue` from a static string slice.
    pub static fn fromStatic(literal: []const u8): HeaderValue {
        return HeaderValue {
            data: unsafe { @constCast(literal) },
            owned: false,
            allocator: null,
        };
    }

    /// Free owned memory, if any.
    pub fn deinit(*_) {
        if (_.owned && _.allocator != null) {
            _.allocator.?.free(_.data);
            _.owned = false;
        }
    }

    /// Return the string slice of this header value.
    pub fn asStr(): []const u8 {
        return _.data;
    }

    /// Exact byte equality comparison.
    pub fn eql(other: HeaderValue): bool {
        return std.mem.eql(u8, _.data, other.data);
    }

    /// Exact byte equality comparison against a raw string slice.
    pub fn eqlStr(other: []const u8): bool {
        return std.mem.eql(u8, _.data, other);
    }

    /// Clone this `HeaderValue` with an owned allocation.
    pub fn clone(allocator: std.mem.Allocator): !HeaderValue {
        const dup = try unsafe { allocator.dupe(u8, _.data) };
        return HeaderValue {
            data: dup,
            owned: true,
            allocator: allocator,
        };
    }
}

// ============================================================================
// HeaderValues
// ============================================================================

/// A non-empty list of values associated with a single `HeaderName`
/// (`http_types::headers::HeaderValues`).
pub struct HeaderValues {
    pub items: std.ArrayList(HeaderValue),
    pub allocator: std.mem.Allocator,

    /// Create an empty `HeaderValues` list.
    pub static fn init(allocator: std.mem.Allocator): HeaderValues {
        return HeaderValues {
            items: std.ArrayList(HeaderValue).empty,
            allocator: allocator,
        };
    }

    /// Create a `HeaderValues` list containing a single initial value.
    pub static fn fromSingle(allocator: std.mem.Allocator, val: HeaderValue): !HeaderValues {
        let hv = HeaderValues.init(allocator);
        try hv.items.append(allocator, val);
        return hv;
    }

    /// Release all owned `HeaderValue`s and the backing list.
    pub fn deinit(*_) {
        let i: usize = 0;
        while (i < _.items.items.len) {
            _.items.items[i].deinit();
            i += 1;
        }
        _.items.deinit(_.allocator);
    }

    /// Append a `HeaderValue` to the list.
    pub fn append(*_, val: HeaderValue): !void {
        try _.items.append(_.allocator, val);
    }

    /// Return the first `HeaderValue`, or `null` if empty.
    pub fn first(): HeaderValue? {
        if (_.items.items.len == 0) return null;
        return _.items.items[0];
    }

    /// Return the last `HeaderValue` (matches `HeaderValues::last()`), or `null` if empty.
    pub fn last(): HeaderValue? {
        if (_.items.items.len == 0) return null;
        return _.items.items[_.items.items.len - 1];
    }

    /// Return the string slice of the last value, or `""` if empty.
    pub fn asStr(): []const u8 {
        if (_.items.items.len == 0) return "";
        return _.items.items[_.items.items.len - 1].asStr();
    }

    /// Return the number of stored values.
    pub fn len(): usize {
        return _.items.items.len;
    }

    /// Returns `true` if there are no stored values.
    pub fn isEmpty(): bool {
        return _.items.items.len == 0;
    }

    /// Get the `idx`-th value.
    pub fn get(idx: usize): HeaderValue? {
        if (idx >= _.items.items.len) return null;
        return _.items.items[idx];
    }

    /// Join all values with `", "` into an allocated slice.
    pub fn joinComma(allocator: std.mem.Allocator): ![]u8 {
        let out = OwnedBytes.init(allocator);
        let i: usize = 0;
        while (i < _.items.items.len) {
            if (i > 0) try out.appendSlice(", ");
            try out.appendSlice(_.items.items[i].asStr());
            i += 1;
        }
        return out.toOwnedSlice();
    }

    /// Deep-clone this `HeaderValues` list.
    pub fn clone(allocator: std.mem.Allocator): !HeaderValues {
        let out = HeaderValues.init(allocator);
        errdefer out.deinit();
        let i: usize = 0;
        while (i < _.items.items.len) {
            const c = try _.items.items[i].clone(allocator);
            try out.append(c);
            i += 1;
        }
        return out;
    }
}

// ============================================================================
// Headers Multi-Map
// ============================================================================

/// A single `(HeaderName, HeaderValues)` entry inside `Headers`.
pub struct HeaderEntry {
    pub name: HeaderName,
    pub values: HeaderValues,
}

/// Case-insensitive HTTP header multi-map (`http_types::Headers`).
pub struct Headers {
    pub entries: std.ArrayList(HeaderEntry),
    pub allocator: std.mem.Allocator,

    /// Create an empty `Headers` map.
    pub static fn init(allocator: std.mem.Allocator): Headers {
        return Headers {
            entries: std.ArrayList(HeaderEntry).empty,
            allocator: allocator,
        };
    }

    /// Release all owned header names, values, and internal storage.
    pub fn deinit(*_) {
        let i: usize = 0;
        while (i < _.entries.items.len) {
            _.entries.items[i].name.deinit();
            _.entries.items[i].values.deinit();
            i += 1;
        }
        _.entries.deinit(_.allocator);
    }

    /// Find the index of a header name (case-insensitive), or `null`.
    fn findIndex(name: []const u8): usize? {
        let i: usize = 0;
        while (i < _.entries.items.len) {
            if (_.entries.items[i].name.eqlStr(name)) {
                return i;
            }
            i += 1;
        }
        return null;
    }

    /// Insert a header `(name, value)`, replacing any existing values for `name`.
    /// Returns `false` if `name` or `value` is invalid.
    pub fn insert(*_, name: []const u8, value: []const u8): !bool {
        const hn = HeaderName.fromStr(_.allocator, name) orelse return false;
        const hv = HeaderValue.fromStr(_.allocator, value) orelse {
            let tmp_hn = hn;
            tmp_hn.deinit();
            return false;
        };
        const idx = _.findIndex(name);
        if (idx != null) {
            let tmp_hn = hn;
            tmp_hn.deinit();
            _.entries.items[idx.?].values.deinit();
            _.entries.items[idx.?].values = try HeaderValues.fromSingle(_.allocator, hv);
            return true;
        }
        const vals = try HeaderValues.fromSingle(_.allocator, hv);
        try _.entries.append(_.allocator, HeaderEntry {
            name: hn,
            values: vals,
        });
        return true;
    }

    /// Append a value to `name` without removing existing values for `name`.
    /// Returns `false` if `name` or `value` is invalid.
    pub fn append(*_, name: []const u8, value: []const u8): !bool {
        const hv = HeaderValue.fromStr(_.allocator, value) orelse return false;
        const idx = _.findIndex(name);
        if (idx != null) {
            try _.entries.items[idx.?].values.append(hv);
            return true;
        }
        const hn = HeaderName.fromStr(_.allocator, name) orelse {
            let tmp_hv = hv;
            tmp_hv.deinit();
            return false;
        };
        const vals = try HeaderValues.fromSingle(_.allocator, hv);
        try _.entries.append(_.allocator, HeaderEntry {
            name: hn,
            values: vals,
        });
        return true;
    }

    /// Get a pointer to the `HeaderValues` for `name` (case-insensitive), or `null`.
    pub fn get(*_, name: []const u8): (*const HeaderValues)? {
        const idx = _.findIndex(name);
        if (idx == null) return null;
        return &_.entries.items[idx.?].values;
    }

    /// Get a mutable pointer to the `HeaderValues` for `name` (case-insensitive), or `null`.
    pub fn getMut(*_, name: []const u8): (*HeaderValues)? {
        const idx = _.findIndex(name);
        if (idx == null) return null;
        return &_.entries.items[idx.?].values;
    }

    /// Get the last (canonical) string value for `name`, or `null` if absent.
    pub fn getStr(name: []const u8): ([]const u8)? {
        const idx = _.findIndex(name);
        if (idx == null) return null;
        const v = _.entries.items[idx.?].values.last();
        if (v == null) return null;
        return v.?.asStr();
    }

    /// Get the first string value for `name`, or `null` if absent.
    pub fn getFirstStr(name: []const u8): ([]const u8)? {
        const idx = _.findIndex(name);
        if (idx == null) return null;
        const v = _.entries.items[idx.?].values.first();
        if (v == null) return null;
        return v.?.asStr();
    }

    /// Remove all values for `name` (case-insensitive). Returns `true` if a header was removed.
    pub fn remove(*_, name: []const u8): bool {
        const idx = _.findIndex(name);
        if (idx == null) return false;
        let entry = _.entries.orderedRemove(idx.?);
        entry.name.deinit();
        entry.values.deinit();
        return true;
    }

    /// Check whether `name` is present (case-insensitive).
    pub fn contains(name: []const u8): bool {
        return _.findIndex(name) != null;
    }

    /// Return the number of distinct header names.
    pub fn len(): usize {
        return _.entries.items.len;
    }

    /// Returns `true` if no headers are stored.
    pub fn isEmpty(): bool {
        return _.entries.items.len == 0;
    }

    /// Remove all headers.
    pub fn clear(*_) {
        let i: usize = 0;
        while (i < _.entries.items.len) {
            _.entries.items[i].name.deinit();
            _.entries.items[i].values.deinit();
            i += 1;
        }
        _.entries.clearRetainingCapacity();
    }

    /// Deep-clone all headers into a new `Headers` instance.
    pub fn clone(allocator: std.mem.Allocator): !Headers {
        let out = Headers.init(allocator);
        errdefer out.deinit();
        let i: usize = 0;
        while (i < _.entries.items.len) {
            const hn = try _.entries.items[i].name.clone(allocator);
            const hv = try _.entries.items[i].values.clone(allocator);
            try out.entries.append(allocator, HeaderEntry {
                name: hn,
                values: hv,
            });
            i += 1;
        }
        return out;
    }

    /// Format all headers in HTTP/1.1 wire format (`"name: value\r\n"`) into `out`.
    pub fn writeHttp1(allocator: std.mem.Allocator, out: *std.ArrayList(u8)): !void {
        let i: usize = 0;
        while (i < _.entries.items.len) {
            const entry = _.entries.items[i];
            let j: usize = 0;
            while (j < entry.values.items.items.len) {
                try out.appendSlice(allocator, entry.name.asStr());
                try out.appendSlice(allocator, ": ");
                try out.appendSlice(allocator, entry.values.items.items[j].asStr());
                try out.appendSlice(allocator, "\r\n");
                j += 1;
            }
            i += 1;
        }
    }
}
