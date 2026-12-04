// Source: crates.io/url (https://github.com/servo/rust-url)
// High-level `Url` operations, `ParseOptions`, `UrlQuery`, `QueryPairsIter`,
// file-path conversion (`from_file_path`, `from_directory_path`, `to_file_path`),
// and invariant verification (`check_invariants`).
// 1:1 parity with `url-2.5.8/src/lib.rs` (lines 252-3231).

import { isAlpha, isDigit, isHexDigit, toLowerByte } from "cap:ascii";
import { bytesEq } from "cap:bin";
import {
    Host,
    HostInternal,
    HostKind,
    IpAddr,
    Ipv4Addr,
    Ipv6Addr,
    parseHostCow,
    parseOpaqueHostCow,
} from "./host.cp";
import {
    ParseError,
    SyntaxViolation,
    ViolationCollector,
    SchemeType,
    schemeTypeIsSpecial,
    schemeTypeIsFile,
    schemeTypeFrom,
    default_port,
    Context,
    Input,
    EncodeSetKind,
    shouldPercentEncode,
    hexDigitUpper,
    percentDecodeBytes,
    is_windows_drive_letter,
    is_normalized_windows_drive_letter,
    starts_with_windows_drive_letter,
    to_u32,
    FEATURE_SERDE,
} from "./parser_types.cp";
import {
    Url,
    UrlBuf,
    UrlParseResult,
    Parser,
    matches_host_none,
} from "./parser.cp";
import { Position, url_position_index, url_slice_range } from "./slicing.cp";
import { Origin, url_origin } from "./origin.cp";
import { PathSegmentsIter, PathSegmentsMut } from "./path_segments.cp";

// ============================================================================
// ParseOptions (`url-2.5.8/src/lib.rs:252-316`)
// ============================================================================

/// Full configuration for the URL parser (`url::ParseOptions` parity).
@[Copy, Clone, Debug]
pub struct ParseOptions {
    pub has_base_url: bool,
    pub base_url: Url,
    pub violation_collector: *ViolationCollector?,

    /// Creates default `ParseOptions` with no base URL and no violation callback.
    pub static fn defaultOptions(): ParseOptions {
        return ParseOptions {
            has_base_url: false,
            base_url: Url.emptyRecord(),
            violation_collector: null,
        };
    }

    /// Sets or clears the base URL used for resolving relative references.
    ///
    /// Mirrors `ParseOptions::base_url` (`url-2.5.8/src/lib.rs:266-269`).
    pub fn with_base_url(new_base: Url?): ParseOptions {
        if (b := new_base) {
            return ParseOptions {
                has_base_url: true,
                base_url: b,
                violation_collector: _.violation_collector,
            };
        }
        return ParseOptions {
            has_base_url: false,
            base_url: Url.emptyRecord(),
            violation_collector: _.violation_collector,
        };
    }

    /// Attaches a `ViolationCollector` to record non-fatal `SyntaxViolation` events.
    ///
    /// Mirrors `ParseOptions::syntax_violation_callback` (`url-2.5.8/src/lib.rs:300-303`).
    pub fn with_violation_collector(col: *ViolationCollector?): ParseOptions {
        return ParseOptions {
            has_base_url: _.has_base_url,
            base_url: _.base_url,
            violation_collector: col,
        };
    }

    /// Parses a URL string using the configured options.
    ///
    /// Mirrors `ParseOptions::parse` (`url-2.5.8/src/lib.rs:306-315`).
    pub fn parse(input: []const u8): UrlParseResult {
        let base_opt: Url? = null;
        if (_.has_base_url) {
            base_opt = _.base_url;
        }
        let parser = Parser.new(base_opt, _.violation_collector);
        return parser.parse_url(input);
    }
}

/// Returns default `ParseOptions` (`Url::options()` parity).
pub fn url_options(): ParseOptions {
    return ParseOptions.defaultOptions();
}

/// Parses an absolute URL from a string (`Url::parse` parity).
pub fn url_parse(input: []const u8): UrlParseResult {
    return ParseOptions.defaultOptions().parse(input);
}

/// A key-value query parameter pair for `url_parse_with_params` and `QueryPairsIter`.
@[Copy, Clone, Debug]
pub struct QueryParam {
    pub key: []const u8,
    pub value: []const u8,

    pub static fn new(key: []const u8, value: []const u8): QueryParam {
        return QueryParam { key: key, value: value };
    }
}

/// Parses an absolute URL and appends `params` as `application/x-www-form-urlencoded` query pairs.
///
/// Mirrors `Url::parse_with_params` (`url-2.5.8/src/lib.rs:371-386`).
pub fn url_parse_with_params(input: []const u8, params: []const QueryParam): UrlParseResult {
    let res = url_parse(input);
    if (!res.ok) {
        return res;
    }
    let u = res.url;
    let qm = url_query_pairs_mut(&u);
    let i: usize = 0;
    while (i < params.len) {
        qm.append_pair(params[i].key, params[i].value);
        i = i + 1;
    }
    qm.finish();
    return UrlParseResult.success(u);
}

/// Parses `input` as a URL with `base` as the base URL (`Url::join` parity).
///
/// Mirrors `Url::join` (`url-2.5.8/src/lib.rs:471-473`).
pub fn url_join(base: *const Url, input: []const u8): UrlParseResult {
    return ParseOptions.defaultOptions().with_base_url(base.*).parse(input);
}

// ============================================================================
// Migrated Rust `macro_rules! assert!` & `macro_rules! assert_eq!` (`lib.rs:688-712`)
// ============================================================================

/// Result of `url_check_invariants` carrying pass/fail status and diagnostic message.
@[Copy, Clone, Debug]
pub struct InvariantCheckResult {
    pub ok: bool,
    pub message: []const u8,

    pub static fn pass(): InvariantCheckResult {
        return InvariantCheckResult { ok: true, message: "" };
    }

    pub static fn fail(msg: []const u8): InvariantCheckResult {
        return InvariantCheckResult { ok: false, message: msg };
    }
}

/// Ported from Rust `macro_rules! assert!` inside `Url::check_invariants` (`url-2.5.8/src/lib.rs:688-698`).
pub fn checkInvariantAssert(cond: bool, msg: []const u8): InvariantCheckResult {
    if (!cond) {
        return InvariantCheckResult.fail(msg);
    }
    return InvariantCheckResult.pass();
}

/// Ported from Rust `macro_rules! assert_eq!` inside `Url::check_invariants` (`url-2.5.8/src/lib.rs:700-712`).
pub fn checkInvariantAssertEqU8(a: u8, b: u8, msg: []const u8): InvariantCheckResult {
    if (a != b) {
        return InvariantCheckResult.fail(msg);
    }
    return InvariantCheckResult.pass();
}

/// Ported from Rust `macro_rules! assert_eq!` (u32 specialization) inside `Url::check_invariants`.
pub fn checkInvariantAssertEqU32(a: u32, b: u32, msg: []const u8): InvariantCheckResult {
    if (a != b) {
        return InvariantCheckResult.fail(msg);
    }
    return InvariantCheckResult.pass();
}

/// Verifies all internal structural invariants of a parsed `Url`.
///
/// Mirrors `Url::check_invariants` (`url-2.5.8/src/lib.rs:687-880`).
pub fn url_check_invariants(url: *const Url): InvariantCheckResult {
    let r = checkInvariantAssert(url.*.scheme_end >= 1, "scheme_end >= 1");
    if (!r.ok) { return r; }

    r = checkInvariantAssert(isAlpha(url.*.byte_at(0)), "scheme starts with ASCII alpha");
    if (!r.ok) { return r; }

    let i: u32 = 1;
    while (i < url.*.scheme_end) {
        const c = url.*.byte_at(i);
        const valid = isAlpha(c) || isDigit(c) || c == 0x2B || c == 0x2D || c == 0x2E;
        r = checkInvariantAssert(valid, "scheme contains only valid scheme chars");
        if (!r.ok) { return r; }
        i = i + 1;
    }

    r = checkInvariantAssertEqU8(url.*.byte_at(url.*.scheme_end), 0x3A, "byte at scheme_end == ':'");
    if (!r.ok) { return r; }

    if (url.*.hasAuthorityFlag()) {
        if ((url.*.username_end as usize) != url.*.serialization.len) {
            const b = url.*.byte_at(url.*.username_end);
            if (b == 0x3A) {
                r = checkInvariantAssert(url.*.host_start >= url.*.username_end + 2, "host_start >= username_end + 2");
                if (!r.ok) { return r; }
                r = checkInvariantAssertEqU8(url.*.byte_at(url.*.host_start - 1), 0x40, "byte before host_start == '@'");
                if (!r.ok) { return r; }
            } else if (b == 0x40) {
                r = checkInvariantAssertEqU32(url.*.host_start, url.*.username_end + 1, "host_start == username_end + 1");
                if (!r.ok) { return r; }
            }
        }
        r = checkInvariantAssert(url.*.host_end >= url.*.host_start, "host_end >= host_start");
        if (!r.ok) { return r; }
        r = checkInvariantAssert(url.*.path_start >= url.*.host_end, "path_start >= host_end");
        if (!r.ok) { return r; }
    } else {
        r = checkInvariantAssertEqU32(url.*.username_end, url.*.scheme_end + 1, "username_end == scheme_end + 1");
        if (!r.ok) { return r; }
        r = checkInvariantAssertEqU32(url.*.host_start, url.*.username_end, "host_start == username_end");
        if (!r.ok) { return r; }
        r = checkInvariantAssertEqU32(url.*.host_end, url.*.host_start, "host_end == host_start");
        if (!r.ok) { return r; }
        r = checkInvariantAssertEqU32(url.*.path_start, url.*.host_end, "path_start == host_end");
        if (!r.ok) { return r; }
    }

    if (q := url.*.query_start) {
        r = checkInvariantAssertEqU8(url.*.byte_at(q), 0x3F, "byte at query_start == '?'");
        if (!r.ok) { return r; }
        r = checkInvariantAssert(q >= url.*.path_start, "query_start >= path_start");
        if (!r.ok) { return r; }
    }

    if (f := url.*.fragment_start) {
        r = checkInvariantAssertEqU8(url.*.byte_at(f), 0x23, "byte at fragment_start == '#'");
        if (!r.ok) { return r; }
        if (q := url.*.query_start) {
            r = checkInvariantAssert(f > q, "fragment_start > query_start");
            if (!r.ok) { return r; }
        } else {
            r = checkInvariantAssert(f >= url.*.path_start, "fragment_start >= path_start");
            if (!r.ok) { return r; }
        }
    }

    return InvariantCheckResult.pass();
}

// ============================================================================
// Url Getters (`url-2.5.8/src/lib.rs:653-1550`)
// ============================================================================

/// Returns the full serialized URL string (`Url::as_str`).
pub fn url_as_str(url: *const Url): []const u8 {
    return url.*.serialization.asStr();
}

/// Returns the `Origin` of `url` (`Url::origin`).
pub fn url_get_origin(url: *const Url): Origin {
    return url_origin(url);
}

/// Returns the scheme of this URL, lower-cased (`Url::scheme`).
pub fn url_scheme(url: *const Url): []const u8 {
    return url.*.schemeStr();
}

/// Returns `true` if the URL has a WHATWG special scheme (`Url::is_special`).
pub fn url_is_special(url: *const Url): bool {
    return schemeTypeIsSpecial(schemeTypeFrom(url.*.schemeStr()));
}

/// Returns `true` if the URL has an authority (`//`) (`Url::has_authority`).
pub fn url_has_authority(url: *const Url): bool {
    return url.*.hasAuthorityFlag();
}

/// Returns the authority component (`[userinfo@]host[:port]`) or `""` (`Url::authority`).
pub fn url_authority(url: *const Url): []const u8 {
    return url_slice_range(url, Position.BeforeUsername, Position.AfterPort);
}

/// Returns `true` if the URL is a cannot-be-a-base URL (`Url::cannot_be_a_base`).
pub fn url_cannot_be_a_base(url: *const Url): bool {
    return url.*.cannotBeABaseFlag();
}

/// Returns the percent-encoded username, or `""` if none (`Url::username`).
pub fn url_username(url: *const Url): []const u8 {
    return url_slice_range(url, Position.BeforeUsername, Position.AfterUsername);
}

/// Returns the percent-encoded password, or `null` if none (`Url::password`).
pub fn url_password(url: *const Url): ([]const u8)? {
    if (url.*.hasAuthorityFlag() && url.*.byte_at(url.*.username_end) == 0x3A) {
        return url_slice_range(url, Position.BeforePassword, Position.AfterPassword);
    }
    return null;
}

/// Returns `true` if the URL has a parsed host (`Url::has_host`).
pub fn url_has_host(url: *const Url): bool {
    return !matches_host_none(url.*.host);
}

/// Returns the string representation of the host, or `null` if none (`Url::host_str`).
pub fn url_host_str(url: *const Url): ([]const u8)? {
    if (url_has_host(url)) {
        return url.*.sliceU32(url.*.host_start, url.*.host_end);
    }
    return null;
}

/// Returns the parsed `Host` (Domain / Ipv4 / Ipv6), or `null` if none (`Url::host`).
pub fn url_host(url: *const Url): Host? {
    return match (url.*.host) {
        HostInternal.None => null,
        HostInternal.Domain => Host.domain(url.*.sliceU32(url.*.host_start, url.*.host_end)),
        HostInternal.Ipv4(addr) => Host.fromIpv4(addr),
        HostInternal.Ipv6(addr) => Host.fromIpv6(addr),
    };
}

/// Returns the domain string if the host is a domain name, else `null` (`Url::domain`).
pub fn url_domain(url: *const Url): ([]const u8)? {
    return match (url.*.host) {
        HostInternal.Domain => url.*.sliceU32(url.*.host_start, url.*.host_end),
        _ => null,
    };
}

/// Returns the explicit non-default port number, or `null` (`Url::port`).
pub fn url_port(url: *const Url): u16? {
    return url.*.port;
}

/// Returns the explicit port number, or the scheme's known default port, or `null`
/// (`Url::port_or_known_default`).
pub fn url_port_or_known_default(url: *const Url): u16? {
    if (p := url.*.port) {
        return p;
    }
    return default_port(url.*.schemeStr());
}

/// Returns the path component (`Url::path`).
pub fn url_path(url: *const Url): []const u8 {
    return url_slice_range(url, Position.BeforePath, Position.AfterPath);
}

/// Returns a `PathSegmentsIter` over `/`-separated segments if not cannot-be-a-base
/// (`Url::path_segments`).
pub fn url_path_segments(url: *const Url): PathSegmentsIter? {
    if (url.*.cannotBeABaseFlag()) {
        return null;
    }
    return PathSegmentsIter.new(url_path(url));
}

/// Returns the query string without leading `?`, or `null` (`Url::query`).
pub fn url_query(url: *const Url): ([]const u8)? {
    if (q := url.*.query_start) {
        const end_idx = if (f := url.*.fragment_start) { f as usize } else { url.*.serialization.len };
        return url.*.serialization.sliceRange((q as usize) + 1, end_idx);
    }
    return null;
}

/// Returns the fragment identifier without leading `#`, or `null` (`Url::fragment`).
pub fn url_fragment(url: *const Url): ([]const u8)? {
    if (f := url.*.fragment_start) {
        return url.*.serialization.sliceRange((f as usize) + 1, url.*.serialization.len);
    }
    return null;
}

// ============================================================================
// Relative URL Calculation (`Url::make_relative`, `lib.rs:516-624`)
// ============================================================================

/// Computes a relative URL reference that resolves from `base` to `target` when joined.
///
/// Writes the relative reference into `out` and returns bytes written, or `null` if
/// `base` and `target` cannot be expressed relatively (different scheme, authority, or
/// cannot-be-a-base).
///
/// Mirrors `Url::make_relative` (`url-2.5.8/src/lib.rs:516-624`).
pub fn url_make_relative(base: *const Url, target: *const Url, out: []u8): usize? {
    if (base.*.cannotBeABaseFlag()) {
        return null;
    }
    if (!bytesEq(base.*.schemeStr(), target.*.schemeStr())) {
        return null;
    }
    if (!bytesEq(url_authority(base), url_authority(target))) {
        return null;
    }

    let pos: usize = 0;
    const base_path = url_path(base);
    const target_path = url_path(target);

    if (bytesEq(base_path, target_path)) {
        const bq = url_query(base);
        const tq = url_query(target);
        let same_query = false;
        if (bqs := bq) {
            if (tqs := tq) {
                same_query = bytesEq(bqs, tqs);
            }
        } else if (tq == null) {
            same_query = true;
        }
        if (same_query) {
            if (tf := url_fragment(target)) {
                if (pos < out.len) { out[pos] = 0x23; pos = pos + 1; }
                const n = if (pos + tf.len <= out.len) { tf.len } else { out.len - pos };
                if (n > 0) { @memcpy(out[pos..(pos + n)], tf[0..n]); pos = pos + n; }
            }
            return pos;
        }
    }

    // Compute common directory prefix
    let common_slash: usize = 0;
    let i: usize = 0;
    const min_len = if (base_path.len < target_path.len) { base_path.len } else { target_path.len };
    while (i < min_len && base_path[i] == target_path[i]) {
        if (base_path[i] == 0x2F) {
            common_slash = i;
        }
        i = i + 1;
    }

    // Count remaining `/` in base_path after common_slash
    let up_count: usize = 0;
    let bi = common_slash + 1;
    while (bi < base_path.len) {
        if (base_path[bi] == 0x2F) {
            up_count = up_count + 1;
        }
        bi = bi + 1;
    }

    let u: usize = 0;
    while (u < up_count) {
        if (pos + 3 <= out.len) {
            out[pos] = 0x2E;
            out[pos + 1] = 0x2E;
            out[pos + 2] = 0x2F;
            pos = pos + 3;
        }
        u = u + 1;
    }

    const rem_target = if (common_slash + 1 <= target_path.len) {
        target_path[(common_slash + 1)..target_path.len]
    } else {
        target_path[0..0]
    };
    if (rem_target.len > 0 && pos + rem_target.len <= out.len) {
        @memcpy(out[pos..(pos + rem_target.len)], rem_target);
        pos = pos + rem_target.len;
    } else if (up_count == 0 && pos + 2 <= out.len) {
        out[pos] = 0x2E;
        out[pos + 1] = 0x2F;
        pos = pos + 2;
    }

    if (tq := url_query(target)) {
        if (pos < out.len) { out[pos] = 0x3F; pos = pos + 1; }
        const n = if (pos + tq.len <= out.len) { tq.len } else { out.len - pos };
        if (n > 0) { @memcpy(out[pos..(pos + n)], tq[0..n]); pos = pos + n; }
    }
    if (tf := url_fragment(target)) {
        if (pos < out.len) { out[pos] = 0x23; pos = pos + 1; }
        const n = if (pos + tf.len <= out.len) { tf.len } else { out.len - pos };
        if (n > 0) { @memcpy(out[pos..(pos + n)], tf[0..n]); pos = pos + n; }
    }

    return pos;
}

// ============================================================================
// UrlQuery & QueryPairsIter (`url-2.5.8/src/lib.rs:1509-1719, 3196-3231`)
// ============================================================================

/// Percent-decodes an `application/x-www-form-urlencoded` component (`+` -> space, `%XX`).
pub fn formUrlDecode(input: []const u8, out: []u8): usize {
    let tmp: [512]u8 = undefined;
    const n = if (input.len <= 512) { input.len } else { 512 };
    let i: usize = 0;
    while (i < n) {
        tmp[i] = if (input[i] == 0x2B) { 0x20 } else { input[i] };
        i = i + 1;
    }
    return percentDecodeBytes(tmp[0..n], out);
}

/// Appends `s` encoded per `application/x-www-form-urlencoded` (` ` -> `+`).
pub fn formUrlEncodeAppend(buf: *UrlBuf, s: []const u8) {
    let i: usize = 0;
    while (i < s.len) {
        const b = s[i];
        if (b == 0x20) {
            * = buf.*.pushByte(0x2B); // '+'
        } else if (isAlpha(b) || isDigit(b) || b == 0x2A || b == 0x2D || b == 0x2E || b == 0x5F) {
            * = buf.*.pushByte(b);
        } else {
            * = buf.*.pushByte(0x25);
            * = buf.*.pushByte(hexDigitUpper((b >> 4) & 0x0F));
            * = buf.*.pushByte(hexDigitUpper(b & 0x0F));
        }
        i = i + 1;
    }
}

/// Read-only iterator over `&`-delimited `key=value` query pairs (`Url::query_pairs` parity).
@[Copy, Clone, Debug]
pub struct QueryPairsIter {
    pub data: []const u8,
    pub pos: usize,

    pub static fn new(query: []const u8): QueryPairsIter {
        return QueryPairsIter { data: query, pos: 0 };
    }

    /// Returns the next raw `(key, value)` slice pair, or `null` when exhausted.
    pub fn nextRaw(*_): QueryParam? {
        while (_.pos < _.data.len) {
            const start = _.pos;
            let amp = start;
            while (amp < _.data.len && _.data[amp] != 0x26) {
                amp = amp + 1;
            }
            _.pos = if (amp < _.data.len) { amp + 1 } else { _.data.len };
            if (amp == start) {
                continue;
            }
            const pair = _.data[start..amp];
            let eq: usize = 0;
            while (eq < pair.len && pair[eq] != 0x3D) {
                eq = eq + 1;
            }
            if (eq < pair.len) {
                return QueryParam.new(pair[0..eq], pair[(eq + 1)..pair.len]);
            }
            return QueryParam.new(pair, pair[pair.len..pair.len]);
        }
        return null;
    }
}

/// Returns a `QueryPairsIter` over `url`'s query string (`Url::query_pairs`).
pub fn url_query_pairs(url: *const Url): QueryPairsIter {
    if (q := url_query(url)) {
        return QueryPairsIter.new(q);
    }
    return QueryPairsIter.new("");
}

/// Mutable query-pair builder for a `Url` (`url::UrlQuery` + `form_urlencoded::Serializer` parity).
///
/// Mirrors `UrlQuery<'a>` (`url-2.5.8/src/lib.rs:3196-3231`).
@[Copy, Clone, Debug]
pub struct UrlQuery {
    pub url: *Url,
    pub fragment: UrlBuf,
    pub has_fragment: bool,
    pub finished: bool,

    /// Appends a `key=value` pair encoded per `application/x-www-form-urlencoded`.
    pub fn append_pair(*_, key: []const u8, value: []const u8) {
        _.ensureQueryPrefix();
        if (_.needsAmpersand()) {
            * = _.url.*.serialization.pushByte(0x26);
        }
        formUrlEncodeAppend(&_.url.*.serialization, key);
        * = _.url.*.serialization.pushByte(0x3D);
        formUrlEncodeAppend(&_.url.*.serialization, value);
    }

    /// Appends a key-only query entry (`key`).
    pub fn append_key_only(*_, key: []const u8) {
        _.ensureQueryPrefix();
        if (_.needsAmpersand()) {
            * = _.url.*.serialization.pushByte(0x26);
        }
        formUrlEncodeAppend(&_.url.*.serialization, key);
    }

    /// Clears all existing query parameters.
    pub fn clear(*_) {
        if (q := _.url.*.query_start) {
            _.url.*.serialization.truncate(q as usize);
            _.url.*.query_start = null;
        }
    }

    /// Appends a slice of `QueryParam` pairs.
    pub fn extend_pairs(*_, pairs: []const QueryParam) {
        let i: usize = 0;
        while (i < pairs.len) {
            _.append_pair(pairs[i].key, pairs[i].value);
            i = i + 1;
        }
    }

    /// Finalizes the query mutation and restores any saved `#fragment` (`Drop for UrlQuery`).
    pub fn finish(*_) {
        if (_.finished) {
            return;
        }
        _.finished = true;
        if (_.has_fragment) {
            _.url.*.fragment_start = _.url.*.serialization.len as u32;
            * = _.url.*.serialization.pushStr(_.fragment.asStr());
        }
    }

    fn ensureQueryPrefix(*_) {
        if (_.url.*.query_start == null) {
            _.url.*.query_start = _.url.*.serialization.len as u32;
            * = _.url.*.serialization.pushByte(0x3F);
        }
    }

    fn needsAmpersand(): bool {
        if (q := _.url.*.query_start) {
            return _.url.*.serialization.len > (q as usize) + 1;
        }
        return false;
    }
}

/// Opens a mutable `UrlQuery` serializer on `url` (`Url::query_pairs_mut`).
pub fn url_query_pairs_mut(url: *Url): UrlQuery {
    let frag = UrlBuf.new();
    let has_frag = false;
    if (f := url.*.fragment_start) {
        * = frag.pushStr(url.*.serialization.sliceRange(f as usize, url.*.serialization.len));
        url.*.serialization.truncate(f as usize);
        url.*.fragment_start = null;
        has_frag = true;
    }
    return UrlQuery {
        url: url,
        fragment: frag,
        has_fragment: has_frag,
        finished: false,
    };
}

// ============================================================================
// Url Setters (`url-2.5.8/src/lib.rs:1582-2550`)
// ============================================================================

/// Sets or clears the `#fragment` component (`Url::set_fragment`).
pub fn url_set_fragment(url: *Url, fragment: ([]const u8)?) {
    if (f := url.*.fragment_start) {
        url.*.serialization.truncate(f as usize);
        url.*.fragment_start = null;
    }
    if (frag_str := fragment) {
        url.*.fragment_start = url.*.serialization.len as u32;
        * = url.*.serialization.pushByte(0x23);
        let parser = Parser.for_setter(url.*.serialization);
        parser.parse_fragment(Input.new_no_trim(frag_str));
        url.*.serialization = parser.serialization;
    }
}

/// Sets or clears the `?query` component (`Url::set_query`).
pub fn url_set_query(url: *Url, query: ([]const u8)?) {
    let saved_frag = UrlBuf.new();
    let has_frag = false;
    if (f := url.*.fragment_start) {
        * = saved_frag.pushStr(url.*.serialization.sliceRange(f as usize, url.*.serialization.len));
        url.*.serialization.truncate(f as usize);
        url.*.fragment_start = null;
        has_frag = true;
    }
    if (q := url.*.query_start) {
        url.*.serialization.truncate(q as usize);
        url.*.query_start = null;
    }
    if (q_str := query) {
        const scheme_type = schemeTypeFrom(url.*.schemeStr());
        let parser = Parser.for_setter(url.*.serialization);
        const q_res = parser.parse_query(scheme_type, Input.new_no_trim(q_str));
        url.*.serialization = parser.serialization;
        url.*.query_start = q_res.query_start;
    }
    if (has_frag) {
        url.*.fragment_start = url.*.serialization.len as u32;
        * = url.*.serialization.pushStr(saved_frag.asStr());
    }
}

/// Replaces the path component of a hierarchical URL (`Url::set_path`).
pub fn url_set_path(url: *Url, path: []const u8) {
    if (url.*.cannotBeABaseFlag()) {
        return;
    }
    let after_path = UrlBuf.new();
    const after_pos = if (q := url.*.query_start) {
        q as usize
    } else if (f := url.*.fragment_start) {
        f as usize
    } else {
        url.*.serialization.len
    };
    if (after_pos < url.*.serialization.len) {
        * = after_path.pushStr(url.*.serialization.sliceRange(after_pos, url.*.serialization.len));
        url.*.serialization.truncate(after_pos);
    }
    const old_pos = url.*.serialization.len as i64;
    url.*.serialization.truncate(url.*.path_start as usize);

    const scheme_type = schemeTypeFrom(url.*.schemeStr());
    let parser = Parser.for_setter(url.*.serialization);
    let has_host = url_has_host(url);
    * = parser.parse_path_start(scheme_type, &has_host, url.*.path_start as usize, Input.new_no_trim(path));
    url.*.serialization = parser.serialization;

    const delta = (url.*.serialization.len as i64) - old_pos;
    if (after_path.len > 0) {
        * = url.*.serialization.pushStr(after_path.asStr());
    }
    if (q := url.*.query_start) {
        url.*.query_start = ((q as i64) + delta) as u32;
    }
    if (f := url.*.fragment_start) {
        url.*.fragment_start = ((f as i64) + delta) as u32;
    }
}

/// Opens a `PathSegmentsMut` handle if `url` is not cannot-be-a-base (`Url::path_segments_mut`).
pub fn url_path_segments_mut(url: *Url): PathSegmentsMut? {
    if (url.*.cannotBeABaseFlag()) {
        return null;
    }
    return PathSegmentsMut.new(url);
}

/// Sets or clears the port of `url` (`Url::set_port`). Returns `true` on success.
pub fn url_set_port(url: *Url, port_in: u16?): bool {
    if (!url_has_host(url) || bytesEq(url.*.schemeStr(), "file")) {
        return false;
    }
    let port = port_in;
    if (p := port) {
        if (dp := default_port(url.*.schemeStr())) {
            if (dp == p) {
                port = null;
            }
        }
    }
    url_set_port_internal(url, port);
    return true;
}

/// Internal port updater adjusting `path_start`, `query_start`, and `fragment_start`.
pub fn url_set_port_internal(url: *Url, port: u16?) {
    const old_end = url.*.path_start as usize;
    const start = url.*.host_end as usize;
    let new_port_buf = UrlBuf.new();
    if (p := port) {
        * = new_port_buf.pushByte(0x3A);
        * = new_port_buf.pushU16(p);
    }
    const old_span = old_end - start;
    const delta = (new_port_buf.len as i64) - (old_span as i64);
    * = url.*.serialization.replaceRange(start, old_end, new_port_buf.asStr());
    url.*.port = port;
    url.*.path_start = ((url.*.path_start as i64) + delta) as u32;
    if (q := url.*.query_start) {
        url.*.query_start = ((q as i64) + delta) as u32;
    }
    if (f := url.*.fragment_start) {
        url.*.fragment_start = ((f as i64) + delta) as u32;
    }
}

/// Internal host (+ optional port) updater (`Url::set_host_internal`).
pub fn url_set_host_internal(url: *Url, host: Host, update_port: bool, new_port: u16?) {
    let hbuf: [256]u8 = undefined;
    const hlen = host.formatInto(hbuf[0..256]);
    const old_span = (url.*.host_end - url.*.host_start) as usize;
    const delta = (hlen as i64) - (old_span as i64);
    * = url.*.serialization.replaceRange(url.*.host_start as usize, url.*.host_end as usize, hbuf[0..hlen]);
    url.*.host = host.toInternal();
    url.*.host_end = ((url.*.host_end as i64) + delta) as u32;
    url.*.path_start = ((url.*.path_start as i64) + delta) as u32;
    if (q := url.*.query_start) {
        url.*.query_start = ((q as i64) + delta) as u32;
    }
    if (f := url.*.fragment_start) {
        url.*.fragment_start = ((f as i64) + delta) as u32;
    }
    if (update_port) {
        url_set_port_internal(url, new_port);
    }
}

/// Changes this URL's host (`Url::set_host`). Returns `null` on success or a `ParseError`.
pub fn url_set_host(url: *Url, host_opt: ([]const u8)?): ParseError? {
    if (url.*.cannotBeABaseFlag()) {
        return ParseError.SetHostOnCannotBeABaseUrl;
    }
    const scheme_type = schemeTypeFrom(url.*.schemeStr());
    if (h_str := host_opt) {
        if (h_str.len == 0) {
            if (schemeTypeIsSpecial(scheme_type) && !schemeTypeIsFile(scheme_type)) {
                return ParseError.EmptyHost;
            }
            url_set_host_internal(url, Host.domain(""), false, null);
            return null;
        }
        const parsed = if (schemeTypeIsSpecial(scheme_type)) {
            parseHostCow(h_str)
        } else {
            parseOpaqueHostCow(h_str)
        };
        if (!parsed.ok) {
            return parsed.err;
        }
        url_set_host_internal(url, parsed.host, false, null);
        return null;
    }
    if (schemeTypeIsSpecial(scheme_type) && !schemeTypeIsFile(scheme_type)) {
        return ParseError.EmptyHost;
    }
    url_set_host_internal(url, Host.domain(""), true, null);
    return null;
}

/// Changes this URL's host to an `IpAddr` (`Url::set_ip_host`). Returns `true` on success.
pub fn url_set_ip_host(url: *Url, address: IpAddr): bool {
    if (url.*.cannotBeABaseFlag()) {
        return false;
    }
    const h = match (address) {
        IpAddr.V4(v4) => Host.fromIpv4(v4),
        IpAddr.V6(v6) => Host.fromIpv6(v6),
    };
    url_set_host_internal(url, h, false, null);
    return true;
}

/// Changes this URL's username (`Url::set_username`). Returns `true` on success.
pub fn url_set_username(url: *Url, username: []const u8): bool {
    if (!url_has_host(url) || bytesEq(url.*.schemeStr(), "file")) {
        return false;
    }
    const start = url_position_index(url, Position.BeforeUsername);
    const end = url.*.username_end as usize;
    let enc = UrlBuf.new();
    * = enc.pushPercentEncoded(username, EncodeSetKind.Userinfo);

    const has_pw = url.*.hasAuthorityFlag() && url.*.byte_at(url.*.username_end) == 0x3A;
    const had_at = url.*.host_start > (start as u32);
    if (!had_at && enc.len > 0) {
        * = enc.pushByte(0x40); // '@'
        const delta = enc.len as i64;
        * = url.*.serialization.replaceRange(start, end, enc.asStr());
        url.*.username_end = ((start + enc.len - 1) as u32);
        url.*.host_start = ((url.*.host_start as i64) + delta) as u32;
        url.*.host_end = ((url.*.host_end as i64) + delta) as u32;
        url.*.path_start = ((url.*.path_start as i64) + delta) as u32;
        if (q := url.*.query_start) { url.*.query_start = ((q as i64) + delta) as u32; }
        if (f := url.*.fragment_start) { url.*.fragment_start = ((f as i64) + delta) as u32; }
        return true;
    }

    if (had_at && !has_pw && enc.len == 0) {
        // Remove trailing '@' as well
        const old_span = (url.*.host_start as usize) - start;
        const delta = -(old_span as i64);
        * = url.*.serialization.replaceRange(start, url.*.host_start as usize, "");
        url.*.username_end = start as u32;
        url.*.host_start = start as u32;
        url.*.host_end = ((url.*.host_end as i64) + delta) as u32;
        url.*.path_start = ((url.*.path_start as i64) + delta) as u32;
        if (q := url.*.query_start) { url.*.query_start = ((q as i64) + delta) as u32; }
        if (f := url.*.fragment_start) { url.*.fragment_start = ((f as i64) + delta) as u32; }
        return true;
    }

    const old_span = end - start;
    const delta = (enc.len as i64) - (old_span as i64);
    * = url.*.serialization.replaceRange(start, end, enc.asStr());
    url.*.username_end = ((url.*.username_end as i64) + delta) as u32;
    url.*.host_start = ((url.*.host_start as i64) + delta) as u32;
    url.*.host_end = ((url.*.host_end as i64) + delta) as u32;
    url.*.path_start = ((url.*.path_start as i64) + delta) as u32;
    if (q := url.*.query_start) { url.*.query_start = ((q as i64) + delta) as u32; }
    if (f := url.*.fragment_start) { url.*.fragment_start = ((f as i64) + delta) as u32; }
    return true;
}

/// Changes this URL's password (`Url::set_password`). Returns `true` on success.
pub fn url_set_password(url: *Url, password: ([]const u8)?): bool {
    if (!url_has_host(url) || bytesEq(url.*.schemeStr(), "file")) {
        return false;
    }
    const before_user = url_position_index(url, Position.BeforeUsername);
    const has_user = (url.*.username_end as usize) > before_user;
    const start = url.*.username_end as usize;
    const end = url.*.host_start as usize;

    let rep = UrlBuf.new();
    if (pw := password) {
        if (pw.len > 0) {
            * = rep.pushByte(0x3A); // ':'
            * = rep.pushPercentEncoded(pw, EncodeSetKind.Userinfo);
            * = rep.pushByte(0x40); // '@'
        } else if (has_user) {
            * = rep.pushByte(0x40);
        }
    } else if (has_user) {
        * = rep.pushByte(0x40);
    }

    const old_span = end - start;
    const delta = (rep.len as i64) - (old_span as i64);
    * = url.*.serialization.replaceRange(start, end, rep.asStr());
    url.*.host_start = ((url.*.host_start as i64) + delta) as u32;
    url.*.host_end = ((url.*.host_end as i64) + delta) as u32;
    url.*.path_start = ((url.*.path_start as i64) + delta) as u32;
    if (q := url.*.query_start) { url.*.query_start = ((q as i64) + delta) as u32; }
    if (f := url.*.fragment_start) { url.*.fragment_start = ((f as i64) + delta) as u32; }
    return true;
}

/// Changes this URL's scheme (`Url::set_scheme`). Returns `true` on success.
///
/// Mirrors `Url::set_scheme` (`url-2.5.8/src/lib.rs:2462-2550`).
pub fn url_set_scheme(url: *Url, new_scheme: []const u8): bool {
    let parser = Parser.for_setter(UrlBuf.new());
    const res = parser.parse_scheme(Input.new_no_trim(new_scheme));
    if (!res.ok || !res.remaining.is_empty()) {
        return false;
    }
    const old_type = schemeTypeFrom(url.*.schemeStr());
    const new_type = schemeTypeFrom(parser.serialization.asStr());
    if (schemeTypeIsSpecial(old_type) != schemeTypeIsSpecial(new_type)) {
        return false;
    }
    if (schemeTypeIsFile(new_type) && (url_username(url).len > 0 || url_password(url) != null || url.*.port != null)) {
        return false;
    }
    if (schemeTypeIsFile(old_type) && !url_has_host(url)) {
        return false;
    }
    const old_len = url.*.scheme_end as usize;
    const new_len = parser.serialization.len;
    const delta = (new_len as i64) - (old_len as i64);
    * = url.*.serialization.replaceRange(0, old_len, parser.serialization.asStr());
    url.*.scheme_end = new_len as u32;
    url.*.username_end = ((url.*.username_end as i64) + delta) as u32;
    url.*.host_start = ((url.*.host_start as i64) + delta) as u32;
    url.*.host_end = ((url.*.host_end as i64) + delta) as u32;
    url.*.path_start = ((url.*.path_start as i64) + delta) as u32;
    if (q := url.*.query_start) { url.*.query_start = ((q as i64) + delta) as u32; }
    if (f := url.*.fragment_start) { url.*.fragment_start = ((f as i64) + delta) as u32; }

    // Strip port if it equals the new scheme's default port
    if (p := url.*.port) {
        if (dp := default_port(url.*.schemeStr())) {
            if (dp == p) {
                url_set_port_internal(url, null);
            }
        }
    }
    return true;
}

// ============================================================================
// File Path <-> `file://` URL Conversions (`lib.rs:2553-2760, 2948-3194`)
// ============================================================================

/// Converts a POSIX absolute file path (starting with `/`) into a `file://` URL.
///
/// Mirrors `path_to_file_url_segments` (`url-2.5.8/src/lib.rs:2948-2984`).
pub fn path_to_file_url_segments_posix(path: []const u8): Url? {
    if (path.len == 0 || path[0] != 0x2F) {
        return null;
    }
    let buf = UrlBuf.fromStr("file://");
    const host_start = buf.len as u32;
    const path_start = host_start;
    if (path.len == 1) {
        * = buf.pushByte(0x2F);
    } else {
        let i: usize = 0;
        while (i < path.len) {
            if (path[i] == 0x2F) {
                * = buf.pushByte(0x2F);
                i = i + 1;
            } else {
                const start = i;
                while (i < path.len && path[i] != 0x2F) {
                    i = i + 1;
                }
                * = buf.pushPercentEncoded(path[start..i], EncodeSetKind.PathSegment);
            }
        }
    }
    return Url {
        serialization: buf,
        scheme_end: 4,
        username_end: host_start,
        host_start: host_start,
        host_end: host_start,
        host: HostInternal.None,
        port: null,
        path_start: path_start,
        query_start: null,
        fragment_start: null,
    };
}

/// Converts a Windows absolute file path (e.g. `C:\foo\bar` or `\\server\share\file`)
/// into a `file://` URL.
///
/// Mirrors `path_to_file_url_segments_windows` (`url-2.5.8/src/lib.rs:2996-3062`).
pub fn path_to_file_url_segments_windows(path: []const u8): Url? {
    if (path.len < 2) {
        return null;
    }
    // Drive letter path: `C:\...` or `C:/...`
    if (isAlpha(path[0]) && path[1] == 0x3A) {
        if (path.len >= 3 && path[2] != 0x5C && path[2] != 0x2F) {
            return null;
        }
        let buf = UrlBuf.fromStr("file:///");
        const host_start: u32 = 7;
        * = buf.pushByte(path[0]);
        * = buf.pushByte(0x3A);
        let i: usize = 2;
        if (i == path.len) {
            * = buf.pushByte(0x2F);
        }
        while (i < path.len) {
            if (path[i] == 0x5C || path[i] == 0x2F) {
                * = buf.pushByte(0x2F);
                i = i + 1;
            } else {
                const start = i;
                while (i < path.len && path[i] != 0x5C && path[i] != 0x2F) {
                    i = i + 1;
                }
                * = buf.pushPercentEncoded(path[start..i], EncodeSetKind.SpecialPathSegment);
            }
        }
        return Url {
            serialization: buf,
            scheme_end: 4,
            username_end: host_start,
            host_start: host_start,
            host_end: host_start,
            host: HostInternal.None,
            port: null,
            path_start: host_start,
            query_start: null,
            fragment_start: null,
        };
    }
    // UNC path: `\\host\share...`
    if (path[0] == 0x5C && path[1] == 0x5C) {
        let host_end_in: usize = 2;
        while (host_end_in < path.len && path[host_end_in] != 0x5C && path[host_end_in] != 0x2F) {
            host_end_in = host_end_in + 1;
        }
        const host_slice = path[2..host_end_in];
        const parsed = parseHostCow(host_slice);
        if (!parsed.ok) {
            return null;
        }
        let buf = UrlBuf.fromStr("file://");
        const host_start = buf.len as u32;
        let hbuf: [256]u8 = undefined;
        const hlen = parsed.host.formatInto(hbuf[0..256]);
        * = buf.pushStr(hbuf[0..hlen]);
        const host_end = buf.len as u32;
        let i = host_end_in;
        while (i < path.len) {
            if (path[i] == 0x5C || path[i] == 0x2F) {
                * = buf.pushByte(0x2F);
                i = i + 1;
            } else {
                const start = i;
                while (i < path.len && path[i] != 0x5C && path[i] != 0x2F) {
                    i = i + 1;
                }
                * = buf.pushPercentEncoded(path[start..i], EncodeSetKind.SpecialPathSegment);
            }
        }
        return Url {
            serialization: buf,
            scheme_end: 4,
            username_end: host_start,
            host_start: host_start,
            host_end: host_end,
            host: parsed.host.toInternal(),
            port: null,
            path_start: host_end,
            query_start: null,
            fragment_start: null,
        };
    }
    return null;
}

/// Converts a platform-native absolute file path to a `file://` URL (`Url::from_file_path`).
@cfg(os("windows"))
pub fn url_from_file_path(path: []const u8): Url? {
    return path_to_file_url_segments_windows(path);
}

/// Converts a platform-native absolute file path to a `file://` URL (`Url::from_file_path`).
@cfg(not(os("windows")))
pub fn url_from_file_path(path: []const u8): Url? {
    return path_to_file_url_segments_posix(path);
}

/// Converts a platform-native absolute directory path to a `file://` URL with trailing `/`
/// (`Url::from_directory_path`).
pub fn url_from_directory_path(path: []const u8): Url? {
    if (u := url_from_file_path(path)) {
        let mut_u = u;
        if (!mut_u.serialization.endsWithByte(0x2F)) {
            * = mut_u.serialization.pushByte(0x2F);
        }
        return mut_u;
    }
    return null;
}

/// Converts a `file://` URL to a POSIX file path, writing into `out` and returning bytes written.
///
/// Mirrors `file_url_segments_to_pathbuf` (`url-2.5.8/src/lib.rs:3064-3115`).
pub fn file_url_segments_to_pathbuf_posix(url: *const Url, out: []u8): usize? {
    if (!bytesEq(url.*.schemeStr(), "file")) {
        return null;
    }
    if (h := url_host_str(url)) {
        if (h.len > 0 && !bytesEq(h, "localhost")) {
            return null;
        }
    }
    const path = url_path(url);
    return percentDecodeBytes(path, out);
}

/// Converts a `file://` URL to a Windows file path, writing into `out` and returning bytes written.
///
/// Mirrors `file_url_segments_to_pathbuf_windows` (`url-2.5.8/src/lib.rs:3128-3194`).
pub fn file_url_segments_to_pathbuf_windows(url: *const Url, out: []u8): usize? {
    if (!bytesEq(url.*.schemeStr(), "file")) {
        return null;
    }
    let pos: usize = 0;
    const path = url_path(url);
    if (h := url_host_str(url)) {
        if (h.len > 0 && !bytesEq(h, "localhost")) {
            // UNC path `\\host\...`
            if (pos + 2 + h.len > out.len) { return null; }
            out[pos] = 0x5C;
            out[pos + 1] = 0x5C;
            pos = pos + 2;
            @memcpy(out[pos..(pos + h.len)], h);
            pos = pos + h.len;
        }
    }
    let decoded: [1024]u8 = undefined;
    const dlen = percentDecodeBytes(path, decoded[0..1024]);
    let start: usize = 0;
    if (pos == 0 && dlen >= 3 && decoded[0] == 0x2F && starts_with_windows_drive_letter(decoded[1..dlen])) {
        start = 1;
    }
    let i = start;
    while (i < dlen && pos < out.len) {
        const b = decoded[i];
        out[pos] = if (b == 0x2F) { 0x5C } else { b };
        pos = pos + 1;
        i = i + 1;
    }
    return pos;
}

/// Converts a `file://` URL into a platform-native file path (`Url::to_file_path`).
@cfg(os("windows"))
pub fn url_to_file_path(url: *const Url, out: []u8): usize? {
    return file_url_segments_to_pathbuf_windows(url, out);
}

/// Converts a `file://` URL into a platform-native file path (`Url::to_file_path`).
@cfg(not(os("windows")))
pub fn url_to_file_path(url: *const Url, out: []u8): usize? {
    return file_url_segments_to_pathbuf_posix(url, out);
}

// ============================================================================
// Traits & Comparisons (`PartialEq`, `Ord`, `Hash`, `Display`, `AsRef`, `serde`)
// ============================================================================

/// Ordering comparison trait for `Url` (`core::cmp::Ord` / `PartialEq` parity).
pub trait UrlCompare {
    /// Returns `true` if `self` and `other` have identical serializations.
    pub fn eq_url(other: *const Url): bool;
    /// Lexicographically compares `self` and `other` (`-1`, `0`, `1`).
    pub fn cmp_url(other: *const Url): i32;
    /// Computes an FNV-1a 64-bit hash of the URL serialization.
    pub fn hash_url(): u64;
}

impl UrlCompare for Url {
    pub fn eq_url(other: *const Url): bool {
        return bytesEq(_.serialization.asStr(), other.*.serialization.asStr());
    }

    pub fn cmp_url(other: *const Url): i32 {
        const a = _.serialization.asStr();
        const b = other.*.serialization.asStr();
        const min_len = if (a.len < b.len) { a.len } else { b.len };
        let i: usize = 0;
        while (i < min_len) {
            if (a[i] < b[i]) { return -1; }
            if (a[i] > b[i]) { return 1; }
            i = i + 1;
        }
        if (a.len < b.len) { return -1; }
        if (a.len > b.len) { return 1; }
        return 0;
    }

    pub fn hash_url(): u64 {
        const s = _.serialization.asStr();
        let h: u64 = 14695981039346656037;
        let i: usize = 0;
        while (i < s.len) {
            h = h ^ (s[i] as u64);
            h = h *% 1099511628211;
            i = i + 1;
        }
        return h;
    }
}

/// Optional serde serialization helper for `Url` (`#[cfg(feature = "serde")]`).
@cfg(FEATURE_SERDE)
pub fn url_serialize_internal(url: *const Url): []const u8 {
    return url.*.serialization.asStr();
}

/// Optional serde deserialization helper for `Url` (`#[cfg(feature = "serde")]`).
@cfg(FEATURE_SERDE)
pub fn url_deserialize_internal(input: []const u8): UrlParseResult {
    return url_parse(input);
}
