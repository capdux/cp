// Origin: /data/dev/capcode/src/opencode/core/machineLink.cp (CapCode v2.6.0, upstreamed via task-capcode-20261227-cp-ecosystem-upstream-v2 on 2026-12-27)
// @cap/machine-link — Pure-CP Strict-RAII cross-machine pairing handshake, heartbeat sweep,
// remote workspace mounts, HMAC-SHA256 one-time file tickets, and SSRF-guarded BrowserTunnelRouter
// for Dux / Capdux Container edge nodes.
// 100% Pure Safe CP (Strict-RAII compliant, zero FFI, zero unsafe, zero manual heap frees).

const std = @import("std");
import { OwnedBytes, ManagedVec, ManagedStringMap } from "cap:col";
import { hmacSha256Raw, sha256Raw } from "cap:crypto";
import { ctEqual } from "cap:bin";

// ============================================================================
// Constants & Errors
// ============================================================================

pub const MAX_TUNNELS: usize = 64;
pub const MAX_HANDSHAKES: usize = 32;
pub const DEFAULT_PAIRING_TTL_MS: i64 = 10 * 60 * 1000;
pub const DEFAULT_HEARTBEAT_TIMEOUT_MS: i64 = 60 * 1000;
pub const DEFAULT_FILE_TICKET_TTL_MS: i64 = 60 * 60 * 1000;
pub const DEFAULT_TUNNEL_IDLE_TIMEOUT_MS: i64 = 15 * 60 * 1000;

pub const MACHINE_FILE_TICKET_ENDPOINT: []const u8 = "/api/experimental/machine/file/ticket";
pub const MACHINE_FILE_READ_ENDPOINT: []const u8 = "/api/experimental/machine/file/read";
pub const MACHINE_FILE_LIST_ENDPOINT: []const u8 = "/api/experimental/machine/file/list";
const FILE_TICKET_DOMAIN: []const u8 = "capdux-machine-file-v1";
const PAIRING_TOKEN_DOMAIN: []const u8 = "capdux-machine-pair-v1";

pub err MachineLinkError {
    OutOfMemory,
    InvalidArgument,
    InvalidMachineName,
    InvalidPath,
    PathTraversal,
    NotFound,
    AlreadyExists,
    AlreadyPaired,
    InvalidState,
    MachineOffline,
    MachineRevoked,
    PairingExpired,
    InvalidToken,
    TicketExpired,
    TicketInvalid,
    TicketScopeMismatch,
    ReplayDetected,
    ReadOnlyMount,
    SsrfBlocked,
    InvalidPort,
    TunnelLimitReached,
    TunnelInactive,
    PathNotAllowed,
}

// ============================================================================
// Internal Helpers (Zero-Allocation Stack Utilities)
// ============================================================================

fn copyFixed(dst: []u8, src: []const u8): usize {
    const n = if (src.len < dst.len) src.len else dst.len;
    if (n > 0) @memcpy(dst[0..n], src[0..n]);
    return n;
}

fn hasNulOrControl(s: []const u8): bool {
    let i: usize = 0;
    while (i < s.len) : (i += 1) {
        const c = s[i];
        if (c == 0 || c == '\r' || c == '\n') return true;
    }
    return false;
}

fn asciiLower(c: u8): u8 {
    if (c >= 'A' && c <= 'Z') return c + 32;
    return c;
}

fn bytesToLowerHex(src: []const u8, dst: []u8): usize {
    const hex_chars = "0123456789abcdef";
    const pairs = if (src.len * 2 <= dst.len) src.len else dst.len / 2;
    let i: usize = 0;
    while (i < pairs) : (i += 1) {
        const b = src[i];
        dst[i * 2] = hex_chars[(b >> 4) & 0x0f];
        dst[i * 2 + 1] = hex_chars[b & 0x0f];
    }
    return pairs * 2;
}

fn parseI64Decimal(s: []const u8): i64? {
    if (s.len == 0 || s.len > 19) return null;
    let acc: i64 = 0;
    let i: usize = 0;
    while (i < s.len) : (i += 1) {
        const c = s[i];
        if (c < '0' || c > '9') return null;
        acc = acc * 10 + @as(i64, c - '0');
    }
    return acc;
}

/// Returns true iff normalized `path` is equal to or strictly inside normalized `root`.
/// Enforces segment boundary so `/workspace/app2` does NOT match `/workspace/app`.
pub fn isPathWithinRoot(path: []const u8, root: []const u8): bool {
    if (root.len == 0 || path.len == 0) return false;
    if (std.mem.eql(u8, root, "/")) {
        return path[0] == '/';
    }
    if (std.mem.eql(u8, path, root)) {
        return true;
    }
    if (path.len > root.len && std.mem.startsWith(u8, path, root) && path[root.len] == '/') {
        return true;
    }
    return false;
}

/// Validates machine name rules:
/// lowercase letters, digits and hyphens, starting with a lowercase letter,
/// length 2..63, not ending with hyphen, and not "local".
pub fn isValidMachineName(name: []const u8): bool {
    if (name.len < 2 || name.len > 63) return false;
    if (std.mem.eql(u8, name, "local")) return false;
    const first = name[0];
    if (first < 'a' || first > 'z') return false;
    if (name[name.len - 1] == '-') return false;
    let i: usize = 0;
    while (i < name.len) : (i += 1) {
        const c = name[i];
        const ok = (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '-';
        if (!ok) return false;
    }
    return true;
}

/// Checks whether `path` contains NUL/control bytes, backslash tricks,
/// or `..` traversal segments (including URL-encoded `%2e` / `%2f` / `%5c` attempts).
pub fn hasPathTraversal(path: []const u8): bool {
    if (path.len == 0) return true;
    let i: usize = 0;
    while (i < path.len) : (i += 1) {
        const c = path[i];
        if (c == 0 || c == '\\' || c == '\r' || c == '\n') return true;
        if (c == '%' && i + 2 < path.len) {
            const h1 = asciiLower(path[i + 1]);
            const h2 = asciiLower(path[i + 2]);
            if ((h1 == '2' && (h2 == 'e' || h2 == 'f')) ||
                (h1 == '5' && h2 == 'c') ||
                (h1 == '0' && h2 == '0'))
            {
                return true;
            }
        }
    }

    let seg_start: usize = 0;
    let pos: usize = 0;
    while (pos <= path.len) : (pos += 1) {
        if (pos == path.len || path[pos] == '/') {
            const seg = path[seg_start..pos];
            if (std.mem.eql(u8, seg, "..")) return true;
            seg_start = pos + 1;
        }
    }
    return false;
}

/// Validates that a remote POSIX path is absolute (`/`-prefixed) and traversal-free.
pub fn validateSafeAbsolutePath(path: []const u8): void ! MachineLinkError {
    if (path.len == 0) return MachineLinkError.InvalidPath;
    if (path[0] != '/') return MachineLinkError.InvalidPath;
    if (hasPathTraversal(path)) return MachineLinkError.PathTraversal;
}

/// Parsed `<machine>:/abs/path` remote machine path reference.
pub struct ParsedMachinePath {
    pub machine_buf: [64]u8 = [0; 64],
    pub machine_len: usize = 0,
    pub path_buf: [512]u8 = [0; 512],
    pub path_len: usize = 0,

    pub fn machineSlice(): []const u8 { return _.machine_buf[0.._.machine_len]; }
    pub fn pathSlice(): []const u8 { return _.path_buf[0.._.path_len]; }
}

/// Parses `<machine>:/abs/path` and validates both machine name and safe absolute path.
pub fn parseMachinePath(raw: []const u8): ParsedMachinePath ! MachineLinkError {
    if (raw.len == 0 || hasNulOrControl(raw)) return MachineLinkError.InvalidPath;
    const colon_idx = std.mem.indexOfScalar(u8, raw, ':') orelse return MachineLinkError.InvalidPath;
    const mname = raw[0..colon_idx];
    const rpath = raw[colon_idx + 1 ..];
    if (!isValidMachineName(mname)) return MachineLinkError.InvalidMachineName;
    validateSafeAbsolutePath(rpath)?;
    if (rpath.len > 512) return MachineLinkError.InvalidPath;

    let out = ParsedMachinePath {};
    out.machine_len = copyFixed(out.machine_buf[0..], mname);
    out.path_len = copyFixed(out.path_buf[0..], rpath);
    return out;
}

// ============================================================================
// 1. MachineLinkManager — Remote Machine Registry, Pairing, Heartbeat & Mounts
// ============================================================================

pub enum MachineTransport: u8 {
    Direct = 0,
    Relay = 1,
    Iroh = 2,
    Dux = 3,

    pub fn asString(): []const u8 {
        return switch (_) {
            .Direct => "direct",
            .Relay => "relay",
            .Iroh => "iroh",
            .Dux => "dux",
        };
    }
}

pub enum MachinePairingState: u8 {
    Unpaired = 0,
    Pairing = 1,
    Paired = 2,
    Online = 3,
    Offline = 4,
    Revoked = 5,

    pub fn asString(): []const u8 {
        return switch (_) {
            .Unpaired => "unpaired",
            .Pairing => "pairing",
            .Paired => "paired",
            .Online => "online",
            .Offline => "offline",
            .Revoked => "revoked",
        };
    }
}

/// Throughput & concurrency policy per transport (Direct, Relay, Iroh, Capdux Container Dux).
pub struct TransportRelayPolicy {
    pub chunk_bytes: usize = 4 * 1024 * 1024,
    pub max_bulk_permits: u32 = 0,
    pub relayed: bool = false,
}

pub fn relayPolicyForTransport(transport: MachineTransport): TransportRelayPolicy {
    return switch (transport) {
        .Direct => TransportRelayPolicy {
            chunk_bytes: 4 * 1024 * 1024,
            max_bulk_permits: 0,
            relayed: false,
        },
        .Relay => TransportRelayPolicy {
            chunk_bytes: 64 * 1024,
            max_bulk_permits: 1,
            relayed: true,
        },
        .Iroh => TransportRelayPolicy {
            chunk_bytes: 256 * 1024,
            max_bulk_permits: 4,
            relayed: true,
        },
        .Dux => TransportRelayPolicy {
            chunk_bytes: 4 * 1024 * 1024,
            max_bulk_permits: 2,
            relayed: false,
        },
    };
}

pub struct RemoteMachineRecord {
    pub name_buf: [64]u8 = [0; 64],
    pub name_len: usize = 0,
    pub endpoint_buf: [256]u8 = [0; 256],
    pub endpoint_len: usize = 0,
    pub transport: MachineTransport = MachineTransport.Direct,
    pub state: MachinePairingState = MachinePairingState.Unpaired,
    pub pairing_token_buf: [64]u8 = [0; 64],
    pub pairing_token_len: usize = 0,
    pub pairing_expires_ms: i64 = 0,
    pub peer_pubkey_buf: [64]u8 = [0; 64],
    pub peer_pubkey_len: usize = 0,
    pub registered_at_ms: i64 = 0,
    pub paired_at_ms: i64 = 0,
    pub last_heartbeat_ms: i64 = 0,
    pub heartbeat_count: u64 = 0,

    pub fn nameSlice(): []const u8 { return _.name_buf[0.._.name_len]; }
    pub fn endpointSlice(): []const u8 { return _.endpoint_buf[0.._.endpoint_len]; }
    pub fn pairingTokenSlice(): []const u8 { return _.pairing_token_buf[0.._.pairing_token_len]; }
    pub fn peerPubkeySlice(): []const u8 { return _.peer_pubkey_buf[0.._.peer_pubkey_len]; }
}

pub struct RemoteWorkspaceMount {
    pub mount_id_buf: [64]u8 = [0; 64],
    pub mount_id_len: usize = 0,
    pub machine_name_buf: [64]u8 = [0; 64],
    pub machine_name_len: usize = 0,
    pub remote_root_buf: [512]u8 = [0; 512],
    pub remote_root_len: usize = 0,
    pub read_only: bool = false,
    pub mounted_at_ms: i64 = 0,

    pub fn mountIdSlice(): []const u8 { return _.mount_id_buf[0.._.mount_id_len]; }
    pub fn machineNameSlice(): []const u8 { return _.machine_name_buf[0.._.machine_name_len]; }
    pub fn remoteRootSlice(): []const u8 { return _.remote_root_buf[0.._.remote_root_len]; }
}

pub struct PairingChallenge {
    pub machine_buf: [64]u8 = [0; 64],
    pub machine_len: usize = 0,
    pub token_buf: [64]u8 = [0; 64],
    pub token_len: usize = 0,
    pub expires_at_ms: i64 = 0,

    pub fn machineSlice(): []const u8 { return _.machine_buf[0.._.machine_len]; }
    pub fn tokenSlice(): []const u8 { return _.token_buf[0.._.token_len]; }
}

pub struct MachineLinkManager {
    alloc: std.mem.Allocator,
    machines: ManagedStringMap<RemoteMachineRecord>,
    mounts: ManagedStringMap<RemoteWorkspaceMount>,
    signing_secret: OwnedBytes,
    pairing_seq: u64 = 0,
    active: bool = true,

    pub static fn init(alloc: std.mem.Allocator, signing_secret: []const u8): MachineLinkManager ! MachineLinkError {
        if (signing_secret.len == 0) return MachineLinkError.InvalidArgument;
        let secret = OwnedBytes.fromSlice(alloc, signing_secret) catch return MachineLinkError.OutOfMemory;
        return MachineLinkManager {
            alloc: alloc,
            machines: ManagedStringMap<RemoteMachineRecord>.init(alloc),
            mounts: ManagedStringMap<RemoteWorkspaceMount>.init(alloc),
            signing_secret: move secret,
            pairing_seq: 0,
            active: true,
        };
    }

    ~init() {
        if (_.active) {
            _.mounts.deinit();
            _.machines.deinit();
            _.signing_secret.deinit();
            _.active = false;
        }
    }

    pub fn deinit(*_) {
        _.~init();
    }

    /// Registers a new remote machine in `Unpaired` state.
    pub fn registerMachine(
        *_,
        name: []const u8,
        endpoint: []const u8,
        transport: MachineTransport,
        now_ms: i64,
    ): void ! MachineLinkError {
        if (!isValidMachineName(name)) return MachineLinkError.InvalidMachineName;
        if (endpoint.len == 0 || endpoint.len > 256 || hasNulOrControl(endpoint)) {
            return MachineLinkError.InvalidArgument;
        }
        if (_.machines.contains(name)) return MachineLinkError.AlreadyExists;

        let rec = RemoteMachineRecord {
            transport: transport,
            state: MachinePairingState.Unpaired,
            registered_at_ms: now_ms,
        };
        rec.name_len = copyFixed(rec.name_buf[0..], name);
        rec.endpoint_len = copyFixed(rec.endpoint_buf[0..], endpoint);
        _.machines.put(name, rec) catch return MachineLinkError.OutOfMemory;
    }

    /// Updates a machine's endpoint and transport without breaking its pairing identity.
    pub fn updateTransport(
        *_,
        name: []const u8,
        endpoint: []const u8,
        transport: MachineTransport,
    ): void ! MachineLinkError {
        if (endpoint.len == 0 || endpoint.len > 256 || hasNulOrControl(endpoint)) {
            return MachineLinkError.InvalidArgument;
        }
        let rec = _.machines.getPtr(name) orelse return MachineLinkError.NotFound;
        if (rec.state == MachinePairingState.Revoked) return MachineLinkError.MachineRevoked;
        rec.endpoint_len = copyFixed(rec.endpoint_buf[0..], endpoint);
        rec.transport = transport;
    }

    /// Begins a pairing handshake for a registered machine.
    /// If already paired/online/offline, `replace` must be `true` to rotate keys.
    pub fn beginPairing(
        *_,
        name: []const u8,
        now_ms: i64,
        ttl_ms: i64,
        replace: bool,
    ): PairingChallenge ! MachineLinkError {
        let rec = _.machines.getPtr(name) orelse return MachineLinkError.NotFound;
        if ((rec.state == MachinePairingState.Paired ||
            rec.state == MachinePairingState.Online ||
            rec.state == MachinePairingState.Offline) && !replace)
        {
            return MachineLinkError.AlreadyPaired;
        }

        _.pairing_seq += 1;
        const effective_ttl = if (ttl_ms > 0) ttl_ms else DEFAULT_PAIRING_TTL_MS;
        const expires = now_ms + effective_ttl;

        let payload = OwnedBytes.init(_.alloc);
        defer payload.deinit();
        payload.appendFmt("{s}\n{s}\n{d}\n{d}", .{
            PAIRING_TOKEN_DOMAIN,
            name,
            expires,
            _.pairing_seq,
        }) catch return MachineLinkError.OutOfMemory;

        let mac: [32]u8 = [0; 32];
        hmacSha256Raw(&mac, _.signing_secret.asSlice(), payload.asSlice());

        let token_hex: [64]u8 = [0; 64];
        const hex_len = bytesToLowerHex(mac[0..], token_hex[0..]);

        rec.state = MachinePairingState.Pairing;
        rec.pairing_token_len = copyFixed(rec.pairing_token_buf[0..], token_hex[0..hex_len]);
        rec.pairing_expires_ms = expires;
        rec.peer_pubkey_len = 0;

        let out = PairingChallenge {
            expires_at_ms: expires,
        };
        out.machine_len = copyFixed(out.machine_buf[0..], name);
        out.token_len = copyFixed(out.token_buf[0..], token_hex[0..hex_len]);
        return out;
    }

    /// Completes the pairing handshake by verifying the pairing token (constant-time)
    /// and binding the remote Dux node's public key fingerprint.
    pub fn completePairing(
        *_,
        name: []const u8,
        token: []const u8,
        peer_pubkey: []const u8,
        now_ms: i64,
    ): void ! MachineLinkError {
        if (token.len == 0 || peer_pubkey.len == 0 || peer_pubkey.len > 64 || hasNulOrControl(peer_pubkey)) {
            return MachineLinkError.InvalidArgument;
        }
        let rec = _.machines.getPtr(name) orelse return MachineLinkError.NotFound;
        if (rec.state != MachinePairingState.Pairing) return MachineLinkError.InvalidState;
        if (now_ms > rec.pairing_expires_ms) {
            rec.state = MachinePairingState.Unpaired;
            rec.pairing_token_len = 0;
            return MachineLinkError.PairingExpired;
        }
        if (!ctEqual(token, rec.pairingTokenSlice())) {
            return MachineLinkError.InvalidToken;
        }

        rec.state = MachinePairingState.Paired;
        rec.peer_pubkey_len = copyFixed(rec.peer_pubkey_buf[0..], peer_pubkey);
        rec.pairing_token_len = 0;
        rec.pairing_expires_ms = 0;
        rec.paired_at_ms = now_ms;
    }

    /// Transitions a paired/offline/online machine to `Online` and stamps heartbeat time.
    pub fn markOnline(*_, name: []const u8, now_ms: i64): void ! MachineLinkError {
        let rec = _.machines.getPtr(name) orelse return MachineLinkError.NotFound;
        if (rec.state == MachinePairingState.Revoked) return MachineLinkError.MachineRevoked;
        if (rec.state == MachinePairingState.Unpaired || rec.state == MachinePairingState.Pairing) {
            return MachineLinkError.InvalidState;
        }
        rec.state = MachinePairingState.Online;
        rec.last_heartbeat_ms = now_ms;
        rec.heartbeat_count += 1;
    }

    /// Transitions an `Online` machine to `Offline`.
    pub fn markOffline(*_, name: []const u8): void ! MachineLinkError {
        let rec = _.machines.getPtr(name) orelse return MachineLinkError.NotFound;
        if (rec.state == MachinePairingState.Revoked) return MachineLinkError.MachineRevoked;
        if (rec.state == MachinePairingState.Online) {
            rec.state = MachinePairingState.Offline;
        }
    }

    /// Records a heartbeat from a paired/online/offline machine, bringing it `Online`.
    pub fn recordHeartbeat(*_, name: []const u8, now_ms: i64): void ! MachineLinkError {
        return _.markOnline(name, now_ms);
    }

    /// Sweeps all `Online` machines whose last heartbeat exceeded `stale_timeout_ms`
    /// and transitions them to `Offline`. Returns the number of machines swept.
    pub fn sweepStaleMachines(*_, now_ms: i64, stale_timeout_ms: i64): usize {
        const timeout = if (stale_timeout_ms > 0) stale_timeout_ms else DEFAULT_HEARTBEAT_TIMEOUT_MS;
        let swept: usize = 0;
        const slots = _.machines.slotCount();
        let i: usize = 0;
        while (i < slots) : (i += 1) {
            if (_.machines.isOccupied(i)) {
                let rec = _.machines.valuePtrAt(i);
                if (rec.state == MachinePairingState.Online && now_ms - rec.last_heartbeat_ms > timeout) {
                    rec.state = MachinePairingState.Offline;
                    swept += 1;
                }
            }
        }
        return swept;
    }

    /// Revokes a machine's trust immediately, clearing its peer key and pairing token.
    pub fn revokeMachine(*_, name: []const u8): void ! MachineLinkError {
        let rec = _.machines.getPtr(name) orelse return MachineLinkError.NotFound;
        rec.state = MachinePairingState.Revoked;
        rec.pairing_token_len = 0;
        rec.pairing_expires_ms = 0;
        rec.peer_pubkey_len = 0;
    }

    /// Removes a machine and automatically unmounts any workspace mounts attached to it.
    pub fn removeMachine(*_, name: []const u8): bool {
        if (!_.machines.contains(name)) return false;

        let to_remove = ManagedVec<OwnedBytes>.init(_.alloc);
        defer {
            let k: usize = 0;
            while (k < to_remove.length()) : (k += 1) {
                if (p := to_remove.atMut(k)) p.deinit();
            }
            to_remove.deinit();
        }

        const mslots = _.mounts.slotCount();
        let mi: usize = 0;
        while (mi < mslots) : (mi += 1) {
            if (_.mounts.isOccupied(mi)) {
                const m = _.mounts.valueAt(mi);
                if (std.mem.eql(u8, m.machineNameSlice(), name)) {
                    let owned_id = OwnedBytes.fromSlice(_.alloc, m.mountIdSlice()) catch break;
                    to_remove.push(move owned_id) catch break;
                }
            }
        }

        let ri: usize = 0;
        while (ri < to_remove.length()) : (ri += 1) {
            if (p := to_remove.atMut(ri)) {
                * = _.mounts.remove(p.asSlice());
            }
        }
        return _.machines.remove(name);
    }

    pub fn getMachine(name: []const u8): RemoteMachineRecord? {
        return _.machines.get(name);
    }

    pub fn machineCount(): usize {
        return _.machines.count();
    }

    pub fn onlineMachineCount(): usize {
        let total: usize = 0;
        const slots = _.machines.slotCount();
        let i: usize = 0;
        while (i < slots) : (i += 1) {
            if (_.machines.isOccupied(i)) {
                if (_.machines.valueAt(i).state == MachinePairingState.Online) {
                    total += 1;
                }
            }
        }
        return total;
    }

    // --- Remote Workspace Mount Table ---

    /// Mounts a remote workspace directory on a paired/online machine.
    pub fn mountWorkspace(
        *_,
        mount_id: []const u8,
        machine_name: []const u8,
        remote_root: []const u8,
        read_only: bool,
        now_ms: i64,
    ): void ! MachineLinkError {
        if (mount_id.len == 0 || mount_id.len > 64 || hasNulOrControl(mount_id)) {
            return MachineLinkError.InvalidArgument;
        }
        if (_.mounts.contains(mount_id)) return MachineLinkError.AlreadyExists;
        validateSafeAbsolutePath(remote_root)?;
        if (remote_root.len > 512) return MachineLinkError.InvalidPath;

        const m = _.machines.get(machine_name) orelse return MachineLinkError.NotFound;
        if (m.state == MachinePairingState.Revoked) return MachineLinkError.MachineRevoked;
        if (m.state == MachinePairingState.Unpaired || m.state == MachinePairingState.Pairing) {
            return MachineLinkError.InvalidState;
        }

        let mount = RemoteWorkspaceMount {
            read_only: read_only,
            mounted_at_ms: now_ms,
        };
        mount.mount_id_len = copyFixed(mount.mount_id_buf[0..], mount_id);
        mount.machine_name_len = copyFixed(mount.machine_name_buf[0..], machine_name);
        mount.remote_root_len = copyFixed(mount.remote_root_buf[0..], remote_root);
        _.mounts.put(mount_id, mount) catch return MachineLinkError.OutOfMemory;
    }

    pub fn unmountWorkspace(*_, mount_id: []const u8): bool {
        return _.mounts.remove(mount_id);
    }

    pub fn getMount(mount_id: []const u8): RemoteWorkspaceMount? {
        return _.mounts.get(mount_id);
    }

    pub fn mountCount(): usize {
        return _.mounts.count();
    }

    pub fn mountCountForMachine(machine_name: []const u8): usize {
        let total: usize = 0;
        const slots = _.mounts.slotCount();
        let i: usize = 0;
        while (i < slots) : (i += 1) {
            if (_.mounts.isOccupied(i)) {
                if (std.mem.eql(u8, _.mounts.valueAt(i).machineNameSlice(), machine_name)) {
                    total += 1;
                }
            }
        }
        return total;
    }

    /// Validates that `target_path` is safely contained within `mount_id`'s `remote_root`,
    /// the backing machine is `Online`, and write operations respect `read_only`.
    pub fn authorizeMountPath(
        mount_id: []const u8,
        target_path: []const u8,
        is_write: bool,
    ): void ! MachineLinkError {
        const mount = _.mounts.get(mount_id) orelse return MachineLinkError.NotFound;
        const machine = _.machines.get(mount.machineNameSlice()) orelse return MachineLinkError.NotFound;
        if (machine.state == MachinePairingState.Revoked) return MachineLinkError.MachineRevoked;
        if (machine.state != MachinePairingState.Online) return MachineLinkError.MachineOffline;
        if (is_write && mount.read_only) return MachineLinkError.ReadOnlyMount;

        validateSafeAbsolutePath(target_path)?;
        if (!isPathWithinRoot(target_path, mount.remoteRootSlice())) {
            return MachineLinkError.PathTraversal;
        }
    }
}

// ============================================================================
// 2. MachineFileTicketService — HMAC-SHA256 Signed One-Time File Tickets
// ============================================================================

pub enum FileTicketScope: u8 {
    Read = 0,
    List = 1,

    pub fn asString(): []const u8 {
        return switch (_) {
            .Read => "read",
            .List => "list",
        };
    }

    pub static fn fromString(s: []const u8): FileTicketScope? {
        if (std.mem.eql(u8, s, "read")) return FileTicketScope.Read;
        if (std.mem.eql(u8, s, "list")) return FileTicketScope.List;
        return null;
    }
}

pub struct IssuedFileTicket {
    pub ticket: OwnedBytes,
    pub url: OwnedBytes,
    pub expires_at_ms: i64 = 0,
    pub scope: FileTicketScope = FileTicketScope.Read,
    pub active: bool = true,

    pub fn ticketSlice(): []const u8 { return _.ticket.asSlice(); }
    pub fn urlSlice(): []const u8 { return _.url.asSlice(); }

    ~init() {
        if (_.active) {
            _.url.deinit();
            _.ticket.deinit();
            _.active = false;
        }
    }

    pub fn deinit(*_) {
        _.~init();
    }
}

pub struct VerifiedFileTicket {
    pub expires_at_ms: i64 = 0,
    pub scope: FileTicketScope = FileTicketScope.Read,
    pub nonce_buf: [24]u8 = [0; 24],
    pub nonce_len: usize = 0,

    pub fn nonceSlice(): []const u8 { return _.nonce_buf[0.._.nonce_len]; }
}

pub struct MachineFileTicketService {
    alloc: std.mem.Allocator,
    secret: OwnedBytes,
    default_ttl_ms: i64 = DEFAULT_FILE_TICKET_TTL_MS,
    nonce_seq: u64 = 0,
    consumed_nonces: ManagedStringMap<i64>,
    active: bool = true,

    pub static fn init(
        alloc: std.mem.Allocator,
        secret: []const u8,
        default_ttl_ms: i64,
    ): MachineFileTicketService ! MachineLinkError {
        if (secret.len == 0) return MachineLinkError.InvalidArgument;
        let owned = OwnedBytes.fromSlice(alloc, secret) catch return MachineLinkError.OutOfMemory;
        return MachineFileTicketService {
            alloc: alloc,
            secret: move owned,
            default_ttl_ms: if (default_ttl_ms > 0) default_ttl_ms else DEFAULT_FILE_TICKET_TTL_MS,
            nonce_seq: 0,
            consumed_nonces: ManagedStringMap<i64>.init(alloc),
            active: true,
        };
    }

    ~init() {
        if (_.active) {
            _.consumed_nonces.deinit();
            _.secret.deinit();
            _.active = false;
        }
    }

    pub fn deinit(*_) {
        _.~init();
    }

    /// Rotates the HMAC signing key, immediately invalidating all previously issued tickets.
    pub fn rotateSecret(*_, new_secret: []const u8): void ! MachineLinkError {
        if (new_secret.len == 0) return MachineLinkError.InvalidArgument;
        _.secret.clearRetainingCapacity();
        _.secret.appendSlice(new_secret) catch return MachineLinkError.OutOfMemory;
    }

    fn computeTicketMac(
        expires_ms: i64,
        nonce: []const u8,
        scope: FileTicketScope,
        machine_name: []const u8,
        path: []const u8,
        out_hex: *[64]u8,
    ): void ! MachineLinkError {
        let msg = OwnedBytes.init(_.alloc);
        defer msg.deinit();
        msg.appendFmt("{s}\n{d}\n{s}\n{s}\n{s}\n{s}", .{
            FILE_TICKET_DOMAIN,
            expires_ms,
            nonce,
            scope.asString(),
            machine_name,
            path,
        }) catch return MachineLinkError.OutOfMemory;

        let raw_mac: [32]u8 = [0; 32];
        hmacSha256Raw(&raw_mac, _.secret.asSlice(), msg.asSlice());
        * = bytesToLowerHex(raw_mac[0..], out_hex[0..]);
    }

    /// Issues an HMAC-SHA256 signed, path-scoped, expiring one-time file transfer ticket.
    pub fn issueTicket(
        *_,
        machine_name: []const u8,
        path: []const u8,
        scope: FileTicketScope,
        now_ms: i64,
        ttl_ms: i64,
    ): IssuedFileTicket ! MachineLinkError {
        if (!isValidMachineName(machine_name)) return MachineLinkError.InvalidMachineName;
        validateSafeAbsolutePath(path)?;

        _.nonce_seq += 1;
        const effective_ttl = if (ttl_ms > 0) ttl_ms else _.default_ttl_ms;
        const expires_ms = now_ms + effective_ttl;

        let seed = OwnedBytes.init(_.alloc);
        defer seed.deinit();
        seed.appendFmt("{d}:{d}:{s}:{s}", .{ _.nonce_seq, now_ms, machine_name, path }) catch return MachineLinkError.OutOfMemory;
        let digest: [32]u8 = [0; 32];
        sha256Raw(&digest, seed.asSlice());
        let nonce_hex: [16]u8 = [0; 16];
        * = bytesToLowerHex(digest[0..8], nonce_hex[0..]);

        let mac_hex: [64]u8 = [0; 64];
        _.computeTicketMac(expires_ms, nonce_hex[0..], scope, machine_name, path, &mac_hex)?;

        let ticket = OwnedBytes.init(_.alloc);
        ticket.appendFmt("{d}.{s}.{s}.{s}", .{
            expires_ms,
            nonce_hex[0..],
            scope.asString(),
            mac_hex[0..],
        }) catch {
            ticket.deinit();
            return MachineLinkError.OutOfMemory;
        };

        let url = OwnedBytes.init(_.alloc);
        const endpoint = if (scope == FileTicketScope.List) MACHINE_FILE_LIST_ENDPOINT else MACHINE_FILE_READ_ENDPOINT;
        url.appendFmt("{s}?path={s}:{s}&ticket={s}", .{
            endpoint,
            machine_name,
            path,
            ticket.asSlice(),
        }) catch {
            url.deinit();
            ticket.deinit();
            return MachineLinkError.OutOfMemory;
        };

        return IssuedFileTicket {
            ticket: move ticket,
            url: move url,
            expires_at_ms: expires_ms,
            scope: scope,
            active: true,
        };
    }

    /// Verifies and consumes a one-time file ticket.
    /// Rejects path traversal, invalid signature, wrong machine/path/scope, expiry, and replay.
    pub fn verifyTicket(
        *_,
        ticket: []const u8,
        machine_name: []const u8,
        path: []const u8,
        expected_scope: FileTicketScope,
        now_ms: i64,
    ): VerifiedFileTicket ! MachineLinkError {
        if (!isValidMachineName(machine_name)) return MachineLinkError.InvalidMachineName;
        validateSafeAbsolutePath(path)?;
        if (ticket.len == 0 || hasNulOrControl(ticket)) return MachineLinkError.TicketInvalid;

        const dot1 = std.mem.indexOfScalar(u8, ticket, '.') orelse return MachineLinkError.TicketInvalid;
        const rest1 = ticket[dot1 + 1 ..];
        const dot2 = std.mem.indexOfScalar(u8, rest1, '.') orelse return MachineLinkError.TicketInvalid;
        const rest2 = rest1[dot2 + 1 ..];
        const dot3 = std.mem.indexOfScalar(u8, rest2, '.') orelse return MachineLinkError.TicketInvalid;

        const exp_str = ticket[0..dot1];
        const nonce_str = rest1[0..dot2];
        const scope_str = rest2[0..dot3];
        const mac_str = rest2[dot3 + 1 ..];

        if (nonce_str.len == 0 || nonce_str.len > 24 || mac_str.len != 64) {
            return MachineLinkError.TicketInvalid;
        }
        if (std.mem.indexOfScalar(u8, mac_str, '.') != null) return MachineLinkError.TicketInvalid;

        const expires_ms = parseI64Decimal(exp_str) orelse return MachineLinkError.TicketInvalid;
        const parsed_scope = FileTicketScope.fromString(scope_str) orelse return MachineLinkError.TicketInvalid;
        if (parsed_scope != expected_scope) return MachineLinkError.TicketScopeMismatch;

        let expected_mac: [64]u8 = [0; 64];
        _.computeTicketMac(expires_ms, nonce_str, parsed_scope, machine_name, path, &expected_mac)?;
        if (!ctEqual(mac_str, expected_mac[0..])) {
            return MachineLinkError.TicketInvalid;
        }

        if (now_ms >= expires_ms) {
            return MachineLinkError.TicketExpired;
        }

        if (_.consumed_nonces.contains(nonce_str)) {
            return MachineLinkError.ReplayDetected;
        }
        _.consumed_nonces.put(nonce_str, expires_ms) catch return MachineLinkError.OutOfMemory;

        let out = VerifiedFileTicket {
            expires_at_ms: expires_ms,
            scope: parsed_scope,
        };
        out.nonce_len = copyFixed(out.nonce_buf[0..], nonce_str);
        return out;
    }

    /// Convenience wrapper accepting `<machine>:/abs/path` directly.
    pub fn verifyMachinePathTicket(
        *_,
        ticket: []const u8,
        machine_path: []const u8,
        expected_scope: FileTicketScope,
        now_ms: i64,
    ): VerifiedFileTicket ! MachineLinkError {
        const parsed = parseMachinePath(machine_path)?;
        return _.verifyTicket(ticket, parsed.machineSlice(), parsed.pathSlice(), expected_scope, now_ms);
    }

    /// Prunes expired nonces from the replay protection table to bound memory usage.
    pub fn pruneExpiredConsumed(*_, now_ms: i64): usize {
        let expired_keys = ManagedVec<OwnedBytes>.init(_.alloc);
        defer {
            let k: usize = 0;
            while (k < expired_keys.length()) : (k += 1) {
                if (p := expired_keys.atMut(k)) p.deinit();
            }
            expired_keys.deinit();
        }

        const slots = _.consumed_nonces.slotCount();
        let i: usize = 0;
        while (i < slots) : (i += 1) {
            if (_.consumed_nonces.isOccupied(i)) {
                const exp_ms = _.consumed_nonces.valueAt(i);
                if (now_ms >= exp_ms) {
                    let key_copy = OwnedBytes.fromSlice(_.alloc, _.consumed_nonces.keyAt(i)) catch break;
                    expired_keys.push(move key_copy) catch break;
                }
            }
        }

        let removed: usize = 0;
        let r: usize = 0;
        while (r < expired_keys.length()) : (r += 1) {
            if (p := expired_keys.atMut(r)) {
                if (_.consumed_nonces.remove(p.asSlice())) {
                    removed += 1;
                }
            }
        }
        return removed;
    }

    pub fn consumedCount(): usize {
        return _.consumed_nonces.count();
    }
}

// ============================================================================
// 3. BrowserTunnelRouter — Loopback-Only Preview Proxy Sessions & Path Guard
// ============================================================================

/// Strictly validates that `host` resolves ONLY to a loopback address.
/// Blocks SSRF targets (cloud metadata 169.254.169.254, RFC1918, 0.0.0.0, public hosts,
/// IPv6 link-local/ULA, userinfo smuggling `@`, and trailing port/path injection).
pub fn isLoopbackHost(raw_host: []const u8): bool {
    if (raw_host.len == 0 || raw_host.len > 64) return false;
    if (hasNulOrControl(raw_host)) return false;

    let k: usize = 0;
    while (k < raw_host.len) : (k += 1) {
        const c = raw_host[k];
        if (c == '@' || c == '/' || c == '\\' || c == '?' || c == '#' || c == ' ' || c == '\t') {
            return false;
        }
    }

    let lower_buf: [64]u8 = [0; 64];
    let i: usize = 0;
    while (i < raw_host.len) : (i += 1) {
        lower_buf[i] = asciiLower(raw_host[i]);
    }
    const host = lower_buf[0..raw_host.len];

    if (std.mem.eql(u8, host, "localhost")) return true;
    if (std.mem.eql(u8, host, "::1") || std.mem.eql(u8, host, "[::1]")) return true;
    if (std.mem.eql(u8, host, "0:0:0:0:0:0:0:1") || std.mem.eql(u8, host, "[0:0:0:0:0:0:0:1]")) return true;

    return isIpv4Loopback(host);
}

fn isIpv4Loopback(host: []const u8): bool {
    let octet_idx: usize = 0;
    let first_octet: u32 = 0;
    let pos: usize = 0;
    while (octet_idx < 4) : (octet_idx += 1) {
        if (pos >= host.len) return false;
        let val: u32 = 0;
        let digits: usize = 0;
        const start = pos;
        while (pos < host.len && host[pos] != '.') : (pos += 1) {
            const c = host[pos];
            if (c < '0' || c > '9') return false;
            val = val * 10 + @as(u32, c - '0');
            digits += 1;
            if (digits > 3 || val > 255) return false;
        }
        if (digits == 0) return false;
        if (digits > 1 && host[start] == '0') return false;
        if (octet_idx == 0) first_octet = val;
        if (octet_idx < 3) {
            if (pos >= host.len || host[pos] != '.') return false;
            pos += 1;
        }
    }
    if (pos != host.len) return false;
    return first_octet == 127;
}

pub struct BrowserTunnelSession {
    pub tunnel_id_buf: [64]u8 = [0; 64],
    pub tunnel_id_len: usize = 0,
    pub machine_name_buf: [64]u8 = [0; 64],
    pub machine_name_len: usize = 0,
    pub host_buf: [64]u8 = [0; 64],
    pub host_len: usize = 0,
    pub target_port: u16 = 0,
    pub active: bool = true,
    pub created_at_ms: i64 = 0,
    pub last_activity_ms: i64 = 0,
    pub request_count: u64 = 0,
    pub path_allowlist: ManagedVec<OwnedBytes>,
    pub owns_memory: bool = true,

    pub fn tunnelIdSlice(): []const u8 { return _.tunnel_id_buf[0.._.tunnel_id_len]; }
    pub fn machineNameSlice(): []const u8 { return _.machine_name_buf[0.._.machine_name_len]; }
    pub fn hostSlice(): []const u8 { return _.host_buf[0.._.host_len]; }
    pub fn allowlistCount(): usize { return _.path_allowlist.length(); }

    pub fn deinit(*_) {
        if (_.owns_memory) {
            let i: usize = 0;
            while (i < _.path_allowlist.length()) : (i += 1) {
                if (p := _.path_allowlist.atMut(i)) p.deinit();
            }
            _.path_allowlist.deinit();
            _.owns_memory = false;
        }
    }
}

pub struct BrowserTunnelRouter {
    alloc: std.mem.Allocator,
    tunnels: ManagedStringMap<BrowserTunnelSession>,
    max_tunnels: usize = MAX_TUNNELS,
    active: bool = true,

    pub static fn init(alloc: std.mem.Allocator, max_tunnels: usize): BrowserTunnelRouter {
        return BrowserTunnelRouter {
            alloc: alloc,
            tunnels: ManagedStringMap<BrowserTunnelSession>.init(alloc),
            max_tunnels: if (max_tunnels > 0) max_tunnels else MAX_TUNNELS,
            active: true,
        };
    }

    ~init() {
        if (_.active) {
            const slots = _.tunnels.slotCount();
            let i: usize = 0;
            while (i < slots) : (i += 1) {
                if (_.tunnels.isOccupied(i)) {
                    _.tunnels.valuePtrAt(i).deinit();
                }
            }
            _.tunnels.deinit();
            _.active = false;
        }
    }

    pub fn deinit(*_) {
        _.~init();
    }

    /// Opens a browser-tunnel preview proxy session with strict loopback-only SSRF validation.
    pub fn openTunnel(
        *_,
        tunnel_id: []const u8,
        machine_name: []const u8,
        host: []const u8,
        target_port: u16,
        now_ms: i64,
    ): void ! MachineLinkError {
        if (tunnel_id.len == 0 || tunnel_id.len > 64 || hasNulOrControl(tunnel_id)) {
            return MachineLinkError.InvalidArgument;
        }
        if (!isValidMachineName(machine_name)) return MachineLinkError.InvalidMachineName;
        if (target_port == 0) return MachineLinkError.InvalidPort;
        if (!isLoopbackHost(host)) return MachineLinkError.SsrfBlocked;
        if (_.tunnels.contains(tunnel_id)) return MachineLinkError.AlreadyExists;
        if (_.tunnels.count() >= _.max_tunnels) return MachineLinkError.TunnelLimitReached;

        let sess = BrowserTunnelSession {
            target_port: target_port,
            active: true,
            created_at_ms: now_ms,
            last_activity_ms: now_ms,
            request_count: 0,
            path_allowlist: ManagedVec<OwnedBytes>.init(_.alloc),
            owns_memory: true,
        };
        sess.tunnel_id_len = copyFixed(sess.tunnel_id_buf[0..], tunnel_id);
        sess.machine_name_len = copyFixed(sess.machine_name_buf[0..], machine_name);
        sess.host_len = copyFixed(sess.host_buf[0..], host);

        _.tunnels.put(tunnel_id, move sess) catch return MachineLinkError.OutOfMemory;
    }

    /// Adds an allowed URL path prefix (e.g. `/preview`, `/assets`) to a tunnel session.
    pub fn addAllowedPath(*_, tunnel_id: []const u8, path_prefix: []const u8): void ! MachineLinkError {
        validateSafeAbsolutePath(path_prefix)?;
        let sess = _.tunnels.getPtr(tunnel_id) orelse return MachineLinkError.NotFound;
        let owned = OwnedBytes.fromSlice(_.alloc, path_prefix) catch return MachineLinkError.OutOfMemory;
        sess.path_allowlist.push(move owned) catch return MachineLinkError.OutOfMemory;
    }

    /// Validates an incoming preview proxy request against tunnel state, traversal guards,
    /// loopback target invariant, and path allowlist.
    pub fn routeRequest(
        *_,
        tunnel_id: []const u8,
        req_path: []const u8,
        now_ms: i64,
    ): u16 ! MachineLinkError {
        let sess = _.tunnels.getPtr(tunnel_id) orelse return MachineLinkError.NotFound;
        if (!sess.active) return MachineLinkError.TunnelInactive;
        if (!isLoopbackHost(sess.hostSlice())) return MachineLinkError.SsrfBlocked;

        const q_idx = std.mem.indexOfScalar(u8, req_path, '?');
        const clean_path = if (q_idx != null) req_path[0 .. q_idx.?] else req_path;
        validateSafeAbsolutePath(clean_path)?;

        const n = sess.path_allowlist.length();
        if (n > 0) {
            let matched = false;
            let i: usize = 0;
            while (i < n) : (i += 1) {
                if (prefix := sess.path_allowlist.atMut(i)) {
                    if (isPathWithinRoot(clean_path, prefix.asSlice())) {
                        matched = true;
                        break;
                    }
                }
            }
            if (!matched) return MachineLinkError.PathNotAllowed;
        }

        sess.last_activity_ms = now_ms;
        sess.request_count += 1;
        return sess.target_port;
    }

    pub fn setTunnelActive(*_, tunnel_id: []const u8, is_active: bool): void ! MachineLinkError {
        let sess = _.tunnels.getPtr(tunnel_id) orelse return MachineLinkError.NotFound;
        sess.active = is_active;
    }

    pub fn closeTunnel(*_, tunnel_id: []const u8): bool {
        if (sess := _.tunnels.getPtr(tunnel_id)) {
            sess.deinit();
        }
        return _.tunnels.remove(tunnel_id);
    }

    /// Sweeps and closes tunnels idle longer than `idle_timeout_ms`.
    pub fn sweepIdleTunnels(*_, now_ms: i64, idle_timeout_ms: i64): usize {
        const timeout = if (idle_timeout_ms > 0) idle_timeout_ms else DEFAULT_TUNNEL_IDLE_TIMEOUT_MS;
        let stale_ids = ManagedVec<OwnedBytes>.init(_.alloc);
        defer {
            let k: usize = 0;
            while (k < stale_ids.length()) : (k += 1) {
                if (p := stale_ids.atMut(k)) p.deinit();
            }
            stale_ids.deinit();
        }

        const slots = _.tunnels.slotCount();
        let i: usize = 0;
        while (i < slots) : (i += 1) {
            if (_.tunnels.isOccupied(i)) {
                const sess = _.tunnels.valuePtrAt(i);
                if (now_ms - sess.last_activity_ms > timeout) {
                    let owned_id = OwnedBytes.fromSlice(_.alloc, sess.tunnelIdSlice()) catch break;
                    stale_ids.push(move owned_id) catch break;
                }
            }
        }

        let closed: usize = 0;
        let r: usize = 0;
        while (r < stale_ids.length()) : (r += 1) {
            if (p := stale_ids.atMut(r)) {
                if (_.closeTunnel(p.asSlice())) {
                    closed += 1;
                }
            }
        }
        return closed;
    }

    pub fn tunnelCount(): usize {
        return _.tunnels.count();
    }

    pub fn activeTunnelCount(): usize {
        let total: usize = 0;
        const slots = _.tunnels.slotCount();
        let i: usize = 0;
        while (i < slots) : (i += 1) {
            if (_.tunnels.isOccupied(i)) {
                if (_.tunnels.valueAt(i).active) {
                    total += 1;
                }
            }
        }
        return total;
    }
}

export * from "./relay.cp";
export * from "./callers.cp";
export * from "./ptyHandover.cp";
export * from "./vtSnapshot.cp";
export * from "./portDiscovery.cp";
export * from "./hangWatchdog.cp";
export * from "./sshDeploy.cp";
