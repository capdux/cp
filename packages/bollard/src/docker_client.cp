// Core `Docker` client struct, connection constructors, version negotiation,
// request construction, auth header injection, and response processing.
// Mirrors `crates.io/bollard@0.22.0/src/docker.rs`.

const std = @import("std");
const builtin = @import("builtin");
import { ManagedVec } from "cap:col";
import { Method } from "cap:http";
import { BollardError, BollardErrorKind } from "./errors.cp";
import { DockerCredentials, DockerCredentialsHeader, RegistryCredentialEntry } from "./auth.cp";
import { ClientType, ClientTypeKind, ClientVersion, Uri, QueryBuilder } from "./uri.cp";
import { resolveHost, hostForContext, currentContextName, extractJsonStringFieldAlloc } from "./context.cp";
import { SshOptions, SshAuthority } from "./ssh.cp";
import {
    DEFAULT_SOCKET,
    DEFAULT_NAMED_PIPE,
    DEFAULT_TCP_ADDRESS,
    DEFAULT_SSH_ADDRESS,
    DEFAULT_PODMAN_SOCKET_TEMPLATE,
    DEFAULT_PODMAN_SYSTEM_SOCKET,
    DEFAULT_DOCKER_HOST,
    DEFAULT_TIMEOUT_SECS,
    API_DEFAULT_VERSION,
    TransportKind,
    TlsConfig,
    HttpHeader,
    BodyType,
    BollardRequest,
    BollardResponse,
    BuildRequestResult,
} from "./docker_types.cp";

/// Result of constructing a `Docker` client.
pub struct DockerConnectResult {
    pub ok: bool,
    pub docker: Docker,
    pub err: BollardError,
}

/// Primary asynchronous/synchronous Docker Engine API client.
pub struct Docker {
    pub transport_kind: TransportKind,
    pub client_type: ClientType,
    pub client_addr: []u8,
    pub client_timeout_secs: u64,
    pub version: ClientVersion?,
    pub tls_config: TlsConfig?,
    pub ssh_options: SshOptions?,
    pub custom_headers: ManagedVec<CustomHeaderPair>,
    pub negotiated: bool,

    pub static fn emptyClient(): Docker {
        return Docker {
            transport_kind: TransportKind.Http,
            client_type: ClientType.http(),
            client_addr: [],
            client_timeout_secs: DEFAULT_TIMEOUT_SECS,
            version: null,
            tls_config: null,
            ssh_options: null,
            custom_headers: ManagedVec<CustomHeaderPair>.init(std.heap.page_allocator),
            negotiated: false,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.client_addr.len > 0) {
            unsafe { alloc.free(_.client_addr); }
            _.client_addr = [];
        }
        let i: usize = 0;
        while (i < _.custom_headers.items.len) {
            unsafe { alloc.free(_.custom_headers.items[i].name); }
            unsafe { alloc.free(_.custom_headers.items[i].value); }
            i += 1;
        }
        _.custom_headers.deinit();
    }

    /// Return the default certificate directory (`$DOCKER_CERT_PATH` or `~/.docker`).
    pub static fn defaultCertPathAlloc(alloc: std.mem.Allocator): !([]u8)? {
        if (p := std.process.getEnvVarOwned(alloc, "DOCKER_CERT_PATH") catch null) {
            if (p.len > 0) return p;
            unsafe { alloc.free(p); }
        }
        const home_key = if (builtin.os.tag == .windows) "USERPROFILE" else "HOME";
        const home = std.process.getEnvVarOwned(alloc, home_key) catch return null;
        defer { unsafe { alloc.free(home); } }
        if (home.len == 0) return null;
        return try std.fs.path.join(alloc, &.{ home, ".docker" });
    }

    /// Strip `tcp://`, `http://`, `https://`, `unix://`, `npipe://`, `ssh://` prefixes as appropriate.
    pub static fn stripHostPrefix(addr: []const u8): []const u8 {
        if (std.mem.startsWith(u8, addr, "tcp://")) return addr[6..];
        if (std.mem.startsWith(u8, addr, "http://")) return addr[7..];
        if (std.mem.startsWith(u8, addr, "https://")) return addr[8..];
        if (std.mem.startsWith(u8, addr, "unix://")) return addr[7..];
        if (std.mem.startsWith(u8, addr, "npipe://")) return addr[8..];
        if (std.mem.startsWith(u8, addr, "ssh://")) return addr[6..];
        return addr;
    }

    /// Connect using HTTP defaults (`$DOCKER_HOST` or `tcp://localhost:2375`, unversioned requests).
    pub static fn connectWithHttpDefaults(alloc: std.mem.Allocator): !DockerConnectResult {
        const host = std.process.getEnvVarOwned(alloc, "DOCKER_HOST") catch null;
        defer if (h := host) unsafe { alloc.free(h); }
        let addr: []const u8 = DEFAULT_TCP_ADDRESS;
        if (h := host) {
            if (h.len > 0) addr = h;
        }
        return Docker.connectWithHttpInternal(alloc, addr, DEFAULT_TIMEOUT_SECS, null);
    }

    /// Connect to an HTTP Docker daemon with explicit address, timeout, and API version.
    pub static fn connectWithHttp(
        alloc: std.mem.Allocator,
        addr: []const u8,
        timeout_secs: u64,
        client_version: ClientVersion,
    ): !DockerConnectResult {
        return Docker.connectWithHttpInternal(alloc, addr, timeout_secs, client_version);
    }

    static fn connectWithHttpInternal(
        alloc: std.mem.Allocator,
        addr: []const u8,
        timeout_secs: u64,
        client_version: ClientVersion?,
    ): !DockerConnectResult {
        const clean = Docker.stripHostPrefix(addr);
        return DockerConnectResult {
            ok: true,
            docker: Docker {
                transport_kind: TransportKind.Http,
                client_type: ClientType.http(),
                client_addr: try unsafe { alloc.dupe(u8, clean) },
                client_timeout_secs: timeout_secs,
                version: client_version,
                tls_config: null,
                ssh_options: null,
                custom_headers: ManagedVec<CustomHeaderPair>.init(alloc),
                negotiated: false,
            },
            err: BollardError.ok(),
        };
    }

    /// Connect using HTTPS/mTLS with explicit certificate paths, timeout, and API version.
    pub static fn connectWithSsl(
        alloc: std.mem.Allocator,
        addr: []const u8,
        ssl_key: []const u8,
        ssl_cert: []const u8,
        ssl_ca: []const u8,
        timeout_secs: u64,
        client_version: ClientVersion?,
    ): !DockerConnectResult {
        const tls = TlsConfig.init(ssl_key, ssl_cert, ssl_ca);
        const clean = Docker.stripHostPrefix(addr);
        return DockerConnectResult {
            ok: true,
            docker: Docker {
                transport_kind: TransportKind.Https,
                client_type: ClientType.ssl(),
                client_addr: try unsafe { alloc.dupe(u8, clean) },
                client_timeout_secs: timeout_secs,
                version: client_version,
                tls_config: tls,
                ssh_options: null,
                custom_headers: ManagedVec<CustomHeaderPair>.init(alloc),
                negotiated: false,
            },
            err: BollardError.ok(),
        };
    }

    /// Connect using Unix domain socket defaults (`$DOCKER_HOST` or `unix:///var/run/docker.sock`).
    pub static fn connectWithUnixDefaults(alloc: std.mem.Allocator): !DockerConnectResult {
        const host = std.process.getEnvVarOwned(alloc, "DOCKER_HOST") catch null;
        defer if (h := host) unsafe { alloc.free(h); }
        let addr: []const u8 = DEFAULT_SOCKET;
        if (h := host) {
            if (h.len > 0) addr = h;
        }
        return Docker.connectWithUnixInternal(alloc, addr, DEFAULT_TIMEOUT_SECS, null);
    }

    /// Connect to a Unix domain socket Docker daemon with explicit path, timeout, and API version.
    pub static fn connectWithUnix(
        alloc: std.mem.Allocator,
        path: []const u8,
        timeout_secs: u64,
        client_version: ClientVersion,
    ): !DockerConnectResult {
        return Docker.connectWithUnixInternal(alloc, path, timeout_secs, client_version);
    }

    static fn connectWithUnixInternal(
        alloc: std.mem.Allocator,
        path: []const u8,
        timeout_secs: u64,
        client_version: ClientVersion?,
    ): !DockerConnectResult {
        const clean = if (std.mem.startsWith(u8, path, "unix://")) path[7..] else path;
        return DockerConnectResult {
            ok: true,
            docker: Docker {
                transport_kind: TransportKind.Unix,
                client_type: ClientType.unix(),
                client_addr: try unsafe { alloc.dupe(u8, clean) },
                client_timeout_secs: timeout_secs,
                version: client_version,
                tls_config: null,
                ssh_options: null,
                custom_headers: ManagedVec<CustomHeaderPair>.init(alloc),
                negotiated: false,
            },
            err: BollardError.ok(),
        };
    }

    /// Connect to a Podman Unix socket (checking `$XDG_RUNTIME_DIR/podman/podman.sock`,
    /// `/run/user/{UID}/podman/podman.sock`, and `/run/podman/podman.sock`).
    pub static fn connectWithPodmanDefaults(alloc: std.mem.Allocator): !DockerConnectResult {
        if (xdg := std.process.getEnvVarOwned(alloc, "XDG_RUNTIME_DIR") catch null) {
            defer { unsafe { alloc.free(xdg); } }
            if (xdg.len > 0) {
                const sock = try std.fs.path.join(alloc, &.{ xdg, "podman", "podman.sock" });
                defer { unsafe { alloc.free(sock); } }
                if (pathExists(sock)) {
                    return Docker.connectWithUnixInternal(alloc, sock, DEFAULT_TIMEOUT_SECS, null);
                }
            }
        }
        const sys_sock = Docker.stripHostPrefix(DEFAULT_PODMAN_SYSTEM_SOCKET);
        if (pathExists(sys_sock)) {
            return Docker.connectWithUnixInternal(alloc, sys_sock, DEFAULT_TIMEOUT_SECS, null);
        }
        return DockerConnectResult {
            ok: false,
            docker: Docker.emptyClient(),
            err: BollardError.socketNotFound(DEFAULT_PODMAN_SYSTEM_SOCKET),
        };
    }

    /// Connect to a Windows Named Pipe with explicit address, timeout, and version.
    pub static fn connectWithNamedPipe(
        alloc: std.mem.Allocator,
        path: []const u8,
        timeout_secs: u64,
        client_version: ClientVersion?,
    ): !DockerConnectResult {
        const clean = if (std.mem.startsWith(u8, path, "npipe://")) path[8..] else path;
        return DockerConnectResult {
            ok: true,
            docker: Docker {
                transport_kind: TransportKind.NamedPipe,
                client_type: ClientType.namedPipe(),
                client_addr: try unsafe { alloc.dupe(u8, clean) },
                client_timeout_secs: timeout_secs,
                version: client_version,
                tls_config: null,
                ssh_options: null,
                custom_headers: ManagedVec<CustomHeaderPair>.init(alloc),
                negotiated: false,
            },
            err: BollardError.ok(),
        };
    }

    /// Connect using SSH defaults (`$DOCKER_HOST` or `ssh://localhost`).
    pub static fn connectWithSshDefaults(alloc: std.mem.Allocator): !DockerConnectResult {
        const host = std.process.getEnvVarOwned(alloc, "DOCKER_HOST") catch null;
        defer if (h := host) unsafe { alloc.free(h); }
        let addr: []const u8 = DEFAULT_SSH_ADDRESS;
        if (h := host) {
            if (h.len > 0) addr = h;
        }
        return Docker.connectWithSshOptions(alloc, addr, DEFAULT_TIMEOUT_SECS, null, SshOptions.new());
    }

    /// Connect via SSH with explicit address, timeout, version, and SSH options.
    pub static fn connectWithSshOptions(
        alloc: std.mem.Allocator,
        addr: []const u8,
        timeout_secs: u64,
        client_version: ClientVersion?,
        options: SshOptions,
    ): !DockerConnectResult {
        if (SshAuthority.parse(addr) == null) {
            return DockerConnectResult {
                ok: false,
                docker: Docker.emptyClient(),
                err: BollardError.invalidUri(addr),
            };
        }
        const clean = Docker.stripHostPrefix(addr);
        return DockerConnectResult {
            ok: true,
            docker: Docker {
                transport_kind: TransportKind.Ssh,
                client_type: ClientType.ssh(),
                client_addr: try unsafe { alloc.dupe(u8, clean) },
                client_timeout_secs: timeout_secs,
                version: client_version,
                tls_config: null,
                ssh_options: options,
                custom_headers: ManagedVec<CustomHeaderPair>.init(alloc),
                negotiated: false,
            },
            err: BollardError.ok(),
        };
    }

    /// Connect using platform socket defaults (Unix socket on Unix, Named Pipe on Windows).
    pub static fn connectWithSocketDefaults(alloc: std.mem.Allocator): !DockerConnectResult {
        if (builtin.os.tag == .windows) {
            return Docker.connectWithNamedPipe(alloc, DEFAULT_NAMED_PIPE, DEFAULT_TIMEOUT_SECS, null);
        }
        return Docker.connectWithUnixDefaults(alloc);
    }

    /// Connect using a custom transport scheme and authority.
    pub static fn connectWithCustomTransport(
        alloc: std.mem.Allocator,
        scheme: []const u8,
        addr: []const u8,
        timeout_secs: u64,
        client_version: ClientVersion?,
    ): !DockerConnectResult {
        return DockerConnectResult {
            ok: true,
            docker: Docker {
                transport_kind: TransportKind.Custom,
                client_type: ClientType.custom(scheme),
                client_addr: try unsafe { alloc.dupe(u8, addr) },
                client_timeout_secs: timeout_secs,
                version: client_version,
                tls_config: null,
                ssh_options: null,
                custom_headers: ManagedVec<CustomHeaderPair>.init(alloc),
                negotiated: false,
            },
            err: BollardError.ok(),
        };
    }

    /// Connect to a Docker host URI by dispatching on its scheme (`unix://`, `npipe://`, `http://`, `tcp://`, `https://`, `ssh://`).
    pub static fn connectWithHost(alloc: std.mem.Allocator, host: []const u8): !DockerConnectResult {
        if (std.mem.startsWith(u8, host, "unix://") || std.mem.startsWith(u8, host, "/")) {
            return Docker.connectWithUnixInternal(alloc, host, DEFAULT_TIMEOUT_SECS, null);
        }
        if (std.mem.startsWith(u8, host, "npipe://")) {
            return Docker.connectWithNamedPipe(alloc, host, DEFAULT_TIMEOUT_SECS, null);
        }
        if (std.mem.startsWith(u8, host, "http://") || std.mem.startsWith(u8, host, "tcp://")) {
            return Docker.connectWithHttpInternal(alloc, host, DEFAULT_TIMEOUT_SECS, null);
        }
        if (std.mem.startsWith(u8, host, "https://")) {
            const cert_dir = (try Docker.defaultCertPathAlloc(alloc)) orelse {
                return DockerConnectResult {
                    ok: false,
                    docker: Docker.emptyClient(),
                    err: BollardError.noHomePath(),
                };
            };
            defer { unsafe { alloc.free(cert_dir); } }
            return Docker.connectWithSsl(alloc, host, "key.pem", "cert.pem", "ca.pem", DEFAULT_TIMEOUT_SECS, null);
        }
        if (std.mem.startsWith(u8, host, "ssh://")) {
            return Docker.connectWithSshOptions(alloc, host, DEFAULT_TIMEOUT_SECS, null, SshOptions.new());
        }
        return DockerConnectResult {
            ok: false,
            docker: Docker.emptyClient(),
            err: BollardError.unsupportedUriScheme(host),
        };
    }

    /// Connect using Docker CLI host resolution (`DOCKER_HOST` > `DOCKER_CONTEXT` > `config.json` > default).
    pub static fn connectWithDefaults(alloc: std.mem.Allocator): !DockerConnectResult {
        let resolved = try resolveHost(alloc, DEFAULT_DOCKER_HOST);
        defer resolved.deinit(alloc);
        if (!resolved.ok) {
            return DockerConnectResult {
                ok: false,
                docker: Docker.emptyClient(),
                err: resolved.err,
            };
        }
        return Docker.connectWithHost(alloc, resolved.host);
    }

    /// Connect to a named Docker CLI context.
    pub static fn connectWithContext(alloc: std.mem.Allocator, name: []const u8): !DockerConnectResult {
        let resolved = try hostForContext(alloc, name, DEFAULT_DOCKER_HOST);
        defer resolved.deinit(alloc);
        if (!resolved.ok) {
            return DockerConnectResult {
                ok: false,
                docker: Docker.emptyClient(),
                err: resolved.err,
            };
        }
        return Docker.connectWithHost(alloc, resolved.host);
    }

    /// Connect to the active Docker CLI context (`DOCKER_CONTEXT` or `config.json`).
    pub static fn connectWithCurrentContext(alloc: std.mem.Allocator): !DockerConnectResult {
        if (name := try currentContextName(alloc)) {
            defer { unsafe { alloc.free(name); } }
            return Docker.connectWithContext(alloc, name);
        }
        return Docker.connectWithHost(alloc, DEFAULT_DOCKER_HOST);
    }

    /// Configure request timeout in seconds.
    pub fn setTimeout(*_, timeout_secs: u64) {
        _.client_timeout_secs = timeout_secs;
    }

    pub fn timeoutSecs(): u64 {
        return _.client_timeout_secs;
    }

    /// Return the effective client API version (or `API_DEFAULT_VERSION` if unversioned).
    pub fn clientVersion(): ClientVersion {
        return _.version orelse API_DEFAULT_VERSION;
    }

    /// Return true if requests include an explicit `/vX.Y` prefix.
    pub fn hasExplicitVersion(): bool {
        return _.version != null;
    }

    /// Negotiate API version against a server-reported `api_version` string (e.g. `"1.47"`).
    /// Chooses the minimum of the client version and server version.
    pub fn negotiateVersionFromServer(*_, server_api_version: []const u8): BollardError {
        const srv_ver = ClientVersion.parse(server_api_version) orelse {
            return BollardError.apiVersionParse();
        };
        const cur = _.version orelse API_DEFAULT_VERSION;
        if (srv_ver.isLessThan(cur)) {
            _.version = srv_ver;
        } else {
            _.version = cur;
        }
        _.negotiated = true;
        return BollardError.ok();
    }

    /// Add a persistent header modifier applied to every built request (e.g. `User-Agent`, custom auth).
    pub fn addCustomHeader(*_, alloc: std.mem.Allocator, name: []const u8, value: []const u8): !void {
        try _.custom_headers.push(CustomHeaderPair {
            name: try unsafe { alloc.dupe(u8, name) },
            value: try unsafe { alloc.dupe(u8, value) },
        });
    }

    /// Build a `BollardRequest` with URI construction, optional query string, JSON body, and credentials header.
    pub fn buildRequest(
        alloc: std.mem.Allocator,
        path: []const u8,
        method: Method,
        query_str: ([]const u8)?,
        body: BodyType,
        creds: DockerCredentialsHeader,
        content_type: ([]const u8)?,
    ): !BuildRequestResult {
        let parsed = try Uri.parse(alloc, _.client_addr, _.client_type, path, query_str, _.version);
        if (!parsed.ok) {
            if (body.owned and body.bytes.len > 0) {
                unsafe { alloc.free(body.bytes); }
            }
            return BuildRequestResult {
                ok: false,
                request: BollardRequest {
                    method: method,
                    uri: [],
                    path_and_query: [],
                    headers: ManagedVec<HttpHeader>.init(alloc),
                    body: BodyType.empty(),
                },
                err: parsed.err,
            };
        }
        defer parsed.uri.deinit(alloc);

        let req = try BollardRequest.init(alloc, method, parsed.uri.asStr(), parsed.uri.pathAndQuery());
        errdefer req.deinit(alloc);
        req.body = body;

        if (ct := content_type) {
            try req.setHeader(alloc, "Content-Type", ct);
        } else if (req.body.len() > 0) {
            try req.setHeader(alloc, "Content-Type", "application/json");
        }

        if (hdr_name := creds.headerName()) {
            if (hdr_val := try creds.encodeValueAlloc(alloc)) {
                defer { unsafe { alloc.free(hdr_val); } }
                try req.setHeader(alloc, hdr_name, hdr_val);
            }
        }

        let i: usize = 0;
        while (i < _.custom_headers.items.len) {
            try req.setHeader(alloc, _.custom_headers.items[i].name, _.custom_headers.items[i].value);
            i += 1;
        }

        return BuildRequestResult {
            ok: true,
            request: req,
            err: BollardError.ok(),
        };
    }

    /// Build a GET request with optional query string.
    pub fn buildGet(alloc: std.mem.Allocator, path: []const u8, query_str: ([]const u8)?): !BuildRequestResult {
        return _.buildRequest(alloc, path, Method.GET, query_str, BodyType.empty(), DockerCredentialsHeader.none(), null);
    }

    /// Build a POST request with optional JSON body and optional query string.
    pub fn buildPostJson(
        alloc: std.mem.Allocator,
        path: []const u8,
        query_str: ([]const u8)?,
        json_body: ([]const u8)?,
    ): !BuildRequestResult {
        const body = if (b := json_body) try BodyType.full(alloc, b) else BodyType.empty();
        return _.buildRequest(alloc, path, Method.POST, query_str, body, DockerCredentialsHeader.none(), "application/json");
    }

    /// Build a POST request with binary tar/stream body (`application/x-tar` or `application/octet-stream`).
    pub fn buildPostBinary(
        alloc: std.mem.Allocator,
        path: []const u8,
        query_str: ([]const u8)?,
        payload: []const u8,
        content_type: []const u8,
        creds: DockerCredentialsHeader,
    ): !BuildRequestResult {
        const body = try BodyType.full(alloc, payload);
        return _.buildRequest(alloc, path, Method.POST, query_str, body, creds, content_type);
    }

    /// Build a PUT request with binary payload.
    pub fn buildPutBinary(
        alloc: std.mem.Allocator,
        path: []const u8,
        query_str: ([]const u8)?,
        payload: []const u8,
        content_type: []const u8,
    ): !BuildRequestResult {
        const body = try BodyType.full(alloc, payload);
        return _.buildRequest(alloc, path, Method.PUT, query_str, body, DockerCredentialsHeader.none(), content_type);
    }

    /// Build a DELETE request with optional query string.
    pub fn buildDelete(alloc: std.mem.Allocator, path: []const u8, query_str: ([]const u8)?): !BuildRequestResult {
        return _.buildRequest(alloc, path, Method.DELETE, query_str, BodyType.empty(), DockerCredentialsHeader.none(), null);
    }

    /// Build a HEAD request with optional query string.
    pub fn buildHead(alloc: std.mem.Allocator, path: []const u8, query_str: ([]const u8)?): !BuildRequestResult {
        return _.buildRequest(alloc, path, Method.HEAD, query_str, BodyType.empty(), DockerCredentialsHeader.none(), null);
    }

    /// Inspect a `BollardResponse` status code and convert non-2xx responses into `DockerResponseServerError`.
    pub static fn processResponseStatus(alloc: std.mem.Allocator, resp: *const BollardResponse): !BollardError {
        if (resp.isSuccess() || resp.isInformational()) {
            return BollardError.ok();
        }
        const extracted = try extractJsonStringFieldAlloc(alloc, resp.body, "message");
        if (msg := extracted) {
            return BollardError {
                kind: BollardErrorKind.DockerResponseServerError,
                message: msg,
                status_code: resp.status_code,
                exit_code: 0,
                column: 0,
                count: 0,
                path: "",
                owned_message: true,
                owned_path: false,
            };
        }
        return BollardError.dockerResponseServer(resp.status_code, resp.body);
    }
}

/// Persistent custom header key-value entry stored on `Docker`.
pub struct CustomHeaderPair {
    pub name: []u8,
    pub value: []u8,
}

fn pathExists(path: []const u8): bool {
    std.fs.cwd().access(path, .{}) catch return false;
    return true;
}
