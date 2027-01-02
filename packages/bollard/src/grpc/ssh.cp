// BuildKit `moby.sshforward.v1.SSH` agent forwarding service implementation.
// Mirrors `crates.io/bollard@0.22.0/src/grpc/ssh.rs`.

const std = @import("std");
import { ManagedVec } from "cap:col";
import { GrpcSshError, GrpcSshErrorKind } from "./error.cp";
import { SshAgentSource, SshAgentSourceKind } from "./build.cp";

pub const DEFAULT_SSH_ID: []const u8 = "default";
pub const SSH_FORWARD_SERVICE_NAME: []const u8 = "moby.sshforward.v1.SSH";
pub const SSH_FORWARD_CHECK_METHOD: []const u8 = "/moby.sshforward.v1.SSH/CheckAgent";
pub const SSH_FORWARD_FORWARD_METHOD: []const u8 = "/moby.sshforward.v1.SSH/ForwardAgent";

/// A registered SSH agent binding inside a BuildKit session.
pub struct SshAgentBinding {
    pub id: []u8,
    pub source: SshAgentSource,
    pub resolved_socket: ([]u8)?,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.id.len > 0) unsafe { alloc.free(_.id); }
        if (rs := _.resolved_socket) unsafe { alloc.free(rs); }
        _.id = [];
        _.resolved_socket = null;
    }
}

/// Request message for `moby.sshforward.v1.SSH/CheckAgent`.
pub struct CheckAgentRequest {
    pub id: []const u8 = DEFAULT_SSH_ID,
}

/// Response message for `moby.sshforward.v1.SSH/CheckAgent`.
pub struct CheckAgentResponse {
    pub ok: bool,
    pub err: GrpcSshError,
}

/// A single bidirectional byte frame for `moby.sshforward.v1.SSH/ForwardAgent`.
pub struct ForwardAgentFrame {
    pub data: []u8,

    pub static fn init(alloc: std.mem.Allocator, payload: []const u8): !ForwardAgentFrame {
        return ForwardAgentFrame {
            data: try unsafe { alloc.dupe(u8, payload) },
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.data.len > 0) unsafe { alloc.free(_.data); }
        _.data = [];
    }
}

/// BuildKit session SSH agent forwarding server.
pub struct SshForwardServer {
    pub bindings: ManagedVec<SshAgentBinding>,
    pub allow_default_env: bool,

    pub static fn init(allow_default_env: bool): SshForwardServer {
        return SshForwardServer {
            bindings: ManagedVec<SshAgentBinding>.init(std.heap.page_allocator),
            allow_default_env: allow_default_env,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        let i: usize = 0;
        while (i < _.bindings.items.len) {
            _.bindings.items[i].deinit(alloc);
            i += 1;
        }
        _.bindings.deinit();
    }

    /// Register or replace an SSH agent source for `id` (defaults to `"default"`).
    pub fn registerAgent(
        *_,
        alloc: std.mem.Allocator,
        id: ([]const u8)?,
        source: SshAgentSource,
    ): !void {
        const key = id orelse DEFAULT_SSH_ID;
        let i: usize = 0;
        while (i < _.bindings.items.len) {
            if (std.mem.eql(u8, _.bindings.items[i].id, key)) {
                _.bindings.items[i].source = source;
                if (rs := _.bindings.items[i].resolved_socket) {
                    unsafe { alloc.free(rs); }
                    _.bindings.items[i].resolved_socket = null;
                }
                return;
            }
            i += 1;
        }
        if (_.bindings.buf.len == 0) _.bindings.alloc = alloc;
        try _.bindings.push(SshAgentBinding {
            id: try unsafe { alloc.dupe(u8, key) },
            source: source,
            resolved_socket: null,
        });
    }

    /// Resolve the Unix socket path for a given SSH agent `id`.
    pub fn resolveSocketPathAlloc(alloc: std.mem.Allocator, id: []const u8): !([]u8)? {
        const target_id = if (id.len == 0) DEFAULT_SSH_ID else id;
        let i: usize = 0;
        while (i < _.bindings.items.len) {
            if (std.mem.eql(u8, _.bindings.items[i].id, target_id)) {
                const src = _.bindings.items[i].source;
                if (src.kind == SshAgentSourceKind.SocketPath) {
                    if (src.path.len == 0) return null;
                    return try unsafe { alloc.dupe(u8, src.path) };
                }
                if (src.kind == SshAgentSourceKind.KeyFile) {
                    if (src.path.len == 0) return null;
                    return try unsafe { alloc.dupe(u8, src.path) };
                }
                // Default -> $SSH_AUTH_SOCK
                return getSshAuthSockAlloc(alloc);
            }
            i += 1;
        }
        if (_.allow_default_env && std.mem.eql(u8, target_id, DEFAULT_SSH_ID)) {
            return getSshAuthSockAlloc(alloc);
        }
        return null;
    }

    /// Handle `moby.sshforward.v1.SSH/CheckAgent`.
    pub fn checkAgent(alloc: std.mem.Allocator, req: CheckAgentRequest): !CheckAgentResponse {
        const target_id = if (req.id.len == 0) DEFAULT_SSH_ID else req.id;
        const resolved = try _.resolveSocketPathAlloc(alloc, target_id);
        if (sock := resolved) {
            defer { unsafe { alloc.free(sock); } }
            if (sock.len == 0) {
                return CheckAgentResponse {
                    ok: false,
                    err: GrpcSshError.socketNotFound(target_id),
                };
            }
            return CheckAgentResponse {
                ok: true,
                err: GrpcSshError.ok(),
            };
        }
        return CheckAgentResponse {
            ok: false,
            err: GrpcSshError.unknownId(target_id),
        };
    }

    pub fn bindingCount(): usize {
        return _.bindings.items.len;
    }
}

/// Read `$SSH_AUTH_SOCK` from the process environment.
pub fn getSshAuthSockAlloc(alloc: std.mem.Allocator): !([]u8)? {
    const val = std.process.getEnvVarOwned(alloc, "SSH_AUTH_SOCK") catch return null;
    if (val.len == 0) {
        unsafe { alloc.free(val); }
        return null;
    }
    return val;
}
