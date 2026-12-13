// Container host/network alias builder and multi-container topology wiring utilities.

const std = @import("std");
import { strEq } from "cap:ascii";
import { TcErr } from "./error.cp";
import { ContainerRequest } from "./image.cp";
import { DockerClient } from "./client.cp";
import { NetworkDnsTable, Ipv4Cidr } from "./network_manager.cp";

/// Node inside a multi-container test topology connected to a shared Docker bridge network.
pub struct TopologyNode {
    alias: []u8 = [],
    container_id: []u8 = [],
    ip_address: []u8 = [],

    pub static fn init(alloc: std.mem.Allocator, alias: []const u8, cid: []const u8, ip: []const u8): TopologyNode! {
        const al = alloc.dupe(u8, alias)?;
        errdefer alloc.free(al);
        const c = alloc.dupe(u8, cid)?;
        errdefer alloc.free(c);
        return TopologyNode{
            alias: al,
            container_id: c,
            ip_address: alloc.dupe(u8, ip)?,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.alias.len > 0) alloc.free(_.alias);
        if (_.container_id.len > 0) alloc.free(_.container_id);
        if (_.ip_address.len > 0) alloc.free(_.ip_address);
    }
}

/// Manages a private bridge network with automatic IPAM allocation and DNS alias registration
/// for multi-container integration test topologies (e.g., app + database + cache).
pub struct ContainerTopology {
    network_name: []u8 = [],
    cidr: Ipv4Cidr,
    dns: NetworkDnsTable = NetworkDnsTable.init(),
    nodes: std.ArrayList(TopologyNode) = std.ArrayList(TopologyNode).empty,
    client: *DockerClient,

    pub static fn init(alloc: std.mem.Allocator, client: *DockerClient, network_name: []const u8, subnet_cidr: []const u8): ContainerTopology! {
        const cidr = Ipv4Cidr.parse(subnet_cidr)?;
        * = client.ensureNetwork(alloc, network_name)?;
        return ContainerTopology{
            network_name: alloc.dupe(u8, network_name)?,
            cidr: cidr,
            client: client,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        for (*n of _.nodes.items) {
            _.client.stopContainer(n.container_id) catch {};
            _.client.removeContainer(alloc, n.container_id) catch {};
            n.deinit(alloc);
        }
        _.nodes.deinit(alloc);
        _.dns.deinit(alloc);
        if (_.network_name.len > 0) alloc.free(_.network_name);
    }

    /// Launch a container inside this topology, assign it a subnet IP, and register its DNS alias.
    pub fn addService(*_, alloc: std.mem.Allocator, alias: []const u8, req: *ContainerRequest): ([]const u8)! {
        req.setNetwork(alloc, _.network_name)?;
        const cid = _.client.createContainer(alloc, req)?;
        defer alloc.free(cid);
        _.client.startContainer(cid)?;

        const ip = _.cidr.allocateNextIp(alloc)?;
        defer alloc.free(ip);
        _.dns.registerAlias(alloc, _.network_name, alias, cid, ip)?;
        _.nodes.append(alloc, TopologyNode.init(alloc, alias, cid, ip)?)?;
        return _.nodes.items[_.nodes.items.len - 1].ip_address;
    }

    pub fn resolveAlias(alias: []const u8): ([]const u8)? {
        return _.dns.resolve(_.network_name, alias);
    }

    pub fn nodeCount(): usize { return _.nodes.items.len; }
}
