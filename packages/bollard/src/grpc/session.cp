// BuildKit gRPC session multiplexer: BuildRef, AuthProvider, SecretsProvider,
// FileSync/SSH service registration, and `/session` HTTP/2 upgrade headers.
// Mirrors the session server & auth/secrets parts of `crates.io/bollard@0.22.0/src/grpc/mod.rs`.

const std = @import("std");
import { ManagedVec } from "cap:col";
import { Hex } from "cap:encoding";
import { DockerCredentials } from "../auth.cp";
import { StringPair } from "../docker_types.cp";
import { GrpcError, GrpcAuthError } from "./error.cp";
import { SecretSource, SecretSourceKind } from "./build.cp";
import { SshForwardServer, SSH_FORWARD_CHECK_METHOD, SSH_FORWARD_FORWARD_METHOD } from "./ssh.cp";
import { FileSyncServer, FILESYNC_DIFFCOPY_METHOD, FILESYNC_TARSTREAM_METHOD, FILESEND_DIFFCOPY_METHOD } from "./filesync_server.cp";
import { WalkLimits } from "./filesync_walk.cp";

pub const AUTH_SERVICE_NAME: []const u8 = "moby.filesync.v1.Auth";
pub const AUTH_CREDENTIALS_METHOD: []const u8 = "/moby.filesync.v1.Auth/Credentials";
pub const AUTH_FETCH_TOKEN_METHOD: []const u8 = "/moby.filesync.v1.Auth/FetchToken";
pub const AUTH_GET_TOKEN_AUTHORITY_METHOD: []const u8 = "/moby.filesync.v1.Auth/GetTokenAuthority";
pub const AUTH_VERIFY_TOKEN_AUTHORITY_METHOD: []const u8 = "/moby.filesync.v1.Auth/VerifyTokenAuthority";

pub const SECRETS_SERVICE_NAME: []const u8 = "moby.buildkit.secrets.v1.Secrets";
pub const SECRETS_GET_SECRET_METHOD: []const u8 = "/moby.buildkit.secrets.v1.Secrets/GetSecret";

pub const HEADER_SESSION_UUID: []const u8 = "X-Docker-Expose-Session-Uuid";
pub const HEADER_SESSION_NAME: []const u8 = "X-Docker-Expose-Session-Name";
pub const HEADER_SESSION_SHAREDKEY: []const u8 = "X-Docker-Expose-Session-Sharedkey";
pub const HEADER_SESSION_GRPC_METHOD: []const u8 = "X-Docker-Expose-Session-Grpc-Method";

/// Unique BuildKit solve reference identifier (25-character lowercase alphanumeric ID).
pub struct BuildRef {
    pub value: []u8,

    pub static fn fromStr(alloc: std.mem.Allocator, s: []const u8): !BuildRef {
        return BuildRef { value: try unsafe { alloc.dupe(u8, s) } };
    }

    /// Generate a deterministic or pseudo-random 25-char BuildKit ref ID from a seed.
    pub static fn fromSeed(alloc: std.mem.Allocator, seed: u64): !BuildRef {
        const alphabet = "0123456789abcdefghijklmnopqrstuvwxyz";
        let out = try unsafe { alloc.alloc(u8, 25) };
        let state = seed ^ 0x9E3779B97F4A7C15;
        let i: usize = 0;
        while (i < 25) {
            state = state *% 6364136223846793005 +% 1442695040888963407;
            out[i] = alphabet[usize((state >> 32) % 36)];
            i += 1;
        }
        return BuildRef { value: out };
    }

    pub fn asStr(): []const u8 {
        return _.value;
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.value.len > 0) {
            unsafe { alloc.free(_.value); }
            _.value = [];
        }
    }
}

/// Entry pairing a registry host with its `DockerCredentials` inside `AuthProvider`.
pub struct RegistryAuthEntry {
    pub host: []u8,
    pub creds: DockerCredentials,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.host.len > 0) unsafe { alloc.free(_.host); }
        _.host = [];
    }
}

/// Response returned by `AuthProvider.credentials`.
pub struct CredentialsResponse {
    pub ok: bool,
    pub username: []const u8 = "",
    pub secret: []const u8 = "",
    pub err: GrpcAuthError = GrpcAuthError.ok(),
}

/// BuildKit `moby.filesync.v1.Auth` provider serving registry credentials over gRPC session.
pub struct AuthProvider {
    pub entries: ManagedVec<RegistryAuthEntry>,

    pub static fn init(): AuthProvider {
        return AuthProvider {
            entries: ManagedVec<RegistryAuthEntry>.init(std.heap.page_allocator),
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        let i: usize = 0;
        while (i < _.entries.items.len) {
            _.entries.items[i].deinit(alloc);
            i += 1;
        }
        _.entries.deinit();
    }

    /// Normalize Docker Hub legacy host aliases (`docker.io`, `index.docker.io`, `registry-1.docker.io`).
    pub static fn normalizeHost(host: []const u8): []const u8 {
        let h = host;
        if (std.mem.startsWith(u8, h, "https://")) h = h[8..];
        if (std.mem.startsWith(u8, h, "http://")) h = h[7..];
        if (slash := std.mem.indexOfScalar(u8, h, '/')) {
            h = h[0..slash];
        }
        if (std.mem.eql(u8, h, "docker.io") ||
            std.mem.eql(u8, h, "index.docker.io") ||
            std.mem.eql(u8, h, "registry-1.docker.io"))
        {
            return "registry-1.docker.io";
        }
        return h;
    }

    pub fn setCredentials(*_, alloc: std.mem.Allocator, host: []const u8, creds: DockerCredentials): !void {
        const norm = AuthProvider.normalizeHost(host);
        let i: usize = 0;
        while (i < _.entries.items.len) {
            if (std.mem.eql(u8, _.entries.items[i].host, norm)) {
                _.entries.items[i].creds = creds;
                return;
            }
            i += 1;
        }
        if (_.entries.buf.len == 0) _.entries.alloc = alloc;
        try _.entries.push(RegistryAuthEntry {
            host: try unsafe { alloc.dupe(u8, norm) },
            creds: creds,
        });
    }

    /// Resolve credentials for `host` (matching BuildKit `Auth.Credentials` RPC).
    pub fn lookupCredentials(host: []const u8): CredentialsResponse {
        const norm = AuthProvider.normalizeHost(host);
        let i: usize = 0;
        while (i < _.entries.items.len) {
            if (std.mem.eql(u8, _.entries.items[i].host, norm)) {
                const c = _.entries.items[i].creds;
                if (tok := c.identitytoken) {
                    return CredentialsResponse {
                        ok: true,
                        username: "",
                        secret: tok,
                        err: GrpcAuthError.ok(),
                    };
                }
                return CredentialsResponse {
                    ok: true,
                    username: c.username orelse "",
                    secret: c.password orelse "",
                    err: GrpcAuthError.ok(),
                };
            }
            i += 1;
        }
        return CredentialsResponse {
            ok: false,
            err: GrpcAuthError.notFound(host),
        };
    }

    pub fn count(): usize {
        return _.entries.items.len;
    }
}

/// Entry pairing a secret ID with its `SecretSource` inside `SecretsProvider`.
pub struct SecretEntry {
    pub id: []u8,
    pub source: SecretSource,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.id.len > 0) unsafe { alloc.free(_.id); }
        _.id = [];
    }
}

/// Result of resolving a secret payload for `moby.buildkit.secrets.v1.Secrets/GetSecret`.
pub struct SecretResolveResult {
    pub ok: bool,
    pub data: []u8,
    pub err: GrpcError,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.data.len > 0) {
            unsafe { alloc.free(_.data); }
            _.data = [];
        }
    }
}

/// BuildKit `moby.buildkit.secrets.v1.Secrets` provider.
pub struct SecretsProvider {
    pub entries: ManagedVec<SecretEntry>,

    pub static fn init(): SecretsProvider {
        return SecretsProvider {
            entries: ManagedVec<SecretEntry>.init(std.heap.page_allocator),
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        let i: usize = 0;
        while (i < _.entries.items.len) {
            _.entries.items[i].deinit(alloc);
            i += 1;
        }
        _.entries.deinit();
    }

    pub fn addSecret(*_, alloc: std.mem.Allocator, id: []const u8, source: SecretSource): !void {
        let i: usize = 0;
        while (i < _.entries.items.len) {
            if (std.mem.eql(u8, _.entries.items[i].id, id)) {
                _.entries.items[i].source = source;
                return;
            }
            i += 1;
        }
        if (_.entries.buf.len == 0) _.entries.alloc = alloc;
        try _.entries.push(SecretEntry {
            id: try unsafe { alloc.dupe(u8, id) },
            source: source,
        });
    }

    /// Resolve secret bytes by ID from memory, environment variable, or file on disk.
    pub fn getSecretAlloc(alloc: std.mem.Allocator, id: []const u8): !SecretResolveResult {
        let i: usize = 0;
        while (i < _.entries.items.len) {
            if (std.mem.eql(u8, _.entries.items[i].id, id)) {
                const src = _.entries.items[i].source;
                if (src.kind == SecretSourceKind.Bytes) {
                    return SecretResolveResult {
                        ok: true,
                        data: try unsafe { alloc.dupe(u8, src.data) },
                        err: GrpcError.ok(),
                    };
                }
                if (src.kind == SecretSourceKind.Env) {
                    const val = std.process.getEnvVarOwned(alloc, src.path_or_env) catch {
                        return SecretResolveResult {
                            ok: false,
                            data: [],
                            err: GrpcError.sessionError("secret environment variable not found"),
                        };
                    };
                    return SecretResolveResult {
                        ok: true,
                        data: val,
                        err: GrpcError.ok(),
                    };
                }
                // File
                const bytes = std.fs.cwd().readFileAlloc(alloc, src.path_or_env, 16 * 1024 * 1024) catch {
                    return SecretResolveResult {
                        ok: false,
                        data: [],
                        err: GrpcError.ioError("failed to read secret file"),
                    };
                };
                return SecretResolveResult {
                    ok: true,
                    data: bytes,
                    err: GrpcError.ok(),
                };
            }
            i += 1;
        }
        return SecretResolveResult {
            ok: false,
            data: [],
            err: GrpcError.sessionError("secret id not registered"),
        };
    }

    pub fn count(): usize {
        return _.entries.items.len;
    }
}

/// Complete BuildKit gRPC Session server bundling Auth, Secrets, SSH, and FileSync services.
pub struct BuildkitSession {
    pub session_id: []u8,
    pub session_name: []u8,
    pub shared_key: []u8,
    pub auth: AuthProvider,
    pub secrets: SecretsProvider,
    pub ssh: SshForwardServer,
    pub filesync: FileSyncServer,
    pub enable_filesend: bool,
    pub is_shutdown: bool,

    pub static fn init(
        alloc: std.mem.Allocator,
        session_id: []const u8,
        session_name: []const u8,
        shared_key: []const u8,
    ): !BuildkitSession {
        return BuildkitSession {
            session_id: try unsafe { alloc.dupe(u8, session_id) },
            session_name: try unsafe { alloc.dupe(u8, session_name) },
            shared_key: try unsafe { alloc.dupe(u8, shared_key) },
            auth: AuthProvider.init(),
            secrets: SecretsProvider.init(),
            ssh: SshForwardServer.init(false),
            filesync: FileSyncServer.init(WalkLimits.unlimited()),
            enable_filesend: false,
            is_shutdown: false,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.session_id.len > 0) unsafe { alloc.free(_.session_id); }
        if (_.session_name.len > 0) unsafe { alloc.free(_.session_name); }
        if (_.shared_key.len > 0) unsafe { alloc.free(_.shared_key); }
        _.auth.deinit(alloc);
        _.secrets.deinit(alloc);
        _.ssh.deinit(alloc);
        _.filesync.deinit(alloc);
    }

    pub fn shutdown(*_) {
        _.is_shutdown = true;
    }

    /// Collect all exposed gRPC method paths to advertise in `X-Docker-Expose-Session-Grpc-Method`.
    pub fn exposedGrpcMethodsAlloc(alloc: std.mem.Allocator): !ManagedVec<[]const u8> {
        let methods = ManagedVec<[]const u8>.init(alloc);

        if (_.auth.count() > 0) {
            try methods.push(AUTH_CREDENTIALS_METHOD);
            try methods.push(AUTH_FETCH_TOKEN_METHOD);
            try methods.push(AUTH_GET_TOKEN_AUTHORITY_METHOD);
            try methods.push(AUTH_VERIFY_TOKEN_AUTHORITY_METHOD);
        }
        if (_.secrets.count() > 0) {
            try methods.push(SECRETS_GET_SECRET_METHOD);
        }
        if (_.ssh.bindingCount() > 0 || _.ssh.allow_default_env) {
            try methods.push(SSH_FORWARD_CHECK_METHOD);
            try methods.push(SSH_FORWARD_FORWARD_METHOD);
        }
        if (_.filesync.dirCount() > 0) {
            try methods.push(FILESYNC_DIFFCOPY_METHOD);
            try methods.push(FILESYNC_TARSTREAM_METHOD);
        }
        if (_.enable_filesend) {
            try methods.push(FILESEND_DIFFCOPY_METHOD);
        }
        return methods;
    }
}

/// Generate a deterministic hex shared key for BuildKit session deduplication.
pub fn computeSharedKeyHexAlloc(alloc: std.mem.Allocator, seed_material: []const u8): ![]u8 {
    let digest: [32]u8 = undefined;
    std.crypto.hash.sha2.Sha256.hash(seed_material, &digest, .{});
    const out = try unsafe { alloc.alloc(u8, Hex.encodedLen(32)) };
    const n = Hex.encodeLower(digest[0..32], out);
    return out[0..n];
}
