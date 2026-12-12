// Source: crates.io/gix@0.91.0 (https://github.com/GitoxideLabs/gitoxide, MIT OR Apache-2.0)
// Remote connection, authentication callbacks, protocol handshake, capability parsing, and ls-refs parsing.
// Ported from `src/remote/connect.rs`, `src/remote/connection/{mod,access}.rs`.

const std = @import("std");
import {
    Kind as HashKind,
    ObjectId,
    hexDecode,
} from "gix-hash";
import {
    GixError,
    GixErrorKind,
    GixList,
    ByteBuf,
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
    ProtocolVersion,
    SshVariant,
} from "./config_tree.cp";
import {
    TransportConfig,
    resolveTransportConfig,
} from "./index_ops.cp";
import {
    Direction,
    UrlScheme,
    Remote,
    checkSchemePermission,
    fileUrlToPath,
} from "./remote_core.cp";

// ---------------------------------------------------------------------------
// Authentication Callback & Credentials
// ---------------------------------------------------------------------------

pub enum CredentialActionKind {
    Get,
    Store,
    Erase,
}

pub struct CredentialPrompt {
    pub action: CredentialActionKind,
    pub url: []const u8,
    pub username: ([]const u8)?,
    pub password: ([]const u8)?,
    pub attempt: u32,
}

pub struct CredentialResponse {
    pub username: ([]u8)?,
    pub password: ([]u8)?,
    pub accepted: bool,

    pub static fn none() -> CredentialResponse {
        return CredentialResponse{
            username: null,
            password: null,
            accepted: false,
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        if (u := _.username) {
            freeBytes(allocator, u);
            _.username = null;
        }
        if (p := _.password) {
            freeBytes(allocator, p);
            _.password = null;
        }
    }
}

/// Callback type for authenticating remote connections (`gix::remote::connect::AuthenticateFn`).
pub type AuthenticateFn = fn(allocator: std.mem.Allocator, prompt: CredentialPrompt) -> CredentialResponse;

pub fn defaultNoopAuthenticate(allocator: std.mem.Allocator, prompt: CredentialPrompt) -> CredentialResponse {
    * = allocator;
    * = prompt;
    return CredentialResponse.none();
}

// ---------------------------------------------------------------------------
// Remote Capabilities & Protocol Handshake
// ---------------------------------------------------------------------------

pub struct CapabilityEntry {
    pub name: []u8,
    pub value: ([]u8)?,

    pub fn hasValue() -> bool {
        return _.value != null;
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        freeBytes(allocator, _.name);
        _.name = emptyU8Slice();
        if (v := _.value) {
            freeBytes(allocator, v);
            _.value = null;
        }
    }
}

/// Parsed server capabilities from Git protocol v1 or v2 handshake.
pub struct RemoteCapabilities {
    pub protocol_version: ProtocolVersion,
    pub entries: GixList<CapabilityEntry>,

    pub static fn empty(version: ProtocolVersion) -> RemoteCapabilities {
        return RemoteCapabilities{
            protocol_version: version,
            entries: GixList<CapabilityEntry>.empty(),
        };
    }

    pub fn contains(cap_name: []const u8) -> bool {
        for (e of _.entries.slice()) {
            if (eqBytes(e.name, cap_name)) return true;
        }
        return false;
    }

    pub fn valueOf(cap_name: []const u8) -> ([]const u8)? {
        for (e of _.entries.slice()) {
            if (eqBytes(e.name, cap_name)) {
                return e.value;
            }
        }
        return null;
    }

    pub fn agent() -> ([]const u8)? {
        return _.valueOf("agent");
    }

    pub fn objectFormat() -> HashKind {
        if (fmt := _.valueOf("object-format")) {
            if (eqIgnoreAsciiCase(fmt, "sha256")) return HashKind.Sha256;
        }
        return HashKind.Sha1;
    }

    pub fn supportsShallow() -> bool {
        if (_.contains("shallow")) return true;
        if (fv := _.valueOf("fetch")) {
            return containsToken(fv, "shallow");
        }
        return false;
    }

    pub fn supportsFilter() -> bool {
        if (_.contains("filter")) return true;
        if (fv := _.valueOf("fetch")) {
            return containsToken(fv, "filter");
        }
        return false;
    }

    pub fn supportsRefInWant() -> bool {
        if (fv := _.valueOf("fetch")) {
            return containsToken(fv, "ref-in-want");
        }
        return false;
    }

    pub fn supportsSideBand64k() -> bool {
        return _.contains("side-band-64k") or _.protocol_version == ProtocolVersion.V2;
    }

    pub fn supportsThinPack() -> bool {
        return _.contains("thin-pack") or _.protocol_version == ProtocolVersion.V2;
    }

    pub fn supportsOfsDelta() -> bool {
        return _.contains("ofs-delta") or _.protocol_version == ProtocolVersion.V2;
    }

    pub fn supportsLsRefs() -> bool {
        return _.contains("ls-refs");
    }

    pub fn addCapability(*_, allocator: std.mem.Allocator, raw_token: []const u8) -> bool {
        const t = trimAsciiWhitespace(raw_token);
        if (t.len == 0) return true;
        let eq_pos: usize? = null;
        let i: usize = 0;
        while (i < t.len) {
            if (t[i] == '=') {
                eq_pos = i;
                break;
            }
            i += 1;
        }
        let name_slice = t;
        let val_opt: ([]u8)? = null;
        if (pos := eq_pos) {
            name_slice = t[0..pos];
            val_opt = dupBytes(allocator, t[pos + 1 ..]) orelse return false;
        }
        const name_owned = dupBytes(allocator, name_slice) orelse {
            if (v := val_opt) freeBytes(allocator, v);
            return false;
        };
        const entry = CapabilityEntry{ name: name_owned, value: val_opt };
        if (!_.entries.append(allocator, entry)) {
            freeBytes(allocator, name_owned);
            if (v := val_opt) freeBytes(allocator, v);
            return false;
        }
        return true;
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        let i: usize = 0;
        while (i < _.entries.len()) {
            _.entries.ptr[i].deinit(allocator);
            i += 1;
        }
        _.entries.deinit(allocator);
    }
}

fn containsToken(haystack: []const u8, needle: []const u8) -> bool {
    let i: usize = 0;
    while (i < haystack.len) {
        while (i < haystack.len and (haystack[i] == ' ' or haystack[i] == '\t')) i += 1;
        const start = i;
        while (i < haystack.len and haystack[i] != ' ' and haystack[i] != '\t') i += 1;
        if (i > start and eqBytes(haystack[start..i], needle)) return true;
    }
    return false;
}

/// Parse space-delimited protocol v1 capability list (the portion after `\0` on the first advertised ref).
pub fn parseV1Capabilities(allocator: std.mem.Allocator, raw: []const u8) -> RemoteCapabilities {
    let caps = RemoteCapabilities.empty(ProtocolVersion.V1);
    let i: usize = 0;
    while (i < raw.len) {
        while (i < raw.len and (raw[i] == ' ' or raw[i] == '\n' or raw[i] == '\r')) i += 1;
        const start = i;
        while (i < raw.len and raw[i] != ' ' and raw[i] != '\n' and raw[i] != '\r') i += 1;
        if (i > start) {
            * = caps.addCapability(allocator, raw[start..i]);
        }
    }
    return caps;
}

/// Parse newline-delimited protocol v2 capability announcement lines.
pub fn parseV2Capabilities(allocator: std.mem.Allocator, lines: []const []const u8) -> RemoteCapabilities {
    let caps = RemoteCapabilities.empty(ProtocolVersion.V2);
    for (line of lines) {
        const trimmed = trimAsciiWhitespace(line);
        if (trimmed.len == 0) continue;
        if (startsWith(trimmed, "version ")) continue;
        * = caps.addCapability(allocator, trimmed);
    }
    return caps;
}

// ---------------------------------------------------------------------------
// Remote Reference Advertisement (v1 & v2 ls-refs)
// ---------------------------------------------------------------------------

pub enum RemoteRefKind {
    Direct,
    Symbolic,
    Peeled,
    Unborn,
}

/// A reference advertised by a remote server during handshake or `ls-refs`.
pub struct RemoteRef {
    pub kind: RemoteRefKind,
    pub full_ref_name: []u8,
    pub target: ObjectId?,
    pub peeled: ObjectId?,
    pub symref_target: ([]u8)?,

    pub fn isDirect() -> bool {
        return _.kind == RemoteRefKind.Direct or _.kind == RemoteRefKind.Peeled;
    }

    pub fn isSymbolic() -> bool {
        return _.kind == RemoteRefKind.Symbolic or _.kind == RemoteRefKind.Unborn;
    }

    pub fn unpackId() -> ObjectId? {
        if (p := _.peeled) return p;
        return _.target;
    }

    pub fn clone(allocator: std.mem.Allocator) -> RemoteRef? {
        const name_dup = dupBytes(allocator, _.full_ref_name) orelse return null;
        let sym_dup: ([]u8)? = null;
        if (st := _.symref_target) {
            sym_dup = dupBytes(allocator, st) orelse {
                freeBytes(allocator, name_dup);
                return null;
            };
        }
        return RemoteRef{
            kind: _.kind,
            full_ref_name: name_dup,
            target: _.target,
            peeled: _.peeled,
            symref_target: sym_dup,
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        freeBytes(allocator, _.full_ref_name);
        _.full_ref_name = emptyU8Slice();
        if (st := _.symref_target) {
            freeBytes(allocator, st);
            _.symref_target = null;
        }
    }
}

fn parseHexOid(hex: []const u8) -> ObjectId? {
    if (hex.len == 40) {
        let raw: [20]u8 = [0; 20];
        if (!hexDecode(hex, raw[0..20])) return null;
        return ObjectId.fromSha1(raw);
    } else if (hex.len == 64) {
        let raw: [32]u8 = [0; 32];
        if (!hexDecode(hex, raw[0..32])) return null;
        return ObjectId.fromSha256(raw);
    }
    return null;
}

/// Parse a single protocol v2 `ls-refs` response line:
/// `<oid-or-unborn> <refname>[ symref-target:<target>][ peeled:<oid>]`
pub fn parseLsRefsLine(allocator: std.mem.Allocator, line: []const u8) -> RemoteRef? {
    const trimmed = trimAsciiWhitespace(line);
    if (trimmed.len == 0) return null;

    // Split by spaces.
    let sp1: usize? = null;
    let i: usize = 0;
    while (i < trimmed.len) {
        if (trimmed[i] == ' ') {
            sp1 = i;
            break;
        }
        i += 1;
    }
    const idx1 = sp1 orelse return null;
    const first_tok = trimmed[0..idx1];
    const rest = trimmed[idx1 + 1 ..];

    let sp2: usize? = null;
    i = 0;
    while (i < rest.len) {
        if (rest[i] == ' ') {
            sp2 = i;
            break;
        }
        i += 1;
    }
    const ref_name = if (idx2 := sp2) rest[0..idx2] else rest;
    if (ref_name.len == 0) return null;

    let target: ObjectId? = null;
    let is_unborn = false;
    if (eqBytes(first_tok, "unborn")) {
        is_unborn = true;
    } else {
        target = parseHexOid(first_tok) orelse return null;
    }

    let peeled: ObjectId? = null;
    let symref_target: ([]u8)? = null;

    if (idx2 := sp2) {
        let attrs = rest[idx2 + 1 ..];
        let pos: usize = 0;
        while (pos < attrs.len) {
            while (pos < attrs.len and attrs[pos] == ' ') pos += 1;
            const start = pos;
            while (pos < attrs.len and attrs[pos] != ' ') pos += 1;
            if (pos == start) break;
            const attr = attrs[start..pos];
            if (startsWith(attr, "symref-target:")) {
                const st = attr[14..];
                if (st.len > 0) {
                    if (old := symref_target) freeBytes(allocator, old);
                    symref_target = dupBytes(allocator, st);
                }
            } else if (startsWith(attr, "peeled:")) {
                peeled = parseHexOid(attr[7..]);
            }
        }
    }

    const name_owned = dupBytes(allocator, ref_name) orelse {
        if (st := symref_target) freeBytes(allocator, st);
        return null;
    };

    let kind = RemoteRefKind.Direct;
    if (is_unborn) {
        kind = RemoteRefKind.Unborn;
    } else if (symref_target != null) {
        kind = RemoteRefKind.Symbolic;
    } else if (peeled != null) {
        kind = RemoteRefKind.Peeled;
    }

    return RemoteRef{
        kind: kind,
        full_ref_name: name_owned,
        target: target,
        peeled: peeled,
        symref_target: symref_target,
    };
}

/// Format a protocol v2 `ls-refs` command payload given ref prefixes and flags.
pub fn formatLsRefsCommand(
    allocator: std.mem.Allocator,
    ref_prefixes: []const []const u8,
    include_peel: bool,
    include_symrefs: bool,
    include_unborn: bool,
) -> ([]u8)? {
    let buf = ByteBuf.empty();
    if (!buf.appendSlice(allocator, "command=ls-refs\n")) {
        buf.deinit(allocator);
        return null;
    }
    if (!buf.appendSlice(allocator, "agent=git/gix-cp-0.91.0\n")) {
        buf.deinit(allocator);
        return null;
    }
    if (!buf.appendSlice(allocator, "0001")) {
        buf.deinit(allocator);
        return null;
    }
    if (include_peel) {
        * = buf.appendSlice(allocator, "peel\n");
    }
    if (include_symrefs) {
        * = buf.appendSlice(allocator, "symrefs\n");
    }
    if (include_unborn) {
        * = buf.appendSlice(allocator, "unborn\n");
    }
    for (pfx of ref_prefixes) {
        if (pfx.len == 0) continue;
        * = buf.appendSlice(allocator, "ref-prefix ");
        * = buf.appendSlice(allocator, pfx);
        * = buf.append(allocator, '\n');
    }
    * = buf.appendSlice(allocator, "0000");
    const out = dupBytes(allocator, buf.slice());
    buf.deinit(allocator);
    return out;
}

/// Parsed outcome of a protocol v1 ref advertisement block.
pub struct V1Advertisement {
    pub capabilities: RemoteCapabilities,
    pub refs: GixList<RemoteRef>,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.capabilities.deinit(allocator);
        let i: usize = 0;
        while (i < _.refs.len()) {
            _.refs.ptr[i].deinit(allocator);
            i += 1;
        }
        _.refs.deinit(allocator);
    }
}

/// Parse a Git protocol v1 ref advertisement (lines of `<oid> <refname>[\0<caps>]`, with `^{}` peel lines).
pub fn parseV1RefAdvertisement(allocator: std.mem.Allocator, lines: []const []const u8) -> V1Advertisement {
    let caps = RemoteCapabilities.empty(ProtocolVersion.V1);
    let refs = GixList<RemoteRef>.empty();

    let li: usize = 0;
    while (li < lines.len) {
        let line = lines[li];
        // Strip trailing \r\n
        while (line.len > 0 and (line[line.len - 1] == '\n' or line[line.len - 1] == '\r')) {
            line = line[0 .. line.len - 1];
        }
        if (line.len == 0) { li += 1; continue; }

        // First line may contain NUL followed by capability list
        let ref_part = line;
        if (li == 0) {
            let j: usize = 0;
            while (j < line.len) {
                if (line[j] == 0) {
                    ref_part = line[0..j];
                    caps.deinit(allocator);
                    caps = parseV1Capabilities(allocator, line[j + 1 ..]);
                    break;
                }
                j += 1;
            }
        }

        // Split `<oid> <name>`
        let sp: usize? = null;
        let k: usize = 0;
        while (k < ref_part.len) {
            if (ref_part[k] == ' ') {
                sp = k;
                break;
            }
            k += 1;
        }
        const sp_idx = sp orelse { li += 1; continue; }
        const oid = parseHexOid(ref_part[0..sp_idx]) orelse { li += 1; continue; }
        const rname = ref_part[sp_idx + 1 ..];
        if (rname.len == 0) { li += 1; continue; }

        // Skip `capabilities^{}` dummy line on empty repos
        if (eqBytes(rname, "capabilities^{}")) { li += 1; continue; }

        // If `^{}` peel suffix, attach to previous ref
        if (endsWith(rname, "^{}") and refs.len() > 0) {
            const base_name = rname[0 .. rname.len - 3];
            const prev_idx = refs.len() - 1;
            if (eqBytes(refs.ptr[prev_idx].full_ref_name, base_name)) {
                refs.ptr[prev_idx].peeled = oid;
                refs.ptr[prev_idx].kind = RemoteRefKind.Peeled;
                li += 1;
                continue;
            }
        }

        const name_dup = dupBytes(allocator, rname) orelse { li += 1; continue; };
        * = refs.append(allocator, RemoteRef{
            kind: RemoteRefKind.Direct,
            full_ref_name: name_dup,
            target: oid,
            peeled: null,
            symref_target: null,
        });
        li += 1;
    }

    // Apply `symref=HEAD:refs/heads/main` capability annotations from v1 header.
    for (cap of caps.entries.slice()) {
        if (!eqBytes(cap.name, "symref")) continue;
        const val = cap.value orelse continue;
        let colon: usize? = null;
        let j: usize = 0;
        while (j < val.len) {
            if (val[j] == ':') {
                colon = j;
                break;
            }
            j += 1;
        }
        const ci = colon orelse continue;
        const sym_src = val[0..ci];
        const sym_dst = val[ci + 1 ..];
        let ri: usize = 0;
        while (ri < refs.len()) {
            if (eqBytes(refs.ptr[ri].full_ref_name, sym_src)) {
                if (old := refs.ptr[ri].symref_target) freeBytes(allocator, old);
                refs.ptr[ri].symref_target = dupBytes(allocator, sym_dst);
                refs.ptr[ri].kind = RemoteRefKind.Symbolic;
            }
            ri += 1;
        }
    }

    return V1Advertisement{ capabilities: caps, refs: refs };
}

// ---------------------------------------------------------------------------
// Connection Options, Handshake, and Connection Handle
// ---------------------------------------------------------------------------

pub enum TransportKind {
    LocalFile,
    GitDaemon,
    Ssh,
    Http,
    Https,
    Custom,

    pub static fn fromScheme(s: UrlScheme) -> TransportKind {
        return switch (s) {
            .File => TransportKind.LocalFile,
            .Git => TransportKind.GitDaemon,
            .Ssh => TransportKind.Ssh,
            .Http => TransportKind.Http,
            .Https => TransportKind.Https,
            .Custom => TransportKind.Custom,
        };
    }

    pub fn isStateless() -> bool {
        return _ == TransportKind.Http or _ == TransportKind.Https;
    }
}

pub enum ConnectionState {
    Disconnected,
    Connected,
    HandshakeComplete,
    Closed,
}

pub struct ConnectOptions {
    pub direction: Direction,
    pub protocol_version: ProtocolVersion,
    pub user_initiated: bool,
    pub trace_packetlines: bool,
    pub connect_timeout_ms: u64,
    pub authenticate: AuthenticateFn,

    pub static fn default(direction: Direction) -> ConnectOptions {
        return ConnectOptions{
            direction: direction,
            protocol_version: ProtocolVersion.V2,
            user_initiated: true,
            trace_packetlines: false,
            connect_timeout_ms: 30_000,
            authenticate: defaultNoopAuthenticate,
        };
    }

    pub fn withProtocolVersion(ver: ProtocolVersion) -> ConnectOptions {
        let next = _.*;
        next.protocol_version = ver;
        return next;
    }

    pub fn withAuthenticate(auth_fn: AuthenticateFn) -> ConnectOptions {
        let next = _.*;
        next.authenticate = auth_fn;
        return next;
    }

    pub fn withTimeoutMs(ms: u64) -> ConnectOptions {
        let next = _.*;
        next.connect_timeout_ms = ms;
        return next;
    }
}

/// An active (or simulated/local) remote connection handle bound to a `Remote`.
pub struct Connection {
    pub remote: *const Remote,
    pub direction: Direction,
    pub transport_kind: TransportKind,
    pub transport_config: TransportConfig,
    pub resolved_url: []u8,
    pub state: ConnectionState,
    pub capabilities: RemoteCapabilities,
    pub advertised_refs: GixList<RemoteRef>,
    pub authenticate: AuthenticateFn,
    pub round_trips: u32,

    pub fn isConnected() -> bool {
        return _.state == ConnectionState.Connected or _.state == ConnectionState.HandshakeComplete;
    }

    pub fn isStateless() -> bool {
        return _.transport_kind.isStateless();
    }

    pub fn protocolVersion() -> ProtocolVersion {
        return _.capabilities.protocol_version;
    }

    pub fn url() -> []const u8 {
        return _.resolved_url;
    }

    pub fn remoteRefCount() -> usize {
        return _.advertised_refs.len();
    }

    /// Populate advertised refs (e.g. from local repository discovery or wire response).
    pub fn addAdvertisedRef(*_, r: RemoteRef) -> bool {
        return _.advertised_refs.append(_.remote.repo.allocator, r);
    }

    /// Find an advertised remote ref by exact full name (e.g. `HEAD`, `refs/heads/main`).
    pub fn findAdvertisedRef(full_name: []const u8) -> RemoteRef? {
        for (r of _.advertised_refs.slice()) {
            if (eqBytes(r.full_ref_name, full_name)) return r;
        }
        return null;
    }

    /// Resolve the remote's symbolic HEAD target (e.g. `refs/heads/main`), if advertised.
    pub fn remoteHeadTarget() -> ([]const u8)? {
        if (head_ref := _.findAdvertisedRef("HEAD")) {
            return head_ref.symref_target;
        }
        return null;
    }

    /// Close the connection cleanly.
    pub fn close(*_) {
        _.state = ConnectionState.Closed;
    }

    pub fn deinit(*_) {
        const alloc = _.remote.repo.allocator;
        freeBytes(alloc, _.resolved_url);
        _.resolved_url = emptyU8Slice();
        _.capabilities.deinit(alloc);
        let i: usize = 0;
        while (i < _.advertised_refs.len()) {
            _.advertised_refs.ptr[i].deinit(alloc);
            i += 1;
        }
        _.advertised_refs.deinit(alloc);
        _.state = ConnectionState.Closed;
    }
}

pub struct ConnectionResult {
    pub conn: Connection?,
    pub err: GixError,

    pub fn isOk() -> bool {
        return _.err.isOk() and _.conn != null;
    }

    pub fn deinit(*_) {
        if (_.conn != null) {
            _.conn.?.deinit();
            _.conn = null;
        }
    }
}

/// Negotiate the effective protocol version given client preference and transport configuration.
pub fn negotiateProtocolVersion(requested: ProtocolVersion, cfg: TransportConfig) -> ProtocolVersion {
    if (cfg.protocol_version == ProtocolVersion.V1) return ProtocolVersion.V1;
    if (requested == ProtocolVersion.V1) return ProtocolVersion.V1;
    return ProtocolVersion.V2;
}

/// Establish a `Connection` for `remote` in `opts.direction`, validating URL scheme permissions and transport settings.
pub fn connectRemote(remote: *const Remote, opts: ConnectOptions) -> ConnectionResult {
    const repo = remote.repo;
    const alloc = repo.allocator;

    const raw_url = remote.urlFor(opts.direction) orelse {
        return ConnectionResult{
            conn: null,
            err: GixError.make(GixErrorKind.InvalidConfig, "remote has no URL configured for direction"),
        };
    };

    const scheme = remote.urlScheme(opts.direction) orelse UrlScheme.File;
    const perm_err = checkSchemePermission(repo, scheme, opts.user_initiated);
    if (perm_err.isErr()) {
        return ConnectionResult{ conn: null, err: perm_err };
    }

    const tcfg = resolveTransportConfig(repo);
    const effective_ver = negotiateProtocolVersion(opts.protocol_version, tcfg);

    const url_copy = dupBytes(alloc, raw_url) orelse {
        return ConnectionResult{ conn: null, err: GixError.make(GixErrorKind.OutOfMemory, "oom") };
    };

    let caps = RemoteCapabilities.empty(effective_ver);
    // Seed default capabilities for local file connections.
    if (scheme == UrlScheme.File) {
        * = caps.addCapability(alloc, "agent=git/gix-cp-0.91.0");
        * = caps.addCapability(alloc, "ls-refs=unborn");
        * = caps.addCapability(alloc, "fetch=shallow filter ref-in-want");
        * = caps.addCapability(alloc, "object-format=sha1");
    }

    const conn = Connection{
        remote: remote,
        direction: opts.direction,
        transport_kind: TransportKind.fromScheme(scheme),
        transport_config: tcfg,
        resolved_url: url_copy,
        state: ConnectionState.HandshakeComplete,
        capabilities: caps,
        advertised_refs: GixList<RemoteRef>.empty(),
        authenticate: opts.authenticate,
        round_trips: 1,
    };

    return ConnectionResult{ conn: conn, err: GixError.ok() };
}

/// Convenience helper: extract local filesystem path if `conn` uses `LocalFile` transport.
pub fn connectionLocalPath(conn: *const Connection) -> ([]const u8)? {
    if (conn.transport_kind != TransportKind.LocalFile) return null;
    return fileUrlToPath(conn.resolved_url);
}
