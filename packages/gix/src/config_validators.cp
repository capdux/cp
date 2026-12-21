// Source: crates.io/gix@0.91.0 (https://github.com/GitoxideLabs/gitoxide, MIT OR Apache-2.0)
// Typed configuration validators, enum parsers, and key-spec metadata dispatch.
// Ported from `src/config/tree/sections/{core,http,diff,gpg,merge,protocol,fetch,remote,gitoxide,extensions,status,ssh,notes}.rs`.

const std = @import("std");
import {
    GixError,
    GixErrorKind,
    GixList,
    ByteBuf,
    dupBytes,
    freeBytes,
    eqBytes,
    eqIgnoreAsciiCase,
    startsWith,
    endsWith,
    trimAsciiWhitespace,
} from "./types.cp";
import {
    parseConfigBool,
    parseConfigInt,
    parseConfigUint,
} from "./config_tree.cp";

// ---------------------------------------------------------------------------
// Core section typed enums & validators (`src/config/tree/sections/core.rs`)
// ---------------------------------------------------------------------------

pub enum CoreAbbrevMode {
    Auto,
    No,
    Fixed,
}

pub struct CoreAbbrevValue {
    pub mode: CoreAbbrevMode,
    pub length: usize,
    pub err: GixError,

    pub static fn okAuto() -> CoreAbbrevValue {
        return CoreAbbrevValue{ mode: CoreAbbrevMode.Auto, length: 0, err: GixError.ok() };
    }

    pub static fn okNo() -> CoreAbbrevValue {
        return CoreAbbrevValue{ mode: CoreAbbrevMode.No, length: 0, err: GixError.ok() };
    }

    pub static fn okFixed(len: usize) -> CoreAbbrevValue {
        return CoreAbbrevValue{ mode: CoreAbbrevMode.Fixed, length: len, err: GixError.ok() };
    }

    pub static fn fail(msg: []const u8) -> CoreAbbrevValue {
        return CoreAbbrevValue{
            mode: CoreAbbrevMode.Auto,
            length: 0,
            err: GixError.make(GixErrorKind.InvalidConfig, msg),
        };
    }

    pub fn isOk() -> bool {
        return _.err.isOk();
    }
}

/// Validate and parse `core.abbrev` (`auto`, `no`, or integer in `[4, max_hex_len]`).
pub fn validateCoreAbbrev(raw: []const u8, max_hex_len: usize) -> CoreAbbrevValue {
    const trimmed = trimAsciiWhitespace(raw);
    if (trimmed.len == 0 or eqIgnoreAsciiCase(trimmed, "auto")) {
        return CoreAbbrevValue.okAuto();
    }
    if (eqIgnoreAsciiCase(trimmed, "no") or eqIgnoreAsciiCase(trimmed, "false")) {
        return CoreAbbrevValue.okNo();
    }
    if (v := parseConfigUint(trimmed)) {
        const cap = if (max_hex_len < 4) 40 else max_hex_len;
        if (v < 4 or v > @as(u64, cap)) {
            return CoreAbbrevValue.fail("core.abbrev must be between 4 and hash hex length");
        }
        return CoreAbbrevValue.okFixed(@intCast(v));
    }
    return CoreAbbrevValue.fail("invalid core.abbrev value");
}

pub enum AutoCrlfMode {
    False,
    True,
    Input,
}

pub struct AutoCrlfRes {
    pub mode: AutoCrlfMode,
    pub err: GixError,
}

pub fn validateCoreAutoCrlf(raw: []const u8) -> AutoCrlfRes {
    const trimmed = trimAsciiWhitespace(raw);
    if (eqIgnoreAsciiCase(trimmed, "input")) {
        return AutoCrlfRes{ mode: AutoCrlfMode.Input, err: GixError.ok() };
    }
    if (b := parseConfigBool(trimmed)) {
        return AutoCrlfRes{
            mode: if (b) AutoCrlfMode.True else AutoCrlfMode.False,
            err: GixError.ok(),
        };
    }
    return AutoCrlfRes{
        mode: AutoCrlfMode.False,
        err: GixError.withDetail(GixErrorKind.InvalidConfig, "invalid core.autocrlf", trimmed),
    };
}

pub enum CoreEolMode {
    Lf,
    Crlf,
    Native,
}

pub struct CoreEolRes {
    pub mode: CoreEolMode,
    pub err: GixError,
}

pub fn validateCoreEol(raw: []const u8) -> CoreEolRes {
    const trimmed = trimAsciiWhitespace(raw);
    if (eqIgnoreAsciiCase(trimmed, "lf")) {
        return CoreEolRes{ mode: CoreEolMode.Lf, err: GixError.ok() };
    }
    if (eqIgnoreAsciiCase(trimmed, "crlf")) {
        return CoreEolRes{ mode: CoreEolMode.Crlf, err: GixError.ok() };
    }
    if (eqIgnoreAsciiCase(trimmed, "native") or trimmed.len == 0) {
        return CoreEolRes{ mode: CoreEolMode.Native, err: GixError.ok() };
    }
    return CoreEolRes{
        mode: CoreEolMode.Native,
        err: GixError.withDetail(GixErrorKind.InvalidConfig, "invalid core.eol", trimmed),
    };
}

pub enum CheckStatMode {
    Default,
    Minimal,
}

pub struct CheckStatRes {
    pub mode: CheckStatMode,
    pub err: GixError,
}

pub fn validateCoreCheckStat(raw: []const u8) -> CheckStatRes {
    const trimmed = trimAsciiWhitespace(raw);
    if (eqIgnoreAsciiCase(trimmed, "default") or trimmed.len == 0) {
        return CheckStatRes{ mode: CheckStatMode.Default, err: GixError.ok() };
    }
    if (eqIgnoreAsciiCase(trimmed, "minimal")) {
        return CheckStatRes{ mode: CheckStatMode.Minimal, err: GixError.ok() };
    }
    return CheckStatRes{
        mode: CheckStatMode.Default,
        err: GixError.withDetail(GixErrorKind.InvalidConfig, "invalid core.checkStat", trimmed),
    };
}

pub enum SafeCrlfMode {
    False,
    True,
    Warn,
}

pub struct SafeCrlfRes {
    pub mode: SafeCrlfMode,
    pub err: GixError,
}

pub fn validateCoreSafeCrlf(raw: []const u8) -> SafeCrlfRes {
    const trimmed = trimAsciiWhitespace(raw);
    if (eqIgnoreAsciiCase(trimmed, "warn")) {
        return SafeCrlfRes{ mode: SafeCrlfMode.Warn, err: GixError.ok() };
    }
    if (b := parseConfigBool(trimmed)) {
        return SafeCrlfRes{
            mode: if (b) SafeCrlfMode.True else SafeCrlfMode.False,
            err: GixError.ok(),
        };
    }
    return SafeCrlfRes{
        mode: SafeCrlfMode.False,
        err: GixError.withDetail(GixErrorKind.InvalidConfig, "invalid core.safecrlf", trimmed),
    };
}

pub enum LogAllRefUpdatesMode {
    False,
    True,
    Always,
}

pub struct LogAllRefUpdatesRes {
    pub mode: LogAllRefUpdatesMode,
    pub err: GixError,
}

pub fn validateCoreLogAllRefUpdates(raw: []const u8) -> LogAllRefUpdatesRes {
    const trimmed = trimAsciiWhitespace(raw);
    if (eqIgnoreAsciiCase(trimmed, "always")) {
        return LogAllRefUpdatesRes{ mode: LogAllRefUpdatesMode.Always, err: GixError.ok() };
    }
    if (b := parseConfigBool(trimmed)) {
        return LogAllRefUpdatesRes{
            mode: if (b) LogAllRefUpdatesMode.True else LogAllRefUpdatesMode.False,
            err: GixError.ok(),
        };
    }
    return LogAllRefUpdatesRes{
        mode: LogAllRefUpdatesMode.False,
        err: GixError.withDetail(GixErrorKind.InvalidConfig, "invalid core.logAllRefUpdates", trimmed),
    };
}

pub enum CoreSharedRepository {
    Umask,
    Group,
    All,
    Octal,
}

pub struct SharedRepoRes {
    pub kind: CoreSharedRepository,
    pub octal_mode: u32,
    pub err: GixError,
}

pub fn validateCoreSharedRepository(raw: []const u8) -> SharedRepoRes {
    const trimmed = trimAsciiWhitespace(raw);
    if (trimmed.len == 0 or eqIgnoreAsciiCase(trimmed, "umask") or eqIgnoreAsciiCase(trimmed, "false")) {
        return SharedRepoRes{ kind: CoreSharedRepository.Umask, octal_mode: 0, err: GixError.ok() };
    }
    if (eqIgnoreAsciiCase(trimmed, "group") or eqIgnoreAsciiCase(trimmed, "true")) {
        return SharedRepoRes{ kind: CoreSharedRepository.Group, octal_mode: 0o660, err: GixError.ok() };
    }
    if (eqIgnoreAsciiCase(trimmed, "all") or eqIgnoreAsciiCase(trimmed, "world") or eqIgnoreAsciiCase(trimmed, "everybody")) {
        return SharedRepoRes{ kind: CoreSharedRepository.All, octal_mode: 0o664, err: GixError.ok() };
    }
    if (trimmed[0] == '0' and trimmed.len >= 2 and trimmed.len <= 5) {
        let val: u32 = 0;
        let i: usize = 0;
        while (i < trimmed.len) {
            const c = trimmed[i];
            if (c < '0' or c > '7') {
                return SharedRepoRes{
                    kind: CoreSharedRepository.Umask,
                    octal_mode: 0,
                    err: GixError.withDetail(GixErrorKind.InvalidConfig, "invalid octal core.sharedRepository", trimmed),
                };
            }
            val = (val << 3) | @as(u32, c - '0');
            i += 1;
        }
        return SharedRepoRes{ kind: CoreSharedRepository.Octal, octal_mode: val, err: GixError.ok() };
    }
    return SharedRepoRes{
        kind: CoreSharedRepository.Umask,
        octal_mode: 0,
        err: GixError.withDetail(GixErrorKind.InvalidConfig, "invalid core.sharedRepository", trimmed),
    };
}

pub struct CoreRepoFormatRes {
    pub version: u32,
    pub err: GixError,
}

pub fn validateCoreRepositoryFormatVersion(raw: []const u8) -> CoreRepoFormatRes {
    const trimmed = trimAsciiWhitespace(raw);
    if (v := parseConfigUint(trimmed)) {
        if (v == 0 or v == 1) {
            return CoreRepoFormatRes{ version: @intCast(v), err: GixError.ok() };
        }
        return CoreRepoFormatRes{
            version: 0,
            err: GixError.withDetail(GixErrorKind.Unsupported, "unsupported core.repositoryFormatVersion", trimmed),
        };
    }
    return CoreRepoFormatRes{
        version: 0,
        err: GixError.withDetail(GixErrorKind.InvalidConfig, "invalid core.repositoryFormatVersion", trimmed),
    };
}

pub struct CoreDeltaBaseCacheLimitRes {
    pub bytes: u64,
    pub err: GixError,
}

pub fn validateCoreDeltaBaseCacheLimit(raw: []const u8) -> CoreDeltaBaseCacheLimitRes {
    const trimmed = trimAsciiWhitespace(raw);
    if (v := parseConfigUint(trimmed)) {
        return CoreDeltaBaseCacheLimitRes{ bytes: v, err: GixError.ok() };
    }
    return CoreDeltaBaseCacheLimitRes{
        bytes: 96 * 1024 * 1024,
        err: GixError.withDetail(GixErrorKind.InvalidConfig, "invalid core.deltaBaseCacheLimit", trimmed),
    };
}

pub struct CoreCompressionRes {
    pub level: i32,
    pub err: GixError,
}

pub fn validateCoreCompression(raw: []const u8) -> CoreCompressionRes {
    const trimmed = trimAsciiWhitespace(raw);
    if (v := parseConfigInt(trimmed)) {
        if (v >= -1 and v <= 9) {
            return CoreCompressionRes{ level: @intCast(v), err: GixError.ok() };
        }
        return CoreCompressionRes{
            level: -1,
            err: GixError.withDetail(GixErrorKind.InvalidConfig, "compression level out of range -1..9", trimmed),
        };
    }
    return CoreCompressionRes{
        level: -1,
        err: GixError.withDetail(GixErrorKind.InvalidConfig, "invalid compression level", trimmed),
    };
}

// ---------------------------------------------------------------------------
// HTTP section typed enums & validators (`src/config/tree/sections/http.rs`)
// ---------------------------------------------------------------------------

pub enum HttpProtocolVersion {
    Http1_1,
    Http2,
}

pub struct HttpVersionRes {
    pub version: HttpProtocolVersion,
    pub err: GixError,
}

pub fn validateHttpVersion(raw: []const u8) -> HttpVersionRes {
    const trimmed = trimAsciiWhitespace(raw);
    if (eqIgnoreAsciiCase(trimmed, "HTTP/1.1")) {
        return HttpVersionRes{ version: HttpProtocolVersion.Http1_1, err: GixError.ok() };
    }
    if (eqIgnoreAsciiCase(trimmed, "HTTP/2")) {
        return HttpVersionRes{ version: HttpProtocolVersion.Http2, err: GixError.ok() };
    }
    return HttpVersionRes{
        version: HttpProtocolVersion.Http2,
        err: GixError.withDetail(GixErrorKind.InvalidConfig, "invalid http.version", trimmed),
    };
}

pub enum HttpSslVersion {
    Default,
    TlsV1,
    SslV2,
    SslV3,
    TlsV1_0,
    TlsV1_1,
    TlsV1_2,
    TlsV1_3,
}

pub struct HttpSslVersionRes {
    pub version: HttpSslVersion,
    pub err: GixError,
}

pub fn validateHttpSslVersion(raw: []const u8) -> HttpSslVersionRes {
    const trimmed = trimAsciiWhitespace(raw);
    if (trimmed.len == 0 or eqIgnoreAsciiCase(trimmed, "default")) {
        return HttpSslVersionRes{ version: HttpSslVersion.Default, err: GixError.ok() };
    }
    if (eqIgnoreAsciiCase(trimmed, "tlsv1")) {
        return HttpSslVersionRes{ version: HttpSslVersion.TlsV1, err: GixError.ok() };
    }
    if (eqIgnoreAsciiCase(trimmed, "sslv2")) {
        return HttpSslVersionRes{ version: HttpSslVersion.SslV2, err: GixError.ok() };
    }
    if (eqIgnoreAsciiCase(trimmed, "sslv3")) {
        return HttpSslVersionRes{ version: HttpSslVersion.SslV3, err: GixError.ok() };
    }
    if (eqIgnoreAsciiCase(trimmed, "tlsv1.0")) {
        return HttpSslVersionRes{ version: HttpSslVersion.TlsV1_0, err: GixError.ok() };
    }
    if (eqIgnoreAsciiCase(trimmed, "tlsv1.1")) {
        return HttpSslVersionRes{ version: HttpSslVersion.TlsV1_1, err: GixError.ok() };
    }
    if (eqIgnoreAsciiCase(trimmed, "tlsv1.2")) {
        return HttpSslVersionRes{ version: HttpSslVersion.TlsV1_2, err: GixError.ok() };
    }
    if (eqIgnoreAsciiCase(trimmed, "tlsv1.3")) {
        return HttpSslVersionRes{ version: HttpSslVersion.TlsV1_3, err: GixError.ok() };
    }
    return HttpSslVersionRes{
        version: HttpSslVersion.Default,
        err: GixError.withDetail(GixErrorKind.InvalidConfig, "invalid http.sslVersion", trimmed),
    };
}

pub enum HttpFollowRedirects {
    Initial,
    All,
    None,
}

pub struct HttpFollowRedirectsRes {
    pub mode: HttpFollowRedirects,
    pub err: GixError,
}

pub fn validateHttpFollowRedirects(raw: []const u8) -> HttpFollowRedirectsRes {
    const trimmed = trimAsciiWhitespace(raw);
    if (eqIgnoreAsciiCase(trimmed, "initial")) {
        return HttpFollowRedirectsRes{ mode: HttpFollowRedirects.Initial, err: GixError.ok() };
    }
    if (b := parseConfigBool(trimmed)) {
        return HttpFollowRedirectsRes{
            mode: if (b) HttpFollowRedirects.All else HttpFollowRedirects.None,
            err: GixError.ok(),
        };
    }
    return HttpFollowRedirectsRes{
        mode: HttpFollowRedirects.Initial,
        err: GixError.withDetail(GixErrorKind.InvalidConfig, "invalid http.followRedirects", trimmed),
    };
}

pub enum HttpProxyAuthMethod {
    AnyAuth,
    Basic,
    Digest,
    Negotiate,
    Ntlm,
}

pub struct HttpProxyAuthMethodRes {
    pub method: HttpProxyAuthMethod,
    pub err: GixError,
}

pub fn validateHttpProxyAuthMethod(raw: []const u8) -> HttpProxyAuthMethodRes {
    const trimmed = trimAsciiWhitespace(raw);
    if (eqIgnoreAsciiCase(trimmed, "anyauth") or trimmed.len == 0) {
        return HttpProxyAuthMethodRes{ method: HttpProxyAuthMethod.AnyAuth, err: GixError.ok() };
    }
    if (eqIgnoreAsciiCase(trimmed, "basic")) {
        return HttpProxyAuthMethodRes{ method: HttpProxyAuthMethod.Basic, err: GixError.ok() };
    }
    if (eqIgnoreAsciiCase(trimmed, "digest")) {
        return HttpProxyAuthMethodRes{ method: HttpProxyAuthMethod.Digest, err: GixError.ok() };
    }
    if (eqIgnoreAsciiCase(trimmed, "negotiate")) {
        return HttpProxyAuthMethodRes{ method: HttpProxyAuthMethod.Negotiate, err: GixError.ok() };
    }
    if (eqIgnoreAsciiCase(trimmed, "ntlm")) {
        return HttpProxyAuthMethodRes{ method: HttpProxyAuthMethod.Ntlm, err: GixError.ok() };
    }
    return HttpProxyAuthMethodRes{
        method: HttpProxyAuthMethod.AnyAuth,
        err: GixError.withDetail(GixErrorKind.InvalidConfig, "invalid http.proxyAuthMethod", trimmed),
    };
}

pub struct HttpLowSpeedRes {
    pub limit_bytes_per_sec: u64,
    pub time_secs: u64,
    pub err: GixError,
}

pub fn validateHttpLowSpeed(limit_raw: []const u8, time_raw: []const u8) -> HttpLowSpeedRes {
    const lim = parseConfigUint(trimAsciiWhitespace(limit_raw)) orelse {
        return HttpLowSpeedRes{
            limit_bytes_per_sec: 0,
            time_secs: 0,
            err: GixError.withDetail(GixErrorKind.InvalidConfig, "invalid http.lowSpeedLimit", limit_raw),
        };
    };
    const tm = parseConfigUint(trimAsciiWhitespace(time_raw)) orelse {
        return HttpLowSpeedRes{
            limit_bytes_per_sec: 0,
            time_secs: 0,
            err: GixError.withDetail(GixErrorKind.InvalidConfig, "invalid http.lowSpeedTime", time_raw),
        };
    };
    return HttpLowSpeedRes{ limit_bytes_per_sec: lim, time_secs: tm, err: GixError.ok() };
}

// ---------------------------------------------------------------------------
// Diff & Merge section validators (`src/config/tree/sections/{diff,merge}.rs`)
// ---------------------------------------------------------------------------

pub enum DiffAlgorithmConfig {
    Myers,
    Minimal,
    Patience,
    Histogram,
}

pub struct DiffAlgorithmRes {
    pub algo: DiffAlgorithmConfig,
    pub err: GixError,
}

pub fn validateDiffAlgorithm(raw: []const u8) -> DiffAlgorithmRes {
    const trimmed = trimAsciiWhitespace(raw);
    if (eqIgnoreAsciiCase(trimmed, "myers") or eqIgnoreAsciiCase(trimmed, "default") or trimmed.len == 0) {
        return DiffAlgorithmRes{ algo: DiffAlgorithmConfig.Myers, err: GixError.ok() };
    }
    if (eqIgnoreAsciiCase(trimmed, "minimal")) {
        return DiffAlgorithmRes{ algo: DiffAlgorithmConfig.Minimal, err: GixError.ok() };
    }
    if (eqIgnoreAsciiCase(trimmed, "patience")) {
        return DiffAlgorithmRes{ algo: DiffAlgorithmConfig.Patience, err: GixError.ok() };
    }
    if (eqIgnoreAsciiCase(trimmed, "histogram")) {
        return DiffAlgorithmRes{ algo: DiffAlgorithmConfig.Histogram, err: GixError.ok() };
    }
    return DiffAlgorithmRes{
        algo: DiffAlgorithmConfig.Myers,
        err: GixError.withDetail(GixErrorKind.InvalidConfig, "invalid diff.algorithm", trimmed),
    };
}

pub enum DiffRenamesConfig {
    Disabled,
    Renames,
    Copies,
}

pub struct DiffRenamesRes {
    pub mode: DiffRenamesConfig,
    pub err: GixError,
}

pub fn validateDiffRenames(raw: []const u8) -> DiffRenamesRes {
    const trimmed = trimAsciiWhitespace(raw);
    if (eqIgnoreAsciiCase(trimmed, "copy") or eqIgnoreAsciiCase(trimmed, "copies")) {
        return DiffRenamesRes{ mode: DiffRenamesConfig.Copies, err: GixError.ok() };
    }
    if (b := parseConfigBool(trimmed)) {
        return DiffRenamesRes{
            mode: if (b) DiffRenamesConfig.Renames else DiffRenamesConfig.Disabled,
            err: GixError.ok(),
        };
    }
    return DiffRenamesRes{
        mode: DiffRenamesConfig.Renames,
        err: GixError.withDetail(GixErrorKind.InvalidConfig, "invalid diff.renames", trimmed),
    };
}

pub enum DiffSubmoduleMode {
    Short,
    Log,
    Diff,
}

pub struct DiffSubmoduleRes {
    pub mode: DiffSubmoduleMode,
    pub err: GixError,
}

pub fn validateDiffSubmodule(raw: []const u8) -> DiffSubmoduleRes {
    const trimmed = trimAsciiWhitespace(raw);
    if (eqIgnoreAsciiCase(trimmed, "short") or trimmed.len == 0) {
        return DiffSubmoduleRes{ mode: DiffSubmoduleMode.Short, err: GixError.ok() };
    }
    if (eqIgnoreAsciiCase(trimmed, "log")) {
        return DiffSubmoduleRes{ mode: DiffSubmoduleMode.Log, err: GixError.ok() };
    }
    if (eqIgnoreAsciiCase(trimmed, "diff")) {
        return DiffSubmoduleRes{ mode: DiffSubmoduleMode.Diff, err: GixError.ok() };
    }
    return DiffSubmoduleRes{
        mode: DiffSubmoduleMode.Short,
        err: GixError.withDetail(GixErrorKind.InvalidConfig, "invalid diff.submodule", trimmed),
    };
}

pub enum MergeConflictStyle {
    Merge,
    Diff3,
    ZDiff3,
}

pub struct MergeConflictStyleRes {
    pub style: MergeConflictStyle,
    pub err: GixError,
}

pub fn validateMergeConflictStyle(raw: []const u8) -> MergeConflictStyleRes {
    const trimmed = trimAsciiWhitespace(raw);
    if (eqIgnoreAsciiCase(trimmed, "merge") or trimmed.len == 0) {
        return MergeConflictStyleRes{ style: MergeConflictStyle.Merge, err: GixError.ok() };
    }
    if (eqIgnoreAsciiCase(trimmed, "diff3")) {
        return MergeConflictStyleRes{ style: MergeConflictStyle.Diff3, err: GixError.ok() };
    }
    if (eqIgnoreAsciiCase(trimmed, "zdiff3")) {
        return MergeConflictStyleRes{ style: MergeConflictStyle.ZDiff3, err: GixError.ok() };
    }
    return MergeConflictStyleRes{
        style: MergeConflictStyle.Merge,
        err: GixError.withDetail(GixErrorKind.InvalidConfig, "invalid merge.conflictStyle", trimmed),
    };
}

pub enum MergeFfMode {
    True,
    False,
    Only,
}

pub struct MergeFfRes {
    pub mode: MergeFfMode,
    pub err: GixError,
}

pub fn validateMergeFf(raw: []const u8) -> MergeFfRes {
    const trimmed = trimAsciiWhitespace(raw);
    if (eqIgnoreAsciiCase(trimmed, "only")) {
        return MergeFfRes{ mode: MergeFfMode.Only, err: GixError.ok() };
    }
    if (b := parseConfigBool(trimmed)) {
        return MergeFfRes{
            mode: if (b) MergeFfMode.True else MergeFfMode.False,
            err: GixError.ok(),
        };
    }
    return MergeFfRes{
        mode: MergeFfMode.True,
        err: GixError.withDetail(GixErrorKind.InvalidConfig, "invalid merge.ff", trimmed),
    };
}

// ---------------------------------------------------------------------------
// Protocol, Fetch, Remote, GPG, Extensions, Status, SSH, Notes validators
// ---------------------------------------------------------------------------

pub enum ProtocolVersionConfig {
    V0,
    V1,
    V2,
}

pub struct ProtocolVersionRes {
    pub version: ProtocolVersionConfig,
    pub err: GixError,
}

pub fn validateProtocolVersion(raw: []const u8) -> ProtocolVersionRes {
    const trimmed = trimAsciiWhitespace(raw);
    if (trimmed.len == 0 or eqBytes(trimmed, "2")) {
        return ProtocolVersionRes{ version: ProtocolVersionConfig.V2, err: GixError.ok() };
    }
    if (eqBytes(trimmed, "1")) {
        return ProtocolVersionRes{ version: ProtocolVersionConfig.V1, err: GixError.ok() };
    }
    if (eqBytes(trimmed, "0")) {
        return ProtocolVersionRes{ version: ProtocolVersionConfig.V0, err: GixError.ok() };
    }
    return ProtocolVersionRes{
        version: ProtocolVersionConfig.V2,
        err: GixError.withDetail(GixErrorKind.InvalidConfig, "invalid protocol.version", trimmed),
    };
}

pub enum ProtocolAllowPolicy {
    Always,
    Never,
    User,
}

pub struct ProtocolAllowRes {
    pub policy: ProtocolAllowPolicy,
    pub err: GixError,
}

pub fn validateProtocolAllow(raw: []const u8) -> ProtocolAllowRes {
    const trimmed = trimAsciiWhitespace(raw);
    if (eqIgnoreAsciiCase(trimmed, "always")) {
        return ProtocolAllowRes{ policy: ProtocolAllowPolicy.Always, err: GixError.ok() };
    }
    if (eqIgnoreAsciiCase(trimmed, "never")) {
        return ProtocolAllowRes{ policy: ProtocolAllowPolicy.Never, err: GixError.ok() };
    }
    if (eqIgnoreAsciiCase(trimmed, "user")) {
        return ProtocolAllowRes{ policy: ProtocolAllowPolicy.User, err: GixError.ok() };
    }
    return ProtocolAllowRes{
        policy: ProtocolAllowPolicy.User,
        err: GixError.withDetail(GixErrorKind.InvalidConfig, "invalid protocol.allow", trimmed),
    };
}

pub enum FetchNegotiationAlgorithm {
    Consecutive,
    Skipping,
    Noop,
}

pub struct FetchNegotiationRes {
    pub algo: FetchNegotiationAlgorithm,
    pub err: GixError,
}

pub fn validateFetchNegotiationAlgorithm(raw: []const u8) -> FetchNegotiationRes {
    const trimmed = trimAsciiWhitespace(raw);
    if (trimmed.len == 0 or eqIgnoreAsciiCase(trimmed, "consecutive") or eqIgnoreAsciiCase(trimmed, "default")) {
        return FetchNegotiationRes{ algo: FetchNegotiationAlgorithm.Consecutive, err: GixError.ok() };
    }
    if (eqIgnoreAsciiCase(trimmed, "skipping")) {
        return FetchNegotiationRes{ algo: FetchNegotiationAlgorithm.Skipping, err: GixError.ok() };
    }
    if (eqIgnoreAsciiCase(trimmed, "noop")) {
        return FetchNegotiationRes{ algo: FetchNegotiationAlgorithm.Noop, err: GixError.ok() };
    }
    return FetchNegotiationRes{
        algo: FetchNegotiationAlgorithm.Consecutive,
        err: GixError.withDetail(GixErrorKind.InvalidConfig, "invalid fetch.negotiationAlgorithm", trimmed),
    };
}

pub enum FetchRecurseSubmodules {
    No,
    OnDemand,
    Yes,
}

pub struct FetchRecurseSubmodulesRes {
    pub mode: FetchRecurseSubmodules,
    pub err: GixError,
}

pub fn validateFetchRecurseSubmodules(raw: []const u8) -> FetchRecurseSubmodulesRes {
    const trimmed = trimAsciiWhitespace(raw);
    if (eqIgnoreAsciiCase(trimmed, "on-demand")) {
        return FetchRecurseSubmodulesRes{ mode: FetchRecurseSubmodules.OnDemand, err: GixError.ok() };
    }
    if (b := parseConfigBool(trimmed)) {
        return FetchRecurseSubmodulesRes{
            mode: if (b) FetchRecurseSubmodules.Yes else FetchRecurseSubmodules.No,
            err: GixError.ok(),
        };
    }
    return FetchRecurseSubmodulesRes{
        mode: FetchRecurseSubmodules.OnDemand,
        err: GixError.withDetail(GixErrorKind.InvalidConfig, "invalid fetch.recurseSubmodules", trimmed),
    };
}

pub enum GpgFormatConfig {
    OpenPgp,
    X509,
    Ssh,
}

pub struct GpgFormatRes {
    pub fmt: GpgFormatConfig,
    pub err: GixError,
}

pub fn validateGpgFormat(raw: []const u8) -> GpgFormatRes {
    const trimmed = trimAsciiWhitespace(raw);
    if (trimmed.len == 0 or eqIgnoreAsciiCase(trimmed, "openpgp")) {
        return GpgFormatRes{ fmt: GpgFormatConfig.OpenPgp, err: GixError.ok() };
    }
    if (eqIgnoreAsciiCase(trimmed, "x509")) {
        return GpgFormatRes{ fmt: GpgFormatConfig.X509, err: GixError.ok() };
    }
    if (eqIgnoreAsciiCase(trimmed, "ssh")) {
        return GpgFormatRes{ fmt: GpgFormatConfig.Ssh, err: GixError.ok() };
    }
    return GpgFormatRes{
        fmt: GpgFormatConfig.OpenPgp,
        err: GixError.withDetail(GixErrorKind.InvalidConfig, "invalid gpg.format", trimmed),
    };
}

pub enum ExtensionsObjectFormat {
    Sha1,
    Sha256,
}

pub struct ExtensionsObjectFormatRes {
    pub fmt: ExtensionsObjectFormat,
    pub err: GixError,
}

pub fn validateExtensionsObjectFormat(raw: []const u8) -> ExtensionsObjectFormatRes {
    const trimmed = trimAsciiWhitespace(raw);
    if (trimmed.len == 0 or eqIgnoreAsciiCase(trimmed, "sha1")) {
        return ExtensionsObjectFormatRes{ fmt: ExtensionsObjectFormat.Sha1, err: GixError.ok() };
    }
    if (eqIgnoreAsciiCase(trimmed, "sha256")) {
        return ExtensionsObjectFormatRes{ fmt: ExtensionsObjectFormat.Sha256, err: GixError.ok() };
    }
    return ExtensionsObjectFormatRes{
        fmt: ExtensionsObjectFormat.Sha1,
        err: GixError.withDetail(GixErrorKind.Unsupported, "unsupported extensions.objectFormat", trimmed),
    };
}

pub enum ExtensionsRefStorage {
    Files,
    Reftable,
}

pub struct ExtensionsRefStorageRes {
    pub storage: ExtensionsRefStorage,
    pub err: GixError,
}

pub fn validateExtensionsRefStorage(raw: []const u8) -> ExtensionsRefStorageRes {
    const trimmed = trimAsciiWhitespace(raw);
    if (trimmed.len == 0 or eqIgnoreAsciiCase(trimmed, "files")) {
        return ExtensionsRefStorageRes{ storage: ExtensionsRefStorage.Files, err: GixError.ok() };
    }
    if (eqIgnoreAsciiCase(trimmed, "reftable")) {
        return ExtensionsRefStorageRes{ storage: ExtensionsRefStorage.Reftable, err: GixError.ok() };
    }
    return ExtensionsRefStorageRes{
        storage: ExtensionsRefStorage.Files,
        err: GixError.withDetail(GixErrorKind.Unsupported, "unsupported extensions.refStorage", trimmed),
    };
}

pub enum StatusUntrackedFilesMode {
    No,
    Normal,
    All,
}

pub struct StatusUntrackedFilesRes {
    pub mode: StatusUntrackedFilesMode,
    pub err: GixError,
}

pub fn validateStatusShowUntrackedFiles(raw: []const u8) -> StatusUntrackedFilesRes {
    const trimmed = trimAsciiWhitespace(raw);
    if (eqIgnoreAsciiCase(trimmed, "no")) {
        return StatusUntrackedFilesRes{ mode: StatusUntrackedFilesMode.No, err: GixError.ok() };
    }
    if (trimmed.len == 0 or eqIgnoreAsciiCase(trimmed, "normal")) {
        return StatusUntrackedFilesRes{ mode: StatusUntrackedFilesMode.Normal, err: GixError.ok() };
    }
    if (eqIgnoreAsciiCase(trimmed, "all")) {
        return StatusUntrackedFilesRes{ mode: StatusUntrackedFilesMode.All, err: GixError.ok() };
    }
    return StatusUntrackedFilesRes{
        mode: StatusUntrackedFilesMode.Normal,
        err: GixError.withDetail(GixErrorKind.InvalidConfig, "invalid status.showUntrackedFiles", trimmed),
    };
}

pub enum SshVariantConfig {
    Auto,
    Ssh,
    Plink,
    Putty,
    TortoisePlink,
    Simple,
}

pub struct SshVariantRes {
    pub variant: SshVariantConfig,
    pub err: GixError,
}

pub fn validateSshVariant(raw: []const u8) -> SshVariantRes {
    const trimmed = trimAsciiWhitespace(raw);
    if (trimmed.len == 0 or eqIgnoreAsciiCase(trimmed, "auto")) {
        return SshVariantRes{ variant: SshVariantConfig.Auto, err: GixError.ok() };
    }
    if (eqIgnoreAsciiCase(trimmed, "ssh")) {
        return SshVariantRes{ variant: SshVariantConfig.Ssh, err: GixError.ok() };
    }
    if (eqIgnoreAsciiCase(trimmed, "plink")) {
        return SshVariantRes{ variant: SshVariantConfig.Plink, err: GixError.ok() };
    }
    if (eqIgnoreAsciiCase(trimmed, "putty")) {
        return SshVariantRes{ variant: SshVariantConfig.Putty, err: GixError.ok() };
    }
    if (eqIgnoreAsciiCase(trimmed, "tortoiseplink")) {
        return SshVariantRes{ variant: SshVariantConfig.TortoisePlink, err: GixError.ok() };
    }
    if (eqIgnoreAsciiCase(trimmed, "simple")) {
        return SshVariantRes{ variant: SshVariantConfig.Simple, err: GixError.ok() };
    }
    return SshVariantRes{
        variant: SshVariantConfig.Auto,
        err: GixError.withDetail(GixErrorKind.InvalidConfig, "invalid ssh.variant", trimmed),
    };
}

pub enum BranchAutoSetupMerge {
    False,
    True,
    Always,
    Inherit,
    Simple,
}

pub struct BranchAutoSetupMergeRes {
    pub mode: BranchAutoSetupMerge,
    pub err: GixError,
}

pub fn validateBranchAutoSetupMerge(raw: []const u8) -> BranchAutoSetupMergeRes {
    const trimmed = trimAsciiWhitespace(raw);
    if (eqIgnoreAsciiCase(trimmed, "always")) {
        return BranchAutoSetupMergeRes{ mode: BranchAutoSetupMerge.Always, err: GixError.ok() };
    }
    if (eqIgnoreAsciiCase(trimmed, "inherit")) {
        return BranchAutoSetupMergeRes{ mode: BranchAutoSetupMerge.Inherit, err: GixError.ok() };
    }
    if (eqIgnoreAsciiCase(trimmed, "simple")) {
        return BranchAutoSetupMergeRes{ mode: BranchAutoSetupMerge.Simple, err: GixError.ok() };
    }
    if (b := parseConfigBool(trimmed)) {
        return BranchAutoSetupMergeRes{
            mode: if (b) BranchAutoSetupMerge.True else BranchAutoSetupMerge.False,
            err: GixError.ok(),
        };
    }
    return BranchAutoSetupMergeRes{
        mode: BranchAutoSetupMerge.True,
        err: GixError.withDetail(GixErrorKind.InvalidConfig, "invalid branch.autoSetupMerge", trimmed),
    };
}

pub enum PushDefaultMode {
    Nothing,
    Current,
    Upstream,
    Tracking,
    Simple,
    Matching,
}

pub struct PushDefaultRes {
    pub mode: PushDefaultMode,
    pub err: GixError,
}

pub fn validatePushDefault(raw: []const u8) -> PushDefaultRes {
    const trimmed = trimAsciiWhitespace(raw);
    if (eqIgnoreAsciiCase(trimmed, "nothing")) {
        return PushDefaultRes{ mode: PushDefaultMode.Nothing, err: GixError.ok() };
    }
    if (eqIgnoreAsciiCase(trimmed, "current")) {
        return PushDefaultRes{ mode: PushDefaultMode.Current, err: GixError.ok() };
    }
    if (eqIgnoreAsciiCase(trimmed, "upstream")) {
        return PushDefaultRes{ mode: PushDefaultMode.Upstream, err: GixError.ok() };
    }
    if (eqIgnoreAsciiCase(trimmed, "tracking")) {
        return PushDefaultRes{ mode: PushDefaultMode.Tracking, err: GixError.ok() };
    }
    if (trimmed.len == 0 or eqIgnoreAsciiCase(trimmed, "simple")) {
        return PushDefaultRes{ mode: PushDefaultMode.Simple, err: GixError.ok() };
    }
    if (eqIgnoreAsciiCase(trimmed, "matching")) {
        return PushDefaultRes{ mode: PushDefaultMode.Matching, err: GixError.ok() };
    }
    return PushDefaultRes{
        mode: PushDefaultMode.Simple,
        err: GixError.withDetail(GixErrorKind.InvalidConfig, "invalid push.default", trimmed),
    };
}

pub enum RemoteTagOptMode {
    Default,
    AllTags,
    NoTags,
}

pub struct RemoteTagOptRes {
    pub mode: RemoteTagOptMode,
    pub err: GixError,
}

pub fn validateRemoteTagOpt(raw: []const u8) -> RemoteTagOptRes {
    const trimmed = trimAsciiWhitespace(raw);
    if (trimmed.len == 0) {
        return RemoteTagOptRes{ mode: RemoteTagOptMode.Default, err: GixError.ok() };
    }
    if (eqBytes(trimmed, "--tags")) {
        return RemoteTagOptRes{ mode: RemoteTagOptMode.AllTags, err: GixError.ok() };
    }
    if (eqBytes(trimmed, "--no-tags")) {
        return RemoteTagOptRes{ mode: RemoteTagOptMode.NoTags, err: GixError.ok() };
    }
    return RemoteTagOptRes{
        mode: RemoteTagOptMode.Default,
        err: GixError.withDetail(GixErrorKind.InvalidConfig, "invalid remote.<name>.tagOpt", trimmed),
    };
}

pub enum IndexVersionConfig {
    V2,
    V3,
    V4,
}

pub struct IndexVersionRes {
    pub version: IndexVersionConfig,
    pub err: GixError,
}

pub fn validateIndexVersion(raw: []const u8) -> IndexVersionRes {
    const trimmed = trimAsciiWhitespace(raw);
    if (trimmed.len == 0 or eqBytes(trimmed, "2")) {
        return IndexVersionRes{ version: IndexVersionConfig.V2, err: GixError.ok() };
    }
    if (eqBytes(trimmed, "3")) {
        return IndexVersionRes{ version: IndexVersionConfig.V3, err: GixError.ok() };
    }
    if (eqBytes(trimmed, "4")) {
        return IndexVersionRes{ version: IndexVersionConfig.V4, err: GixError.ok() };
    }
    return IndexVersionRes{
        version: IndexVersionConfig.V2,
        err: GixError.withDetail(GixErrorKind.InvalidConfig, "invalid index.version", trimmed),
    };
}

pub enum PackIndexVersionConfig {
    V1,
    V2,
}

pub struct PackIndexVersionRes {
    pub version: PackIndexVersionConfig,
    pub err: GixError,
}

pub fn validatePackIndexVersion(raw: []const u8) -> PackIndexVersionRes {
    const trimmed = trimAsciiWhitespace(raw);
    if (eqBytes(trimmed, "1")) {
        return PackIndexVersionRes{ version: PackIndexVersionConfig.V1, err: GixError.ok() };
    }
    if (trimmed.len == 0 or eqBytes(trimmed, "2")) {
        return PackIndexVersionRes{ version: PackIndexVersionConfig.V2, err: GixError.ok() };
    }
    return PackIndexVersionRes{
        version: PackIndexVersionConfig.V2,
        err: GixError.withDetail(GixErrorKind.InvalidConfig, "invalid pack.indexVersion", trimmed),
    };
}

pub enum CheckoutWorkersMode {
    Sequential,
    Auto,
    Fixed,
}

pub struct CheckoutWorkersRes {
    pub mode: CheckoutWorkersMode,
    pub count: usize,
    pub err: GixError,
}

pub fn validateCheckoutWorkers(raw: []const u8) -> CheckoutWorkersRes {
    const trimmed = trimAsciiWhitespace(raw);
    if (v := parseConfigInt(trimmed)) {
        if (v < 0) {
            return CheckoutWorkersRes{ mode: CheckoutWorkersMode.Auto, count: 0, err: GixError.ok() };
        }
        if (v == 0) {
            return CheckoutWorkersRes{ mode: CheckoutWorkersMode.Auto, count: 0, err: GixError.ok() };
        }
        if (v == 1) {
            return CheckoutWorkersRes{ mode: CheckoutWorkersMode.Sequential, count: 1, err: GixError.ok() };
        }
        return CheckoutWorkersRes{ mode: CheckoutWorkersMode.Fixed, count: @intCast(v), err: GixError.ok() };
    }
    return CheckoutWorkersRes{
        mode: CheckoutWorkersMode.Sequential,
        count: 1,
        err: GixError.withDetail(GixErrorKind.InvalidConfig, "invalid checkout.workers", trimmed),
    };
}

// ---------------------------------------------------------------------------
// Gitoxide section validators (`src/config/tree/sections/gitoxide.rs`)
// ---------------------------------------------------------------------------

pub enum GitoxideAllowProtocol {
    Always,
    Never,
    User,
}

pub struct GitoxideAllowProtocolRes {
    pub policy: GitoxideAllowProtocol,
    pub err: GixError,
}

pub fn validateGitoxideAllowProtocolFromUser(raw: []const u8) -> GitoxideAllowProtocolRes {
    const trimmed = trimAsciiWhitespace(raw);
    if (eqIgnoreAsciiCase(trimmed, "always") or eqBytes(trimmed, "1")) {
        return GitoxideAllowProtocolRes{ policy: GitoxideAllowProtocol.Always, err: GixError.ok() };
    }
    if (eqIgnoreAsciiCase(trimmed, "never") or eqBytes(trimmed, "0")) {
        return GitoxideAllowProtocolRes{ policy: GitoxideAllowProtocol.Never, err: GixError.ok() };
    }
    if (eqIgnoreAsciiCase(trimmed, "user") or trimmed.len == 0) {
        return GitoxideAllowProtocolRes{ policy: GitoxideAllowProtocol.User, err: GixError.ok() };
    }
    return GitoxideAllowProtocolRes{
        policy: GitoxideAllowProtocol.User,
        err: GixError.withDetail(GixErrorKind.InvalidConfig, "invalid gitoxide.allowProtocolFromUser", trimmed),
    };
}

pub struct GitoxideHttpConnectTimeoutRes {
    pub millis: u64,
    pub err: GixError,
}

pub fn validateGitoxideHttpConnectTimeout(raw: []const u8) -> GitoxideHttpConnectTimeoutRes {
    const trimmed = trimAsciiWhitespace(raw);
    if (v := parseConfigUint(trimmed)) {
        return GitoxideHttpConnectTimeoutRes{ millis: v, err: GixError.ok() };
    }
    return GitoxideHttpConnectTimeoutRes{
        millis: 0,
        err: GixError.withDetail(GixErrorKind.InvalidConfig, "invalid gitoxide.http.connectTimeout", trimmed),
    };
}

pub struct GitoxidePackCacheRes {
    pub bytes: u64,
    pub err: GixError,
}

pub fn validateGitoxidePackCache(raw: []const u8) -> GitoxidePackCacheRes {
    const trimmed = trimAsciiWhitespace(raw);
    if (v := parseConfigUint(trimmed)) {
        return GitoxidePackCacheRes{ bytes: v, err: GixError.ok() };
    }
    return GitoxidePackCacheRes{
        bytes: 0,
        err: GixError.withDetail(GixErrorKind.InvalidConfig, "invalid gitoxide.objects.cacheLimit", trimmed),
    };
}

// ---------------------------------------------------------------------------
// Generic Key Validator Dispatcher & Report
// ---------------------------------------------------------------------------

pub enum ConfigValidationSeverity {
    Ok,
    Warning,
    Error,
}

pub struct ConfigValidationIssue {
    pub key: []const u8,
    pub value: []const u8,
    pub severity: ConfigValidationSeverity,
    pub message: []const u8,
}

pub struct ConfigValidationReport {
    pub issues: GixList<ConfigValidationIssue>,
    pub checked_count: usize,
    pub error_count: usize,
    pub warning_count: usize,

    pub static fn empty() -> ConfigValidationReport {
        return ConfigValidationReport{
            issues: GixList<ConfigValidationIssue>.empty(),
            checked_count: 0,
            error_count: 0,
            warning_count: 0,
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.issues.deinit(allocator);
        _.checked_count = 0;
        _.error_count = 0;
        _.warning_count = 0;
    }

    pub fn isValid() -> bool {
        return _.error_count == 0;
    }

    pub fn recordError(*_, allocator: std.mem.Allocator, key: []const u8, value: []const u8, msg: []const u8) {
        * = _.issues.append(allocator, ConfigValidationIssue{
            key: key,
            value: value,
            severity: ConfigValidationSeverity.Error,
            message: msg,
        });
        _.error_count += 1;
    }

    pub fn recordWarning(*_, allocator: std.mem.Allocator, key: []const u8, value: []const u8, msg: []const u8) {
        * = _.issues.append(allocator, ConfigValidationIssue{
            key: key,
            value: value,
            severity: ConfigValidationSeverity.Warning,
            message: msg,
        });
        _.warning_count += 1;
    }
}

/// Validate a single `section.key` (or `section.subsection.key`) against known Git/gitoxide rules.
pub fn validateKnownConfigKey(
    section: []const u8,
    key: []const u8,
    raw_value: []const u8,
) -> GixError {
    if (eqIgnoreAsciiCase(section, "core")) {
        if (eqIgnoreAsciiCase(key, "abbrev")) {
            return validateCoreAbbrev(raw_value, 40).err;
        }
        if (eqIgnoreAsciiCase(key, "autocrlf")) {
            return validateCoreAutoCrlf(raw_value).err;
        }
        if (eqIgnoreAsciiCase(key, "eol")) {
            return validateCoreEol(raw_value).err;
        }
        if (eqIgnoreAsciiCase(key, "checkstat")) {
            return validateCoreCheckStat(raw_value).err;
        }
        if (eqIgnoreAsciiCase(key, "safecrlf")) {
            return validateCoreSafeCrlf(raw_value).err;
        }
        if (eqIgnoreAsciiCase(key, "logallrefupdates")) {
            return validateCoreLogAllRefUpdates(raw_value).err;
        }
        if (eqIgnoreAsciiCase(key, "sharedrepository")) {
            return validateCoreSharedRepository(raw_value).err;
        }
        if (eqIgnoreAsciiCase(key, "repositoryformatversion")) {
            return validateCoreRepositoryFormatVersion(raw_value).err;
        }
        if (eqIgnoreAsciiCase(key, "deltabasecachelimit")) {
            return validateCoreDeltaBaseCacheLimit(raw_value).err;
        }
        if (eqIgnoreAsciiCase(key, "compression") or eqIgnoreAsciiCase(key, "loosecompression")) {
            return validateCoreCompression(raw_value).err;
        }
        if (eqIgnoreAsciiCase(key, "bare") or
            eqIgnoreAsciiCase(key, "filemode") or
            eqIgnoreAsciiCase(key, "ignorecase") or
            eqIgnoreAsciiCase(key, "symlinks") or
            eqIgnoreAsciiCase(key, "precomposeunicode") or
            eqIgnoreAsciiCase(key, "protecthfs") or
            eqIgnoreAsciiCase(key, "protectntfs") or
            eqIgnoreAsciiCase(key, "trustctime") or
            eqIgnoreAsciiCase(key, "longpaths") or
            eqIgnoreAsciiCase(key, "commitgraph") or
            eqIgnoreAsciiCase(key, "multipackindex") or
            eqIgnoreAsciiCase(key, "quotepath") or
            eqIgnoreAsciiCase(key, "disambiguate"))
        {
            if (eqIgnoreAsciiCase(key, "disambiguate")) return GixError.ok();
            if (parseConfigBool(trimAsciiWhitespace(raw_value)) == null) {
                return GixError.withDetail(GixErrorKind.InvalidConfig, "expected boolean for core key", key);
            }
            return GixError.ok();
        }
        return GixError.ok();
    }

    if (eqIgnoreAsciiCase(section, "http")) {
        if (eqIgnoreAsciiCase(key, "version")) {
            return validateHttpVersion(raw_value).err;
        }
        if (eqIgnoreAsciiCase(key, "sslversion")) {
            return validateHttpSslVersion(raw_value).err;
        }
        if (eqIgnoreAsciiCase(key, "followredirects")) {
            return validateHttpFollowRedirects(raw_value).err;
        }
        if (eqIgnoreAsciiCase(key, "proxyauthmethod")) {
            return validateHttpProxyAuthMethod(raw_value).err;
        }
        if (eqIgnoreAsciiCase(key, "sslverify") or eqIgnoreAsciiCase(key, "sslcainfo") or eqIgnoreAsciiCase(key, "emptyauth")) {
            if (eqIgnoreAsciiCase(key, "sslcainfo")) return GixError.ok();
            if (parseConfigBool(trimAsciiWhitespace(raw_value)) == null) {
                return GixError.withDetail(GixErrorKind.InvalidConfig, "expected boolean for http key", key);
            }
            return GixError.ok();
        }
        if (eqIgnoreAsciiCase(key, "lowspeedlimit") or eqIgnoreAsciiCase(key, "lowspeedtime") or eqIgnoreAsciiCase(key, "postbuffer")) {
            if (parseConfigUint(trimAsciiWhitespace(raw_value)) == null) {
                return GixError.withDetail(GixErrorKind.InvalidConfig, "expected unsigned integer for http key", key);
            }
            return GixError.ok();
        }
        return GixError.ok();
    }

    if (eqIgnoreAsciiCase(section, "diff")) {
        if (eqIgnoreAsciiCase(key, "algorithm")) {
            return validateDiffAlgorithm(raw_value).err;
        }
        if (eqIgnoreAsciiCase(key, "renames")) {
            return validateDiffRenames(raw_value).err;
        }
        if (eqIgnoreAsciiCase(key, "submodule")) {
            return validateDiffSubmodule(raw_value).err;
        }
        if (eqIgnoreAsciiCase(key, "renamelimit")) {
            if (parseConfigUint(trimAsciiWhitespace(raw_value)) == null) {
                return GixError.withDetail(GixErrorKind.InvalidConfig, "invalid diff.renameLimit", raw_value);
            }
            return GixError.ok();
        }
        return GixError.ok();
    }

    if (eqIgnoreAsciiCase(section, "merge")) {
        if (eqIgnoreAsciiCase(key, "conflictstyle")) {
            return validateMergeConflictStyle(raw_value).err;
        }
        if (eqIgnoreAsciiCase(key, "ff")) {
            return validateMergeFf(raw_value).err;
        }
        if (eqIgnoreAsciiCase(key, "renames")) {
            return validateDiffRenames(raw_value).err;
        }
        if (eqIgnoreAsciiCase(key, "renamelimit")) {
            if (parseConfigUint(trimAsciiWhitespace(raw_value)) == null) {
                return GixError.withDetail(GixErrorKind.InvalidConfig, "invalid merge.renameLimit", raw_value);
            }
            return GixError.ok();
        }
        return GixError.ok();
    }

    if (eqIgnoreAsciiCase(section, "protocol")) {
        if (eqIgnoreAsciiCase(key, "version")) {
            return validateProtocolVersion(raw_value).err;
        }
        if (eqIgnoreAsciiCase(key, "allow")) {
            return validateProtocolAllow(raw_value).err;
        }
        return GixError.ok();
    }

    if (eqIgnoreAsciiCase(section, "fetch")) {
        if (eqIgnoreAsciiCase(key, "negotiationalgorithm")) {
            return validateFetchNegotiationAlgorithm(raw_value).err;
        }
        if (eqIgnoreAsciiCase(key, "recursesubmodules")) {
            return validateFetchRecurseSubmodules(raw_value).err;
        }
        if (eqIgnoreAsciiCase(key, "prune") or
            eqIgnoreAsciiCase(key, "prunetags") or
            eqIgnoreAsciiCase(key, "writecommitgraph") or
            eqIgnoreAsciiCase(key, "fsckobjects"))
        {
            if (parseConfigBool(trimAsciiWhitespace(raw_value)) == null) {
                return GixError.withDetail(GixErrorKind.InvalidConfig, "expected boolean for fetch key", key);
            }
            return GixError.ok();
        }
        return GixError.ok();
    }

    if (eqIgnoreAsciiCase(section, "gpg")) {
        if (eqIgnoreAsciiCase(key, "format")) {
            return validateGpgFormat(raw_value).err;
        }
        return GixError.ok();
    }

    if (eqIgnoreAsciiCase(section, "extensions")) {
        if (eqIgnoreAsciiCase(key, "objectformat")) {
            return validateExtensionsObjectFormat(raw_value).err;
        }
        if (eqIgnoreAsciiCase(key, "refstorage")) {
            return validateExtensionsRefStorage(raw_value).err;
        }
        if (eqIgnoreAsciiCase(key, "worktreeconfig") or eqIgnoreAsciiCase(key, "preciousobjects")) {
            if (parseConfigBool(trimAsciiWhitespace(raw_value)) == null) {
                return GixError.withDetail(GixErrorKind.InvalidConfig, "expected boolean for extensions key", key);
            }
            return GixError.ok();
        }
        return GixError.ok();
    }

    if (eqIgnoreAsciiCase(section, "status")) {
        if (eqIgnoreAsciiCase(key, "showuntrackedfiles")) {
            return validateStatusShowUntrackedFiles(raw_value).err;
        }
        if (eqIgnoreAsciiCase(key, "branch") or eqIgnoreAsciiCase(key, "short") or eqIgnoreAsciiCase(key, "renames")) {
            if (parseConfigBool(trimAsciiWhitespace(raw_value)) == null) {
                return GixError.withDetail(GixErrorKind.InvalidConfig, "expected boolean for status key", key);
            }
            return GixError.ok();
        }
        return GixError.ok();
    }

    if (eqIgnoreAsciiCase(section, "ssh")) {
        if (eqIgnoreAsciiCase(key, "variant")) {
            return validateSshVariant(raw_value).err;
        }
        return GixError.ok();
    }

    if (eqIgnoreAsciiCase(section, "branch")) {
        if (eqIgnoreAsciiCase(key, "autosetupmerge")) {
            return validateBranchAutoSetupMerge(raw_value).err;
        }
        return GixError.ok();
    }

    if (eqIgnoreAsciiCase(section, "push")) {
        if (eqIgnoreAsciiCase(key, "default")) {
            return validatePushDefault(raw_value).err;
        }
        return GixError.ok();
    }

    if (eqIgnoreAsciiCase(section, "remote")) {
        if (eqIgnoreAsciiCase(key, "tagopt")) {
            return validateRemoteTagOpt(raw_value).err;
        }
        if (eqIgnoreAsciiCase(key, "prune") or eqIgnoreAsciiCase(key, "prunetags") or eqIgnoreAsciiCase(key, "mirror")) {
            if (parseConfigBool(trimAsciiWhitespace(raw_value)) == null) {
                return GixError.withDetail(GixErrorKind.InvalidConfig, "expected boolean for remote key", key);
            }
            return GixError.ok();
        }
        return GixError.ok();
    }

    if (eqIgnoreAsciiCase(section, "index")) {
        if (eqIgnoreAsciiCase(key, "version")) {
            return validateIndexVersion(raw_value).err;
        }
        if (eqIgnoreAsciiCase(key, "threads") or eqIgnoreAsciiCase(key, "sparse") or eqIgnoreAsciiCase(key, "manyfiles")) {
            if (eqIgnoreAsciiCase(key, "threads")) {
                if (parseConfigBool(trimAsciiWhitespace(raw_value)) != null or parseConfigUint(trimAsciiWhitespace(raw_value)) != null) {
                    return GixError.ok();
                }
                return GixError.withDetail(GixErrorKind.InvalidConfig, "invalid index.threads", raw_value);
            }
            if (parseConfigBool(trimAsciiWhitespace(raw_value)) == null) {
                return GixError.withDetail(GixErrorKind.InvalidConfig, "expected boolean for index key", key);
            }
            return GixError.ok();
        }
        return GixError.ok();
    }

    if (eqIgnoreAsciiCase(section, "pack")) {
        if (eqIgnoreAsciiCase(key, "indexversion")) {
            return validatePackIndexVersion(raw_value).err;
        }
        if (eqIgnoreAsciiCase(key, "compression")) {
            return validateCoreCompression(raw_value).err;
        }
        if (eqIgnoreAsciiCase(key, "threads") or eqIgnoreAsciiCase(key, "windowmemory") or eqIgnoreAsciiCase(key, "packsizelimit")) {
            if (parseConfigUint(trimAsciiWhitespace(raw_value)) == null) {
                return GixError.withDetail(GixErrorKind.InvalidConfig, "expected unsigned integer for pack key", key);
            }
            return GixError.ok();
        }
        return GixError.ok();
    }

    if (eqIgnoreAsciiCase(section, "checkout")) {
        if (eqIgnoreAsciiCase(key, "workers")) {
            return validateCheckoutWorkers(raw_value).err;
        }
        if (eqIgnoreAsciiCase(key, "thresholdforparallelism")) {
            if (parseConfigUint(trimAsciiWhitespace(raw_value)) == null) {
                return GixError.withDetail(GixErrorKind.InvalidConfig, "invalid checkout.thresholdForParallelism", raw_value);
            }
            return GixError.ok();
        }
        return GixError.ok();
    }

    if (eqIgnoreAsciiCase(section, "gitoxide")) {
        if (eqIgnoreAsciiCase(key, "allowprotocolfromuser")) {
            return validateGitoxideAllowProtocolFromUser(raw_value).err;
        }
        if (eqIgnoreAsciiCase(key, "connecttimeout")) {
            return validateGitoxideHttpConnectTimeout(raw_value).err;
        }
        if (eqIgnoreAsciiCase(key, "cachelimit")) {
            return validateGitoxidePackCache(raw_value).err;
        }
        return GixError.ok();
    }

    return GixError.ok();
}

// ---------------------------------------------------------------------------
// Environment Override Lookup Table (`src/config/tree/sections/gitoxide.rs`)
// ---------------------------------------------------------------------------

pub struct EnvConfigMapping {
    pub env_var: []const u8,
    pub section: []const u8,
    pub subsection: ([]const u8)?,
    pub key: []const u8,
    pub is_sensitive: bool,
}

pub fn standardEnvConfigMappings() -> [24]EnvConfigMapping {
    return [
        EnvConfigMapping{ env_var: "GIT_AUTHOR_NAME", section: "gitoxide", subsection: "author", key: "nameFallback", is_sensitive: false },
        EnvConfigMapping{ env_var: "GIT_AUTHOR_EMAIL", section: "gitoxide", subsection: "author", key: "emailFallback", is_sensitive: false },
        EnvConfigMapping{ env_var: "GIT_AUTHOR_DATE", section: "gitoxide", subsection: "commit", key: "authorDate", is_sensitive: false },
        EnvConfigMapping{ env_var: "GIT_COMMITTER_NAME", section: "gitoxide", subsection: "committer", key: "nameFallback", is_sensitive: false },
        EnvConfigMapping{ env_var: "GIT_COMMITTER_EMAIL", section: "gitoxide", subsection: "committer", key: "emailFallback", is_sensitive: false },
        EnvConfigMapping{ env_var: "GIT_COMMITTER_DATE", section: "gitoxide", subsection: "commit", key: "committerDate", is_sensitive: false },
        EnvConfigMapping{ env_var: "EMAIL", section: "gitoxide", subsection: "user", key: "emailFallback", is_sensitive: false },
        EnvConfigMapping{ env_var: "GIT_SSH_COMMAND", section: "core", subsection: null, key: "sshCommand", is_sensitive: false },
        EnvConfigMapping{ env_var: "GIT_SSH_VARIANT", section: "ssh", subsection: null, key: "variant", is_sensitive: false },
        EnvConfigMapping{ env_var: "GIT_HTTP_USER_AGENT", section: "http", subsection: null, key: "userAgent", is_sensitive: false },
        EnvConfigMapping{ env_var: "GIT_HTTP_LOW_SPEED_LIMIT", section: "http", subsection: null, key: "lowSpeedLimit", is_sensitive: false },
        EnvConfigMapping{ env_var: "GIT_HTTP_LOW_SPEED_TIME", section: "http", subsection: null, key: "lowSpeedTime", is_sensitive: false },
        EnvConfigMapping{ env_var: "GIT_SSL_NO_VERIFY", section: "http", subsection: null, key: "sslVerify", is_sensitive: false },
        EnvConfigMapping{ env_var: "GIT_SSL_CAINFO", section: "http", subsection: null, key: "sslCAInfo", is_sensitive: false },
        EnvConfigMapping{ env_var: "GIT_SSL_VERSION", section: "http", subsection: null, key: "sslVersion", is_sensitive: false },
        EnvConfigMapping{ env_var: "GIT_HTTP_PROXY_AUTHMETHOD", section: "http", subsection: null, key: "proxyAuthMethod", is_sensitive: false },
        EnvConfigMapping{ env_var: "GIT_ALLOW_PROTOCOL", section: "gitoxide", subsection: "allow", key: "protocolFromUser", is_sensitive: false },
        EnvConfigMapping{ env_var: "GIT_ASKPASS", section: "core", subsection: null, key: "askPass", is_sensitive: true },
        EnvConfigMapping{ env_var: "SSH_ASKPASS", section: "gitoxide", subsection: "credentials", key: "terminalPrompt", is_sensitive: true },
        EnvConfigMapping{ env_var: "GIT_TERMINAL_PROMPT", section: "gitoxide", subsection: "credentials", key: "terminalPrompt", is_sensitive: false },
        EnvConfigMapping{ env_var: "GIT_DIR", section: "gitoxide", subsection: "path", key: "gitDir", is_sensitive: false },
        EnvConfigMapping{ env_var: "GIT_WORK_TREE", section: "core", subsection: null, key: "worktree", is_sensitive: false },
        EnvConfigMapping{ env_var: "GIT_INDEX_FILE", section: "gitoxide", subsection: "path", key: "indexFile", is_sensitive: false },
        EnvConfigMapping{ env_var: "GIT_OBJECT_DIRECTORY", section: "gitoxide", subsection: "path", key: "objectsDir", is_sensitive: false },
    ];
}

/// Find the standard environment variable mapping for a given env var name.
pub fn findEnvConfigMapping(env_var: []const u8) -> EnvConfigMapping? {
    const mappings = standardEnvConfigMappings();
    for (m of mappings) {
        if (eqBytes(m.env_var, env_var)) return m;
    }
    return null;
}

/// Find the first environment variable that overrides `(section, subsection, key)`.
pub fn findEnvOverrideForKey(section: []const u8, subsection: ([]const u8)?, key: []const u8) -> ([]const u8)? {
    const mappings = standardEnvConfigMappings();
    for (m of mappings) {
        if (!eqIgnoreAsciiCase(m.section, section)) continue;
        if (!eqIgnoreAsciiCase(m.key, key)) continue;
        if (sub := subsection) {
            if (msub := m.subsection) {
                if (eqBytes(sub, msub)) return m.env_var;
            }
        } else {
            if (m.subsection == null) return m.env_var;
        }
    }
    return null;
}

// ---------------------------------------------------------------------------
// Config Value Formatting & Sanitization Helpers
// ---------------------------------------------------------------------------

/// Format a boolean value using canonical Git config string (`"true"` / `"false"`).
pub fn formatConfigBool(v: bool) -> []const u8 {
    return if (v) "true" else "false";
}

/// Format an `AutoCrlfMode` as canonical Git config value.
pub fn formatAutoCrlfMode(mode: AutoCrlfMode) -> []const u8 {
    return switch (mode) {
        .False => "false",
        .True => "true",
        .Input => "input",
    };
}

/// Format a `CoreEolMode` as canonical Git config value.
pub fn formatCoreEolMode(mode: CoreEolMode) -> []const u8 {
    return switch (mode) {
        .Lf => "lf",
        .Crlf => "crlf",
        .Native => "native",
    };
}

/// Format a `DiffAlgorithmConfig` as canonical Git config value.
pub fn formatDiffAlgorithm(algo: DiffAlgorithmConfig) -> []const u8 {
    return switch (algo) {
        .Myers => "myers",
        .Minimal => "minimal",
        .Patience => "patience",
        .Histogram => "histogram",
    };
}

/// Format a `MergeConflictStyle` as canonical Git config value.
pub fn formatMergeConflictStyle(style: MergeConflictStyle) -> []const u8 {
    return switch (style) {
        .Merge => "merge",
        .Diff3 => "diff3",
        .ZDiff3 => "zdiff3",
    };
}

/// Format a `ProtocolVersionConfig` as canonical Git config value.
pub fn formatProtocolVersion(v: ProtocolVersionConfig) -> []const u8 {
    return switch (v) {
        .V0 => "0",
        .V1 => "1",
        .V2 => "2",
    };
}

/// Format a `GpgFormatConfig` as canonical Git config value.
pub fn formatGpgFormat(fmt: GpgFormatConfig) -> []const u8 {
    return switch (fmt) {
        .OpenPgp => "openpgp",
        .X509 => "x509",
        .Ssh => "ssh",
    };
}

/// Format a `PushDefaultMode` as canonical Git config value.
pub fn formatPushDefault(mode: PushDefaultMode) -> []const u8 {
    return switch (mode) {
        .Nothing => "nothing",
        .Current => "current",
        .Upstream => "upstream",
        .Tracking => "tracking",
        .Simple => "simple",
        .Matching => "matching",
    };
}

/// Format an `ExtensionsObjectFormat` as canonical Git config value.
pub fn formatExtensionsObjectFormat(fmt: ExtensionsObjectFormat) -> []const u8 {
    return switch (fmt) {
        .Sha1 => "sha1",
        .Sha256 => "sha256",
    };
}

/// Format an `SshVariantConfig` as canonical Git config value.
pub fn formatSshVariant(v: SshVariantConfig) -> []const u8 {
    return switch (v) {
        .Auto => "auto",
        .Ssh => "ssh",
        .Plink => "plink",
        .Putty => "putty",
        .TortoisePlink => "tortoiseplink",
        .Simple => "simple",
    };
}

/// Check whether a config section name is syntactically valid per Git's rules
/// (alphanumeric, `-`, or `.` only, non-empty).
pub fn isValidSectionName(name: []const u8) -> bool {
    if (name.len == 0) return false;
    for (c of name) {
        const ok = (c >= 'a' and c <= 'z') or
            (c >= 'A' and c <= 'Z') or
            (c >= '0' and c <= '9') or
            c == '-' or
            c == '.';
        if (!ok) return false;
    }
    return true;
}

/// Check whether a config key name is syntactically valid per Git's rules
/// (must start with ASCII letter, followed by ASCII alphanumeric or `-`).
pub fn isValidKeyName(name: []const u8) -> bool {
    if (name.len == 0) return false;
    const first = name[0];
    if (!((first >= 'a' and first <= 'z') or (first >= 'A' and first <= 'Z'))) {
        return false;
    }
    let i: usize = 1;
    while (i < name.len) {
        const c = name[i];
        const ok = (c >= 'a' and c <= 'z') or
            (c >= 'A' and c <= 'Z') or
            (c >= '0' and c <= '9') or
            c == '-';
        if (!ok) return false;
        i += 1;
    }
    return true;
}

/// Check whether a subsection name is valid (no NUL or newline bytes).
pub fn isValidSubsectionName(name: []const u8) -> bool {
    for (c of name) {
        if (c == 0 or c == '\n') return false;
    }
    return true;
}

/// Normalize a config section or key name to lowercase ASCII into a newly allocated buffer.
pub fn normalizeConfigIdentifier(allocator: std.mem.Allocator, raw: []const u8) -> ([]u8)? {
    let out = unsafe { allocator.alloc(u8, raw.len) } catch return null;
    let i: usize = 0;
    while (i < raw.len) {
        const c = raw[i];
        out[i] = if (c >= 'A' and c <= 'Z') c + 32 else c;
        i += 1;
    }
    return out;
}

/// Escape a config value for writing into a `.git/config` file.
pub fn escapeConfigValue(allocator: std.mem.Allocator, raw: []const u8) -> ([]u8)? {
    let needs_quotes = raw.len > 0 and (raw[0] == ' ' or raw[0] == '\t' or raw[raw.len - 1] == ' ' or raw[raw.len - 1] == '\t');
    if (!needs_quotes) {
        for (c of raw) {
            if (c == '#' or c == ';' or c == '"' or c == '\\' or c == '\n' or c == '\t' or c == 0x08) {
                needs_quotes = true;
                break;
            }
        }
    }
    let buf = ByteBuf.empty();
    if (needs_quotes) {
        if (!buf.append(allocator, '"')) { buf.deinit(allocator); return null; }
    }
    for (c of raw) {
        if (c == '\\') {
            if (!buf.appendSlice(allocator, "\\\\")) { buf.deinit(allocator); return null; }
        } else if (c == '"') {
            if (!buf.appendSlice(allocator, "\\\"")) { buf.deinit(allocator); return null; }
        } else if (c == '\n') {
            if (!buf.appendSlice(allocator, "\\n")) { buf.deinit(allocator); return null; }
        } else if (c == '\t') {
            if (!buf.appendSlice(allocator, "\\t")) { buf.deinit(allocator); return null; }
        } else if (c == 0x08) {
            if (!buf.appendSlice(allocator, "\\b")) { buf.deinit(allocator); return null; }
        } else {
            if (!buf.append(allocator, c)) { buf.deinit(allocator); return null; }
        }
    }
    if (needs_quotes) {
        if (!buf.append(allocator, '"')) { buf.deinit(allocator); return null; }
    }
    return buf.toOwnedSlice(allocator);
}

// ---------------------------------------------------------------------------
// Config Value Duration & Size Parsers (`src/config/tree/keys.rs`)
// ---------------------------------------------------------------------------

pub struct ParsedByteSize {
    pub bytes: u64,
    pub err: GixError,
}

/// Parse Git size strings with optional `k`/`m`/`g` suffixes (case-insensitive, 1024-based).
pub fn parseConfigByteSize(raw: []const u8) -> ParsedByteSize {
    const trimmed = trimAsciiWhitespace(raw);
    if (trimmed.len == 0) {
        return ParsedByteSize{ bytes: 0, err: GixError.make(GixErrorKind.InvalidConfig, "empty byte size") };
    }
    let mult: u64 = 1;
    let num_part = trimmed;
    const last = trimmed[trimmed.len - 1];
    if (last == 'k' or last == 'K') {
        mult = 1024;
        num_part = trimmed[0 .. trimmed.len - 1];
    } else if (last == 'm' or last == 'M') {
        mult = 1024 * 1024;
        num_part = trimmed[0 .. trimmed.len - 1];
    } else if (last == 'g' or last == 'G') {
        mult = 1024 * 1024 * 1024;
        num_part = trimmed[0 .. trimmed.len - 1];
    }
    const base = parseConfigUint(trimAsciiWhitespace(num_part)) orelse {
        return ParsedByteSize{
            bytes: 0,
            err: GixError.withDetail(GixErrorKind.InvalidConfig, "invalid byte size", trimmed),
        };
    };
    const res = @mulWithOverflow(base, mult);
    if (res[1] != 0) {
        return ParsedByteSize{
            bytes: 0,
            err: GixError.withDetail(GixErrorKind.InvalidConfig, "byte size overflow", trimmed),
        };
    }
    return ParsedByteSize{ bytes: res[0], err: GixError.ok() };
}

pub struct ParsedExpiry {
    pub is_never: bool,
    pub is_now: bool,
    pub seconds: u64,
    pub err: GixError,
}

/// Parse Git expiry expressions (`never`, `false`, `now`, `<N>.seconds/minutes/hours/days/weeks/years`).
pub fn parseConfigExpiry(raw: []const u8) -> ParsedExpiry {
    const trimmed = trimAsciiWhitespace(raw);
    if (eqIgnoreAsciiCase(trimmed, "never") or eqIgnoreAsciiCase(trimmed, "false")) {
        return ParsedExpiry{ is_never: true, is_now: false, seconds: 0, err: GixError.ok() };
    }
    if (eqIgnoreAsciiCase(trimmed, "now") or eqIgnoreAsciiCase(trimmed, "0")) {
        return ParsedExpiry{ is_never: false, is_now: true, seconds: 0, err: GixError.ok() };
    }
    if (dot := std.mem.indexOfScalar(u8, trimmed, '.')) {
        const num_str = trimmed[0..dot];
        const unit_str = trimmed[dot + 1 ..];
        const qty = parseConfigUint(num_str) orelse {
            return ParsedExpiry{
                is_never: false,
                is_now: false,
                seconds: 0,
                err: GixError.withDetail(GixErrorKind.InvalidConfig, "invalid expiry number", trimmed),
            };
        };
        let unit_secs: u64 = 0;
        if (eqIgnoreAsciiCase(unit_str, "second") or eqIgnoreAsciiCase(unit_str, "seconds")) {
            unit_secs = 1;
        } else if (eqIgnoreAsciiCase(unit_str, "minute") or eqIgnoreAsciiCase(unit_str, "minutes")) {
            unit_secs = 60;
        } else if (eqIgnoreAsciiCase(unit_str, "hour") or eqIgnoreAsciiCase(unit_str, "hours")) {
            unit_secs = 3600;
        } else if (eqIgnoreAsciiCase(unit_str, "day") or eqIgnoreAsciiCase(unit_str, "days")) {
            unit_secs = 86400;
        } else if (eqIgnoreAsciiCase(unit_str, "week") or eqIgnoreAsciiCase(unit_str, "weeks")) {
            unit_secs = 86400 * 7;
        } else if (eqIgnoreAsciiCase(unit_str, "month") or eqIgnoreAsciiCase(unit_str, "months")) {
            unit_secs = 86400 * 30;
        } else if (eqIgnoreAsciiCase(unit_str, "year") or eqIgnoreAsciiCase(unit_str, "years")) {
            unit_secs = 86400 * 365;
        } else {
            return ParsedExpiry{
                is_never: false,
                is_now: false,
                seconds: 0,
                err: GixError.withDetail(GixErrorKind.InvalidConfig, "unknown expiry unit", trimmed),
            };
        }
        return ParsedExpiry{ is_never: false, is_now: false, seconds: qty * unit_secs, err: GixError.ok() };
    }
    if (secs := parseConfigUint(trimmed)) {
        return ParsedExpiry{ is_never: false, is_now: false, seconds: secs, err: GixError.ok() };
    }
    return ParsedExpiry{
        is_never: false,
        is_now: false,
        seconds: 0,
        err: GixError.withDetail(GixErrorKind.InvalidConfig, "invalid expiry value", trimmed),
    };
}

// ---------------------------------------------------------------------------
// Notes & Credential Helper Configuration (`src/config/tree/sections/notes.rs`)
// ---------------------------------------------------------------------------

pub enum NotesMergeStrategy {
    Manual,
    Ours,
    Theirs,
    Union,
    CatSortUniq,
}

pub struct NotesMergeStrategyRes {
    pub strategy: NotesMergeStrategy,
    pub err: GixError,
}

pub fn validateNotesMergeStrategy(raw: []const u8) -> NotesMergeStrategyRes {
    const trimmed = trimAsciiWhitespace(raw);
    if (trimmed.len == 0 or eqIgnoreAsciiCase(trimmed, "manual")) {
        return NotesMergeStrategyRes{ strategy: NotesMergeStrategy.Manual, err: GixError.ok() };
    }
    if (eqIgnoreAsciiCase(trimmed, "ours")) {
        return NotesMergeStrategyRes{ strategy: NotesMergeStrategy.Ours, err: GixError.ok() };
    }
    if (eqIgnoreAsciiCase(trimmed, "theirs")) {
        return NotesMergeStrategyRes{ strategy: NotesMergeStrategy.Theirs, err: GixError.ok() };
    }
    if (eqIgnoreAsciiCase(trimmed, "union")) {
        return NotesMergeStrategyRes{ strategy: NotesMergeStrategy.Union, err: GixError.ok() };
    }
    if (eqIgnoreAsciiCase(trimmed, "cat_sort_uniq")) {
        return NotesMergeStrategyRes{ strategy: NotesMergeStrategy.CatSortUniq, err: GixError.ok() };
    }
    return NotesMergeStrategyRes{
        strategy: NotesMergeStrategy.Manual,
        err: GixError.withDetail(GixErrorKind.InvalidConfig, "invalid notes.mergeStrategy", trimmed),
    };
}

pub enum SubmoduleIgnoreMode {
    None,
    Untracked,
    Dirty,
    All,
}

pub struct SubmoduleIgnoreRes {
    pub mode: SubmoduleIgnoreMode,
    pub err: GixError,
}

pub fn validateSubmoduleIgnore(raw: []const u8) -> SubmoduleIgnoreRes {
    const trimmed = trimAsciiWhitespace(raw);
    if (trimmed.len == 0 or eqIgnoreAsciiCase(trimmed, "none")) {
        return SubmoduleIgnoreRes{ mode: SubmoduleIgnoreMode.None, err: GixError.ok() };
    }
    if (eqIgnoreAsciiCase(trimmed, "untracked")) {
        return SubmoduleIgnoreRes{ mode: SubmoduleIgnoreMode.Untracked, err: GixError.ok() };
    }
    if (eqIgnoreAsciiCase(trimmed, "dirty")) {
        return SubmoduleIgnoreRes{ mode: SubmoduleIgnoreMode.Dirty, err: GixError.ok() };
    }
    if (eqIgnoreAsciiCase(trimmed, "all")) {
        return SubmoduleIgnoreRes{ mode: SubmoduleIgnoreMode.All, err: GixError.ok() };
    }
    return SubmoduleIgnoreRes{
        mode: SubmoduleIgnoreMode.None,
        err: GixError.withDetail(GixErrorKind.InvalidConfig, "invalid submodule.<name>.ignore", trimmed),
    };
}

pub enum SubmoduleUpdateStrategy {
    Checkout,
    Rebase,
    Merge,
    None,
    Command,
}

pub struct SubmoduleUpdateRes {
    pub strategy: SubmoduleUpdateStrategy,
    pub err: GixError,
}

pub fn validateSubmoduleUpdate(raw: []const u8) -> SubmoduleUpdateRes {
    const trimmed = trimAsciiWhitespace(raw);
    if (trimmed.len == 0 or eqIgnoreAsciiCase(trimmed, "checkout")) {
        return SubmoduleUpdateRes{ strategy: SubmoduleUpdateStrategy.Checkout, err: GixError.ok() };
    }
    if (eqIgnoreAsciiCase(trimmed, "rebase")) {
        return SubmoduleUpdateRes{ strategy: SubmoduleUpdateStrategy.Rebase, err: GixError.ok() };
    }
    if (eqIgnoreAsciiCase(trimmed, "merge")) {
        return SubmoduleUpdateRes{ strategy: SubmoduleUpdateStrategy.Merge, err: GixError.ok() };
    }
    if (eqIgnoreAsciiCase(trimmed, "none")) {
        return SubmoduleUpdateRes{ strategy: SubmoduleUpdateStrategy.None, err: GixError.ok() };
    }
    if (startsWith(trimmed, "!")) {
        return SubmoduleUpdateRes{ strategy: SubmoduleUpdateStrategy.Command, err: GixError.ok() };
    }
    return SubmoduleUpdateRes{
        strategy: SubmoduleUpdateStrategy.Checkout,
        err: GixError.withDetail(GixErrorKind.InvalidConfig, "invalid submodule.<name>.update", trimmed),
    };
}

pub enum InitDefaultBranchValidation {
    Valid,
    Empty,
    InvalidRefFormat,
}

/// Validate `init.defaultBranch` as a legal Git branch component name.
pub fn validateInitDefaultBranch(raw: []const u8) -> InitDefaultBranchValidation {
    const trimmed = trimAsciiWhitespace(raw);
    if (trimmed.len == 0) return InitDefaultBranchValidation.Empty;
    if (trimmed[0] == '.' or trimmed[0] == '/' or trimmed[trimmed.len - 1] == '/' or trimmed[trimmed.len - 1] == '.') {
        return InitDefaultBranchValidation.InvalidRefFormat;
    }
    if (endsWith(trimmed, ".lock")) {
        return InitDefaultBranchValidation.InvalidRefFormat;
    }
    let i: usize = 0;
    while (i < trimmed.len) {
        const c = trimmed[i];
        if (c <= 0x20 or c == 0x7f or c == '~' or c == '^' or c == ':' or c == '?' or c == '*' or c == '[' or c == '\\') {
            return InitDefaultBranchValidation.InvalidRefFormat;
        }
        if (i + 1 < trimmed.len) {
            const next = trimmed[i + 1];
            if ((c == '.' and next == '.') or (c == '/' and next == '/') or (c == '@' and next == '{')) {
                return InitDefaultBranchValidation.InvalidRefFormat;
            }
        }
        i += 1;
    }
    return InitDefaultBranchValidation.Valid;
}
