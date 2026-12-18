// Source: crates.io/gix@0.91.0 (https://github.com/GitoxideLabs/gitoxide, MIT OR Apache-2.0)
// Remote configuration, Direction, RefSpec parsing/matching, FetchTags, Shallow, URL rewrite, and Remote discovery/saving.
// Ported from `src/remote/{mod,name,init,access,build,save,url/*}.rs`.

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
    endsWith,
    trimAsciiWhitespace,
} from "./types.cp";
import {
    parseConfigBool,
    parseConfigUint,
} from "./config_tree.cp";
import {
    ConfigSourceKind,
    lookupLastEntry,
    lookupAllEntries,
    appendEntry,
} from "./config_cache.cp";
import {
    UrlRewriteRule,
    rewriteUrl,
} from "./index_ops.cp";

// ---------------------------------------------------------------------------
// Direction, FetchTags, Shallow, RemoteName
// ---------------------------------------------------------------------------

/// The direction of a remote operation (fetch or push).
pub enum Direction {
    Fetch,
    Push,

    pub fn asStr() -> []const u8 {
        return switch (_) {
            .Fetch => "fetch",
            .Push => "push",
        };
    }

    pub fn isFetch() -> bool {
        return _ == Direction.Fetch;
    }

    pub fn isPush() -> bool {
        return _ == Direction.Push;
    }
}

/// How tags should be handled during a fetch operation.
pub enum FetchTags {
    /// Fetch tags that point to objects already being fetched (Git default).
    Included,
    /// Fetch all tags from the remote regardless of whether objects are reachable.
    All,
    /// Do not fetch any tags automatically (`--no-tags`).
    None,

    pub fn asStr() -> []const u8 {
        return switch (_) {
            .Included => "included",
            .All => "all",
            .None => "none",
        };
    }

    pub fn toRefSpecStr() -> ([]const u8)? {
        return switch (_) {
            .All => "refs/tags/*:refs/tags/*",
            else => null,
        };
    }

    pub static fn fromTagOptConfig(val: []const u8) -> FetchTags? {
        const trimmed = trimAsciiWhitespace(val);
        if (eqIgnoreAsciiCase(trimmed, "--tags")) return FetchTags.All;
        if (eqIgnoreAsciiCase(trimmed, "--no-tags")) return FetchTags.None;
        if (trimmed.len == 0) return FetchTags.Included;
        return null;
    }
}

/// Shallow fetch boundary strategy (mirroring `gix::remote::fetch::Shallow`).
pub enum ShallowKind {
    /// Do not alter shallow boundaries.
    NoChange,
    /// Fetch history truncated to the specified number of commits from each tip.
    DepthAtRemote,
    /// Deepen existing shallow history by the specified number of commits.
    Deepen,
    /// Deepen or shorten history to include all commits since the given UNIX timestamp.
    Since,
    /// Deepen or shorten history excluding commits reachable from the given revision/ref.
    Exclude,
}

/// Shallow clone/fetch specification.
pub struct Shallow {
    pub kind: ShallowKind,
    pub depth: u32,
    pub since_seconds: i64,
    pub exclude_ref: []u8,

    pub static fn noChange() -> Shallow {
        return Shallow{
            kind: ShallowKind.NoChange,
            depth: 0,
            since_seconds: 0,
            exclude_ref: emptyU8Slice(),
        };
    }

    pub static fn depthAtRemote(commits: u32) -> Shallow {
        return Shallow{
            kind: ShallowKind.DepthAtRemote,
            depth: if (commits == 0) 1 else commits,
            since_seconds: 0,
            exclude_ref: emptyU8Slice(),
        };
    }

    pub static fn deepen(commits: u32) -> Shallow {
        return Shallow{
            kind: ShallowKind.Deepen,
            depth: commits,
            since_seconds: 0,
            exclude_ref: emptyU8Slice(),
        };
    }

    pub static fn since(unix_seconds: i64) -> Shallow {
        return Shallow{
            kind: ShallowKind.Since,
            depth: 0,
            since_seconds: unix_seconds,
            exclude_ref: emptyU8Slice(),
        };
    }

    pub static fn exclude(allocator: std.mem.Allocator, rev: []const u8) -> Shallow? {
        const copy = dupBytes(allocator, rev) orelse return null;
        return Shallow{
            kind: ShallowKind.Exclude,
            depth: 0,
            since_seconds: 0,
            exclude_ref: copy,
        };
    }

    pub fn isShallow() -> bool {
        return _.kind != ShallowKind.NoChange;
    }

    pub fn clone(allocator: std.mem.Allocator) -> Shallow? {
        let ex = emptyU8Slice();
        if (_.exclude_ref.len > 0) {
            ex = dupBytes(allocator, _.exclude_ref) orelse return null;
        }
        return Shallow{
            kind: _.kind,
            depth: _.depth,
            since_seconds: _.since_seconds,
            exclude_ref: ex,
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        freeBytes(allocator, _.exclude_ref);
        _.exclude_ref = emptyU8Slice();
    }
}

/// Remote name origin: either a configured symbolic name (e.g. `origin`) or an anonymous URL.
pub enum RemoteNameKind {
    Symbol,
    Url,
}

pub struct RemoteName {
    pub kind: RemoteNameKind,
    pub value: []u8,

    pub static fn symbol(allocator: std.mem.Allocator, name: []const u8) -> RemoteName? {
        const copy = dupBytes(allocator, name) orelse return null;
        return RemoteName{ kind: RemoteNameKind.Symbol, value: copy };
    }

    pub static fn url(allocator: std.mem.Allocator, raw_url: []const u8) -> RemoteName? {
        const copy = dupBytes(allocator, raw_url) orelse return null;
        return RemoteName{ kind: RemoteNameKind.Url, value: copy };
    }

    pub fn asSymbol() -> ([]const u8)? {
        if (_.kind == RemoteNameKind.Symbol) return _.value;
        return null;
    }

    pub fn asUrl() -> ([]const u8)? {
        if (_.kind == RemoteNameKind.Url) return _.value;
        return null;
    }

    pub fn asBstr() -> []const u8 {
        return _.value;
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        freeBytes(allocator, _.value);
        _.value = emptyU8Slice();
    }
}

// ---------------------------------------------------------------------------
// RefSpec Parsing, Normalization & Matching
// ---------------------------------------------------------------------------

pub enum RefSpecMode {
    Normal,
    Force,
    Negative,

    pub fn asPrefix() -> []const u8 {
        return switch (_) {
            .Normal => "",
            .Force => "+",
            .Negative => "^",
        };
    }
}

pub enum RefSpecOp {
    Fetch,
    Push,
}

/// A parsed Git refspec: `[+|^]<src>[:<dst>]`.
pub struct RefSpec {
    pub mode: RefSpecMode,
    pub op: RefSpecOp,
    pub src: []u8,
    pub dst: []u8,
    pub has_dst: bool,
    pub has_glob: bool,

    pub fn isForce() -> bool {
        return _.mode == RefSpecMode.Force;
    }

    pub fn isNegative() -> bool {
        return _.mode == RefSpecMode.Negative;
    }

    pub fn isDeletion() -> bool {
        return _.op == RefSpecOp.Push and _.src.len == 0 and _.has_dst and _.dst.len > 0;
    }

    pub fn source() -> ([]const u8)? {
        if (_.src.len == 0) return null;
        return _.src;
    }

    pub fn destination() -> ([]const u8)? {
        if (!_.has_dst or _.dst.len == 0) return null;
        return _.dst;
    }

    pub fn format(allocator: std.mem.Allocator) -> ([]u8)? {
        let buf = ByteBuf.empty();
        if (!buf.appendSlice(allocator, _.mode.asPrefix())) {
            buf.deinit(allocator);
            return null;
        }
        if (!buf.appendSlice(allocator, _.src)) {
            buf.deinit(allocator);
            return null;
        }
        if (_.has_dst) {
            if (!buf.append(allocator, ':') or !buf.appendSlice(allocator, _.dst)) {
                buf.deinit(allocator);
                return null;
            }
        }
        const out = dupBytes(allocator, buf.slice());
        buf.deinit(allocator);
        return out;
    }

    pub fn clone(allocator: std.mem.Allocator) -> RefSpec? {
        const s = dupBytes(allocator, _.src) orelse return null;
        const d = dupBytes(allocator, _.dst) orelse {
            freeBytes(allocator, s);
            return null;
        };
        return RefSpec{
            mode: _.mode,
            op: _.op,
            src: s,
            dst: d,
            has_dst: _.has_dst,
            has_glob: _.has_glob,
        };
    }

    pub fn eql(other: *const RefSpec) -> bool {
        return _.mode == other.mode and
            _.op == other.op and
            _.has_dst == other.has_dst and
            _.has_glob == other.has_glob and
            eqBytes(_.src, other.src) and
            eqBytes(_.dst, other.dst);
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        freeBytes(allocator, _.src);
        freeBytes(allocator, _.dst);
        _.src = emptyU8Slice();
        _.dst = emptyU8Slice();
    }
}

pub struct RefSpecParseResult {
    pub spec: RefSpec?,
    pub err: GixError,

    pub fn isOk() -> bool {
        return _.err.isOk() and _.spec != null;
    }
}

fn countChar(s: []const u8, ch: u8) -> usize {
    let n: usize = 0;
    for (c of s) {
        if (c == ch) n += 1;
    }
    return n;
}

fn findChar(s: []const u8, ch: u8) -> usize? {
    let i: usize = 0;
    while (i < s.len) {
        if (s[i] == ch) return i;
        i += 1;
    }
    return null;
}

fn validateRefSpecSide(side: []const u8) -> bool {
    if (side.len == 0) return true;
    // Reject obvious invalid Git ref patterns like `..`, `@{`, trailing `.`, or control chars
    let i: usize = 0;
    while (i < side.len) {
        const c = side[i];
        if (c < 0x20 or c == 0x7f or c == ' ' or c == '~' or c == '^' or c == ':' or c == '?' or c == '[') {
            return false;
        }
        if (c == '.' and i + 1 < side.len and side[i + 1] == '.') {
            return false;
        }
        if (c == '@' and i + 1 < side.len and side[i + 1] == '{') {
            return false;
        }
        i += 1;
    }
    if (side[side.len - 1] == '.' or side[side.len - 1] == '/') return false;
    return true;
}

/// Parse a Git refspec string for either `Fetch` or `Push`.
pub fn parseRefSpec(allocator: std.mem.Allocator, raw: []const u8, op: RefSpecOp) -> RefSpecParseResult {
    const trimmed = trimAsciiWhitespace(raw);
    if (trimmed.len == 0) {
        return RefSpecParseResult{
            spec: null,
            err: GixError.make(GixErrorKind.InvalidInput, "empty refspec"),
        };
    }

    let mode = RefSpecMode.Normal;
    let body = trimmed;
    if (body[0] == '+') {
        mode = RefSpecMode.Force;
        body = body[1..];
    } else if (body[0] == '^') {
        mode = RefSpecMode.Negative;
        body = body[1..];
    }

    if (body.len == 0) {
        return RefSpecParseResult{
            spec: null,
            err: GixError.make(GixErrorKind.InvalidInput, "refspec missing pattern after prefix"),
        };
    }

    let src_part: []const u8 = body;
    let dst_part: []const u8 = "";
    let has_dst = false;

    if (colon_idx := findChar(body, ':')) {
        src_part = body[0..colon_idx];
        dst_part = body[colon_idx + 1 ..];
        has_dst = true;
        // Negative refspecs cannot have a destination side.
        if (mode == RefSpecMode.Negative) {
            return RefSpecParseResult{
                spec: null,
                err: GixError.make(GixErrorKind.InvalidInput, "negative refspec cannot have a destination"),
            };
        }
        // Reject a second colon.
        if (findChar(dst_part, ':') != null) {
            return RefSpecParseResult{
                spec: null,
                err: GixError.make(GixErrorKind.InvalidInput, "refspec contains multiple colons"),
            };
        }
    }

    if (op == RefSpecOp.Fetch and src_part.len == 0) {
        return RefSpecParseResult{
            spec: null,
            err: GixError.make(GixErrorKind.InvalidInput, "fetch refspec must have a non-empty source"),
        };
    }

    if (!validateRefSpecSide(src_part) or !validateRefSpecSide(dst_part)) {
        return RefSpecParseResult{
            spec: null,
            err: GixError.make(GixErrorKind.InvalidInput, "invalid characters in refspec"),
        };
    }

    const src_stars = countChar(src_part, '*');
    const dst_stars = countChar(dst_part, '*');
    if (src_stars > 1 or dst_stars > 1) {
        return RefSpecParseResult{
            spec: null,
            err: GixError.make(GixErrorKind.InvalidInput, "refspec may contain at most one '*' per side"),
        };
    }
    if (has_dst and dst_part.len > 0 and (src_stars != dst_stars)) {
        return RefSpecParseResult{
            spec: null,
            err: GixError.make(GixErrorKind.InvalidInput, "refspec glob '*' must appear on both sides or neither"),
        };
    }

    const src_owned = dupBytes(allocator, src_part) orelse {
        return RefSpecParseResult{ spec: null, err: GixError.make(GixErrorKind.OutOfMemory, "oom") };
    };
    const dst_owned = dupBytes(allocator, dst_part) orelse {
        freeBytes(allocator, src_owned);
        return RefSpecParseResult{ spec: null, err: GixError.make(GixErrorKind.OutOfMemory, "oom") };
    };

    return RefSpecParseResult{
        spec: RefSpec{
            mode: mode,
            op: op,
            src: src_owned,
            dst: dst_owned,
            has_dst: has_dst,
            has_glob: src_stars == 1,
        },
        err: GixError.ok(),
    };
}

/// Match a single ref name against a single RefSpec source pattern.
/// Returns the mapped destination ref name (if destination exists) or null if no match.
pub struct RefSpecSingleMatch {
    pub matched: bool,
    pub mapped_dst: ([]u8)?,
    pub is_force: bool,
    pub is_negative: bool,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        if (d := _.mapped_dst) {
            freeBytes(allocator, d);
            _.mapped_dst = null;
        }
    }
}

fn matchGlobPattern(pattern: []const u8, candidate: []const u8) -> ([]const u8)? {
    if (star := findChar(pattern, '*')) {
        const prefix = pattern[0..star];
        const suffix = pattern[star + 1 ..];
        if (candidate.len < prefix.len + suffix.len) return null;
        if (!startsWith(candidate, prefix)) return null;
        if (!endsWith(candidate, suffix)) return null;
        return candidate[prefix.len .. candidate.len - suffix.len];
    }
    if (eqBytes(pattern, candidate)) return "";
    return null;
}

fn expandGlobPattern(allocator: std.mem.Allocator, pattern: []const u8, captured: []const u8) -> ([]u8)? {
    if (star := findChar(pattern, '*')) {
        let buf = ByteBuf.empty();
        if (!buf.appendSlice(allocator, pattern[0..star]) or
            !buf.appendSlice(allocator, captured) or
            !buf.appendSlice(allocator, pattern[star + 1 ..]))
        {
            buf.deinit(allocator);
            return null;
        }
        const out = dupBytes(allocator, buf.slice());
        buf.deinit(allocator);
        return out;
    }
    return dupBytes(allocator, pattern);
}

/// Expand short ref names like `main` against standard `refs/heads/` or `refs/tags/` when matching.
fn matchRefSpecSource(pattern: []const u8, ref_name: []const u8) -> ([]const u8)? {
    if (cap := matchGlobPattern(pattern, ref_name)) return cap;
    // If pattern does not start with `refs/` and is not `HEAD`, try matching against `refs/heads/<pattern>` and `refs/tags/<pattern>`.
    if (!startsWith(pattern, "refs/") and !eqBytes(pattern, "HEAD") and findChar(pattern, '*') == null) {
        if (startsWith(ref_name, "refs/heads/") and eqBytes(ref_name[11..], pattern)) {
            return "";
        }
        if (startsWith(ref_name, "refs/tags/") and eqBytes(ref_name[10..], pattern)) {
            return "";
        }
    }
    return null;
}

/// Match a single `RefSpec` against `ref_name`.
pub fn matchSingleRefSpec(allocator: std.mem.Allocator, spec: *const RefSpec, ref_name: []const u8) -> RefSpecSingleMatch {
    const captured = matchRefSpecSource(spec.src, ref_name) orelse {
        return RefSpecSingleMatch{
            matched: false,
            mapped_dst: null,
            is_force: false,
            is_negative: false,
        };
    };

    if (spec.isNegative()) {
        return RefSpecSingleMatch{
            matched: true,
            mapped_dst: null,
            is_force: false,
            is_negative: true,
        };
    }

    let mapped: ([]u8)? = null;
    if (spec.has_dst and spec.dst.len > 0) {
        mapped = expandGlobPattern(allocator, spec.dst, captured);
    }
    return RefSpecSingleMatch{
        matched: true,
        mapped_dst: mapped,
        is_force: spec.isForce(),
        is_negative: false,
    };
}

/// A matched entry produced by `matchRefSpecs`.
pub struct RefSpecMatchItem {
    pub spec_index: usize,
    pub src_name: []u8,
    pub dst_name: ([]u8)?,
    pub is_force: bool,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        freeBytes(allocator, _.src_name);
        _.src_name = emptyU8Slice();
        if (d := _.dst_name) {
            freeBytes(allocator, d);
            _.dst_name = null;
        }
    }
}

/// Outcome of matching a list of candidate ref names against a set of refspecs (respecting negative specs).
pub struct RefSpecMatchGroup {
    pub mappings: GixList<RefSpecMatchItem>,
    pub unmatched_spec_indices: GixList<usize>,

    pub static fn empty() -> RefSpecMatchGroup {
        return RefSpecMatchGroup{
            mappings: GixList<RefSpecMatchItem>.empty(),
            unmatched_spec_indices: GixList<usize>.empty(),
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        let i: usize = 0;
        while (i < _.mappings.len()) {
            _.mappings.ptr[i].deinit(allocator);
            i += 1;
        }
        _.mappings.deinit(allocator);
        _.unmatched_spec_indices.deinit(allocator);
    }
}

/// Match `ref_names` against `specs`, applying negative refspecs as exclusions.
pub fn matchRefSpecs(
    allocator: std.mem.Allocator,
    specs: []const RefSpec,
    ref_names: []const []const u8,
) -> RefSpecMatchGroup {
    let out = RefSpecMatchGroup.empty();
    let spec_matched = GixList<bool>.empty();
    defer spec_matched.deinit(allocator);
    let i: usize = 0;
    while (i < specs.len) {
        * = spec_matched.append(allocator, false);
        i += 1;
    }

    for (ref_name of ref_names) {
        // First check if excluded by any negative refspec.
        let excluded = false;
        let si: usize = 0;
        while (si < specs.len) {
            if (!specs[si].isNegative()) { si += 1; continue; }
            let m = matchSingleRefSpec(allocator, &specs[si], ref_name);
            if (m.matched) {
                excluded = true;
                spec_matched.ptr[si] = true;
                m.deinit(allocator);
                break;
            }
            m.deinit(allocator);
            si += 1;
        }
        if (excluded) continue;

        // Apply all positive refspecs.
        si = 0;
        while (si < specs.len) {
            if (specs[si].isNegative()) { si += 1; continue; }
            let m = matchSingleRefSpec(allocator, &specs[si], ref_name);
            if (m.matched) {
                spec_matched.ptr[si] = true;
                const src_dup = dupBytes(allocator, ref_name) orelse {
                    m.deinit(allocator);
                    continue;
                };
                const item = RefSpecMatchItem{
                    spec_index: si,
                    src_name: src_dup,
                    dst_name: m.mapped_dst,
                    is_force: m.is_force,
                };
                if (!out.mappings.append(allocator, item)) {
                    freeBytes(allocator, src_dup);
                    if (d := m.mapped_dst) freeBytes(allocator, d);
                }
            } else {
                m.deinit(allocator);
            }
            si += 1;
        }
    }

    let si: usize = 0;
    while (si < specs.len) {
        if (!spec_matched.ptr[si] and !specs[si].isNegative()) {
            * = out.unmatched_spec_indices.append(allocator, si);
        }
        si += 1;
    }
    return out;
}

// ---------------------------------------------------------------------------
// URL Scheme Classification & Permission Check (src/remote/url/*)
// ---------------------------------------------------------------------------

pub enum UrlScheme {
    File,
    Git,
    Ssh,
    Http,
    Https,
    Custom,

    pub fn asStr() -> []const u8 {
        return switch (_) {
            .File => "file",
            .Git => "git",
            .Ssh => "ssh",
            .Http => "http",
            .Https => "https",
            .Custom => "custom",
        };
    }

    pub fn isLocal() -> bool {
        return _ == UrlScheme.File;
    }

    pub fn isNetwork() -> bool {
        return _ != UrlScheme.File;
    }
}

pub enum SchemePermission {
    Allow,
    Deny,
    AllowForUser,
}

/// Detect the transport URL scheme of a Git remote URL (supports SCP-like `user@host:path` and local paths).
pub struct ParsedGitUrl {
    pub scheme: UrlScheme,
    pub raw: []const u8,
}

pub fn parseGitUrl(raw_url: []const u8) -> ParsedGitUrl {
    return ParsedGitUrl{ scheme: detectUrlScheme(raw_url), raw: raw_url };
}

pub fn detectUrlScheme(raw_url: []const u8) -> UrlScheme {
    const u = trimAsciiWhitespace(raw_url);
    if (startsWith(u, "https://") or startsWith(u, "HTTPS://")) return UrlScheme.Https;
    if (startsWith(u, "http://") or startsWith(u, "HTTP://")) return UrlScheme.Http;
    if (startsWith(u, "ssh://") or startsWith(u, "SSH://") or startsWith(u, "git+ssh://")) return UrlScheme.Ssh;
    if (startsWith(u, "git://") or startsWith(u, "GIT://")) return UrlScheme.Git;
    if (startsWith(u, "file://") or startsWith(u, "FILE://")) return UrlScheme.File;

    // Check for `scheme://`
    let i: usize = 0;
    while (i + 2 < u.len) {
        if (u[i] == ':' and u[i + 1] == '/' and u[i + 2] == '/') {
            return UrlScheme.Custom;
        }
        i += 1;
    }

    // SCP-like syntax: `host:path` where colon precedes any slash and is not a Windows drive letter (`C:\` or `C:/`).
    if (colon := findChar(u, ':')) {
        if (colon > 1) {
            const slash = findChar(u, '/');
            if (slash == null or colon < slash.?) {
                return UrlScheme.Ssh;
            }
        }
    }
    return UrlScheme.File;
}

/// Strip `file://` prefix if present, returning a filesystem path.
pub fn fileUrlToPath(raw_url: []const u8) -> []const u8 {
    if (startsWith(raw_url, "file://")) {
        return raw_url[7..];
    }
    return raw_url;
}

/// Evaluate `protocol.<scheme>.allow` configuration (mirroring `src/remote/url/scheme_permission.rs`).
pub fn checkSchemePermission(repo: *const Repository, scheme: UrlScheme, is_user_initiated: bool) -> GixError {
    const scheme_name = scheme.asStr();
    // Lookup `protocol.<scheme>.allow`
    if (val := lookupLastEntry(&repo.config_entries, "protocol", scheme_name, "allow")) {
        if (eqIgnoreAsciiCase(val, "always")) return GixError.ok();
        if (eqIgnoreAsciiCase(val, "never")) {
            return GixError.withDetail(GixErrorKind.PermissionDenied, "protocol scheme disallowed by config", scheme_name);
        }
        if (eqIgnoreAsciiCase(val, "user")) {
            if (is_user_initiated) return GixError.ok();
            return GixError.withDetail(GixErrorKind.PermissionDenied, "protocol scheme allowed only for user-initiated operations", scheme_name);
        }
    }
    // Lookup `protocol.allow`
    if (val := lookupLastEntry(&repo.config_entries, "protocol", null, "allow")) {
        if (eqIgnoreAsciiCase(val, "always")) return GixError.ok();
        if (eqIgnoreAsciiCase(val, "never")) {
            return GixError.withDetail(GixErrorKind.PermissionDenied, "all protocols disallowed by config", scheme_name);
        }
        if (eqIgnoreAsciiCase(val, "user")) {
            if (is_user_initiated) return GixError.ok();
            return GixError.withDetail(GixErrorKind.PermissionDenied, "protocols allowed only for user-initiated operations", scheme_name);
        }
    }
    // Built-in defaults: file, git, ssh, http, https allowed; custom schemes require explicit config.
    if (scheme == UrlScheme.Custom and !is_user_initiated) {
        return GixError.withDetail(GixErrorKind.PermissionDenied, "custom protocol disallowed without explicit allow", scheme_name);
    }
    return GixError.ok();
}

/// Collect `url.<base>.insteadOf` and `url.<base>.pushInsteadOf` rewrite rules from repository config.
pub fn collectUrlRewriteRules(repo: *const Repository, direction: Direction) -> GixList<UrlRewriteRule> {
    let rules = GixList<UrlRewriteRule>.empty();
    const target_key = if (direction == Direction.Push) "pushinsteadof" else "insteadof";
    for (kv of repo.config_entries.slice()) {
        if (!eqIgnoreAsciiCase(kv.section, "url")) continue;
        const sub = kv.subsection orelse continue;
        if (eqIgnoreAsciiCase(kv.key, "insteadof") or
            (direction == Direction.Push and eqIgnoreAsciiCase(kv.key, target_key)))
        {
            const rule = UrlRewriteRule{
                instead_of: kv.value,
                replacement: sub,
                push_only: eqIgnoreAsciiCase(kv.key, "pushinsteadof"),
            };
            * = rules.append(repo.allocator, rule);
        }
    }
    return rules;
}

/// Rewrite a remote URL using configured `url.<base>.insteadOf` / `pushInsteadOf` rules.
pub fn rewriteRemoteUrl(repo: *const Repository, raw_url: []const u8, direction: Direction) -> ([]u8)? {
    let rules = collectUrlRewriteRules(repo, direction);
    defer rules.deinit(repo.allocator);
    return rewriteUrl(repo.allocator, raw_url, rules.slice(), direction == Direction.Push);
}

// ---------------------------------------------------------------------------
// Remote Struct & Lifecycle (src/remote/{mod,init,access,build,save}.rs)
// ---------------------------------------------------------------------------

/// A configured or anonymous Git remote bound to a `Repository`.
pub struct Remote {
    pub repo: *const Repository,
    pub name: RemoteName?,
    pub url: ([]u8)?,
    pub push_url: ([]u8)?,
    pub fetch_specs: GixList<RefSpec>,
    pub push_specs: GixList<RefSpec>,
    pub fetch_tags: FetchTags,
    pub mirror: bool,
    pub prune: bool,
    pub prune_tags: bool,
    pub promisor: bool,
    pub partial_clone_filter: ([]u8)?,

    pub static fn initAnonymous(repo: *const Repository, raw_url: []const u8) -> Remote? {
        const u = rewriteRemoteUrl(repo, raw_url, Direction.Fetch) orelse dupBytes(repo.allocator, raw_url) orelse return null;
        return Remote{
            repo: repo,
            name: RemoteName.url(repo.allocator, u),
            url: u,
            push_url: null,
            fetch_specs: GixList<RefSpec>.empty(),
            push_specs: GixList<RefSpec>.empty(),
            fetch_tags: FetchTags.Included,
            mirror: false,
            prune: false,
            prune_tags: false,
            promisor: false,
            partial_clone_filter: null,
        };
    }

    /// Return the remote name (symbolic name or URL), if present.
    pub fn remoteName() -> ([]const u8)? {
        if (n := _.name) return n.asBstr();
        return null;
    }

    /// Return the symbolic name (e.g. `origin`), or null for anonymous remotes.
    pub fn symbolName() -> ([]const u8)? {
        if (n := _.name) return n.asSymbol();
        return null;
    }

    /// Return the effective URL for the given `Direction`.
    pub fn urlFor(direction: Direction) -> ([]const u8)? {
        if (direction == Direction.Push) {
            if (pu := _.push_url) return pu;
        }
        if (u := _.url) return u;
        return null;
    }

    /// Return the detected URL scheme for `direction`.
    pub fn urlScheme(direction: Direction) -> UrlScheme? {
        const u = _.urlFor(direction) orelse return null;
        return detectUrlScheme(u);
    }

    /// Return the refspecs for the given `Direction`.
    pub fn refSpecs(direction: Direction) -> []const RefSpec {
        return switch (direction) {
            .Fetch => _.fetch_specs.slice(),
            .Push => _.push_specs.slice(),
        };
    }

    /// Override fetch tags behavior.
    pub fn withFetchTags(*_, tags: FetchTags) {
        _.fetch_tags = tags;
    }

    /// Replace refspecs for `direction` from raw refspec strings.
    pub fn replaceRefSpecs(*_, raw_specs: []const []const u8, direction: Direction) -> GixError {
        const alloc = _.repo.allocator;
        const op = if (direction == Direction.Fetch) RefSpecOp.Fetch else RefSpecOp.Push;
        let parsed = GixList<RefSpec>.empty();
        for (raw of raw_specs) {
            const res = parseRefSpec(alloc, raw, op);
            if (res.err.isErr()) {
                let i: usize = 0;
                while (i < parsed.len()) {
                    parsed.ptr[i].deinit(alloc);
                    i += 1;
                }
                parsed.deinit(alloc);
                return res.err;
            }
            if (!parsed.append(alloc, res.spec.?)) {
                let tmp = res.spec.?;
                tmp.deinit(alloc);
                let i: usize = 0;
                while (i < parsed.len()) {
                    parsed.ptr[i].deinit(alloc);
                    i += 1;
                }
                parsed.deinit(alloc);
                return GixError.make(GixErrorKind.OutOfMemory, "oom");
            }
        }
        if (direction == Direction.Fetch) {
            let i: usize = 0;
            while (i < _.fetch_specs.len()) {
                _.fetch_specs.ptr[i].deinit(alloc);
                i += 1;
            }
            _.fetch_specs.deinit(alloc);
            _.fetch_specs = parsed;
        } else {
            let i: usize = 0;
            while (i < _.push_specs.len()) {
                _.push_specs.ptr[i].deinit(alloc);
                i += 1;
            }
            _.push_specs.deinit(alloc);
            _.push_specs = parsed;
        }
        return GixError.ok();
    }

    /// Append a single refspec string for `direction`.
    pub fn addRefSpec(*_, raw_spec: []const u8, direction: Direction) -> GixError {
        const alloc = _.repo.allocator;
        const op = if (direction == Direction.Fetch) RefSpecOp.Fetch else RefSpecOp.Push;
        const res = parseRefSpec(alloc, raw_spec, op);
        if (res.err.isErr()) return res.err;
        if (direction == Direction.Fetch) {
            if (!_.fetch_specs.append(alloc, res.spec.?)) return GixError.make(GixErrorKind.OutOfMemory, "oom");
        } else {
            if (!_.push_specs.append(alloc, res.spec.?)) return GixError.make(GixErrorKind.OutOfMemory, "oom");
        }
        return GixError.ok();
    }

    /// Set or replace the URL for `direction`.
    pub fn setUrl(*_, raw_url: []const u8, direction: Direction) -> GixError {
        const alloc = _.repo.allocator;
        const copy = dupBytes(alloc, raw_url) orelse return GixError.make(GixErrorKind.OutOfMemory, "oom");
        if (direction == Direction.Push) {
            if (old := _.push_url) freeBytes(alloc, old);
            _.push_url = copy;
        } else {
            if (old := _.url) freeBytes(alloc, old);
            _.url = copy;
        }
        return GixError.ok();
    }

    /// Persist this remote's configuration into a mutable repository's `config_entries`.
    pub fn saveToRepoConfig(repo_mut: *Repository) -> GixError {
        const sym = _.symbolName() orelse {
            return GixError.make(GixErrorKind.InvalidInput, "cannot save anonymous remote without symbolic name");
        };
        const alloc = repo_mut.allocator;
        if (u := _.url) {
            if (!appendEntry(alloc, &repo_mut.config_entries, "remote", sym, "url", u, ConfigSourceKind.Local)) {
                return GixError.make(GixErrorKind.OutOfMemory, "oom");
            }
        }
        if (pu := _.push_url) {
            if (!appendEntry(alloc, &repo_mut.config_entries, "remote", sym, "pushurl", pu, ConfigSourceKind.Local)) {
                return GixError.make(GixErrorKind.OutOfMemory, "oom");
            }
        }
        for (spec of _.fetch_specs.slice()) {
            const formatted = spec.format(alloc) orelse return GixError.make(GixErrorKind.OutOfMemory, "oom");
            defer freeBytes(alloc, formatted);
            if (!appendEntry(alloc, &repo_mut.config_entries, "remote", sym, "fetch", formatted, ConfigSourceKind.Local)) {
                return GixError.make(GixErrorKind.OutOfMemory, "oom");
            }
        }
        for (spec of _.push_specs.slice()) {
            const formatted = spec.format(alloc) orelse return GixError.make(GixErrorKind.OutOfMemory, "oom");
            defer freeBytes(alloc, formatted);
            if (!appendEntry(alloc, &repo_mut.config_entries, "remote", sym, "push", formatted, ConfigSourceKind.Local)) {
                return GixError.make(GixErrorKind.OutOfMemory, "oom");
            }
        }
        if (_.fetch_tags == FetchTags.All) {
            * = appendEntry(alloc, &repo_mut.config_entries, "remote", sym, "tagOpt", "--tags", ConfigSourceKind.Local);
        } else if (_.fetch_tags == FetchTags.None) {
            * = appendEntry(alloc, &repo_mut.config_entries, "remote", sym, "tagOpt", "--no-tags", ConfigSourceKind.Local);
        }
        if (_.mirror) {
            * = appendEntry(alloc, &repo_mut.config_entries, "remote", sym, "mirror", "true", ConfigSourceKind.Local);
        }
        if (_.prune) {
            * = appendEntry(alloc, &repo_mut.config_entries, "remote", sym, "prune", "true", ConfigSourceKind.Local);
        }
        if (_.prune_tags) {
            * = appendEntry(alloc, &repo_mut.config_entries, "remote", sym, "pruneTags", "true", ConfigSourceKind.Local);
        }
        return GixError.ok();
    }

    pub fn deinit(*_) {
        const alloc = _.repo.allocator;
        if (_.name != null) {
            _.name.?.deinit(alloc);
            _.name = null;
        }
        if (u := _.url) {
            freeBytes(alloc, u);
            _.url = null;
        }
        if (pu := _.push_url) {
            freeBytes(alloc, pu);
            _.push_url = null;
        }
        let i: usize = 0;
        while (i < _.fetch_specs.len()) {
            _.fetch_specs.ptr[i].deinit(alloc);
            i += 1;
        }
        _.fetch_specs.deinit(alloc);
        i = 0;
        while (i < _.push_specs.len()) {
            _.push_specs.ptr[i].deinit(alloc);
            i += 1;
        }
        _.push_specs.deinit(alloc);
        if (pcf := _.partial_clone_filter) {
            freeBytes(alloc, pcf);
            _.partial_clone_filter = null;
        }
    }
}

pub struct RemoteResult {
    pub remote: Remote?,
    pub err: GixError,

    pub fn isOk() -> bool {
        return _.err.isOk() and _.remote != null;
    }

    pub fn deinit(*_) {
        if (_.remote != null) {
            _.remote.?.deinit();
            _.remote = null;
        }
    }
}

// ---------------------------------------------------------------------------
// Remote Discovery & Construction (findRemote, tryFindRemote, remoteAt, remoteNames)
// ---------------------------------------------------------------------------

/// List all unique symbolic remote names configured in `repo`.
pub fn remoteNames(repo: *const Repository) -> GixList<[]u8> {
    let out = GixList<[]u8>.empty();
    for (kv of repo.config_entries.slice()) {
        if (!eqIgnoreAsciiCase(kv.section, "remote")) continue;
        const sub = kv.subsection orelse continue;
        let exists_already = false;
        for (existing of out.slice()) {
            if (eqBytes(existing, sub)) {
                exists_already = true;
                break;
            }
        }
        if (!exists_already) {
            if (dup := dupBytes(repo.allocator, sub)) {
                if (!out.append(repo.allocator, dup)) {
                    freeBytes(repo.allocator, dup);
                }
            }
        }
    }
    return out;
}

/// Free a list of owned remote name strings returned by `remoteNames`.
pub fn freeRemoteNames(allocator: std.mem.Allocator, names: *GixList<[]u8>) {
    for (n of names.slice()) {
        freeBytes(allocator, n);
    }
    names.deinit(allocator);
}

/// Create an anonymous `Remote` pointing to `raw_url` (with URL rewrite applied).
pub fn remoteAt(repo: *const Repository, raw_url: []const u8) -> RemoteResult {
    if (trimAsciiWhitespace(raw_url).len == 0) {
        return RemoteResult{
            remote: null,
            err: GixError.make(GixErrorKind.InvalidInput, "empty remote URL"),
        };
    }
    const rem = Remote.initAnonymous(repo, raw_url) orelse {
        return RemoteResult{
            remote: null,
            err: GixError.make(GixErrorKind.OutOfMemory, "oom allocating anonymous remote"),
        };
    };
    return RemoteResult{ remote: rem, err: GixError.ok() };
}

/// Create a named `Remote` with default fetch refspec `+refs/heads/*:refs/remotes/<name>/*`.
pub fn newRemoteWithDefaultFetchSpec(
    repo: *const Repository,
    name: []const u8,
    raw_url: []const u8,
) -> RemoteResult {
    const alloc = repo.allocator;
    const u = rewriteRemoteUrl(repo, raw_url, Direction.Fetch) orelse dupBytes(alloc, raw_url) orelse {
        return RemoteResult{ remote: null, err: GixError.make(GixErrorKind.OutOfMemory, "oom") };
    };
    const rname = RemoteName.symbol(alloc, name) orelse {
        freeBytes(alloc, u);
        return RemoteResult{ remote: null, err: GixError.make(GixErrorKind.OutOfMemory, "oom") };
    };
    let rem = Remote{
        repo: repo,
        name: rname,
        url: u,
        push_url: null,
        fetch_specs: GixList<RefSpec>.empty(),
        push_specs: GixList<RefSpec>.empty(),
        fetch_tags: FetchTags.Included,
        mirror: false,
        prune: false,
        prune_tags: false,
        promisor: false,
        partial_clone_filter: null,
    };

    // Build `+refs/heads/*:refs/remotes/<name>/*`
    let spec_buf = ByteBuf.empty();
    defer spec_buf.deinit(alloc);
    * = spec_buf.appendSlice(alloc, "+refs/heads/*:refs/remotes/");
    * = spec_buf.appendSlice(alloc, name);
    * = spec_buf.appendSlice(alloc, "/*");
    const err = rem.addRefSpec(spec_buf.slice(), Direction.Fetch);
    if (err.isErr()) {
        rem.deinit();
        return RemoteResult{ remote: null, err: err };
    }
    return RemoteResult{ remote: rem, err: GixError.ok() };
}

/// Try to find a configured remote by symbolic name. Returns `remote: null, err: ok` if not found.
pub fn tryFindRemote(repo: *const Repository, name: []const u8) -> RemoteResult {
    const alloc = repo.allocator;
    let found_any = false;
    let raw_url: ([]const u8)? = null;
    let raw_push_url: ([]const u8)? = null;
    let fetch_tags = FetchTags.Included;
    let mirror = false;
    let prune = false;
    let prune_tags = false;
    let promisor = false;
    let pcf: ([]const u8)? = null;

    // Global defaults from `[fetch]`
    if (gp := lookupLastEntry(&repo.config_entries, "fetch", null, "prune")) {
        if (b := parseConfigBool(gp)) prune = b;
    }
    if (gpt := lookupLastEntry(&repo.config_entries, "fetch", null, "prunetags")) {
        if (b := parseConfigBool(gpt)) prune_tags = b;
    }

    let fetch_specs = GixList<RefSpec>.empty();
    let push_specs = GixList<RefSpec>.empty();

    for (kv of repo.config_entries.slice()) {
        if (!eqIgnoreAsciiCase(kv.section, "remote")) continue;
        const sub = kv.subsection orelse continue;
        if (!eqBytes(sub, name)) continue;
        found_any = true;

        if (eqIgnoreAsciiCase(kv.key, "url")) {
            raw_url = kv.value;
        } else if (eqIgnoreAsciiCase(kv.key, "pushurl")) {
            raw_push_url = kv.value;
        } else if (eqIgnoreAsciiCase(kv.key, "fetch")) {
            const parsed = parseRefSpec(alloc, kv.value, RefSpecOp.Fetch);
            if (parsed.isOk()) {
                * = fetch_specs.append(alloc, parsed.spec.?);
            }
        } else if (eqIgnoreAsciiCase(kv.key, "push")) {
            const parsed = parseRefSpec(alloc, kv.value, RefSpecOp.Push);
            if (parsed.isOk()) {
                * = push_specs.append(alloc, parsed.spec.?);
            }
        } else if (eqIgnoreAsciiCase(kv.key, "tagopt")) {
            if (ft := FetchTags.fromTagOptConfig(kv.value)) {
                fetch_tags = ft;
            }
        } else if (eqIgnoreAsciiCase(kv.key, "mirror")) {
            if (b := parseConfigBool(kv.value)) mirror = b;
        } else if (eqIgnoreAsciiCase(kv.key, "prune")) {
            if (b := parseConfigBool(kv.value)) prune = b;
        } else if (eqIgnoreAsciiCase(kv.key, "prunetags")) {
            if (b := parseConfigBool(kv.value)) prune_tags = b;
        } else if (eqIgnoreAsciiCase(kv.key, "promisor")) {
            if (b := parseConfigBool(kv.value)) promisor = b;
        } else if (eqIgnoreAsciiCase(kv.key, "partialclonefilter")) {
            pcf = kv.value;
        }
    }

    if (!found_any) {
        let i: usize = 0;
        while (i < fetch_specs.len()) { fetch_specs.ptr[i].deinit(alloc); i += 1; }
        fetch_specs.deinit(alloc);
        i = 0;
        while (i < push_specs.len()) { push_specs.ptr[i].deinit(alloc); i += 1; }
        push_specs.deinit(alloc);
        return RemoteResult{ remote: null, err: GixError.ok() };
    }

    let url_owned: ([]u8)? = null;
    if (ru := raw_url) {
        url_owned = rewriteRemoteUrl(repo, ru, Direction.Fetch) orelse dupBytes(alloc, ru);
    }
    let push_url_owned: ([]u8)? = null;
    if (rpu := raw_push_url) {
        push_url_owned = rewriteRemoteUrl(repo, rpu, Direction.Push) orelse dupBytes(alloc, rpu);
    } else if (ru := raw_url) {
        // Apply pushInsteadOf if different from fetch URL.
        if (rewritten := rewriteRemoteUrl(repo, ru, Direction.Push)) {
            if (url_owned != null and !eqBytes(rewritten, url_owned.?)) {
                push_url_owned = rewritten;
            } else {
                freeBytes(alloc, rewritten);
            }
        }
    }

    let pcf_owned: ([]u8)? = null;
    if (p := pcf) {
        pcf_owned = dupBytes(alloc, p);
    }

    const rname = RemoteName.symbol(alloc, name);
    return RemoteResult{
        remote: Remote{
            repo: repo,
            name: rname,
            url: url_owned,
            push_url: push_url_owned,
            fetch_specs: fetch_specs,
            push_specs: push_specs,
            fetch_tags: fetch_tags,
            mirror: mirror,
            prune: prune,
            prune_tags: prune_tags,
            promisor: promisor,
            partial_clone_filter: pcf_owned,
        },
        err: GixError.ok(),
    };
}

/// Find a configured remote by name, or return `NotFound` error if absent.
pub fn findRemote(repo: *const Repository, name: []const u8) -> RemoteResult {
    const res = tryFindRemote(repo, name);
    if (res.err.isErr()) return res;
    if (res.remote == null) {
        return RemoteResult{
            remote: null,
            err: GixError.withDetail(GixErrorKind.NotFound, "remote not found", name),
        };
    }
    return res;
}

/// Find the default remote for `direction` (checks `branch.<name>.remote`, `remote.pushDefault`, `origin`, or sole remote).
pub fn findDefaultRemote(repo: *const Repository, current_branch: ([]const u8)?, direction: Direction) -> RemoteResult {
    if (direction == Direction.Push) {
        if (pd := lookupLastEntry(&repo.config_entries, "remote", null, "pushdefault")) {
            return findRemote(repo, pd);
        }
    }
    if (br := current_branch) {
        if (direction == Direction.Push) {
            if (pr := lookupLastEntry(&repo.config_entries, "branch", br, "pushremote")) {
                return findRemote(repo, pr);
            }
        }
        if (r := lookupLastEntry(&repo.config_entries, "branch", br, "remote")) {
            return findRemote(repo, r);
        }
    }
    // Fall back to `origin` if configured.
    const orig = tryFindRemote(repo, "origin");
    if (orig.isOk()) return orig;

    // Otherwise if there is exactly one configured remote, return it.
    let names = remoteNames(repo);
    defer freeRemoteNames(repo.allocator, &names);
    if (names.len() == 1) {
        return findRemote(repo, names.ptr[0]);
    }
    return RemoteResult{
        remote: null,
        err: GixError.make(GixErrorKind.NotFound, "no default remote configured"),
    };
}
