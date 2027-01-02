// Dex OIDC provider YAML configuration model and renderer (src/dex/config.rs & mod.rs).

const std = @import("std");
import { OwnedBytes, ManagedVec } from "cap:col";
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
    id: OwnedBytes = OwnedBytes.init(std.heap.page_allocator),
    secret: OwnedBytes = OwnedBytes.init(std.heap.page_allocator),
    name: OwnedBytes = OwnedBytes.init(std.heap.page_allocator),
    redirect_uri: OwnedBytes = OwnedBytes.init(std.heap.page_allocator),

    pub static fn init(alloc: std.mem.Allocator, id: []const u8, secret: []const u8, name: []const u8, redirect_uri: []const u8): DexStaticClient! {
        let c = DexStaticClient{};
        errdefer c.deinit(alloc);
        c.id = OwnedBytes.fromSlice(alloc, id)?;
        c.secret = OwnedBytes.fromSlice(alloc, secret)?;
        c.name = OwnedBytes.fromSlice(alloc, name)?;
        c.redirect_uri = OwnedBytes.fromSlice(alloc, redirect_uri)?;
        return c;
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        * = alloc;
        _.id.deinit();
        _.secret.deinit();
        _.name.deinit();
        _.redirect_uri.deinit();
    }
}

pub struct DexStaticPassword {
    email: OwnedBytes = OwnedBytes.init(std.heap.page_allocator),
    bcrypt_hash: OwnedBytes = OwnedBytes.init(std.heap.page_allocator),
    username: OwnedBytes = OwnedBytes.init(std.heap.page_allocator),
    user_id: OwnedBytes = OwnedBytes.init(std.heap.page_allocator),

    pub static fn init(alloc: std.mem.Allocator, email: []const u8, hash: []const u8, username: []const u8, user_id: []const u8): DexStaticPassword! {
        let p = DexStaticPassword{};
        errdefer p.deinit(alloc);
        p.email = OwnedBytes.fromSlice(alloc, email)?;
        p.bcrypt_hash = OwnedBytes.fromSlice(alloc, hash)?;
        p.username = OwnedBytes.fromSlice(alloc, username)?;
        p.user_id = OwnedBytes.fromSlice(alloc, user_id)?;
        return p;
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        * = alloc;
        _.email.deinit();
        _.bcrypt_hash.deinit();
        _.username.deinit();
        _.user_id.deinit();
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
    clients: ManagedVec<DexStaticClient> = ManagedVec<DexStaticClient>.init(std.heap.page_allocator),
    passwords: ManagedVec<DexStaticPassword> = ManagedVec<DexStaticPassword>.init(std.heap.page_allocator),

    pub static fn init(): DexConfig { return DexConfig{}; }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        for (*c of _.clients.items) c.deinit(alloc);
        _.clients.deinit();
        for (*p of _.passwords.items) p.deinit(alloc);
        _.passwords.deinit();
    }

    pub fn withIssuer(*_, issuer: []const u8): *DexConfig { _.issuer = issuer; return _; }
    pub fn withStorage(*_, st: DexStorageKind): *DexConfig { _.storage = st; return _; }

    pub fn addStaticClient(*_, alloc: std.mem.Allocator, id: []const u8, secret: []const u8, name: []const u8, redirect_uri: []const u8): !void {
        if (_.clients.buf.len == 0) _.clients.alloc = alloc;
        _.clients.push(DexStaticClient.init(alloc, id, secret, name, redirect_uri)?)?;
    }

    pub fn addStaticPassword(*_, alloc: std.mem.Allocator, email: []const u8, hash: []const u8, username: []const u8, user_id: []const u8): !void {
        if (_.passwords.buf.len == 0) _.passwords.alloc = alloc;
        _.passwords.push(DexStaticPassword.init(alloc, email, hash, username, user_id)?)?;
    }

    fn renderYamlBuf(alloc: std.mem.Allocator): OwnedBytes! {
        let out = OwnedBytes.init(alloc);

        out.appendFmt(
            "issuer: {s}\nstorage:\n  type: {s}\nweb:\n  http: {s}\ngrpc:\n  addr: {s}\nenablePasswordDB: {s}\n",
            .{
                _.issuer,
                _.storage.asStr(),
                _.web_http,
                _.grpc_addr,
                if (_.enable_password_db) "true" else "false",
            },
        )?;

        if (_.clients.items.len > 0) {
            out.appendSlice("staticClients:\n")?;
            for (i of 0.._.clients.items.len) {
                const c = &_.clients.items[i];
                out.appendFmt(
                    "  - id: {s}\n    secret: {s}\n    name: {s}\n    redirectURIs:\n      - {s}\n",
                    .{ c.id.asSlice(), c.secret.asSlice(), c.name.asSlice(), c.redirect_uri.asSlice() },
                )?;
            }
        }
        if (_.passwords.items.len > 0) {
            out.appendSlice("staticPasswords:\n")?;
            for (i of 0.._.passwords.items.len) {
                const p = &_.passwords.items[i];
                out.appendFmt(
                    "  - email: {s}\n    hash: \"{s}\"\n    username: {s}\n    userID: {s}\n",
                    .{ p.email.asSlice(), p.bcrypt_hash.asSlice(), p.username.asSlice(), p.user_id.asSlice() },
                )?;
            }
        }
        return out;
    }

    pub fn renderYaml(alloc: std.mem.Allocator): ([]u8)! {
        let out = _.renderYamlBuf(alloc)?;
        return out.toOwnedSlice();
    }

    pub fn toRequest(alloc: std.mem.Allocator, tag: []const u8): ContainerRequest! {
        let req = ContainerRequest.init(alloc, DEX_IMAGE, if (tag.len > 0) tag else DEX_TAG)?;
        errdefer req.deinit(alloc);
        req.addExposedPort(alloc, ContainerPort.tcp(DEX_HTTP_PORT))?;
        req.addExposedPort(alloc, ContainerPort.tcp(DEX_GRPC_PORT))?;
        let yaml = _.renderYamlBuf(alloc)?;
        req.addCopyTo(alloc, CopyToContainer.fromData(alloc, yaml.asSlice(), "/etc/dex/config.yaml")?)?;
        req.addCmdArg(alloc, "dex")?;
        req.addCmdArg(alloc, "serve")?;
        req.addCmdArg(alloc, "/etc/dex/config.yaml")?;
        req.addWaitFor(alloc, WaitFor.messageOnStderr(alloc, "listening (http)")?)?;
        return req;
    }
}
