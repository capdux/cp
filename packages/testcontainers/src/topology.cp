// Container host/network alias builder and multi-container topology wiring utilities.

const std = @import("std");
import { strEq } from "cap:ascii";
import { OwnedBytes, ManagedVec } from "cap:col";
import { TcErr } from "./error.cp";
import { ContainerRequest } from "./image.cp";
import { DockerClient } from "./client.cp";
import { NetworkDnsTable, Ipv4Cidr } from "./network_manager.cp";

fn dupeBytes(alloc: std.mem.Allocator, s: []const u8): ([]u8)! {
    let b = OwnedBytes.fromSlice(alloc, s)?;
    return b.toOwnedSlice();
}

fn freeBytes(alloc: std.mem.Allocator, s: []u8) {
    if (s.len == 0) return;
    let b = OwnedBytes{ alloc: alloc, buf: s, len: s.len, items: s };
    b.deinit();
}

/// Node inside a multi-container test topology connected to a shared Docker bridge network.
pub struct TopologyNode {
    alias: []u8 = [],
    container_id: []u8 = [],
    ip_address: []u8 = [],

    pub static fn init(alloc: std.mem.Allocator, alias: []const u8, cid: []const u8, ip: []const u8): TopologyNode! {
        const al = dupeBytes(alloc, alias)?;
        errdefer freeBytes(alloc, al);
        const c = dupeBytes(alloc, cid)?;
        errdefer freeBytes(alloc, c);
        return TopologyNode{
            alias: al,
            container_id: c,
            ip_address: dupeBytes(alloc, ip)?,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.alias.len > 0) freeBytes(alloc, _.alias);
        if (_.container_id.len > 0) freeBytes(alloc, _.container_id);
        if (_.ip_address.len > 0) freeBytes(alloc, _.ip_address);
    }
}

/// Manages a private bridge network with automatic IPAM allocation and DNS alias registration
/// for multi-container integration test topologies (e.g., app + database + cache).
pub struct ContainerTopology {
    network_name: []u8 = [],
    cidr: Ipv4Cidr,
    dns: NetworkDnsTable = NetworkDnsTable.init(),
    nodes: ManagedVec<TopologyNode> = ManagedVec<TopologyNode>.init(std.heap.page_allocator),
    client: *DockerClient,

    pub static fn init(alloc: std.mem.Allocator, client: *DockerClient, network_name: []const u8, subnet_cidr: []const u8): ContainerTopology! {
        const cidr = Ipv4Cidr.parse(subnet_cidr)?;
        * = client.ensureNetwork(alloc, network_name)?;
        return ContainerTopology{
            network_name: dupeBytes(alloc, network_name)?,
            cidr: cidr,
            nodes: ManagedVec<TopologyNode>.init(alloc),
            client: client,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        for (*n of _.nodes.items) {
            _.client.stopContainer(n.container_id) catch {};
            _.client.removeContainer(alloc, n.container_id) catch {};
            n.deinit(alloc);
        }
        _.nodes.deinit();
        _.dns.deinit(alloc);
        if (_.network_name.len > 0) freeBytes(alloc, _.network_name);
    }

    /// Launch a container inside this topology, assign it a subnet IP, and register its DNS alias.
    pub fn addService(*_, alloc: std.mem.Allocator, alias: []const u8, req: *ContainerRequest): ([]const u8)! {
        req.setNetwork(alloc, _.network_name)?;
        const cid = _.client.createContainer(alloc, req)?;
        defer freeBytes(alloc, cid);
        _.client.startContainer(cid)?;

        const ip = _.cidr.allocateNextIp(alloc)?;
        defer freeBytes(alloc, ip);
        _.dns.registerAlias(alloc, _.network_name, alias, cid, ip)?;
        if (_.nodes.buf.len == 0) _.nodes.alloc = alloc;
        _.nodes.push(TopologyNode.init(alloc, alias, cid, ip)?)?;
        return _.nodes.items[_.nodes.items.len - 1].ip_address;
    }

    pub fn resolveAlias(alias: []const u8): ([]const u8)? {
        return _.dns.resolve(_.network_name, alias);
    }

    pub fn nodeCount(): usize { return _.nodes.items.len; }
}
