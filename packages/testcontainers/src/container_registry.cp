// Session manager, container health monitor, and graceful/kill teardown coordinator.

const std = @import("std");
import { strEq } from "cap:ascii";
import { OwnedBytes } from "cap:col";
import { DockerClient, ContainerStatus } from "./client.cp";
import { HealthStatus } from "./healthcheck.cp";
import { Watchdog } from "./container.cp";
import { VolumeRegistry } from "./volume_manager.cp";
import { NetworkDnsTable } from "./network_manager.cp";

fn dupeBytes(alloc: std.mem.Allocator, s: []const u8): ([]u8)! {
    let b = OwnedBytes.fromSlice(alloc, s)?;
    return b.toOwnedSlice();
}

fn freeBytes(alloc: std.mem.Allocator, s: []u8) {
    if (s.len == 0) return;
    let b = OwnedBytes{ alloc: alloc, buf: s, len: s.len, items: s };
    b.deinit();
}

pub enum StopStrategy: u8 {
    Graceful,
    ForceKill,
}

/// Summary metrics for an active Testcontainers session.
pub struct SessionSummary {
    session_id: []const u8 = "",
    total_containers: usize = 0,
    running_containers: usize = 0,
    healthy_containers: usize = 0,
    tracked_by_watchdog: usize = 0,
    managed_networks: usize = 0,
    managed_volumes: usize = 0,
}

/// High-level session coordinator owning `DockerClient`, `Watchdog`, `VolumeRegistry`,
/// and `NetworkDnsTable` for deterministic integration test suites.
pub struct TestSession {
    client: DockerClient,
    watchdog: Watchdog = Watchdog.init(),
    volumes: VolumeRegistry = VolumeRegistry.init(),
    dns: NetworkDnsTable = NetworkDnsTable.init(),
    stop_strategy: StopStrategy = .Graceful,

    pub static fn init(alloc: std.mem.Allocator, session_id: []const u8): TestSession! {
        let client = DockerClient.defaultClient(alloc)?;
        errdefer client.deinit(alloc);
        if (session_id.len > 0) {
            freeBytes(alloc, client.session_id);
            client.session_id = dupeBytes(alloc, session_id)?;
        }
        return TestSession{ client: client };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        * = _.teardown(alloc);
        _.watchdog.deinit(alloc);
        _.volumes.deinit(alloc);
        _.dns.deinit(alloc);
        _.client.deinit(alloc);
    }

    pub fn withStopStrategy(*_, strat: StopStrategy): *TestSession {
        _.stop_strategy = strat;
        return _;
    }

    pub fn summarize(): SessionSummary {
        let running: usize = 0;
        let healthy: usize = 0;
        for (c of _.client.containers.items) {
            if (c.status == .Running) running += 1;
            if (c.health == .Healthy) healthy += 1;
        }
        return SessionSummary{
            session_id: _.client.session_id,
            total_containers: _.client.containerCount(),
            running_containers: running,
            healthy_containers: healthy,
            tracked_by_watchdog: _.watchdog.trackedCount(),
            managed_networks: _.client.networkCount(),
            managed_volumes: _.volumes.count(),
        };
    }

    /// Clean up all tracked containers, DNS records, and unused volumes.
    pub fn teardown(*_, alloc: std.mem.Allocator): usize {
        const cleaned = _.watchdog.cleanupAll(alloc, &_.client);
        * = _.volumes.pruneUnused(alloc);
        return cleaned;
    }
}
