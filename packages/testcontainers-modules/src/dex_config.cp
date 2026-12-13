// Dex OIDC provider YAML configuration model and renderer (src/dex/config.rs & mod.rs).

const std = @import("std");
import {
    ContainerPort, WaitFor, ContainerRequest, CopyToContainer,
} from "../../testcontainers/src/index.cp";
import { DEX_IMAGE, DEX_TAG, DEX_HTTP_PORT, DEX_GRPC_PORT } from "./graph_identity.cp";

pub enum DexStorageKind: u8 {
    Memory,
    Sqlite3,
    Postgres,

    pub fn asStr(): []const u8 {
        return switch (_) {
            .Memory => "memory",
            .Sqlite3 => "sqlite3",
            .Postgres => "postgres",
        };
    }
}

pub struct DexStaticClient {
    id: []u8 = [],
    secret: []u8 = [],
    name: []u8 = [],
    redirect_uri: []u8 = [],

    pub static fn init(alloc: std.mem.Allocator, id: []const u8, secret: []const u8, name: []const u8, redirect_uri: []const u8): DexStaticClient! {
        let c = DexStaticClient{};
        errdefer c.deinit(alloc);
        c.id = alloc.dupe(u8, id)?;
        c.secret = alloc.dupe(u8, secret)?;
        c.name = alloc.dupe(u8, name)?;
        c.redirect_uri = alloc.dupe(u8, redirect_uri)?;
        return c;
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.id.len > 0) alloc.free(_.id);
        if (_.secret.len > 0) alloc.free(_.secret);
        if (_.name.len > 0) alloc.free(_.name);
        if (_.redirect_uri.len > 0) alloc.free(_.redirect_uri);
    }
}

pub struct DexStaticPassword {
    email: []u8 = [],
    bcrypt_hash: []u8 = [],
    username: []u8 = [],
    user_id: []u8 = [],

    pub static fn init(alloc: std.mem.Allocator, email: []const u8, hash: []const u8, username: []const u8, user_id: []const u8): DexStaticPassword! {
        let p = DexStaticPassword{};
        errdefer p.deinit(alloc);
        p.email = alloc.dupe(u8, email)?;
        p.bcrypt_hash = alloc.dupe(u8, hash)?;
        p.username = alloc.dupe(u8, username)?;
        p.user_id = alloc.dupe(u8, user_id)?;
        return p;
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.email.len > 0) alloc.free(_.email);
        if (_.bcrypt_hash.len > 0) alloc.free(_.bcrypt_hash);
        if (_.username.len > 0) alloc.free(_.username);
        if (_.user_id.len > 0) alloc.free(_.user_id);
    }
}

/// Complete Dex OIDC configuration YAML generator (mirrors `dex::Config` in src/dex/config.rs).
pub struct DexConfig {
    issuer: []const u8 = "http://127.0.0.1:5556/dex",
    storage: DexStorageKind = .Memory,
    sqlite_file: []const u8 = "/tmp/dex.db",
    web_http: []const u8 = "0.0.0.0:5556",
    grpc_addr: []const u8 = "0.0.0.0:5557",
    enable_password_db: bool = true,
    clients: std.ArrayList(DexStaticClient) = std.ArrayList(DexStaticClient).empty,
    passwords: std.ArrayList(DexStaticPassword) = std.ArrayList(DexStaticPassword).empty,

    pub static fn init(): DexConfig { return DexConfig{}; }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        for (*c of _.clients.items) c.deinit(alloc);
        _.clients.deinit(alloc);
        for (*p of _.passwords.items) p.deinit(alloc);
        _.passwords.deinit(alloc);
    }

    pub fn withIssuer(*_, issuer: []const u8): *DexConfig { _.issuer = issuer; return _; }
    pub fn withStorage(*_, st: DexStorageKind): *DexConfig { _.storage = st; return _; }

    pub fn addStaticClient(*_, alloc: std.mem.Allocator, id: []const u8, secret: []const u8, name: []const u8, redirect_uri: []const u8): !void {
        _.clients.append(alloc, DexStaticClient.init(alloc, id, secret, name, redirect_uri)?)?;
    }

    pub fn addStaticPassword(*_, alloc: std.mem.Allocator, email: []const u8, hash: []const u8, username: []const u8, user_id: []const u8): !void {
        _.passwords.append(alloc, DexStaticPassword.init(alloc, email, hash, username, user_id)?)?;
    }

    pub fn renderYaml(alloc: std.mem.Allocator): ([]u8)! {
        let out: std.ArrayList(u8) = std.ArrayList(u8).empty;
        errdefer out.deinit(alloc);

        const head = std.fmt.allocPrint(
            alloc,
            "issuer: {s}\nstorage:\n  type: {s}\nweb:\n  http: {s}\ngrpc:\n  addr: {s}\nenablePasswordDB: {s}\n",
            .{
                _.issuer,
                _.storage.asStr(),
                _.web_http,
                _.grpc_addr,
                if (_.enable_password_db) "true" else "false",
            },
        )?;
        defer alloc.free(head);
        out.appendSlice(alloc, head)?;

        if (_.clients.items.len > 0) {
            out.appendSlice(alloc, "staticClients:\n")?;
            for (c of _.clients.items) {
                const block = std.fmt.allocPrint(
                    alloc,
                    "  - id: {s}\n    secret: {s}\n    name: {s}\n    redirectURIs:\n      - {s}\n",
                    .{ c.id, c.secret, c.name, c.redirect_uri },
                )?;
                defer alloc.free(block);
                out.appendSlice(alloc, block)?;
            }
        }
        if (_.passwords.items.len > 0) {
            out.appendSlice(alloc, "staticPasswords:\n")?;
            for (p of _.passwords.items) {
                const block = std.fmt.allocPrint(
                    alloc,
                    "  - email: {s}\n    hash: \"{s}\"\n    username: {s}\n    userID: {s}\n",
                    .{ p.email, p.bcrypt_hash, p.username, p.user_id },
                )?;
                defer alloc.free(block);
                out.appendSlice(alloc, block)?;
            }
        }
        return out.toOwnedSlice(alloc);
    }

    pub fn toRequest(alloc: std.mem.Allocator, tag: []const u8): ContainerRequest! {
        let req = ContainerRequest.init(alloc, DEX_IMAGE, if (tag.len > 0) tag else DEX_TAG)?;
        errdefer req.deinit(alloc);
        req.addExposedPort(alloc, ContainerPort.tcp(DEX_HTTP_PORT))?;
        req.addExposedPort(alloc, ContainerPort.tcp(DEX_GRPC_PORT))?;
        const yaml = _.renderYaml(alloc)?;
        defer alloc.free(yaml);
        req.addCopyTo(alloc, CopyToContainer.fromData(alloc, yaml, "/etc/dex/config.yaml")?)?;
        req.addCmdArg(alloc, "dex")?;
        req.addCmdArg(alloc, "serve")?;
        req.addCmdArg(alloc, "/etc/dex/config.yaml")?;
        req.addWaitFor(alloc, WaitFor.messageOnStderr(alloc, "listening (http)")?)?;
        return req;
    }
}
