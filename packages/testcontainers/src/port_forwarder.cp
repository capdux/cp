// Host-to-container port forwarding (host.testcontainers.internal / socat sidecar) (src/images/socat.rs).

const std = @import("std");
import { OwnedBytes, ManagedVec } from "cap:col";
import { ContainerPort } from "./ports.cp";
import { ContainerRequest, ExtraHost } from "./image.cp";
import { buildSocatRequest } from "./buildable.cp";

fn dupeBytes(alloc: std.mem.Allocator, s: []const u8): ([]u8)! {
    let b = OwnedBytes.fromSlice(alloc, s)?;
    return b.toOwnedSlice();
}

fn freeBytes(alloc: std.mem.Allocator, s: []u8) {
    if (s.len == 0) return;
    let b = OwnedBytes{ alloc: alloc, buf: s, len: s.len, items: s };
    b.deinit();
}

pub const HOST_TESTCONTAINERS_INTERNAL: []const u8 = "host.testcontainers.internal";

/// Forwarding rule exposing a host TCP port to containers via a socat tunnel sidecar.
pub struct PortForwardRule {
    host_port: u16 = 0,
    internal_port: u16 = 0,
    target_host: []u8 = [],

    pub static fn init(alloc: std.mem.Allocator, host_port: u16, internal_port: u16): PortForwardRule! {
        return PortForwardRule{
            host_port: host_port,
            internal_port: internal_port,
            target_host: dupeBytes(alloc, "host.docker.internal")?,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.target_host.len > 0) freeBytes(alloc, _.target_host);
    }

    /// Construct a `ContainerRequest` running `alpine/socat` for this forwarding rule.
    pub fn toSocatRequest(alloc: std.mem.Allocator): ContainerRequest! {
        let req = buildSocatRequest(alloc, _.internal_port, _.target_host, _.host_port)?;
        errdefer req.deinit(alloc);
        req.extra_hosts.append(alloc, ExtraHost.hostGateway(alloc, "host.docker.internal")?)?;
        return req;
    }
}

/// Manages a set of exposed host ports for container-to-host callback testing.
pub struct HostPortExposer {
    rules: ManagedVec<PortForwardRule> = ManagedVec<PortForwardRule>.init(std.heap.page_allocator),

    pub static fn init(): HostPortExposer { return HostPortExposer{}; }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        for (*r of _.rules.items) r.deinit(alloc);
        _.rules.deinit();
    }

    pub fn exposeHostPort(*_, alloc: std.mem.Allocator, host_port: u16): !void {
        for (r of _.rules.items) {
            if (r.host_port == host_port) return;
        }
        if (_.rules.buf.len == 0) _.rules.alloc = alloc;
        _.rules.push(PortForwardRule.init(alloc, host_port, host_port)?)?;
    }

    pub fn isExposed(host_port: u16): bool {
        for (r of _.rules.items) {
            if (r.host_port == host_port) return true;
        }
        return false;
    }

    pub fn ruleCount(): usize { return _.rules.items.len; }

    /// Attach `host.testcontainers.internal:host-gateway` to `req` so containers
    /// can reach exposed host ports by name.
    pub static fn injectInternalHostMapping(alloc: std.mem.Allocator, req: *ContainerRequest): !void {
        req.extra_hosts.append(alloc, ExtraHost.hostGateway(alloc, HOST_TESTCONTAINERS_INTERNAL)?)?;
    }
}
