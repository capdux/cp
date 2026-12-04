// Source: crates.io/url (https://github.com/servo/rust-url)
// @cap/url — Pure CP 1:1 implementation of the WHATWG URL Standard (`crates.io/url` 2.5.8).
//
// Modular architecture mirroring `url-2.5.8/src/`:
// - `whatwg_url.cp`   — Backward-compatible zero-allocation `WhatwgUrl` & `defaultPortForScheme`
// - `parser_types.cp` — `ParseError`, `SyntaxViolation`, `SchemeType`, `Context`, `Pattern`, `Input`
// - `host.cp`         — `Host`, `HostInternal`, `Ipv4Addr`, `Ipv6Addr`, `IpAddr`, RFC 5952 IPv6
// - `parser.cp`       — `Url`, `UrlBuf`, `Parser` WHATWG URL state machine
// - `slicing.cp`      — `Position`, `RangeArg`, `count_digits`, component slicing
// - `origin.cp`       — `Origin`, `OpaqueOrigin`, `url_origin`, ASCII/Unicode serialization
// - `path_segments.cp`— `PathSegmentsMut`, `PathSegmentsIter`
// - `url.cp`          — `ParseOptions`, `UrlQuery`, `QueryPairsIter`, full `Url` getters/setters & file paths
// - `quirks.cp`       — WHATWG DOM URL getters/setters & `InternalComponents`

/// Legacy backward-compatible zero-allocation WHATWG URL exports.
export {
    WhatwgUrl,
    defaultPortForScheme,
} from "./whatwg_url.cp";

/// Core parser types, error enums, syntax violations, `SchemeType`, `Pattern`, and `Input`.
export {
    FEATURE_STD,
    FEATURE_SERDE,
    FEATURE_EXPOSE_INTERNALS,
    hasStdSupport,
    EncodeSetKind,
    isControlByte,
    isFragmentEncodeByte,
    isPathEncodeByte,
    isUserinfoEncodeByte,
    isPathSegmentEncodeByte,
    isSpecialPathSegmentEncodeByte,
    isQueryEncodeByte,
    isSpecialQueryEncodeByte,
    shouldPercentEncode,
    hexDigitUpper,
    hexDigitValue,
    percentDecodeBytes,
    ParseError,
    UrlErrorDisplay,
    parseErrorFromIdna,
    ParseStatus,
    isAsciiTabOrNewlineByte,
    asciiTabOrNewline,
    SyntaxViolation,
    syntaxViolationDescription,
    ViolationCollector,
    SchemeType,
    schemeTypeIsSpecial,
    schemeTypeIsFile,
    schemeTypeFrom,
    default_port,
    Context,
    Pattern,
    BytePattern,
    StrPattern,
    SplitFirstResult,
    CountMatchingResult,
    NextUtf8Result,
    Input,
    is_url_code_point,
    check_url_code_point,
    c0_control_or_space,
    ascii_alpha,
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

/// Host parsing, IPv4/IPv6 types, and RFC 5952 IPv6 serialization.
export {
    Ipv4Addr,
    Ipv6Addr,
    IpAddr,
    HostInternal,
    HostKind,
    Host,
    HostParseResult,
    HostFormat,
    parseHostCow,
    isForbiddenOpaqueHostByte,
    parseOpaqueHostCow,
    ZeroSequenceRange,
    finishSequence,
    longest_zero_sequence,
    write_ipv6,
    Ipv4NumberResult,
    parse_ipv4number,
    ends_in_a_number,
    Ipv4ParseResult,
    parse_ipv4addr,
    Ipv6ParseResult,
    parse_ipv6addr,
} from "./host.cp";

/// Core `Url`, `UrlBuf`, and WHATWG state-machine `Parser`.
export {
    URL_BUF_CAPACITY,
    UrlBuf,
    Url,
    UrlParseResult,
    SchemeParseResult,
    UserinfoParseResult,
    HostInputParseResult,
    HostPortParseResult,
    PortParseResult,
    FileHostResult,
    QueryParseResult,
    Parser,
    matches_host_none,
} from "./parser.cp";

/// Component-based URL slicing (`Position` & `RangeArg`).
export {
    count_digits,
    Position,
    url_position_index,
    url_slice_full,
    url_slice_from,
    url_slice_to,
    url_slice_range,
    RangeArg,
    U32Range,
    U32RangeFrom,
    U32RangeTo,
} from "./slicing.cp";

/// Origin calculation and ASCII/Unicode serialization.
export {
    OpaqueOrigin,
    OriginKind,
    Origin,
    url_origin,
} from "./origin.cp";

/// Hierarchical path segment iteration and mutation.
export {
    PathSegmentsIter,
    PathSegmentsMut,
} from "./path_segments.cp";

/// High-level `Url` API, `ParseOptions`, `UrlQuery`, `QueryPairsIter`, and file path conversion.
export {
    ParseOptions,
    url_options,
    url_parse,
    QueryParam,
    url_parse_with_params,
    url_join,
    InvariantCheckResult,
    checkInvariantAssert,
    checkInvariantAssertEqU8,
    checkInvariantAssertEqU32,
    url_check_invariants,
    url_as_str,
    url_get_origin,
    url_scheme,
    url_is_special,
    url_has_authority,
    url_authority,
    url_cannot_be_a_base,
    url_username,
    url_password,
    url_has_host,
    url_host_str,
    url_host,
    url_domain,
    url_port,
    url_port_or_known_default,
    url_path,
    url_path_segments,
    url_query,
    url_fragment,
    url_make_relative,
    formUrlDecode,
    formUrlEncodeAppend,
    QueryPairsIter,
    url_query_pairs,
    UrlQuery,
    url_query_pairs_mut,
    url_set_fragment,
    url_set_query,
    url_set_path,
    url_path_segments_mut,
    url_set_port,
    url_set_port_internal,
    url_set_host_internal,
    url_set_host,
    url_set_ip_host,
    url_set_username,
    url_set_password,
    url_set_scheme,
    path_to_file_url_segments_posix,
    path_to_file_url_segments_windows,
    url_from_file_path,
    url_from_directory_path,
    file_url_segments_to_pathbuf_posix,
    file_url_segments_to_pathbuf_windows,
    url_to_file_path,
    UrlCompare,
} from "./url.cp";

/// WHATWG DOM URL API (`quirks`).
export {
    InternalComponents,
    internal_components,
    quirks_domain_to_ascii,
    quirks_domain_to_unicode,
    quirks_href,
    quirks_set_href,
    quirks_origin,
    quirks_protocol,
    quirks_set_protocol,
    quirks_username,
    quirks_set_username,
    quirks_password,
    quirks_set_password,
    quirks_host,
    quirks_set_host,
    quirks_hostname,
    quirks_set_hostname,
    quirks_port,
    quirks_set_port,
    quirks_pathname,
    quirks_set_pathname,
    quirks_search,
    quirks_set_search,
    quirks_hash,
    quirks_set_hash,
} from "./quirks.cp";
