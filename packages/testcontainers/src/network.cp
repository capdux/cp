// Docker network attachment and managed network lifecycle (src/core/network.rs).

const std = @import("std");
import { strEq } from "cap:ascii";

/// Network attachment specification for attaching a container to a Docker network
/// with optional DNS aliases (mirrors `NetworkAttachment` in src/core/network.rs).
pub struct NetworkAttachment {
    name: []u8 = [],
    aliases: std.ArrayList([]u8) = std.ArrayList([]u8).empty,

    pub static fn init(alloc: std.mem.Allocator, name: []const u8): NetworkAttachment! {
        return NetworkAttachment{
            name: alloc.dupe(u8, name)?,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.name.len > 0) { alloc.free(_.name); _.name = []; }
        for (a of _.aliases.items) alloc.free(a);
        _.aliases.deinit(alloc);
    }

    pub fn clone(alloc: std.mem.Allocator): NetworkAttachment! {
        let out = NetworkAttachment.init(alloc, _.name)?;
        errdefer out.deinit(alloc);
        for (a of _.aliases.items) {
            out.aliases.append(alloc, alloc.dupe(u8, a)?)?;
        }
        return out;
    }

    pub fn addAlias(*_, alloc: std.mem.Allocator, alias: []const u8): !void {
        for (existing of _.aliases.items) {
            if (strEq(existing, alias)) return;
        }
        _.aliases.append(alloc, alloc.dupe(u8, alias)?)?;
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
        let buf: std.ArrayList(u8) = std.ArrayList(u8).empty;
        errdefer buf.deinit(alloc);
        buf.appendSlice(alloc, "{\"Aliases\":[")?;
        for (i of 0.._.aliases.items.len) {
            if (i > 0) buf.append(alloc, ',')?;
            const s = std.fmt.allocPrint(alloc, "\"{s}\"", .{_.aliases.items[i]})?;
            defer alloc.free(s);
            buf.appendSlice(alloc, s)?;
        }
        buf.appendSlice(alloc, "]}")?;
        return buf.toOwnedSlice(alloc);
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
        const n = alloc.dupe(u8, name)?;
        errdefer alloc.free(n);
        return NetworkCreateOptions{
            name: n,
            driver: alloc.dupe(u8, "bridge")?,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.name.len > 0) { alloc.free(_.name); _.name = []; }
        if (_.driver.len > 0) { alloc.free(_.driver); _.driver = []; }
        if (s := _.subnet) { alloc.free(s); _.subnet = null; }
        if (g := _.gateway) { alloc.free(g); _.gateway = null; }
    }

    pub fn setDriver(*_, alloc: std.mem.Allocator, driver: []const u8): !void {
        if (_.driver.len > 0) alloc.free(_.driver);
        _.driver = alloc.dupe(u8, driver)?;
    }

    pub fn setSubnet(*_, alloc: std.mem.Allocator, subnet: []const u8): !void {
        if (s := _.subnet) alloc.free(s);
        _.subnet = alloc.dupe(u8, subnet)?;
    }

    pub fn setGateway(*_, alloc: std.mem.Allocator, gateway: []const u8): !void {
        if (g := _.gateway) alloc.free(g);
        _.gateway = alloc.dupe(u8, gateway)?;
    }
}

/// Reference-counted Docker network tracked by `DockerClient` so networks
/// created on demand for containers are cleaned up once the last container detaches.
pub struct ManagedNetwork {
    id: []u8 = [],
    name: []u8 = [],
    driver: []u8 = [],
    created_by_tc: bool = true,
    attached_containers: std.ArrayList([]u8) = std.ArrayList([]u8).empty,

    pub static fn init(alloc: std.mem.Allocator, id: []const u8, name: []const u8, driver: []const u8, created_by_tc: bool): ManagedNetwork! {
        const id_dup = alloc.dupe(u8, id)?;
        errdefer alloc.free(id_dup);
        const name_dup = alloc.dupe(u8, name)?;
        errdefer alloc.free(name_dup);
        return ManagedNetwork{
            id: id_dup,
            name: name_dup,
            driver: alloc.dupe(u8, driver)?,
            created_by_tc: created_by_tc,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.id.len > 0) { alloc.free(_.id); _.id = []; }
        if (_.name.len > 0) { alloc.free(_.name); _.name = []; }
        if (_.driver.len > 0) { alloc.free(_.driver); _.driver = []; }
        for (cid of _.attached_containers.items) alloc.free(cid);
        _.attached_containers.deinit(alloc);
    }

    pub fn attachContainer(*_, alloc: std.mem.Allocator, container_id: []const u8): !void {
        for (existing of _.attached_containers.items) {
            if (strEq(existing, container_id)) return;
        }
        _.attached_containers.append(alloc, alloc.dupe(u8, container_id)?)?;
    }

    pub fn detachContainer(*_, alloc: std.mem.Allocator, container_id: []const u8): bool {
        for (i of 0.._.attached_containers.items.len) {
            if (strEq(_.attached_containers.items[i], container_id)) {
                const removed = _.attached_containers.swapRemove(@intCast(i));
                alloc.free(removed);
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
