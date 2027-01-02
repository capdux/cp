// Docker network attachment and managed network lifecycle (src/core/network.rs).

const std = @import("std");
import { strEq } from "cap:ascii";
import { OwnedBytes, ManagedVec } from "cap:col";

fn dupeBytes(alloc: std.mem.Allocator, s: []const u8): ([]u8)! {
    let b = OwnedBytes.fromSlice(alloc, s)?;
    return b.toOwnedSlice();
}

fn freeBytes(alloc: std.mem.Allocator, s: []u8) {
    if (s.len == 0) return;
    let b = OwnedBytes{ alloc: alloc, buf: s, len: s.len, items: s };
    b.deinit();
}

/// Network attachment specification for attaching a container to a Docker network
/// with optional DNS aliases (mirrors `NetworkAttachment` in src/core/network.rs).
pub struct NetworkAttachment {
    name: []u8 = [],
    aliases: ManagedVec<[]u8> = ManagedVec<[]u8>.init(std.heap.page_allocator),

    pub static fn init(alloc: std.mem.Allocator, name: []const u8): NetworkAttachment! {
        return NetworkAttachment{
            name: dupeBytes(alloc, name)?,
            aliases: ManagedVec<[]u8>.init(alloc),
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.name.len > 0) { freeBytes(alloc, _.name); _.name = []; }
        for (a of _.aliases.items) freeBytes(alloc, a);
        _.aliases.deinit();
    }

    pub fn clone(alloc: std.mem.Allocator): NetworkAttachment! {
        let out = NetworkAttachment.init(alloc, _.name)?;
        errdefer out.deinit(alloc);
        for (a of _.aliases.items) {
            out.aliases.push(dupeBytes(alloc, a)?)?;
        }
        return out;
    }

    pub fn addAlias(*_, alloc: std.mem.Allocator, alias: []const u8): !void {
        for (existing of _.aliases.items) {
            if (strEq(existing, alias)) return;
        }
        if (_.aliases.buf.len == 0) _.aliases.alloc = alloc;
        _.aliases.push(dupeBytes(alloc, alias)?)?;
    }

    pub fn networkName(): []const u8 {
        return _.name;
    }

    pub fn aliasCount(): usize {
        return _.aliases.items.len;
    }

    pub fn hasAlias(alias: []const u8): bool {
        for (existing of _.aliases.items) {
            if (strEq(existing, alias)) return true;
        }
        return false;
    }

    pub fn toEndpointConfigJson(alloc: std.mem.Allocator): ([]u8)! {
        let buf = OwnedBytes.init(alloc);
        errdefer buf.deinit();
        buf.appendSlice("{\"Aliases\":[")?;
        for (i of 0.._.aliases.items.len) {
            if (i > 0) buf.appendByte(',')?;
            buf.appendFmt("\"{s}\"", .{_.aliases.items[i]})?;
        }
        buf.appendSlice("]}")?;
        return buf.toOwnedSlice();
    }
}

/// Configuration for creating a managed Docker network.
pub struct NetworkCreateOptions {
    name: []u8 = [],
    driver: []u8 = [],
    internal: bool = false,
    attachable: bool = true,
    subnet: ([]u8)? = null,
    gateway: ([]u8)? = null,

    pub static fn init(alloc: std.mem.Allocator, name: []const u8): NetworkCreateOptions! {
        const n = dupeBytes(alloc, name)?;
        errdefer freeBytes(alloc, n);
        return NetworkCreateOptions{
            name: n,
            driver: dupeBytes(alloc, "bridge")?,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.name.len > 0) { freeBytes(alloc, _.name); _.name = []; }
        if (_.driver.len > 0) { freeBytes(alloc, _.driver); _.driver = []; }
        if (s := _.subnet) { freeBytes(alloc, s); _.subnet = null; }
        if (g := _.gateway) { freeBytes(alloc, g); _.gateway = null; }
    }

    pub fn setDriver(*_, alloc: std.mem.Allocator, driver: []const u8): !void {
        if (_.driver.len > 0) freeBytes(alloc, _.driver);
        _.driver = dupeBytes(alloc, driver)?;
    }

    pub fn setSubnet(*_, alloc: std.mem.Allocator, subnet: []const u8): !void {
        if (s := _.subnet) freeBytes(alloc, s);
        _.subnet = dupeBytes(alloc, subnet)?;
    }

    pub fn setGateway(*_, alloc: std.mem.Allocator, gateway: []const u8): !void {
        if (g := _.gateway) freeBytes(alloc, g);
        _.gateway = dupeBytes(alloc, gateway)?;
    }
}

/// Reference-counted Docker network tracked by `DockerClient` so networks
/// created on demand for containers are cleaned up once the last container detaches.
pub struct ManagedNetwork {
    id: []u8 = [],
    name: []u8 = [],
    driver: []u8 = [],
    created_by_tc: bool = true,
    attached_containers: ManagedVec<[]u8> = ManagedVec<[]u8>.init(std.heap.page_allocator),

    pub static fn init(alloc: std.mem.Allocator, id: []const u8, name: []const u8, driver: []const u8, created_by_tc: bool): ManagedNetwork! {
        const id_dup = dupeBytes(alloc, id)?;
        errdefer freeBytes(alloc, id_dup);
        const name_dup = dupeBytes(alloc, name)?;
        errdefer freeBytes(alloc, name_dup);
        return ManagedNetwork{
            id: id_dup,
            name: name_dup,
            driver: dupeBytes(alloc, driver)?,
            created_by_tc: created_by_tc,
            attached_containers: ManagedVec<[]u8>.init(alloc),
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.id.len > 0) { freeBytes(alloc, _.id); _.id = []; }
        if (_.name.len > 0) { freeBytes(alloc, _.name); _.name = []; }
        if (_.driver.len > 0) { freeBytes(alloc, _.driver); _.driver = []; }
        for (cid of _.attached_containers.items) freeBytes(alloc, cid);
        _.attached_containers.deinit();
    }

    pub fn attachContainer(*_, alloc: std.mem.Allocator, container_id: []const u8): !void {
        for (existing of _.attached_containers.items) {
            if (strEq(existing, container_id)) return;
        }
        if (_.attached_containers.buf.len == 0) _.attached_containers.alloc = alloc;
        _.attached_containers.push(dupeBytes(alloc, container_id)?)?;
    }

    pub fn detachContainer(*_, alloc: std.mem.Allocator, container_id: []const u8): bool {
        for (i of 0.._.attached_containers.items.len) {
            if (strEq(_.attached_containers.items[i], container_id)) {
                if (removed := _.attached_containers.swapRemove(@intCast(i))) {
                    freeBytes(alloc, removed);
                }
                return true;
            }
        }
        return false;
    }

    pub fn attachedCount(): usize {
        return _.attached_containers.items.len;
    }

    pub fn shouldAutoRemove(): bool {
        return _.created_by_tc && _.attached_containers.items.len == 0;
    }
}
