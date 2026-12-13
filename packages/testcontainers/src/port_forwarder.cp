// Host-to-container port forwarding (host.testcontainers.internal / socat sidecar) (src/images/socat.rs).

const std = @import("std");
import { ContainerPort } from "./ports.cp";
import { ContainerRequest, ExtraHost } from "./image.cp";
import { buildSocatRequest } from "./buildable.cp";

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
            target_host: alloc.dupe(u8, "host.docker.internal")?,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.target_host.len > 0) alloc.free(_.target_host);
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
    rules: std.ArrayList(PortForwardRule) = std.ArrayList(PortForwardRule).empty,

    pub static fn init(): HostPortExposer { return HostPortExposer{}; }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        for (*r of _.rules.items) r.deinit(alloc);
        _.rules.deinit(alloc);
    }

    pub fn exposeHostPort(*_, alloc: std.mem.Allocator, host_port: u16): !void {
        for (r of _.rules.items) {
            if (r.host_port == host_port) return;
        }
        _.rules.append(alloc, PortForwardRule.init(alloc, host_port, host_port)?)?;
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
