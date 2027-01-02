// OCI image name parser, Docker registry authentication, and X-Registry-Auth encoder.

const std = @import("std");
import { strEq, startsWith } from "cap:ascii";
import { OwnedBytes, ManagedVec } from "cap:col";
import { TcErr } from "./error.cp";

fn dupeBytes(alloc: std.mem.Allocator, s: []const u8): ([]u8)! {
    let b = OwnedBytes.fromSlice(alloc, s)?;
    return b.toOwnedSlice();
}

fn freeBytes(alloc: std.mem.Allocator, s: []u8) {
    if (s.len == 0) return;
    let b = OwnedBytes{ alloc: alloc, buf: s, len: s.len, items: s };
    b.deinit();
}

pub const DEFAULT_REGISTRY: []const u8 = "docker.io";
pub const DEFAULT_NAMESPACE: []const u8 = "library";
pub const DEFAULT_TAG: []const u8 = "latest";

/// Canonical OCI / Docker image reference decomposed into registry, repository,
/// tag, and optional digest (`registry/namespace/name:tag@sha256:...`).
pub struct ParsedOciImage {
    registry: []u8 = [],
    repository: []u8 = [],
    tag: []u8 = [],
    digest: ([]u8)? = null,

    /// Parse any Docker/OCI image reference into its normalized components.
    /// Examples:
    /// - `"postgres"` -> `docker.io/library/postgres:latest`
    /// - `"postgres:16-alpine"` -> `docker.io/library/postgres:16-alpine`
    /// - `"ghcr.io/org/app:v1.2"` -> `ghcr.io/org/app:v1.2`
    /// - `"localhost:5000/myimg@sha256:abc"` -> `localhost:5000/myimg@sha256:abc`
    pub static fn parse(alloc: std.mem.Allocator, raw: []const u8): ParsedOciImage! {
        if (raw.len == 0) return TcErr.InvalidImageReference;

        // 1. Split digest (@sha256:...)
        let rest = raw;
        let digest_part: ([]const u8)? = null;
        if (at := std.mem.indexOfScalar(u8, raw, '@')) {
            digest_part = raw[at + 1 ..];
            rest = raw[0..at];
            if (rest.len == 0) return TcErr.InvalidImageReference;
        }

        // 2. Split tag (last ':' after last '/')
        let tag_slice: []const u8 = DEFAULT_TAG;
        let name_part = rest;
        const last_slash = std.mem.lastIndexOfScalar(u8, rest, '/');
        if (colon := std.mem.lastIndexOfScalar(u8, rest, ':')) {
            let after_slash = true;
            if (ls := last_slash) { after_slash = colon > ls; }
            if (after_slash) {
                tag_slice = rest[colon + 1 ..];
                name_part = rest[0..colon];
                if (name_part.len == 0 || tag_slice.len == 0) return TcErr.InvalidImageReference;
            }
        }

        // 3. Split registry domain vs repository path
        let registry_slice: []const u8 = DEFAULT_REGISTRY;
        let repo_slice: []const u8 = name_part;
        if (first_slash := std.mem.indexOfScalar(u8, name_part, '/')) {
            const first_seg = name_part[0..first_slash];
            const is_domain = std.mem.indexOfScalar(u8, first_seg, '.') != null ||
                std.mem.indexOfScalar(u8, first_seg, ':') != null ||
                strEq(first_seg, "localhost");
            if (is_domain) {
                registry_slice = first_seg;
                repo_slice = name_part[first_slash + 1 ..];
                if (repo_slice.len == 0) return TcErr.InvalidImageReference;
            }
        }

        // Normalize official Docker Hub single-segment images to `library/<name>`
        let repo_owned: []u8 = [];
        if (strEq(registry_slice, DEFAULT_REGISTRY) && std.mem.indexOfScalar(u8, repo_slice, '/') == null) {
            repo_owned = std.fmt.allocPrint(alloc, "{s}/{s}", .{ DEFAULT_NAMESPACE, repo_slice })?;
        } else {
            repo_owned = dupeBytes(alloc, repo_slice)?;
        }
        errdefer freeBytes(alloc, repo_owned);

        const reg_owned = dupeBytes(alloc, registry_slice)?;
        errdefer freeBytes(alloc, reg_owned);
        const tag_owned = dupeBytes(alloc, tag_slice)?;
        errdefer freeBytes(alloc, tag_owned);
        let dig_owned: ([]u8)? = null;
        if (d := digest_part) dig_owned = dupeBytes(alloc, d)?;

        return ParsedOciImage{
            registry: reg_owned,
            repository: repo_owned,
            tag: tag_owned,
            digest: dig_owned,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.registry.len > 0) freeBytes(alloc, _.registry);
        if (_.repository.len > 0) freeBytes(alloc, _.repository);
        if (_.tag.len > 0) freeBytes(alloc, _.tag);
        if (d := _.digest) freeBytes(alloc, d);
    }

    pub fn isDockerHub(): bool {
        return strEq(_.registry, DEFAULT_REGISTRY) || strEq(_.registry, "index.docker.io");
    }

    pub fn formatCanonical(alloc: std.mem.Allocator): ([]u8)! {
        if (d := _.digest) {
            return std.fmt.allocPrint(alloc, "{s}/{s}@{s}", .{ _.registry, _.repository, d });
        }
        return std.fmt.allocPrint(alloc, "{s}/{s}:{s}", .{ _.registry, _.repository, _.tag });
    }
}

/// Credentials for authenticating against a container registry.
pub struct RegistryCredential {
    server_address: []u8 = [],
    username: []u8 = [],
    password: []u8 = [],
    identity_token: ([]u8)? = null,

    pub static fn init(alloc: std.mem.Allocator, server: []const u8, user: []const u8, pass: []const u8): RegistryCredential! {
        const s = dupeBytes(alloc, server)?;
        errdefer freeBytes(alloc, s);
        const u = dupeBytes(alloc, user)?;
        errdefer freeBytes(alloc, u);
        return RegistryCredential{
            server_address: s,
            username: u,
            password: dupeBytes(alloc, pass)?,
        };
    }

    pub static fn fromBasicAuthBase64(alloc: std.mem.Allocator, server: []const u8, b64_auth: []const u8): RegistryCredential! {
        const dec_len = std.base64.standard.Decoder.calcSizeForSlice(b64_auth) catch return TcErr.InvalidConfig;
        let buf = OwnedBytes.init(alloc);
        defer buf.deinit();
        buf.reserve(dec_len)?;
        const dst = buf.buf[0..dec_len];
        std.base64.standard.Decoder.decode(dst, b64_auth) catch return TcErr.InvalidConfig;
        const colon = std.mem.indexOfScalar(u8, dst, ':') orelse return TcErr.InvalidConfig;
        return RegistryCredential.init(alloc, server, dst[0..colon], dst[colon + 1 ..]);
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.server_address.len > 0) freeBytes(alloc, _.server_address);
        if (_.username.len > 0) freeBytes(alloc, _.username);
        if (_.password.len > 0) freeBytes(alloc, _.password);
        if (tok := _.identity_token) freeBytes(alloc, tok);
    }

    /// Encode this credential as the Base64-encoded JSON value required for Docker's
    /// `X-Registry-Auth` HTTP header.
    pub fn encodeXRegistryAuthHeader(alloc: std.mem.Allocator): ([]u8)! {
        let json: []u8 = [];
        if (tok := _.identity_token) {
            json = std.fmt.allocPrint(alloc, "{{\"identitytoken\":\"{s}\",\"serveraddress\":\"{s}\"}}", .{
                tok, _.server_address,
            })?;
        } else {
            json = std.fmt.allocPrint(alloc, "{{\"username\":\"{s}\",\"password\":\"{s}\",\"serveraddress\":\"{s}\"}}", .{
                _.username, _.password, _.server_address,
            })?;
        }
        defer freeBytes(alloc, json);
        const enc_len = std.base64.standard.Encoder.calcSize(json.len);
        let out = OwnedBytes.init(alloc);
        errdefer out.deinit();
        out.reserve(enc_len)?;
        * = std.base64.standard.Encoder.encode(out.buf[0..enc_len], json);
        out.len = enc_len;
        out.items = out.buf[0..enc_len];
        return out.toOwnedSlice();
    }
}

/// Registry credential store mirroring `~/.docker/config.json` auth lookup.
pub struct RegistryAuthStore {
    entries: ManagedVec<RegistryCredential> = ManagedVec<RegistryCredential>.init(std.heap.page_allocator),
    creds_store: ([]u8)? = null,

    pub static fn init(): RegistryAuthStore { return RegistryAuthStore{}; }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        for (*e of _.entries.items) e.deinit(alloc);
        _.entries.deinit();
        if (cs := _.creds_store) freeBytes(alloc, cs);
    }

    pub fn addCredential(*_, alloc: std.mem.Allocator, cred: RegistryCredential): !void {
        if (_.entries.buf.len == 0) _.entries.alloc = alloc;
        _.entries.push(cred)?;
    }

    pub fn setCredsStore(*_, alloc: std.mem.Allocator, store: []const u8): !void {
        if (old := _.creds_store) freeBytes(alloc, old);
        _.creds_store = dupeBytes(alloc, store)?;
    }

    /// Resolve matching credentials for a registry hostname (normalizing Docker Hub aliases).
    pub fn lookup(registry: []const u8): RegistryCredential? {
        for (e of _.entries.items) {
            if (strEq(e.server_address, registry)) return e;
            if ((strEq(registry, "docker.io") || strEq(registry, "index.docker.io")) &&
                (strEq(e.server_address, "https://index.docker.io/v1/") || strEq(e.server_address, "docker.io")))
            {
                return e;
            }
        }
        return null;
    }

    pub fn count(): usize {
        return _.entries.items.len;
    }
}
