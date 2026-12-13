// Type definitions for CP

export fn defaultPortForScheme(scheme: string): i32;
export class WhatwgUrl {
    scheme: [32]u8,
    scheme_len: usize,
    username: [128]u8,
    username_len: usize,
    password: [128]u8,
    password_len: usize,
    host: [256]u8,
    host_len: usize,
    port: i32,
    path: [512]u8,
    path_len: usize,
    query: [512]u8,
    query_len: usize,
    fragment: [256]u8,
    fragment_len: usize,
    has_authority: bool,
    has_query: bool,
    has_fragment: bool,
    ok: bool,
    fn invalid(): WhatwgUrl;
    fn schemeStr(): &[]u8;
    fn usernameStr(): &[]u8;
    fn passwordStr(): &[]u8;
    fn hostStr(): &[]u8;
    fn pathStr(): &[]u8;
    fn queryStr(): &[]u8;
    fn fragmentStr(): &[]u8;
    fn effectivePort(): i32;
    fn parse(input: string): WhatwgUrl;
    fn join(base: WhatwgUrl, rel: string): WhatwgUrl;
    fn toStr(out: []u8): usize;
    fn origin(out: []u8): usize;
}

export { WhatwgUrl, defaultPortForScheme };
export fn hasStdSupport(): bool;
export fn hasStdSupport(): bool;
export enum EncodeSetKind {
    Controls,
    Fragment,
    Path,
    Userinfo,
    PathSegment,
    SpecialPathSegment,
    Query,
    SpecialQuery
}

export fn isControlByte(b: u8): bool;
export fn isFragmentEncodeByte(b: u8): bool;
export fn isPathEncodeByte(b: u8): bool;
export fn isUserinfoEncodeByte(b: u8): bool;
export fn isPathSegmentEncodeByte(b: u8): bool;
export fn isSpecialPathSegmentEncodeByte(b: u8): bool;
export fn isQueryEncodeByte(b: u8): bool;
export fn isSpecialQueryEncodeByte(b: u8): bool;
export fn shouldPercentEncode(b: u8, kind: EncodeSetKind): bool;
export fn hexDigitUpper(nibble: u8): u8;
export fn hexDigitValue(b: u8): i32;
export fn percentDecodeBytes(input: &[]u8, out: []u8): usize;
export enum ParseError {
    EmptyHost,
    IdnaError,
    InvalidPort,
    InvalidIpv4Address,
    InvalidIpv6Address,
    InvalidDomainCharacter,
    RelativeUrlWithoutBase,
    RelativeUrlWithCannotBeABaseBase,
    SetHostOnCannotBeABaseUrl,
    Overflow
}

export trait UrlErrorDisplay {
    fn display_str(): &[]u8;
}

export fn parseErrorFromIdna(): ParseError;
export class ParseStatus {
    ok: bool,
    err: ParseError,
    fn success(): ParseStatus;
    fn failure(e: ParseError): ParseStatus;
}

export fn isAsciiTabOrNewlineByte(b: u8): bool;
export fn asciiTabOrNewline(ch: u32): bool;
export enum SyntaxViolation {
    Backslash,
    C0SpaceIgnored,
    EmbeddedCredentials,
    ExpectedDoubleSlash,
    ExpectedFileDoubleSlash,
    FileWithHostAndWindowsDrive,
    NonUrlCodePoint,
    NullInFragment,
    PercentDecode,
    TabOrNewlineIgnored,
    UnencodedAtSign
}

export fn syntaxViolationDescription(v: SyntaxViolation): &[]u8;
export class ViolationCollector {
    items: [64]SyntaxViolation,
    len: usize,
    overflowed: bool,
    fn new(): ViolationCollector;
    fn record(_: auto, v: SyntaxViolation);
    fn asSlice(): &[]SyntaxViolation;
    fn clear(_: auto);
    fn isEmpty(): bool;
}

export enum SchemeType {
    File,
    SpecialNotFile,
    NotSpecial
}

export fn schemeTypeIsSpecial(st: SchemeType): bool;
export fn schemeTypeIsFile(st: SchemeType): bool;
export fn schemeTypeFrom(s: &[]u8): SchemeType;
export fn default_port(scheme: &[]u8): u16?;
export enum Context {
    UrlParser,
    Setter,
    PathSegmentSetter
}

export trait Pattern {
    fn split_prefix(input: &mut Input): bool;
}

export class BytePattern {
    ch: u8,
    fn new(ch: u8): BytePattern;
}

export class StrPattern {
    prefix: &[]u8,
    fn new(prefix: &[]u8): StrPattern;
}

export class SplitFirstResult {
    first: u8?,
    remaining: Input,
}

export class CountMatchingResult {
    count: u32,
    remaining: Input,
}

export class NextUtf8Result {
    codepoint: u32,
    bytes: &[]u8,
    ok: bool,
}

export class Input {
    data: &[]u8,
    pos: usize,
    fn new_no_trim(input: &[]u8): Input;
    fn new_trim_tab_and_newlines(original_input: &[]u8, collector: (&mut ViolationCollector)?): Input;
    fn new_trim_c0_control_and_space(original_input: &[]u8, collector: (&mut ViolationCollector)?): Input;
    fn asStr(): &[]u8;
    fn sizeHintMax(): usize;
    fn nextByte(_: auto): u8?;
    fn nextUtf8(_: auto): NextUtf8Result;
    fn is_empty(): bool;
    fn startsWithByte(ch: u8): bool;
    fn startsWithStr(prefix: &[]u8): bool;
    fn splitPrefixByte(ch: u8): Input?;
    fn splitPrefixStr(prefix: &[]u8): Input?;
    fn splitFirst(): SplitFirstResult;
    fn countMatchingSlashes(allow_backslash: bool): CountMatchingResult;
}

export fn is_url_code_point(c: u32): bool;
export fn check_url_code_point(col: &mut ViolationCollector, c: u32, input: Input);
export fn c0_control_or_space(ch: u32): bool;
export fn ascii_alpha(ch: u8): bool;
export fn to_u32(i: usize): u32?;
export fn is_normalized_windows_drive_letter(segment: &[]u8): bool;
export fn is_windows_drive_letter(segment: &[]u8): bool;
export fn path_starts_with_windows_drive_letter(s: &[]u8): bool;
export fn starts_with_windows_drive_letter(s: &[]u8): bool;
export fn starts_with_windows_drive_letter_segment(input: Input): bool;
export fn fast_u16_to_str(buf: &mut [5]u8, value: u16): usize;
export fn isSingleDotSegment(seg: &[]u8): bool;
export fn isDoubleDotSegment(seg: &[]u8): bool;
export class Ipv4Addr {
    octets_buf: [4]u8,
    fn new(a: u8, b: u8, c: u8, d: u8): Ipv4Addr;
    fn fromU32(ip: u32): Ipv4Addr;
    fn octets(): [4]u8;
    fn toU32(): u32;
    fn isLoopback(): bool;
    fn isUnspecified(): bool;
    fn formatInto(out: []u8): usize;
}

export class Ipv6Addr {
    segs: [8]u16,
    fn new(a: u16, b: u16, c: u16, d: u16, e: u16, f: u16, g: u16, h: u16): Ipv6Addr;
    fn segments(): [8]u16;
    fn isLoopback(): bool;
    fn isUnspecified(): bool;
    fn formatInto(out: []u8): usize;
}

export enum IpAddr {
    V4,
    V6
}

export enum HostInternal {
    None,
    Domain,
    Ipv4,
    Ipv6
}

export enum HostKind {
    Domain,
    Ipv4,
    Ipv6
}

export class Host {
    kind: HostKind,
    domain_buf: [256]u8,
    domain_len: usize,
    ipv4: Ipv4Addr,
    ipv6: Ipv6Addr,
    fn domain(s: &[]u8): Host;
    fn fromIpv4(addr: Ipv4Addr): Host;
    fn fromIpv6(addr: Ipv6Addr): Host;
    fn isDomain(): bool;
    fn isIpv4(): bool;
    fn isIpv6(): bool;
    fn domainStr(): &[]u8;
    fn toInternal(): HostInternal;
    fn equals(other: Host): bool;
    fn formatInto(out: []u8): usize;
    fn parse(input: &[]u8): HostParseResult;
    fn parse_opaque(input: &[]u8): HostParseResult;
}

export class HostParseResult {
    ok: bool,
    host: Host,
    err: ParseError,
    fn success(h: Host): HostParseResult;
    fn failure(e: ParseError): HostParseResult;
}

export trait HostFormat {
    fn write_host(out: []u8): usize;
}

export fn parseHostCow(input: &[]u8): HostParseResult;
export fn isForbiddenOpaqueHostByte(b: u8): bool;
export fn parseOpaqueHostCow(input: &[]u8): HostParseResult;
export fn finishSequence(state: &mut ZeroSeqState, end_idx: i32);
export class ZeroSequenceRange {
    start: i32,
    end: i32,
}

export fn longest_zero_sequence(pieces: [8]u16): ZeroSequenceRange;
export fn write_ipv6(addr: Ipv6Addr, out: []u8): usize;
export class Ipv4NumberResult {
    ok: bool,
    overflow: bool,
    value: u32,
}

export fn parse_ipv4number(input_in: &[]u8): Ipv4NumberResult;
export fn ends_in_a_number(input: &[]u8): bool;
export class Ipv4ParseResult {
    ok: bool,
    addr: Ipv4Addr,
    err: ParseError,
}

export fn parse_ipv4addr(input: &[]u8): Ipv4ParseResult;
export class Ipv6ParseResult {
    ok: bool,
    addr: Ipv6Addr,
    err: ParseError,
}

export fn parse_ipv6addr(input: &[]u8): Ipv6ParseResult;
export class UrlBuf {
    data: [4096]u8,
    len: usize,
    fn new(): UrlBuf;
    fn fromStr(s: &[]u8): UrlBuf;
    fn asStr(): &[]u8;
    fn sliceRange(start: usize, end: usize): &[]u8;
    fn byteAt(idx: usize): u8;
    fn pushByte(_: auto, b: u8): bool;
    fn pushStr(_: auto, s: &[]u8): bool;
    fn pushU16(_: auto, value: u16): bool;
    fn pushPercentEncoded(_: auto, s: &[]u8, kind: EncodeSetKind): bool;
    fn truncate(_: auto, new_len: usize);
    fn pop(_: auto): u8?;
    fn clear(_: auto);
    fn endsWithByte(b: u8): bool;
    fn rfindByteFrom(start_idx: usize, b: u8): usize?;
    fn replaceRange(_: auto, start: usize, end: usize, replacement: &[]u8): bool;
}

export class Url {
    serialization: UrlBuf,
    scheme_end: u32,
    username_end: u32,
    host_start: u32,
    host_end: u32,
    host: HostInternal,
    port: u16?,
    path_start: u32,
    query_start: u32?,
    fragment_start: u32?,
    fn emptyRecord(): Url;
    fn byte_at(i: u32): u8;
    fn sliceU32(start: u32, end: u32): &[]u8;
    fn sliceFromU32(start: u32): &[]u8;
    fn schemeStr(): &[]u8;
    fn hasAuthorityFlag(): bool;
    fn cannotBeABaseFlag(): bool;
}

export class UrlParseResult {
    ok: bool,
    url: Url,
    err: ParseError,
    fn success(u: Url): UrlParseResult;
    fn failure(e: ParseError): UrlParseResult;
}

export class SchemeParseResult {
    ok: bool,
    remaining: Input,
}

export class UserinfoParseResult {
    ok: bool,
    username_end: u32,
    host_start: u32,
    remaining: Input,
    err: ParseError,
}

export class HostInputParseResult {
    ok: bool,
    host: Host,
    remaining: Input,
    err: ParseError,
}

export class HostPortParseResult {
    ok: bool,
    host: HostInternal,
    host_end: u32,
    port: u16?,
    remaining: Input,
    err: ParseError,
}

export class PortParseResult {
    ok: bool,
    port: u16?,
    remaining: Input,
    err: ParseError,
}

export class FileHostResult {
    ok: bool,
    is_empty: bool,
    host: Host,
    remaining: Input,
    err: ParseError,
}

export class QueryParseResult {
    query_start: u32?,
    remaining: Input?,
}

export class Parser {
    serialization: UrlBuf,
    has_base_url: bool,
    base_url: Url,
    violation_collector: (&mut ViolationCollector)?,
    context: Context,
    fn new(base_url: Url?, violation_collector: (&mut ViolationCollector)?): Parser;
    fn for_setter(serialization: UrlBuf): Parser;
    fn log_violation(v: SyntaxViolation);
    fn log_violation_if(v: SyntaxViolation, cond: bool);
    fn checkUrlCodePoint(c: u32, input: Input);
    fn parse_url(_: auto, input_str: &[]u8): UrlParseResult;
    fn parse_scheme(_: auto, input_in: Input): SchemeParseResult;
    fn parse_with_scheme(_: auto, input: Input): UrlParseResult;
    fn parse_non_special(_: auto, input: Input, scheme_type: SchemeType, scheme_end: u32): UrlParseResult;
    fn parse_file(_: auto, input_in: Input, scheme_type: SchemeType, has_base: bool, base_url: Url): UrlParseResult;
    fn parse_relative(_: auto, input: Input, base_url: Url): UrlParseResult;
    fn after_double_slash(_: auto, input: Input, scheme_type: SchemeType, scheme_end: u32): UrlParseResult;
    fn parse_userinfo(_: auto, input_in: Input, scheme_type: SchemeType): UserinfoParseResult;
    fn parse_host_and_port(_: auto, input: Input, scheme_end: u32, scheme_type: SchemeType): HostPortParseResult;
    fn parse_host(input_in: Input, scheme_type: SchemeType): HostInputParseResult;
    fn file_host(input_in: Input): FileHostResult;
    fn parse_file_host(_: auto, input: Input, scheme_type: SchemeType, scheme_end: u32): UrlParseResult;
    fn parse_port(input_in: Input, default_port_val: u16?, context: Context): PortParseResult;
    fn parse_path_start(_: auto, scheme_type: SchemeType, has_host: &mut bool, path_start: usize, input_in: Input): Input;
    fn parse_path(_: auto, scheme_type: SchemeType, has_host: &mut bool, path_start: usize, input_in: Input): Input;
    fn last_slash_can_be_removed(serialization: &[]u8, path_start: usize): bool;
    fn shorten_path(_: auto, scheme_type: SchemeType, path_start: usize);
    fn pop_path(_: auto, scheme_type: SchemeType, path_start: usize);
    fn parse_cannot_be_a_base_path(_: auto, input_in: Input): Input;
    fn with_query_and_fragment(_: auto, scheme_end: u32, username_end: u32, host_start: u32, host_end: u32, host: HostInternal, port: u16?, path_start: u32, remaining: Input): UrlParseResult;
    fn parse_query(_: auto, scheme_type: SchemeType, input_in: Input): QueryParseResult;
    fn fragment_only(_: auto, base_url: Url, input: Input): UrlParseResult;
    fn parse_fragment(_: auto, input_in: Input);
}

export fn matches_host_none(h: HostInternal): bool;
export fn count_digits(n: u16): usize;
export enum Position {
    BeforeScheme,
    AfterScheme,
    BeforeUsername,
    AfterUsername,
    BeforePassword,
    AfterPassword,
    BeforeHost,
    AfterHost,
    BeforePort,
    AfterPort,
    BeforePath,
    AfterPath,
    BeforeQuery,
    AfterQuery,
    BeforeFragment,
    AfterFragment
}

export fn url_position_index(url: &Url, position: Position): usize;
export fn url_slice_full(url: &Url): &[]u8;
export fn url_slice_from(url: &Url, start: Position): &[]u8;
export fn url_slice_to(url: &Url, end: Position): &[]u8;
export fn url_slice_range(url: &Url, start: Position, end: Position): &[]u8;
export trait RangeArg {
    fn slice_of(s: &[]u8): &[]u8;
}

export class U32Range {
    start: u32,
    end: u32,
    fn new(start: u32, end: u32): U32Range;
}

export class U32RangeFrom {
    start: u32,
    fn new(start: u32): U32RangeFrom;
}

export class U32RangeTo {
    end: u32,
    fn new(end: u32): U32RangeTo;
}

export class OpaqueOrigin {
    id: usize,
    fn next(): OpaqueOrigin;
}

export enum OriginKind {
    Opaque,
    Tuple
}

export class Origin {
    kind: OriginKind,
    opaque_id: OpaqueOrigin,
    scheme_buf: [32]u8,
    scheme_len: usize,
    host: Host,
    port: u16,
    fn new_opaque(): Origin;
    fn tuple(scheme: &[]u8, host: Host, port: u16): Origin;
    fn is_tuple(): bool;
    fn schemeStr(): &[]u8;
    fn equals(other: Origin): bool;
    fn ascii_serialization(out: []u8): usize;
    fn unicode_serialization(out: []u8): usize;
}

export fn url_origin(url: &Url): Origin;
export class PathSegmentsIter {
    path: &[]u8,
    pos: usize,
    done: bool,
    fn new(path: &[]u8): PathSegmentsIter;
    fn next(_: auto): (&[]u8)?;
}

export class PathSegmentsMut {
    url: &mut Url,
    after_first_slash: usize,
    after_path: UrlBuf,
    old_after_path_position: u32,
    finished: bool,
    fn new(url: &mut Url): PathSegmentsMut;
    fn finish(_: auto);
    fn clear(_: auto);
    fn pop_if_empty(_: auto);
    fn pop(_: auto);
    fn push(_: auto, segment: &[]u8);
    fn extend(_: auto, segments: &[]&[]u8);
}

export class ParseOptions {
    has_base_url: bool,
    base_url: Url,
    violation_collector: (&mut ViolationCollector)?,
    fn defaultOptions(): ParseOptions;
    fn with_base_url(new_base: Url?): ParseOptions;
    fn with_violation_collector(col: (&mut ViolationCollector)?): ParseOptions;
    fn parse(input: &[]u8): UrlParseResult;
}

export fn url_options(): ParseOptions;
export fn url_parse(input: &[]u8): UrlParseResult;
export class QueryParam {
    key: &[]u8,
    value: &[]u8,
    fn new(key: &[]u8, value: &[]u8): QueryParam;
}

export fn url_parse_with_params(input: &[]u8, params: &[]QueryParam): UrlParseResult;
export fn url_join(base: &Url, input: &[]u8): UrlParseResult;
export class InvariantCheckResult {
    ok: bool,
    message: &[]u8,
    fn pass(): InvariantCheckResult;
    fn fail(msg: &[]u8): InvariantCheckResult;
}

export fn checkInvariantAssert(cond: bool, msg: &[]u8): InvariantCheckResult;
export fn checkInvariantAssertEqU8(a: u8, b: u8, msg: &[]u8): InvariantCheckResult;
export fn checkInvariantAssertEqU32(a: u32, b: u32, msg: &[]u8): InvariantCheckResult;
export fn url_check_invariants(url: &Url): InvariantCheckResult;
export fn url_as_str(url: &Url): &[]u8;
export fn url_get_origin(url: &Url): Origin;
export fn url_scheme(url: &Url): &[]u8;
export fn url_is_special(url: &Url): bool;
export fn url_has_authority(url: &Url): bool;
export fn url_authority(url: &Url): &[]u8;
export fn url_cannot_be_a_base(url: &Url): bool;
export fn url_username(url: &Url): &[]u8;
export fn url_password(url: &Url): (&[]u8)?;
export fn url_has_host(url: &Url): bool;
export fn url_host_str(url: &Url): (&[]u8)?;
export fn url_host(url: &Url): Host?;
export fn url_domain(url: &Url): (&[]u8)?;
export fn url_port(url: &Url): u16?;
export fn url_port_or_known_default(url: &Url): u16?;
export fn url_path(url: &Url): &[]u8;
export fn url_path_segments(url: &Url): PathSegmentsIter?;
export fn url_query(url: &Url): (&[]u8)?;
export fn url_fragment(url: &Url): (&[]u8)?;
export fn url_make_relative(base: &Url, target: &Url, out: []u8): usize?;
export fn formUrlDecode(input: &[]u8, out: []u8): usize;
export fn formUrlEncodeAppend(buf: &mut UrlBuf, s: &[]u8);
export class QueryPairsIter {
    data: &[]u8,
    pos: usize,
    fn new(query: &[]u8): QueryPairsIter;
    fn nextRaw(_: auto): QueryParam?;
}

export fn url_query_pairs(url: &Url): QueryPairsIter;
export class UrlQuery {
    url: &mut Url,
    fragment: UrlBuf,
    has_fragment: bool,
    finished: bool,
    fn append_pair(_: auto, key: &[]u8, value: &[]u8);
    fn append_key_only(_: auto, key: &[]u8);
    fn clear(_: auto);
    fn extend_pairs(_: auto, pairs: &[]QueryParam);
    fn finish(_: auto);
    fn ensureQueryPrefix(_: auto);
    fn needsAmpersand(): bool;
}

export fn url_query_pairs_mut(url: &mut Url): UrlQuery;
export fn url_set_fragment(url: &mut Url, fragment: (&[]u8)?);
export fn url_set_query(url: &mut Url, query: (&[]u8)?);
export fn url_set_path(url: &mut Url, path: &[]u8);
export fn url_path_segments_mut(url: &mut Url): PathSegmentsMut?;
export fn url_set_port(url: &mut Url, port_in: u16?): bool;
export fn url_set_port_internal(url: &mut Url, port: u16?);
export fn url_set_host_internal(url: &mut Url, host: Host, update_port: bool, new_port: u16?);
export fn url_set_host(url: &mut Url, host_opt: (&[]u8)?): ParseError?;
export fn url_set_ip_host(url: &mut Url, address: IpAddr): bool;
export fn url_set_username(url: &mut Url, username: &[]u8): bool;
export fn url_set_password(url: &mut Url, password: (&[]u8)?): bool;
export fn url_set_scheme(url: &mut Url, new_scheme: &[]u8): bool;
export fn path_to_file_url_segments_posix(path: &[]u8): Url?;
export fn path_to_file_url_segments_windows(path: &[]u8): Url?;
export fn url_from_file_path(path: &[]u8): Url?;
export fn url_from_file_path(path: &[]u8): Url?;
export fn url_from_directory_path(path: &[]u8): Url?;
export fn file_url_segments_to_pathbuf_posix(url: &Url, out: []u8): usize?;
export fn file_url_segments_to_pathbuf_windows(url: &Url, out: []u8): usize?;
export fn url_to_file_path(url: &Url, out: []u8): usize?;
export fn url_to_file_path(url: &Url, out: []u8): usize?;
export trait UrlCompare {
    fn eq_url(other: &Url): bool;
    fn cmp_url(other: &Url): i32;
    fn hash_url(): u64;
}

export class InternalComponents {
    scheme_end: u32,
    username_end: u32,
    host_start: u32,
    host_end: u32,
    port: u16?,
    path_start: u32,
    query_start: u32?,
    fragment_start: u32?,
}

export fn internal_components(url: &Url): InternalComponents;
export fn quirks_domain_to_ascii(domain: &[]u8, out: []u8): usize;
export fn quirks_domain_to_unicode(domain: &[]u8, out: []u8): usize;
export fn quirks_href(url: &Url): &[]u8;
export fn quirks_set_href(url: &mut Url, value: &[]u8): ParseError?;
export fn quirks_origin(url: &Url, out: []u8): usize;
export fn quirks_protocol(url: &Url): &[]u8;
export fn quirks_set_protocol(url: &mut Url, new_protocol: &[]u8): bool;
export fn quirks_username(url: &Url): &[]u8;
export fn quirks_set_username(url: &mut Url, new_username: &[]u8): bool;
export fn quirks_password(url: &Url): &[]u8;
export fn quirks_set_password(url: &mut Url, new_password: &[]u8): bool;
export fn quirks_host(url: &Url): &[]u8;
export fn quirks_set_host(url: &mut Url, new_host: &[]u8): bool;
export fn quirks_hostname(url: &Url): &[]u8;
export fn quirks_set_hostname(url: &mut Url, new_hostname: &[]u8): bool;
export fn quirks_port(url: &Url): &[]u8;
export fn quirks_set_port(url: &mut Url, new_port: &[]u8): bool;
export fn quirks_pathname(url: &Url): &[]u8;
export fn quirks_set_pathname(url: &mut Url, new_pathname: &[]u8);
export fn quirks_search(url: &Url): &[]u8;
export fn quirks_set_search(url: &mut Url, new_search: &[]u8);
export fn quirks_hash(url: &Url): &[]u8;
export fn quirks_set_hash(url: &mut Url, new_hash: &[]u8);
