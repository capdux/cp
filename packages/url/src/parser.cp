// Source: crates.io/url (https://github.com/servo/rust-url)
// WHATWG URL Standard state-machine parser, `UrlBuf`, `Url` core layout, and `Parser`.
// 1:1 parity with `url-2.5.8/src/parser.rs` (lines 338-1703) and `lib.rs` (lines 226-250).

import { isAlpha, isDigit, toLowerByte } from "cap:ascii";
import { bytesEq } from "cap:bin";
import {
    Host,
    HostInternal,
    HostKind,
    Ipv4Addr,
    Ipv6Addr,
    HostParseResult,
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
    check_url_code_point,
    to_u32,
    is_normalized_windows_drive_letter,
    is_windows_drive_letter,
    path_starts_with_windows_drive_letter,
    starts_with_windows_drive_letter,
    starts_with_windows_drive_letter_segment,
    fast_u16_to_str,
    isSingleDotSegment,
    isDoubleDotSegment,
} from "./parser_types.cp";

/// Maximum serialized URL byte capacity for zero-allocation `UrlBuf`.
pub const URL_BUF_CAPACITY: usize = 4096;

/// Zero-allocation growable UTF-8 string buffer backing `Url.serialization`.
///
/// Supports in-place truncation, range splicing, percent-encoded appending,
/// and fast `u16` formatting without heap allocations.
@[Copy, Clone, Debug]
pub struct UrlBuf {
    pub data: [4096]u8,
    pub len: usize,

    /// Creates an empty `UrlBuf`.
    pub static fn new(): UrlBuf {
        return UrlBuf {
            data: undefined,
            len: 0,
        };
    }

    /// Creates a `UrlBuf` initialized with `s`.
    pub static fn fromStr(s: []const u8): UrlBuf {
        let b = UrlBuf.new();
        b.pushStr(s);
        return b;
    }

    /// Returns the populated byte slice.
    pub fn asStr(): []const u8 {
        return _.data[0.._.len];
    }

    /// Returns a sub-slice `[start..end]`, clamped to `_.len`.
    pub fn sliceRange(start: usize, end: usize): []const u8 {
        const s = if (start <= _.len) { start } else { _.len };
        const e = if (end <= _.len) { end } else { _.len };
        if (s >= e) {
            return _.data[0..0];
        }
        return _.data[s..e];
    }

    /// Returns the byte at `idx`, or `0` if out of bounds.
    pub fn byteAt(idx: usize): u8 {
        if (idx >= _.len) {
            return 0;
        }
        return _.data[idx];
    }

    /// Appends a single byte if capacity permits.
    pub fn pushByte(*_, b: u8): bool {
        if (_.len >= URL_BUF_CAPACITY) {
            return false;
        }
        _.data[_.len] = b;
        _.len = _.len + 1;
        return true;
    }

    /// Appends a byte slice if capacity permits.
    pub fn pushStr(*_, s: []const u8): bool {
        if (_.len + s.len > URL_BUF_CAPACITY) {
            return false;
        }
        if (s.len > 0) {
            @memcpy(_.data[_.len..(_.len + s.len)], s);
            _.len = _.len + s.len;
        }
        return true;
    }

    /// Appends a `u16` formatted in base-10.
    pub fn pushU16(*_, value: u16): bool {
        let tmp: [5]u8 = undefined;
        const idx = fast_u16_to_str(&tmp, value);
        return _.pushStr(tmp[idx..5]);
    }

    /// Appends `s` percent-encoded according to `kind`.
    pub fn pushPercentEncoded(*_, s: []const u8, kind: EncodeSetKind): bool {
        let i: usize = 0;
        while (i < s.len) {
            const b = s[i];
            if (shouldPercentEncode(b, kind)) {
                if (_.len + 3 > URL_BUF_CAPACITY) {
                    return false;
                }
                _.data[_.len] = 0x25;
                _.data[_.len + 1] = hexDigitUpper((b >> 4) & 0x0F);
                _.data[_.len + 2] = hexDigitUpper(b & 0x0F);
                _.len = _.len + 3;
            } else {
                if (!_.pushByte(b)) {
                    return false;
                }
            }
            i = i + 1;
        }
        return true;
    }

    /// Truncates the buffer to `new_len` bytes.
    pub fn truncate(*_, new_len: usize) {
        if (new_len < _.len) {
            _.len = new_len;
        }
    }

    /// Removes and returns the last byte, or `null` if empty.
    pub fn pop(*_): u8? {
        if (_.len == 0) {
            return null;
        }
        _.len = _.len - 1;
        return _.data[_.len];
    }

    /// Clears the buffer to length 0.
    pub fn clear(*_) {
        _.len = 0;
    }

    /// Returns `true` if the buffer ends with `b`.
    pub fn endsWithByte(b: u8): bool {
        return _.len > 0 && _.data[_.len - 1] == b;
    }

    /// Finds the last index of `b` in `[start_idx.._.len]`, relative to `start_idx`, or `null`.
    pub fn rfindByteFrom(start_idx: usize, b: u8): usize? {
        if (start_idx >= _.len) {
            return null;
        }
        let i = _.len;
        while (i > start_idx) {
            i = i - 1;
            if (_.data[i] == b) {
                return i - start_idx;
            }
        }
        return null;
    }

    /// Replaces bytes in `[start..end]` with `replacement`.
    pub fn replaceRange(*_, start: usize, end: usize, replacement: []const u8): bool {
        const s = if (start <= _.len) { start } else { _.len };
        const e = if (end <= _.len) { end } else { _.len };
        const old_span = if (e > s) { e - s } else { 0 };
        const tail_len = _.len - e;
        const new_len = _.len - old_span + replacement.len;
        if (new_len > URL_BUF_CAPACITY) {
            return false;
        }
        // Save tail into temporary stack buffer to avoid overlap issues
        let tail_buf: [4096]u8 = undefined;
        if (tail_len > 0) {
            @memcpy(tail_buf[0..tail_len], _.data[e.._.len]);
        }
        if (replacement.len > 0) {
            @memcpy(_.data[s..(s + replacement.len)], replacement);
        }
        if (tail_len > 0) {
            @memcpy(_.data[(s + replacement.len)..(s + replacement.len + tail_len)], tail_buf[0..tail_len]);
        }
        _.len = new_len;
        return true;
    }
}

/// A parsed URL record (`url::Url` parity).
///
/// Syntax in pseudo-BNF:
/// ```text
/// url = scheme ":" [ hierarchical | non-hierarchical ] [ "?" query ]? [ "#" fragment ]?
/// non-hierarchical = non-hierarchical-path
/// non-hierarchical-path = /* Does not start with "/" */
/// hierarchical = authority? hierarchical-path
/// authority = "//" userinfo? host [ ":" port ]?
/// userinfo = username [ ":" password ]? "@"
/// hierarchical-path = [ "/" path-segment ]+
/// ```
@[Copy, Clone, Debug]
pub struct Url {
    /// Full normalized URL serialization.
    pub serialization: UrlBuf,
    /// Byte index before `:` terminating the scheme.
    pub scheme_end: u32,
    /// Byte index before `:` (if password present) or `@` (if not).
    pub username_end: u32,
    /// Byte index of host start.
    pub host_start: u32,
    /// Byte index of host end.
    pub host_end: u32,
    /// Compact parsed host kind/value.
    pub host: HostInternal,
    /// Optional explicit non-default port number.
    pub port: u16?,
    /// Byte index before initial `/` of path, if any.
    pub path_start: u32,
    /// Byte index before `?` of query, if any.
    pub query_start: u32?,
    /// Byte index before `#` of fragment, if any.
    pub fragment_start: u32?,

    /// Returns a placeholder empty `Url` record (internal helper).
    pub static fn emptyRecord(): Url {
        return Url {
            serialization: UrlBuf.new(),
            scheme_end: 0,
            username_end: 0,
            host_start: 0,
            host_end: 0,
            host: HostInternal.None,
            port: null,
            path_start: 0,
            query_start: null,
            fragment_start: null,
        };
    }

    /// Returns the byte at `i` in `serialization`.
    pub fn byte_at(i: u32): u8 {
        return _.serialization.byteAt(i as usize);
    }

    /// Returns a slice of `serialization[start..end]`.
    pub fn sliceU32(start: u32, end: u32): []const u8 {
        return _.serialization.sliceRange(start as usize, end as usize);
    }

    /// Returns a slice of `serialization[start..]`.
    pub fn sliceFromU32(start: u32): []const u8 {
        return _.serialization.sliceRange(start as usize, _.serialization.len);
    }

    /// Returns the scheme of this URL as a lower-case ASCII string.
    pub fn schemeStr(): []const u8 {
        return _.serialization.sliceRange(0, _.scheme_end as usize);
    }

    /// Returns `true` if this URL has an authority section (`//`).
    pub fn hasAuthorityFlag(): bool {
        const after = (_.scheme_end + 1) as usize;
        if (after + 2 > _.serialization.len) {
            return false;
        }
        return _.serialization.data[after] == 0x2F && _.serialization.data[after + 1] == 0x2F;
    }

    /// Returns `true` if this URL cannot be a base URL (opaque path).
    pub fn cannotBeABaseFlag(): bool {
        const ps = _.path_start as usize;
        if (ps >= _.serialization.len) {
            return false;
        }
        const b = _.serialization.data[ps];
        return b != 0x2F && b != 0x3F && b != 0x23;
    }
}

/// Result of parsing a `Url`, carrying either the parsed `Url` or a `ParseError`.
@[Copy, Clone, Debug]
pub struct UrlParseResult {
    pub ok: bool,
    pub url: Url,
    pub err: ParseError,

    pub static fn success(u: Url): UrlParseResult {
        return UrlParseResult {
            ok: true,
            url: u,
            err: ParseError.EmptyHost,
        };
    }

    pub static fn failure(e: ParseError): UrlParseResult {
        return UrlParseResult {
            ok: false,
            url: Url.emptyRecord(),
            err: e,
        };
    }
}

/// Result of `Parser.parse_scheme`.
@[Copy, Clone, Debug]
pub struct SchemeParseResult {
    pub ok: bool,
    pub remaining: Input,
}

/// Result of `Parser.parse_userinfo`.
@[Copy, Clone, Debug]
pub struct UserinfoParseResult {
    pub ok: bool,
    pub username_end: u32,
    pub host_start: u32,
    pub remaining: Input,
    pub err: ParseError,
}

/// Result of `Parser.parse_host`.
@[Copy, Clone, Debug]
pub struct HostInputParseResult {
    pub ok: bool,
    pub host: Host,
    pub remaining: Input,
    pub err: ParseError,
}

/// Result of `Parser.parse_host_and_port`.
@[Copy, Clone, Debug]
pub struct HostPortParseResult {
    pub ok: bool,
    pub host: HostInternal,
    pub host_end: u32,
    pub port: u16?,
    pub remaining: Input,
    pub err: ParseError,
}

/// Result of `Parser.parse_port`.
@[Copy, Clone, Debug]
pub struct PortParseResult {
    pub ok: bool,
    pub port: u16?,
    pub remaining: Input,
    pub err: ParseError,
}

/// Result of `Parser.file_host`.
@[Copy, Clone, Debug]
pub struct FileHostResult {
    pub ok: bool,
    pub is_empty: bool,
    pub host: Host,
    pub remaining: Input,
    pub err: ParseError,
}

/// Result of `Parser.parse_query`.
@[Copy, Clone, Debug]
pub struct QueryParseResult {
    pub query_start: u32?,
    pub remaining: Input?,
}

/// Stateful WHATWG URL Standard parser (`url::parser::Parser` parity).
@[Copy, Clone, Debug]
pub struct Parser {
    pub serialization: UrlBuf,
    pub has_base_url: bool,
    pub base_url: Url,
    pub violation_collector: *ViolationCollector?,
    pub context: Context,

    /// Creates a new `Parser` for full URL parsing.
    pub static fn new(
        base_url: Url?,
        violation_collector: *ViolationCollector?,
    ): Parser {
        if (base := base_url) {
            return Parser {
                serialization: UrlBuf.new(),
                has_base_url: true,
                base_url: base,
                violation_collector: violation_collector,
                context: Context.UrlParser,
            };
        }
        return Parser {
            serialization: UrlBuf.new(),
            has_base_url: false,
            base_url: Url.emptyRecord(),
            violation_collector: violation_collector,
            context: Context.UrlParser,
        };
    }

    /// Creates a `Parser` configured for component setter operations (`Parser::for_setter`).
    pub static fn for_setter(serialization: UrlBuf): Parser {
        return Parser {
            serialization: serialization,
            has_base_url: false,
            base_url: Url.emptyRecord(),
            violation_collector: null,
            context: Context.Setter,
        };
    }

    /// Records a syntax violation if a violation collector is attached.
    pub fn log_violation(v: SyntaxViolation) {
        if (col := _.violation_collector) {
            col.*.record(v);
        }
    }

    /// Records a syntax violation if `cond` is `true` and a collector is attached.
    pub fn log_violation_if(v: SyntaxViolation, cond: bool) {
        if (cond) {
            _.log_violation(v);
        }
    }

    /// Checks a code point against WHATWG URL code points and logs violations if attached.
    pub fn checkUrlCodePoint(c: u32, input: Input) {
        if (col := _.violation_collector) {
            check_url_code_point(col, c, input);
        }
    }

    /// Parses a full URL string (absolute or relative against `_.base_url`).
    ///
    /// Mirrors `Parser::parse_url` (`url-2.5.8/src/parser.rs:379-402`).
    pub fn parse_url(*_, input_str: []const u8): UrlParseResult {
        const input = Input.new_trim_c0_control_and_space(input_str, _.violation_collector);
        const scheme_res = _.parse_scheme(input);
        if (scheme_res.ok) {
            return _.parse_with_scheme(scheme_res.remaining);
        }
        // No scheme found — parse as relative URL against base_url
        _.serialization.clear();
        if (_.has_base_url) {
            return _.parse_relative(input, _.base_url);
        }
        return UrlParseResult.failure(ParseError.RelativeUrlWithoutBase);
    }

    /// Parses the scheme component (`scheme ":"`), lower-casing ASCII letters into `_.serialization`.
    ///
    /// Mirrors `Parser::parse_scheme` (`url-2.5.8/src/parser.rs:404-428`).
    pub fn parse_scheme(*_, input_in: Input): SchemeParseResult {
        let input = Input { data: input_in.data, pos: input_in.pos };
        if (input.is_empty()) {
            return SchemeParseResult { ok: false, remaining: input };
        }
        const first = input.splitFirst();
        if (c0 := first.first) {
            if (!isAlpha(c0)) {
                return SchemeParseResult { ok: false, remaining: input_in };
            }
        } else {
            return SchemeParseResult { ok: false, remaining: input_in };
        }

        const start_len = _.serialization.len;
        while (c := input.nextByte()) {
            if (isAlpha(c) || isDigit(c) || c == 0x2B || c == 0x2D || c == 0x2E) {
                * = _.serialization.pushByte(toLowerByte(c));
            } else if (c == 0x3A) {
                return SchemeParseResult { ok: true, remaining: input };
            } else {
                _.serialization.truncate(start_len);
                return SchemeParseResult { ok: false, remaining: input_in };
            }
        }
        // EOF before ':' — valid only in Setter context
        if (_.context == Context.Setter) {
            return SchemeParseResult { ok: true, remaining: input };
        }
        _.serialization.truncate(start_len);
        return SchemeParseResult { ok: false, remaining: input_in };
    }

    /// Continues parsing after a valid scheme and `:` have been parsed.
    ///
    /// Mirrors `Parser::parse_with_scheme` (`url-2.5.8/src/parser.rs:430-474`).
    pub fn parse_with_scheme(*_, input: Input): UrlParseResult {
        const scheme_end_opt = to_u32(_.serialization.len);
        if (scheme_end_opt == null) {
            return UrlParseResult.failure(ParseError.Overflow);
        }
        const scheme_end = scheme_end_opt ?? 0;
        const scheme_type = schemeTypeFrom(_.serialization.asStr());
        * = _.serialization.pushByte(0x3A); // ':'

        if (schemeTypeIsFile(scheme_type)) {
            _.log_violation_if(SyntaxViolation.ExpectedFileDoubleSlash, !input.startsWithStr("//"));
            if (_.has_base_url) {
                return _.parse_file(input, scheme_type, true, _.base_url);
            }
            return _.parse_file(input, scheme_type, false, Url.emptyRecord());
        }

        if (schemeTypeIsSpecial(scheme_type)) {
            if (_.has_base_url && bytesEq(_.base_url.schemeStr(), _.serialization.sliceRange(0, scheme_end as usize))) {
                const count_res = input.countMatchingSlashes(true);
                if (count_res.count == 0) {
                    // Relative URL with same special scheme as base
                    _.serialization.clear();
                    return _.parse_relative(input, _.base_url);
                }
                _.log_violation_if(SyntaxViolation.ExpectedDoubleSlash, count_res.count != 2);
                return _.after_double_slash(count_res.remaining, scheme_type, scheme_end);
            }
            const count_res = input.countMatchingSlashes(true);
            _.log_violation_if(SyntaxViolation.ExpectedDoubleSlash, count_res.count != 2);
            return _.after_double_slash(count_res.remaining, scheme_type, scheme_end);
        }

        return _.parse_non_special(input, scheme_type, scheme_end);
    }

    /// Parses a non-special scheme URL after `scheme:`.
    ///
    /// Mirrors `Parser::parse_non_special` (`url-2.5.8/src/parser.rs:476-510`).
    pub fn parse_non_special(*_, input: Input, scheme_type: SchemeType, scheme_end: u32): UrlParseResult {
        if (rem := input.splitPrefixStr("//")) {
            return _.after_double_slash(rem, scheme_type, scheme_end);
        }
        const path_start_opt = to_u32(_.serialization.len);
        if (path_start_opt == null) {
            return UrlParseResult.failure(ParseError.Overflow);
        }
        const path_start = path_start_opt ?? 0;
        const username_end = path_start;
        const host_start = path_start;
        const host_end = path_start;

        let remaining = input;
        if (input.startsWithByte(0x2F)) {
            let has_host = false;
            remaining = _.parse_path(scheme_type, &has_host, path_start as usize, input);
        } else {
            remaining = _.parse_cannot_be_a_base_path(input);
        }

        return _.with_query_and_fragment(
            scheme_end,
            username_end,
            host_start,
            host_end,
            HostInternal.None,
            null,
            path_start,
            remaining,
        );
    }

    /// Parses a `file:` URL after `file:`.
    ///
    /// Mirrors `Parser::parse_file` (`url-2.5.8/src/parser.rs:512-721`).
    pub fn parse_file(
        *_,
        input_in: Input,
        scheme_type: SchemeType,
        has_base: bool,
        base_url: Url,
    ): UrlParseResult {
        const scheme_end = (_.serialization.len - 1) as u32;
        const first = input_in.splitFirst();

        if (c := first.first) {
            if (c == 0x2F || c == 0x5C) {
                if (c == 0x5C) {
                    _.log_violation(SyntaxViolation.Backslash);
                }
                const second = first.remaining.splitFirst();
                if (c2 := second.first) {
                    if (c2 == 0x2F || c2 == 0x5C) {
                        if (c2 == 0x5C) {
                            _.log_violation(SyntaxViolation.Backslash);
                        }
                        // File host state
                        return _.parse_file_host(second.remaining, scheme_type, scheme_end);
                    }
                }
                // Single slash after `file:`
                * = _.serialization.pushStr("//");
                const host_start = _.serialization.len as u32;
                let host = HostInternal.None;
                let host_end = host_start;
                let path_start = host_start;

                if (has_base && bytesEq(base_url.schemeStr(), "file")
                    && !starts_with_windows_drive_letter_segment(first.remaining)) {
                    const base_host = base_url.sliceU32(base_url.host_start, base_url.host_end);
                    * = _.serialization.pushStr(base_host);
                    host = base_url.host;
                    host_end = _.serialization.len as u32;
                    path_start = host_end;
                    // Preserve Windows drive letter from base path if present
                    const base_path = base_url.sliceFromU32(base_url.path_start);
                    if (path_starts_with_windows_drive_letter(base_path)) {
                        * = _.serialization.pushStr(base_path[0..3]);
                    }
                }
                let has_host = !matches_host_none(host);
                const rem = _.parse_path_start(scheme_type, &has_host, path_start as usize, first.remaining);
                return _.with_query_and_fragment(
                    scheme_end,
                    host_start,
                    host_start,
                    host_end,
                    host,
                    null,
                    path_start,
                    rem,
                );
            }
        }

        // No leading slash after `file:`
        if (has_base && bytesEq(base_url.schemeStr(), "file")) {
            // Relative to file base URL
            if (first.first == null) {
                // Empty input — copy base without fragment
                _.serialization.clear();
                const end_idx = if (f := base_url.fragment_start) { f as usize } else { base_url.serialization.len };
                * = _.serialization.pushStr(base_url.serialization.sliceRange(0, end_idx));
                return UrlParseResult.success(Url {
                    serialization: _.serialization,
                    scheme_end: base_url.scheme_end,
                    username_end: base_url.username_end,
                    host_start: base_url.host_start,
                    host_end: base_url.host_end,
                    host: base_url.host,
                    port: base_url.port,
                    path_start: base_url.path_start,
                    query_start: base_url.query_start,
                    fragment_start: null,
                });
            }
            if (c := first.first) {
                if (c == 0x23) {
                    return _.fragment_only(base_url, first.remaining);
                }
                if (c == 0x3F) {
                    const end_idx = if (q := base_url.query_start) {
                        q as usize
                    } else if (f := base_url.fragment_start) {
                        f as usize
                    } else {
                        base_url.serialization.len
                    };
                    _.serialization.clear();
                    * = _.serialization.pushStr(base_url.serialization.sliceRange(0, end_idx));
                    return _.with_query_and_fragment(
                        base_url.scheme_end,
                        base_url.username_end,
                        base_url.host_start,
                        base_url.host_end,
                        base_url.host,
                        base_url.port,
                        base_url.path_start,
                        input_in,
                    );
                }
            }
            if (!starts_with_windows_drive_letter_segment(input_in)) {
                const path_end = if (q := base_url.query_start) {
                    q as usize
                } else if (f := base_url.fragment_start) {
                    f as usize
                } else {
                    base_url.serialization.len
                };
                _.serialization.clear();
                * = _.serialization.pushStr(base_url.serialization.sliceRange(0, path_end));
                _.pop_path(scheme_type, base_url.path_start as usize);
                let has_host = !matches_host_none(base_url.host);
                const rem = _.parse_path(scheme_type, &has_host, base_url.path_start as usize, input_in);
                return _.with_query_and_fragment(
                    base_url.scheme_end,
                    base_url.username_end,
                    base_url.host_start,
                    base_url.host_end,
                    base_url.host,
                    base_url.port,
                    base_url.path_start,
                    rem,
                );
            }
        }

        // Default `file:///` path
        * = _.serialization.pushStr("//");
        const host_start = _.serialization.len as u32;
        let has_host = false;
        const rem = _.parse_path_start(scheme_type, &has_host, host_start as usize, input_in);
        return _.with_query_and_fragment(
            scheme_end,
            host_start,
            host_start,
            host_start,
            HostInternal.None,
            null,
            host_start,
            rem,
        );
    }

    /// Parses a relative URL reference against `base_url`.
    ///
    /// Mirrors `Parser::parse_relative` (`url-2.5.8/src/parser.rs:723-842`).
    pub fn parse_relative(*_, input: Input, base_url: Url): UrlParseResult {
        const scheme_type = schemeTypeFrom(base_url.schemeStr());
        const first = input.splitFirst();

        if (first.first == null) {
            // Empty relative reference: base URL without fragment
            const end_idx = if (f := base_url.fragment_start) { f as usize } else { base_url.serialization.len };
            * = _.serialization.pushStr(base_url.serialization.sliceRange(0, end_idx));
            return UrlParseResult.success(Url {
                serialization: _.serialization,
                scheme_end: base_url.scheme_end,
                username_end: base_url.username_end,
                host_start: base_url.host_start,
                host_end: base_url.host_end,
                host: base_url.host,
                port: base_url.port,
                path_start: base_url.path_start,
                query_start: base_url.query_start,
                fragment_start: null,
            });
        }

        const c0 = first.first ?? 0;

        if (c0 == 0x23) {
            return _.fragment_only(base_url, first.remaining);
        }

        if (base_url.cannotBeABaseFlag()) {
            return UrlParseResult.failure(ParseError.RelativeUrlWithCannotBeABaseBase);
        }

        if (schemeTypeIsFile(scheme_type)) {
            * = _.serialization.pushStr("file:");
            return _.parse_file(input, scheme_type, true, base_url);
        }

        if (c0 == 0x3F) {
            // Query-only relative URL
            const end_idx = if (q := base_url.query_start) {
                q as usize
            } else if (f := base_url.fragment_start) {
                f as usize
            } else {
                base_url.serialization.len
            };
            * = _.serialization.pushStr(base_url.serialization.sliceRange(0, end_idx));
            return _.with_query_and_fragment(
                base_url.scheme_end,
                base_url.username_end,
                base_url.host_start,
                base_url.host_end,
                base_url.host,
                base_url.port,
                base_url.path_start,
                input,
            );
        }

        if (c0 == 0x2F || (schemeTypeIsSpecial(scheme_type) && c0 == 0x5C)) {
            if (c0 == 0x5C) {
                _.log_violation(SyntaxViolation.Backslash);
            }
            const second = first.remaining.splitFirst();
            if (c1 := second.first) {
                if (c1 == 0x2F || (schemeTypeIsSpecial(scheme_type) && c1 == 0x5C)) {
                    if (c1 == 0x5C) {
                        _.log_violation(SyntaxViolation.Backslash);
                    }
                    // Scheme-relative URL (`//host/...`)
                    * = _.serialization.pushStr(base_url.schemeStr());
                    const scheme_end = _.serialization.len as u32;
                    * = _.serialization.pushByte(0x3A);
                    return _.after_double_slash(second.remaining, scheme_type, scheme_end);
                }
            }
            // Root-relative path (`/foo`)
            * = _.serialization.pushStr(base_url.serialization.sliceRange(0, base_url.path_start as usize));
            let has_host = !matches_host_none(base_url.host);
            const rem = _.parse_path_start(scheme_type, &has_host, base_url.path_start as usize, input);
            return _.with_query_and_fragment(
                base_url.scheme_end,
                base_url.username_end,
                base_url.host_start,
                base_url.host_end,
                base_url.host,
                base_url.port,
                base_url.path_start,
                rem,
            );
        }

        // Relative path (`foo/bar`)
        const path_end = if (q := base_url.query_start) {
            q as usize
        } else if (f := base_url.fragment_start) {
            f as usize
        } else {
            base_url.serialization.len
        };
        * = _.serialization.pushStr(base_url.serialization.sliceRange(0, path_end));
        _.pop_path(scheme_type, base_url.path_start as usize);
        let has_host = !matches_host_none(base_url.host);
        const rem = _.parse_path(scheme_type, &has_host, base_url.path_start as usize, input);
        return _.with_query_and_fragment(
            base_url.scheme_end,
            base_url.username_end,
            base_url.host_start,
            base_url.host_end,
            base_url.host,
            base_url.port,
            base_url.path_start,
            rem,
        );
    }

    /// Parses authority (userinfo, host, port), path, query, and fragment after `//`.
    ///
    /// Mirrors `Parser::after_double_slash` (`url-2.5.8/src/parser.rs:844-878`).
    pub fn after_double_slash(*_, input: Input, scheme_type: SchemeType, scheme_end: u32): UrlParseResult {
        * = _.serialization.pushStr("//");
        const ui_res = _.parse_userinfo(input, scheme_type);
        if (!ui_res.ok) {
            return UrlParseResult.failure(ui_res.err);
        }
        const hp_res = _.parse_host_and_port(ui_res.remaining, scheme_end, scheme_type);
        if (!hp_res.ok) {
            return UrlParseResult.failure(hp_res.err);
        }
        const path_start_opt = to_u32(_.serialization.len);
        if (path_start_opt == null) {
            return UrlParseResult.failure(ParseError.Overflow);
        }
        const path_start = path_start_opt ?? 0;
        let has_host = !matches_host_none(hp_res.host);
        const rem = _.parse_path_start(scheme_type, &has_host, path_start as usize, hp_res.remaining);
        return _.with_query_and_fragment(
            scheme_end,
            ui_res.username_end,
            ui_res.host_start,
            hp_res.host_end,
            hp_res.host,
            hp_res.port,
            path_start,
            rem,
        );
    }

    /// Parses optional `username[:password]@` in the authority section.
    ///
    /// Mirrors `Parser::parse_userinfo` (`url-2.5.8/src/parser.rs:880-952`).
    pub fn parse_userinfo(*_, input_in: Input, scheme_type: SchemeType): UserinfoParseResult {
        let last_at_pos: usize? = null;
        let probe = Input { data: input_in.data, pos: input_in.pos };
        let at_count: u32 = 0;

        while (true) {
            const before_pos = probe.pos;
            if (b := probe.nextByte()) {
                if (b == 0x40) {
                    last_at_pos = probe.pos;
                    at_count = at_count + 1;
                } else if (b == 0x2F || b == 0x3F || b == 0x23
                    || (schemeTypeIsSpecial(scheme_type) && b == 0x5C)) {
                    break;
                }
            } else {
                break;
            }
            if (before_pos == probe.pos) {
                break;
            }
        }

        if (last_at_pos == null) {
            const pos_u32 = _.serialization.len as u32;
            return UserinfoParseResult {
                ok: true,
                username_end: pos_u32,
                host_start: pos_u32,
                remaining: input_in,
                err: ParseError.EmptyHost,
            };
        }

        _.log_violation(SyntaxViolation.EmbeddedCredentials);
        if (at_count > 1) {
            _.log_violation(SyntaxViolation.UnencodedAtSign);
        }

        const at_end = last_at_pos ?? input_in.pos;
        const userinfo_slice = input_in.data[input_in.pos..(at_end - 1)];
        let ui_input = Input { data: userinfo_slice, pos: 0 };
        let has_password = false;
        let username_end: u32 = _.serialization.len as u32;

        while (true) {
            const u = ui_input.nextUtf8();
            if (!u.ok) {
                break;
            }
            if (u.codepoint == 0x3A && !has_password) {
                username_end = _.serialization.len as u32;
                * = _.serialization.pushByte(0x3A);
                has_password = true;
            } else {
                _.checkUrlCodePoint(u.codepoint, ui_input);
                * = _.serialization.pushPercentEncoded(u.bytes, EncodeSetKind.Userinfo);
            }
        }

        if (!has_password) {
            username_end = _.serialization.len as u32;
        }
        * = _.serialization.pushByte(0x40); // '@'
        const host_start = _.serialization.len as u32;
        return UserinfoParseResult {
            ok: true,
            username_end: username_end,
            host_start: host_start,
            remaining: Input { data: input_in.data, pos: at_end },
            err: ParseError.EmptyHost,
        };
    }

    /// Parses host and optional `:port` in the authority section.
    ///
    /// Mirrors `Parser::parse_host_and_port` (`url-2.5.8/src/parser.rs:954-989`).
    pub fn parse_host_and_port(
        *_,
        input: Input,
        scheme_end: u32,
        scheme_type: SchemeType,
    ): HostPortParseResult {
        const host_res = Parser.parse_host(input, scheme_type);
        if (!host_res.ok) {
            return HostPortParseResult {
                ok: false,
                host: HostInternal.None,
                host_end: 0,
                port: null,
                remaining: input,
                err: host_res.err,
            };
        }

        let host_buf: [256]u8 = undefined;
        const host_len = host_res.host.formatInto(host_buf[0..256]);
        * = _.serialization.pushStr(host_buf[0..host_len]);
        const host_end = _.serialization.len as u32;

        let port: u16? = null;
        let rem = host_res.remaining;
        if (after_colon := rem.splitPrefixByte(0x3A)) {
            const scheme_slice = _.serialization.sliceRange(0, scheme_end as usize);
            const def_port = default_port(scheme_slice);
            const port_res = Parser.parse_port(after_colon, def_port, _.context);
            if (!port_res.ok) {
                return HostPortParseResult {
                    ok: false,
                    host: HostInternal.None,
                    host_end: host_end,
                    port: null,
                    remaining: rem,
                    err: port_res.err,
                };
            }
            port = port_res.port;
            rem = port_res.remaining;
            if (p := port) {
                * = _.serialization.pushByte(0x3A);
                * = _.serialization.pushU16(p);
            }
        }

        return HostPortParseResult {
            ok: true,
            host: host_res.host.toInternal(),
            host_end: host_end,
            port: port,
            remaining: rem,
            err: ParseError.EmptyHost,
        };
    }

    /// Parses a host from `input` up to the first authority terminator (`/`, `\`, `?`, `#`, `:`).
    ///
    /// Mirrors `Parser::parse_host` (`url-2.5.8/src/parser.rs:991-1044`).
    pub static fn parse_host(input_in: Input, scheme_type: SchemeType): HostInputParseResult {
        let host_buf: [512]u8 = undefined;
        let host_len: usize = 0;
        let in_brackets = false;
        let rem = Input { data: input_in.data, pos: input_in.pos };

        while (true) {
            const save_pos = rem.pos;
            const b_opt = rem.nextByte();
            if (b_opt == null) {
                break;
            }
            const b = b_opt ?? 0;
            if (b == 0x5B) {
                in_brackets = true;
            } else if (b == 0x5D) {
                in_brackets = false;
            } else if (!in_brackets) {
                if (b == 0x3A || b == 0x2F || b == 0x3F || b == 0x23
                    || (schemeTypeIsSpecial(scheme_type) && b == 0x5C)) {
                    rem.pos = save_pos;
                    break;
                }
            }
            if (host_len < 512) {
                host_buf[host_len] = b;
                host_len = host_len + 1;
            }
        }

        if (in_brackets) {
            return HostInputParseResult {
                ok: false,
                host: Host.domain(""),
                remaining: rem,
                err: ParseError.InvalidIpv6Address,
            };
        }

        const host_slice = host_buf[0..host_len];
        if (schemeTypeIsSpecial(scheme_type)) {
            if (host_slice.len == 0) {
                if (schemeTypeIsFile(scheme_type)) {
                    return HostInputParseResult {
                        ok: true,
                        host: Host.domain(""),
                        remaining: rem,
                        err: ParseError.EmptyHost,
                    };
                }
                return HostInputParseResult {
                    ok: false,
                    host: Host.domain(""),
                    remaining: rem,
                    err: ParseError.EmptyHost,
                };
            }
            const parsed = parseHostCow(host_slice);
            if (!parsed.ok) {
                return HostInputParseResult {
                    ok: false,
                    host: Host.domain(""),
                    remaining: rem,
                    err: parsed.err,
                };
            }
            return HostInputParseResult {
                ok: true,
                host: parsed.host,
                remaining: rem,
                err: ParseError.EmptyHost,
            };
        }

        // Non-special scheme: opaque host
        const parsed = parseOpaqueHostCow(host_slice);
        if (!parsed.ok) {
            return HostInputParseResult {
                ok: false,
                host: Host.domain(""),
                remaining: rem,
                err: parsed.err,
            };
        }
        return HostInputParseResult {
            ok: true,
            host: parsed.host,
            remaining: rem,
            err: ParseError.EmptyHost,
        };
    }

    /// Parses the host portion of a `file://` URL.
    ///
    /// Mirrors `Parser::file_host` (`url-2.5.8/src/parser.rs:1082-1112`).
    pub static fn file_host(input_in: Input): FileHostResult {
        let host_buf: [512]u8 = undefined;
        let host_len: usize = 0;
        let rem = Input { data: input_in.data, pos: input_in.pos };

        while (true) {
            const save_pos = rem.pos;
            const b_opt = rem.nextByte();
            if (b_opt == null) {
                break;
            }
            const b = b_opt ?? 0;
            if (b == 0x2F || b == 0x5C || b == 0x3F || b == 0x23) {
                rem.pos = save_pos;
                break;
            }
            if (host_len < 512) {
                host_buf[host_len] = b;
                host_len = host_len + 1;
            }
        }

        const host_slice = host_buf[0..host_len];
        if (host_slice.len == 0) {
            return FileHostResult {
                ok: true,
                is_empty: true,
                host: Host.domain(""),
                remaining: rem,
                err: ParseError.EmptyHost,
            };
        }
        if (is_windows_drive_letter(host_slice)) {
            return FileHostResult {
                ok: true,
                is_empty: true,
                host: Host.domain(""),
                remaining: input_in,
                err: ParseError.EmptyHost,
            };
        }
        const parsed = parseHostCow(host_slice);
        if (!parsed.ok) {
            return FileHostResult {
                ok: false,
                is_empty: false,
                host: Host.domain(""),
                remaining: rem,
                err: parsed.err,
            };
        }
        if (parsed.host.isDomain() && bytesEq(parsed.host.domainStr(), "localhost")) {
            return FileHostResult {
                ok: true,
                is_empty: true,
                host: Host.domain(""),
                remaining: rem,
                err: ParseError.EmptyHost,
            };
        }
        return FileHostResult {
            ok: true,
            is_empty: false,
            host: parsed.host,
            remaining: rem,
            err: ParseError.EmptyHost,
        };
    }

    /// Parses a `file://` host and subsequent path.
    ///
    /// Mirrors `Parser::parse_file_host` (`url-2.5.8/src/parser.rs:1057-1080`).
    pub fn parse_file_host(*_, input: Input, scheme_type: SchemeType, scheme_end: u32): UrlParseResult {
        * = _.serialization.pushStr("//");
        const host_start = _.serialization.len as u32;
        const fh = Parser.file_host(input);
        if (!fh.ok) {
            return UrlParseResult.failure(fh.err);
        }
        let host = HostInternal.None;
        if (!fh.is_empty) {
            let hbuf: [256]u8 = undefined;
            const hlen = fh.host.formatInto(hbuf[0..256]);
            * = _.serialization.pushStr(hbuf[0..hlen]);
            host = fh.host.toInternal();
        }
        const host_end = _.serialization.len as u32;
        const path_start = host_end;
        let has_host = !fh.is_empty;
        const rem = _.parse_path_start(scheme_type, &has_host, path_start as usize, fh.remaining);
        return _.with_query_and_fragment(
            scheme_end,
            host_start,
            host_start,
            host_end,
            host,
            null,
            path_start,
            rem,
        );
    }

    /// Parses a decimal port number (`0..=65535`), stripping it if equal to `default_port_val`.
    ///
    /// Mirrors `Parser::parse_port` (`url-2.5.8/src/parser.rs:1114-1148`).
    pub static fn parse_port(
        input_in: Input,
        default_port_val: u16?,
        context: Context,
    ): PortParseResult {
        let port_acc: u32 = 0;
        let has_digits = false;
        let rem = Input { data: input_in.data, pos: input_in.pos };

        while (true) {
            const save_pos = rem.pos;
            const b_opt = rem.nextByte();
            if (b_opt == null) {
                break;
            }
            const b = b_opt ?? 0;
            if (isDigit(b)) {
                has_digits = true;
                port_acc = port_acc * 10 + ((b - 0x30) as u32);
                if (port_acc > 65535) {
                    return PortParseResult {
                        ok: false,
                        port: null,
                        remaining: rem,
                        err: ParseError.InvalidPort,
                    };
                }
            } else if (context == Context.UrlParser
                && (b == 0x2F || b == 0x5C || b == 0x3F || b == 0x23)) {
                rem.pos = save_pos;
                break;
            } else if (context == Context.Setter) {
                rem.pos = save_pos;
                break;
            } else {
                return PortParseResult {
                    ok: false,
                    port: null,
                    remaining: rem,
                    err: ParseError.InvalidPort,
                };
            }
        }

        if (!has_digits) {
            return PortParseResult {
                ok: true,
                port: null,
                remaining: rem,
                err: ParseError.EmptyHost,
            };
        }

        const p_u16 = port_acc as u16;
        if (dp := default_port_val) {
            if (dp == p_u16) {
                return PortParseResult {
                    ok: true,
                    port: null,
                    remaining: rem,
                    err: ParseError.EmptyHost,
                };
            }
        }
        return PortParseResult {
            ok: true,
            port: p_u16,
            remaining: rem,
            err: ParseError.EmptyHost,
        };
    }

    /// Parses the start of a hierarchical path component.
    ///
    /// Mirrors `Parser::parse_path_start` (`url-2.5.8/src/parser.rs:1150-1187`).
    pub fn parse_path_start(
        *_,
        scheme_type: SchemeType,
        has_host: *bool,
        path_start: usize,
        input_in: Input,
    ): Input {
        let input = Input { data: input_in.data, pos: input_in.pos };
        const first = input.splitFirst();
        if (c := first.first) {
            if (schemeTypeIsSpecial(scheme_type)) {
                if (c == 0x5C) {
                    _.log_violation(SyntaxViolation.Backslash);
                }
                if (c == 0x2F || c == 0x5C) {
                    input = first.remaining;
                }
                return _.parse_path(scheme_type, has_host, path_start, input);
            }
            if (c == 0x3F || c == 0x23) {
                return input;
            }
            if (c == 0x2F) {
                input = first.remaining;
            }
            return _.parse_path(scheme_type, has_host, path_start, input);
        }
        if (schemeTypeIsSpecial(scheme_type)) {
            * = _.serialization.pushByte(0x2F);
        }
        return input;
    }

    /// Parses hierarchical path segments with `.` and `..` dot-segment normalization
    /// and percent-encoding.
    ///
    /// Mirrors `Parser::parse_path` (`url-2.5.8/src/parser.rs:1189-1382`).
    pub fn parse_path(
        *_,
        scheme_type: SchemeType,
        has_host: *bool,
        path_start: usize,
        input_in: Input,
    ): Input {
        let input = Input { data: input_in.data, pos: input_in.pos };
        const encode_kind = if (_.context == Context.PathSegmentSetter) {
            if (schemeTypeIsSpecial(scheme_type)) { EncodeSetKind.SpecialPathSegment } else { EncodeSetKind.PathSegment }
        } else {
            EncodeSetKind.Path
        };

        while (true) {
            let seg_buf: [512]u8 = undefined;
            let seg_len: usize = 0;
            let ended_by_sep = false;

            while (true) {
                const save_pos = input.pos;
                const u = input.nextUtf8();
                if (!u.ok) {
                    break;
                }
                const cp = u.codepoint;
                if (_.context != Context.PathSegmentSetter) {
                    if (cp == 0x3F || cp == 0x23) {
                        input.pos = save_pos;
                        break;
                    }
                    if (cp == 0x2F || (schemeTypeIsSpecial(scheme_type) && cp == 0x5C)) {
                        if (cp == 0x5C) {
                            _.log_violation(SyntaxViolation.Backslash);
                        }
                        ended_by_sep = true;
                        break;
                    }
                }
                _.checkUrlCodePoint(cp, input);
                let bi: usize = 0;
                while (bi < u.bytes.len) {
                    const b = u.bytes[bi];
                    if (shouldPercentEncode(b, encode_kind)) {
                        if (seg_len + 3 <= 512) {
                            seg_buf[seg_len] = 0x25;
                            seg_buf[seg_len + 1] = hexDigitUpper((b >> 4) & 0x0F);
                            seg_buf[seg_len + 2] = hexDigitUpper(b & 0x0F);
                            seg_len = seg_len + 3;
                        }
                    } else if (seg_len < 512) {
                        seg_buf[seg_len] = b;
                        seg_len = seg_len + 1;
                    }
                    bi = bi + 1;
                }
            }

            const seg = seg_buf[0..seg_len];

            if (_.context != Context.PathSegmentSetter && isDoubleDotSegment(seg)) {
                _.shorten_path(scheme_type, path_start);
                if (!ended_by_sep && !_.serialization.endsWithByte(0x2F)) {
                    * = _.serialization.pushByte(0x2F);
                }
            } else if (_.context != Context.PathSegmentSetter && isSingleDotSegment(seg)) {
                if (!ended_by_sep && _.serialization.len == path_start) {
                    * = _.serialization.pushByte(0x2F);
                }
            } else {
                if (schemeTypeIsFile(scheme_type) && _.serialization.len == path_start
                    && is_windows_drive_letter(seg)) {
                    // Normalize `C|` to `C:`
                    seg_buf[1] = 0x3A;
                    if (has_host.*) {
                        _.log_violation(SyntaxViolation.FileWithHostAndWindowsDrive);
                        has_host.* = false;
                    }
                }
                if (_.context != Context.PathSegmentSetter) {
                    if (_.serialization.len == path_start || !_.serialization.endsWithByte(0x2F)) {
                        * = _.serialization.pushByte(0x2F);
                    }
                }
                * = _.serialization.pushStr(seg_buf[0..seg_len]);
                if (ended_by_sep) {
                    * = _.serialization.pushByte(0x2F);
                }
            }

            if (!ended_by_sep) {
                break;
            }
        }

        if (schemeTypeIsSpecial(scheme_type) && _.serialization.len == path_start) {
            * = _.serialization.pushByte(0x2F);
        }

        return input;
    }

    /// Returns `true` if the trailing `/` at `serialization.len - 1` can be removed
    /// without violating `path_start`.
    pub static fn last_slash_can_be_removed(serialization: []const u8, path_start: usize): bool {
        if (serialization.len <= path_start + 1) {
            return false;
        }
        return serialization[serialization.len - 1] == 0x2F;
    }

    /// Shortens the path by removing the last segment per WHATWG URL Standard,
    /// preserving a normalized Windows drive letter on `file:` URLs.
    ///
    /// Mirrors `Parser::shorten_path` (`url-2.5.8/src/parser.rs:1397-1411`).
    pub fn shorten_path(*_, scheme_type: SchemeType, path_start: usize) {
        if (_.serialization.len <= path_start) {
            return;
        }
        if (schemeTypeIsFile(scheme_type)) {
            const path_slice = _.serialization.sliceRange(path_start, _.serialization.len);
            if (path_slice.len == 3 && path_slice[0] == 0x2F
                && is_normalized_windows_drive_letter(path_slice[1..3])) {
                return;
            }
        }
        _.pop_path(scheme_type, path_start);
    }

    /// Removes the last segment from `_.serialization` starting at `path_start`.
    ///
    /// Mirrors `Parser::pop_path` (`url-2.5.8/src/parser.rs:1413-1425`).
    pub fn pop_path(*_, scheme_type: SchemeType, path_start: usize) {
        if (_.serialization.len <= path_start) {
            return;
        }
        if (_.serialization.endsWithByte(0x2F) && _.serialization.len > path_start + 1) {
            * = _.serialization.pop();
        }
        if (rel := _.serialization.rfindByteFrom(path_start, 0x2F)) {
            _.serialization.truncate(path_start + rel + 1);
        } else {
            _.serialization.truncate(path_start);
            if (schemeTypeIsSpecial(scheme_type)) {
                * = _.serialization.pushByte(0x2F);
            }
        }
    }

    /// Parses an opaque (cannot-be-a-base) path up to `?` or `#`.
    ///
    /// Mirrors `Parser::parse_cannot_be_a_base_path` (`url-2.5.8/src/parser.rs:1427-1443`).
    pub fn parse_cannot_be_a_base_path(*_, input_in: Input): Input {
        let input = Input { data: input_in.data, pos: input_in.pos };
        while (true) {
            const save_pos = input.pos;
            const u = input.nextUtf8();
            if (!u.ok) {
                break;
            }
            if (u.codepoint == 0x3F || u.codepoint == 0x23) {
                input.pos = save_pos;
                break;
            }
            _.checkUrlCodePoint(u.codepoint, input);
            * = _.serialization.pushPercentEncoded(u.bytes, EncodeSetKind.Controls);
        }
        return input;
    }

    /// Parses optional `?query` and `#fragment` and constructs the final `Url`.
    ///
    /// Mirrors `Parser::with_query_and_fragment` (`url-2.5.8/src/parser.rs:1445-1513`).
    pub fn with_query_and_fragment(
        *_,
        scheme_end: u32,
        username_end: u32,
        host_start: u32,
        host_end: u32,
        host: HostInternal,
        port: u16?,
        path_start: u32,
        remaining: Input,
    ): UrlParseResult {
        const scheme_type = schemeTypeFrom(_.serialization.sliceRange(0, scheme_end as usize));
        let query_start: u32? = null;
        let fragment_start: u32? = null;

        let rem = remaining;
        if (after_q := rem.splitPrefixByte(0x3F)) {
            const q_res = _.parse_query(scheme_type, after_q);
            query_start = q_res.query_start;
            if (frag_rem := q_res.remaining) {
                const fs_opt = to_u32(_.serialization.len);
                if (fs_opt == null) {
                    return UrlParseResult.failure(ParseError.Overflow);
                }
                fragment_start = fs_opt;
                * = _.serialization.pushByte(0x23);
                _.parse_fragment(frag_rem);
            }
        } else if (after_f := rem.splitPrefixByte(0x23)) {
            const fs_opt = to_u32(_.serialization.len);
            if (fs_opt == null) {
                return UrlParseResult.failure(ParseError.Overflow);
            }
            fragment_start = fs_opt;
            * = _.serialization.pushByte(0x23);
            _.parse_fragment(after_f);
        }

        return UrlParseResult.success(Url {
            serialization: _.serialization,
            scheme_end: scheme_end,
            username_end: username_end,
            host_start: host_start,
            host_end: host_end,
            host: host,
            port: port,
            path_start: path_start,
            query_start: query_start,
            fragment_start: fragment_start,
        });
    }

    /// Parses `?query` starting immediately after `?`, returning `query_start` and optional `#fragment` input.
    ///
    /// Mirrors `Parser::parse_query` (`url-2.5.8/src/parser.rs:1544-1623`).
    pub fn parse_query(*_, scheme_type: SchemeType, input_in: Input): QueryParseResult {
        const q_start = _.serialization.len as u32;
        * = _.serialization.pushByte(0x3F); // '?'
        const encode_kind = if (schemeTypeIsSpecial(scheme_type)) {
            EncodeSetKind.SpecialQuery
        } else {
            EncodeSetKind.Query
        };

        let input = Input { data: input_in.data, pos: input_in.pos };
        while (true) {
            const u = input.nextUtf8();
            if (!u.ok) {
                break;
            }
            if (u.codepoint == 0x23) {
                return QueryParseResult {
                    query_start: q_start,
                    remaining: input,
                };
            }
            _.checkUrlCodePoint(u.codepoint, input);
            * = _.serialization.pushPercentEncoded(u.bytes, encode_kind);
        }
        return QueryParseResult {
            query_start: q_start,
            remaining: null,
        };
    }

    /// Builds a URL from `base_url` replacing only the `#fragment`.
    ///
    /// Mirrors `Parser::fragment_only` (`url-2.5.8/src/parser.rs:1625-1643`).
    pub fn fragment_only(*_, base_url: Url, input: Input): UrlParseResult {
        const before_frag = if (f := base_url.fragment_start) { f as usize } else { base_url.serialization.len };
        _.serialization.clear();
        * = _.serialization.pushStr(base_url.serialization.sliceRange(0, before_frag));
        const frag_start = _.serialization.len as u32;
        * = _.serialization.pushByte(0x23);
        _.parse_fragment(input);
        return UrlParseResult.success(Url {
            serialization: _.serialization,
            scheme_end: base_url.scheme_end,
            username_end: base_url.username_end,
            host_start: base_url.host_start,
            host_end: base_url.host_end,
            host: base_url.host,
            port: base_url.port,
            path_start: base_url.path_start,
            query_start: base_url.query_start,
            fragment_start: frag_start,
        });
    }

    /// Parses `#fragment` starting immediately after `#`, percent-encoding per `FRAGMENT`.
    ///
    /// Mirrors `Parser::parse_fragment` (`url-2.5.8/src/parser.rs:1645-1695`).
    pub fn parse_fragment(*_, input_in: Input) {
        let input = Input { data: input_in.data, pos: input_in.pos };
        while (true) {
            const u = input.nextUtf8();
            if (!u.ok) {
                break;
            }
            if (u.codepoint == 0) {
                _.log_violation(SyntaxViolation.NullInFragment);
            } else {
                _.checkUrlCodePoint(u.codepoint, input);
            }
            * = _.serialization.pushPercentEncoded(u.bytes, EncodeSetKind.Fragment);
        }
    }
}

/// Returns `true` if `h` is `HostInternal.None`.
pub fn matches_host_none(h: HostInternal): bool {
    return match (h) {
        HostInternal.None => true,
        _ => false,
    };
}
