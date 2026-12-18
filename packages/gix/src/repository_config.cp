// Source: crates.io/gix@0.91.0 (https://github.com/GitoxideLabs/gitoxide, MIT OR Apache-2.0)
// Repository configuration facade: branch tracking/rebase/upstream resolution, remote default selection,
// transport/HTTP/SSH/proxy configuration builders, and typed config readers.
// Ported from `src/repository/config/{mod,branch,remote,transport}.rs`.

const std = @import("std");
import {
    GixError,
    GixErrorKind,
    GixList,
    ByteBuf,
    ConfigKV,
    Repository,
    dupBytes,
    freeBytes,
    emptyU8Slice,
    eqBytes,
    eqIgnoreAsciiCase,
    startsWith,
    trimAsciiWhitespace,
} from "./types.cp";
import {
    lookupLastEntry,
    lookupAllEntries,
    readHttpSettings,
    readSshSettings,
    readFetchSettings,
    readPushSettings,
    readDiffSettings,
    readMergeSettings,
    readPackSettings,
    readIndexSettings,
    readStatusSettings,
    HttpSettings,
    SshSettings,
    FetchSettings,
    PushSettings,
    DiffSettings,
    MergeSettings,
    PackSettings,
    IndexSettings,
    StatusSettings,
} from "./config_cache.cp";
import { parseConfigBool, parseConfigInt } from "./config_tree.cp";
import {
    Direction,
    Remote,
    RemoteResult,
    findRemoteByName,
    remoteDefaultName,
    rewriteRemoteUrl,
} from "./remote_core.cp";
import {
    repoBranchRemoteName,
    repoBranchPushRemoteName,
    repoBranchMergeRefName,
    repoBranchRemoteTrackingRefName,
    repoRemoteNames,
} from "./repository_core.cp";

// ---------------------------------------------------------------------------
// Protocol & Transport Configuration (mirroring `repository/config/transport.rs`)
// ---------------------------------------------------------------------------

/// Git wire protocol version preference (`protocol.version`).
pub enum ConfiguredProtocolVersion {
    V0,
    V1,
    V2,

    pub static fn parse(raw: []const u8) -> ConfiguredProtocolVersion? {
        const s = trimAsciiWhitespace(raw);
        if (eqBytes(s, "0")) return ConfiguredProtocolVersion.V0;
        if (eqBytes(s, "1")) return ConfiguredProtocolVersion.V1;
        if (eqBytes(s, "2")) return ConfiguredProtocolVersion.V2;
        return null;
    }

    pub fn asU8() -> u8 {
        return switch (_) {
            .V0 => 0,
            .V1 => 1,
            .V2 => 2,
        };
    }
}

/// HTTP redirect policy (`http.followRedirects`).
pub enum HttpFollowRedirects {
    Initial,
    True,
    False,

    pub static fn parse(raw: []const u8) -> HttpFollowRedirects? {
        const s = trimAsciiWhitespace(raw);
        if (eqIgnoreAsciiCase(s, "initial")) return HttpFollowRedirects.Initial;
        if (b := parseConfigBool(s)) {
            return if (b) HttpFollowRedirects.True else HttpFollowRedirects.False;
        }
        return null;
    }
}

/// SSH client invocation variant (`ssh.variant`).
pub enum SshVariant {
    Auto,
    Ssh,
    Plink,
    Putty,
    TortoisePlink,
    Simple,

    pub static fn parse(raw: []const u8) -> SshVariant? {
        const s = trimAsciiWhitespace(raw);
        if (eqIgnoreAsciiCase(s, "auto")) return SshVariant.Auto;
        if (eqIgnoreAsciiCase(s, "ssh")) return SshVariant.Ssh;
        if (eqIgnoreAsciiCase(s, "plink")) return SshVariant.Plink;
        if (eqIgnoreAsciiCase(s, "putty")) return SshVariant.Putty;
        if (eqIgnoreAsciiCase(s, "tortoiseplink")) return SshVariant.TortoisePlink;
        if (eqIgnoreAsciiCase(s, "simple")) return SshVariant.Simple;
        return null;
    }
}

/// Resolved HTTP transport configuration for a target URL.
pub struct ResolvedHttpTransportConfig {
    pub ssl_verify: bool,
    pub ssl_cainfo: ([]const u8)?,
    pub proxy: ([]const u8)?,
    pub user_agent: []const u8,
    pub follow_redirects: HttpFollowRedirects,
    pub low_speed_limit: u32,
    pub low_speed_time_secs: u64,
    pub post_buffer_bytes: u64,
    pub connect_timeout_ms: u64?,
    pub extra_headers: GixList<[]const u8>,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.extra_headers.deinit(allocator);
    }
}

/// Resolved SSH transport configuration.
pub struct ResolvedSshTransportConfig {
    pub command: ([]const u8)?,
    pub variant: SshVariant,
    pub disallow_shell: bool,
}

/// Aggregated transport configuration for a repository and target URL.
pub struct ResolvedTransportConfig {
    pub protocol_version: ConfiguredProtocolVersion,
    pub http: ResolvedHttpTransportConfig,
    pub ssh: ResolvedSshTransportConfig,
    pub connect_timeout_ms: u64?,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.http.deinit(allocator);
    }
}

/// Read `protocol.version` from repository config (defaults to `V2`).
pub fn repoProtocolVersion(repo: *const Repository) -> ConfiguredProtocolVersion {
    if (raw := lookupLastEntry(repo.config_entries.slice(), "protocol", null, "version")) {
        if (v := ConfiguredProtocolVersion.parse(raw)) return v;
    }
    return ConfiguredProtocolVersion.V2;
}

/// Match URL-scoped `http.<url_pattern>.<key>` entries, preferring the longest matching prefix.
pub fn lookupHttpUrlScoped(entries: []const ConfigKV, target_url: []const u8, key: []const u8) -> ([]const u8)? {
    let best_len: usize = 0;
    let best_val: ([]const u8)? = null;
    let fallback_val: ([]const u8)? = null;

    for (kv of entries) {
        if (!eqIgnoreAsciiCase(kv.section, "http")) continue;
        if (!eqIgnoreAsciiCase(kv.key, key)) continue;
        if (sub := kv.subsection) {
            if (target_url.len >= sub.len and startsWith(target_url, sub)) {
                if (sub.len >= best_len) {
                    best_len = sub.len;
                    best_val = kv.value;
                }
            }
        } else {
            fallback_val = kv.value;
        }
    }
    return best_val orelse fallback_val;
}

/// Resolve HTTP transport settings for `target_url` in `repo`.
pub fn repoHttpTransportConfig(repo: *const Repository, target_url: []const u8) -> ResolvedHttpTransportConfig {
    const base = readHttpSettings(repo.config_entries.slice());

    let ssl_verify = base.ssl_verify;
    if (v := lookupHttpUrlScoped(repo.config_entries.slice(), target_url, "sslverify")) {
        if (b := parseConfigBool(v)) ssl_verify = b;
    }

    const ssl_cainfo = lookupHttpUrlScoped(repo.config_entries.slice(), target_url, "sslcainfo") orelse base.ssl_cainfo;
    const proxy = lookupHttpUrlScoped(repo.config_entries.slice(), target_url, "proxy") orelse base.proxy;
    const ua: []const u8 = lookupHttpUrlScoped(repo.config_entries.slice(), target_url, "useragent") orelse
        (base.user_agent orelse "git/gix-cp-0.91.0");

    let redirects = HttpFollowRedirects.Initial;
    if (fr := lookupHttpUrlScoped(repo.config_entries.slice(), target_url, "followredirects")) {
        if (parsed := HttpFollowRedirects.parse(fr)) redirects = parsed;
    }

    let extra_headers = GixList<[]const u8>.empty();
    for (kv of repo.config_entries.slice()) {
        if (eqIgnoreAsciiCase(kv.section, "http") and eqIgnoreAsciiCase(kv.key, "extraheader")) {
            if (kv.subsection == null or startsWith(target_url, kv.subsection.?)) {
                if (kv.value.len == 0) {
                    // Empty extraHeader resets previously accumulated headers (Git semantics)
                    extra_headers.deinit(repo.allocator);
                    extra_headers = GixList<[]const u8>.empty();
                } else {
                    * = extra_headers.append(repo.allocator, kv.value);
                }
            }
        }
    }

    return ResolvedHttpTransportConfig{
        ssl_verify: ssl_verify,
        ssl_cainfo: ssl_cainfo,
        proxy: proxy,
        user_agent: ua,
        follow_redirects: redirects,
        low_speed_limit: base.low_speed_limit,
        low_speed_time_secs: base.low_speed_time_secs,
        post_buffer_bytes: base.post_buffer,
        connect_timeout_ms: base.connect_timeout_ms,
        extra_headers: extra_headers,
    };
}

/// Resolve SSH transport settings from `repo`.
pub fn repoSshTransportConfig(repo: *const Repository) -> ResolvedSshTransportConfig {
    const base = readSshSettings(repo.config_entries.slice());
    let variant = SshVariant.Auto;
    if (v := lookupLastEntry(repo.config_entries.slice(), "ssh", null, "variant")) {
        if (parsed := SshVariant.parse(v)) variant = parsed;
    }
    return ResolvedSshTransportConfig{
        command: base.command,
        variant: variant,
        disallow_shell: false,
    };
}

/// Resolve complete transport configuration for `target_url`.
pub fn repoTransportConfig(repo: *const Repository, target_url: []const u8) -> ResolvedTransportConfig {
    const http_cfg = repoHttpTransportConfig(repo, target_url);
    const ssh_cfg = repoSshTransportConfig(repo);
    return ResolvedTransportConfig{
        protocol_version: repoProtocolVersion(repo),
        http: http_cfg,
        ssh: ssh_cfg,
        connect_timeout_ms: http_cfg.connect_timeout_ms,
    };
}

// ---------------------------------------------------------------------------
// Branch Configuration Helpers (mirroring `repository/config/branch.rs`)
// ---------------------------------------------------------------------------

/// `branch.<name>.rebase` setting.
pub enum BranchRebaseMode {
    False,
    True,
    Merges,
    Interactive,

    pub static fn parse(raw: []const u8) -> BranchRebaseMode? {
        const s = trimAsciiWhitespace(raw);
        if (eqIgnoreAsciiCase(s, "merges") or eqIgnoreAsciiCase(s, "preserve")) return BranchRebaseMode.Merges;
        if (eqIgnoreAsciiCase(s, "interactive")) return BranchRebaseMode.Interactive;
        if (b := parseConfigBool(s)) {
            return if (b) BranchRebaseMode.True else BranchRebaseMode.False;
        }
        return null;
    }
}

/// `branch.autoSetupMerge` setting.
pub enum AutoSetupMerge {
    False,
    True,
    Always,
    Inherit,
    Simple,

    pub static fn parse(raw: []const u8) -> AutoSetupMerge? {
        const s = trimAsciiWhitespace(raw);
        if (eqIgnoreAsciiCase(s, "always")) return AutoSetupMerge.Always;
        if (eqIgnoreAsciiCase(s, "inherit")) return AutoSetupMerge.Inherit;
        if (eqIgnoreAsciiCase(s, "simple")) return AutoSetupMerge.Simple;
        if (b := parseConfigBool(s)) {
            return if (b) AutoSetupMerge.True else AutoSetupMerge.False;
        }
        return null;
    }
}

/// `branch.autoSetupRebase` setting.
pub enum AutoSetupRebase {
    Never,
    Local,
    Remote,
    Always,

    pub static fn parse(raw: []const u8) -> AutoSetupRebase? {
        const s = trimAsciiWhitespace(raw);
        if (eqIgnoreAsciiCase(s, "never")) return AutoSetupRebase.Never;
        if (eqIgnoreAsciiCase(s, "local")) return AutoSetupRebase.Local;
        if (eqIgnoreAsciiCase(s, "remote")) return AutoSetupRebase.Remote;
        if (eqIgnoreAsciiCase(s, "always")) return AutoSetupRebase.Always;
        return null;
    }
}

/// Aggregated configuration for a local branch (`branch.<short_name>.*`).
pub struct BranchConfig {
    pub remote_name: ([]const u8)?,
    pub push_remote_name: ([]const u8)?,
    pub merge_ref: ([]const u8)?,
    pub description: ([]const u8)?,
    pub rebase_mode: BranchRebaseMode?,
}

/// Inspect `branch.<short_name>.*` configuration in `repo`.
pub fn repoBranchConfig(repo: *const Repository, short_name: []const u8) -> BranchConfig {
    let rebase_mode: BranchRebaseMode? = null;
    if (raw := lookupLastEntry(repo.config_entries.slice(), "branch", short_name, "rebase")) {
        rebase_mode = BranchRebaseMode.parse(raw);
    }
    return BranchConfig{
        remote_name: repoBranchRemoteName(repo, short_name),
        push_remote_name: repoBranchPushRemoteName(repo, short_name),
        merge_ref: repoBranchMergeRefName(repo, short_name),
        description: lookupLastEntry(repo.config_entries.slice(), "branch", short_name, "description"),
        rebase_mode: rebase_mode,
    };
}

/// Read `branch.autoSetupMerge` (defaults to `True`).
pub fn repoBranchAutoSetupMerge(repo: *const Repository) -> AutoSetupMerge {
    if (raw := lookupLastEntry(repo.config_entries.slice(), "branch", null, "autosetupmerge")) {
        if (v := AutoSetupMerge.parse(raw)) return v;
    }
    return AutoSetupMerge.True;
}

/// Read `branch.autoSetupRebase` (defaults to `Never`).
pub fn repoBranchAutoSetupRebase(repo: *const Repository) -> AutoSetupRebase {
    if (raw := lookupLastEntry(repo.config_entries.slice(), "branch", null, "autosetuprebase")) {
        if (v := AutoSetupRebase.parse(raw)) return v;
    }
    return AutoSetupRebase.Never;
}

// ---------------------------------------------------------------------------
// Remote Configuration Helpers (mirroring `repository/config/remote.rs`)
// ---------------------------------------------------------------------------

/// Find the default remote name for `direction` (`Fetch` or `Push`), considering
/// `remote.pushDefault`, single-remote fallback, and `"origin"`.
pub fn repoRemoteDefaultNameFor(repo: *const Repository, direction: Direction) -> ([]const u8)? {
    return remoteDefaultName(repo, direction);
}

/// Open the remote configured for `branch_short_name` in `direction`, falling back to default remote.
pub fn repoFindRemoteForBranch(
    repo: *const Repository,
    branch_short_name: []const u8,
    direction: Direction,
) -> RemoteResult {
    const rname_opt: ([]const u8)? = if (direction == Direction.Push)
        (repoBranchPushRemoteName(repo, branch_short_name) orelse repoBranchRemoteName(repo, branch_short_name))
    else
        repoBranchRemoteName(repo, branch_short_name);

    const effective = rname_opt orelse (remoteDefaultName(repo, direction) orelse return RemoteResult{
        remote: null,
        err: GixError.withDetail(GixErrorKind.NotFound, "no remote configured for branch", branch_short_name),
    });
    return findRemoteByName(repo, effective);
}

/// Open the repository's default remote for `direction`.
pub fn repoFindDefaultRemote(repo: *const Repository, direction: Direction) -> RemoteResult {
    const rname = remoteDefaultName(repo, direction) orelse return RemoteResult{
        remote: null,
        err: GixError.make(GixErrorKind.NotFound, "no default remote configured"),
    };
    return findRemoteByName(repo, rname);
}

// ---------------------------------------------------------------------------
// Typed Repository Config Readers (mirroring `repository/config/mod.rs`)
// ---------------------------------------------------------------------------

pub fn repoConfigString(repo: *const Repository, section: []const u8, subsection: ([]const u8)?, key: []const u8) -> ([]const u8)? {
    return lookupLastEntry(repo.config_entries.slice(), section, subsection, key);
}

pub fn repoConfigBool(repo: *const Repository, section: []const u8, subsection: ([]const u8)?, key: []const u8) -> bool? {
    const raw = lookupLastEntry(repo.config_entries.slice(), section, subsection, key) orelse return null;
    return parseConfigBool(raw);
}

pub fn repoConfigInt(repo: *const Repository, section: []const u8, subsection: ([]const u8)?, key: []const u8) -> i64? {
    const raw = lookupLastEntry(repo.config_entries.slice(), section, subsection, key) orelse return null;
    return parseConfigInt(raw);
}

pub fn repoConfigAllStrings(
    repo: *const Repository,
    section: []const u8,
    subsection: ([]const u8)?,
    key: []const u8,
) -> GixList<[]const u8> {
    return lookupAllEntries(repo.allocator, repo.config_entries.slice(), section, subsection, key);
}

pub fn repoFetchSettings(repo: *const Repository) -> FetchSettings {
    return readFetchSettings(repo.config_entries.slice());
}

pub fn repoPushSettings(repo: *const Repository) -> PushSettings {
    return readPushSettings(repo.config_entries.slice());
}

pub fn repoDiffSettings(repo: *const Repository) -> DiffSettings {
    return readDiffSettings(repo.config_entries.slice());
}

pub fn repoMergeSettings(repo: *const Repository) -> MergeSettings {
    return readMergeSettings(repo.config_entries.slice());
}

pub fn repoPackSettings(repo: *const Repository) -> PackSettings {
    return readPackSettings(repo.config_entries.slice());
}

pub fn repoIndexSettings(repo: *const Repository) -> IndexSettings {
    return readIndexSettings(repo.config_entries.slice());
}

pub fn repoStatusSettings(repo: *const Repository) -> StatusSettings {
    return readStatusSettings(repo.config_entries.slice());
}

// ---------------------------------------------------------------------------
// Extended Proxy, SSL, Push-Default, Core & Identity Configuration
// (mirroring remaining sections of `src/repository/config/{mod,branch,transport}.rs`)
// ---------------------------------------------------------------------------

/// HTTP proxy authentication method (`http.proxyAuthMethod`).
pub enum ProxyAuthMethod {
    AnyAuth,
    Basic,
    Digest,
    Negotiate,
    Ntlm,

    pub static fn parse(raw: []const u8) -> ProxyAuthMethod? {
        const s = trimAsciiWhitespace(raw);
        if (eqIgnoreAsciiCase(s, "anyauth")) return ProxyAuthMethod.AnyAuth;
        if (eqIgnoreAsciiCase(s, "basic")) return ProxyAuthMethod.Basic;
        if (eqIgnoreAsciiCase(s, "digest")) return ProxyAuthMethod.Digest;
        if (eqIgnoreAsciiCase(s, "negotiate")) return ProxyAuthMethod.Negotiate;
        if (eqIgnoreAsciiCase(s, "ntlm")) return ProxyAuthMethod.Ntlm;
        return null;
    }

    pub fn asStr() -> []const u8 {
        return switch (_) {
            .AnyAuth => "anyauth",
            .Basic => "basic",
            .Digest => "digest",
            .Negotiate => "negotiate",
            .Ntlm => "ntlm",
        };
    }
}

/// TLS/SSL version constraint (`http.sslVersion`).
pub enum SslVersion {
    Default,
    TlsV1,
    SslV2,
    SslV3,
    TlsV1_0,
    TlsV1_1,
    TlsV1_2,
    TlsV1_3,

    pub static fn parse(raw: []const u8) -> SslVersion? {
        const s = trimAsciiWhitespace(raw);
        if (s.len == 0 or eqIgnoreAsciiCase(s, "default")) return SslVersion.Default;
        if (eqIgnoreAsciiCase(s, "tlsv1")) return SslVersion.TlsV1;
        if (eqIgnoreAsciiCase(s, "sslv2")) return SslVersion.SslV2;
        if (eqIgnoreAsciiCase(s, "sslv3")) return SslVersion.SslV3;
        if (eqIgnoreAsciiCase(s, "tlsv1.0")) return SslVersion.TlsV1_0;
        if (eqIgnoreAsciiCase(s, "tlsv1.1")) return SslVersion.TlsV1_1;
        if (eqIgnoreAsciiCase(s, "tlsv1.2")) return SslVersion.TlsV1_2;
        if (eqIgnoreAsciiCase(s, "tlsv1.3")) return SslVersion.TlsV1_3;
        return null;
    }
}

/// `push.default` strategy governing refspec synthesis on `git push`.
pub enum PushDefaultMode {
    Nothing,
    Current,
    Upstream,
    Simple,
    Matching,

    pub static fn parse(raw: []const u8) -> PushDefaultMode? {
        const s = trimAsciiWhitespace(raw);
        if (eqIgnoreAsciiCase(s, "nothing")) return PushDefaultMode.Nothing;
        if (eqIgnoreAsciiCase(s, "current")) return PushDefaultMode.Current;
        if (eqIgnoreAsciiCase(s, "upstream") or eqIgnoreAsciiCase(s, "tracking")) return PushDefaultMode.Upstream;
        if (eqIgnoreAsciiCase(s, "simple")) return PushDefaultMode.Simple;
        if (eqIgnoreAsciiCase(s, "matching")) return PushDefaultMode.Matching;
        return null;
    }
}

/// Read `push.default` from repository configuration (defaults to `Simple`).
pub fn repoPushDefaultMode(repo: *const Repository) -> PushDefaultMode {
    if (raw := lookupLastEntry(repo.config_entries.slice(), "push", null, "default")) {
        if (m := PushDefaultMode.parse(raw)) return m;
    }
    return PushDefaultMode.Simple;
}

/// Read `http.proxyAuthMethod` scoped to `target_url` (defaults to `AnyAuth`).
pub fn repoHttpProxyAuthMethod(repo: *const Repository, target_url: []const u8) -> ProxyAuthMethod {
    if (raw := lookupHttpUrlScoped(repo.config_entries.slice(), target_url, "proxyauthmethod")) {
        if (m := ProxyAuthMethod.parse(raw)) return m;
    }
    return ProxyAuthMethod.AnyAuth;
}

/// Read `http.sslVersion` scoped to `target_url` (defaults to `Default`).
pub fn repoHttpSslVersion(repo: *const Repository, target_url: []const u8) -> SslVersion {
    if (raw := lookupHttpUrlScoped(repo.config_entries.slice(), target_url, "sslversion")) {
        if (v := SslVersion.parse(raw)) return v;
    }
    return SslVersion.Default;
}

/// Aggregated `core.*` repository configuration settings.
pub struct CoreRepositoryConfig {
    pub bare: bool,
    pub filemode: bool,
    pub symlinks: bool,
    pub ignore_case: bool,
    pub precompose_unicode: bool,
    pub long_paths: bool,
    pub protect_hfs: bool,
    pub protect_ntfs: bool,
    pub abbrev_len: usize?,
    pub editor: ([]const u8)?,
    pub pager: ([]const u8)?,
    pub excludes_file: ([]const u8)?,
    pub attributes_file: ([]const u8)?,
    pub hooks_path: ([]const u8)?,
}

/// Read the aggregated `core.*` configuration settings from `repo`.
pub fn repoCoreConfig(repo: *const Repository) -> CoreRepositoryConfig {
    let abbrev: usize? = null;
    if (raw := lookupLastEntry(repo.config_entries.slice(), "core", null, "abbrev")) {
        if (v := parseConfigInt(raw)) {
            if (v >= 4 and v <= 64) {
                abbrev = @as(usize, @intCast(v));
            }
        }
    }
    return CoreRepositoryConfig{
        bare: repoConfigBool(repo, "core", null, "bare") orelse repo.isBare(),
        filemode: repoConfigBool(repo, "core", null, "filemode") orelse repo.config.file_mode,
        symlinks: repoConfigBool(repo, "core", null, "symlinks") orelse repo.config.symlinks,
        ignore_case: repoConfigBool(repo, "core", null, "ignorecase") orelse repo.config.ignore_case,
        precompose_unicode: repoConfigBool(repo, "core", null, "precomposeunicode") orelse repo.config.precompose_unicode,
        long_paths: repoConfigBool(repo, "core", null, "longpaths") orelse false,
        protect_hfs: repoConfigBool(repo, "core", null, "protecthfs") orelse false,
        protect_ntfs: repoConfigBool(repo, "core", null, "protectntfs") orelse true,
        abbrev_len: abbrev,
        editor: lookupLastEntry(repo.config_entries.slice(), "core", null, "editor"),
        pager: lookupLastEntry(repo.config_entries.slice(), "core", null, "pager"),
        excludes_file: lookupLastEntry(repo.config_entries.slice(), "core", null, "excludesfile"),
        attributes_file: lookupLastEntry(repo.config_entries.slice(), "core", null, "attributesfile"),
        hooks_path: lookupLastEntry(repo.config_entries.slice(), "core", null, "hookspath"),
    };
}

/// Resolved upstream tracking target for a local branch.
pub struct BranchUpstreamInfo {
    pub remote_name: []const u8,
    pub merge_ref: []const u8,
    pub tracking_ref_owned: []u8,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        freeBytes(allocator, _.tracking_ref_owned);
        _.tracking_ref_owned = emptyU8Slice();
    }
}

/// Resolve the upstream remote, merge ref, and local remote-tracking ref for `branch_short_name`.
pub fn repoResolveBranchUpstream(repo: *const Repository, branch_short_name: []const u8) -> BranchUpstreamInfo? {
    const rname = repoBranchRemoteName(repo, branch_short_name) orelse return null;
    const mref = repoBranchMergeRefName(repo, branch_short_name) orelse return null;
    const track = repoBranchRemoteTrackingRefName(repo, branch_short_name) orelse return null;
    return BranchUpstreamInfo{
        remote_name: rname,
        merge_ref: mref,
        tracking_ref_owned: track,
    };
}

/// Check whether `target_host` is matched by a comma-separated `no_proxy` pattern list.
pub fn isHostBypassedByNoProxy(target_host: []const u8, no_proxy_list: []const u8) -> bool {
    if (no_proxy_list.len == 0 or target_host.len == 0) return false;
    let pos: usize = 0;
    while (pos < no_proxy_list.len) {
        let end = pos;
        while (end < no_proxy_list.len and no_proxy_list[end] != ',') end += 1;
        const pat = trimAsciiWhitespace(no_proxy_list[pos..end]);
        pos = if (end < no_proxy_list.len) end + 1 else no_proxy_list.len;
        if (pat.len == 0) continue;
        if (eqBytes(pat, "*")) return true;
        if (eqIgnoreAsciiCase(target_host, pat)) return true;
        if (pat[0] == '.' and target_host.len >= pat.len) {
            if (eqIgnoreAsciiCase(target_host[target_host.len - pat.len ..], pat)) return true;
        } else if (target_host.len > pat.len and target_host[target_host.len - pat.len - 1] == '.') {
            if (eqIgnoreAsciiCase(target_host[target_host.len - pat.len ..], pat)) return true;
        }
    }
    return false;
}

/// Rewrite a remote URL according to `url.<base>.insteadOf` / `pushInsteadOf` rules in `repo`.
pub fn repoRewriteRemoteUrl(repo: *const Repository, raw_url: []const u8, direction: Direction) -> ([]u8)? {
    return rewriteRemoteUrl(repo, raw_url, direction);
}
