// Container resource quota enforcement and startup retry helper utilities.

const std = @import("std");
import { OwnedBytes } from "cap:col";
import { TcErr } from "./error.cp";
import { ContainerRequest } from "./image.cp";
import { DockerClient } from "./client.cp";
import { Container, ContainerRunner, Watchdog } from "./container.cp";

fn freeBytes(alloc: std.mem.Allocator, s: []u8) {
    if (s.len == 0) return;
    let b = OwnedBytes{ alloc: alloc, buf: s, len: s.len, items: s };
    b.deinit();
}

/// Retry configuration for transient Docker daemon errors during image pull or startup.
pub struct RetryConfig {
    max_attempts: u32 = 3,
    base_delay_ms: u64 = 250,
    max_delay_ms: u64 = 5000,
    exponential: bool = true,

    pub static fn defaultRetry(): RetryConfig { return RetryConfig{}; }

    pub fn delayForAttempt(attempt: u32): u64 {
        if (!_.exponential) return _.base_delay_ms;
        const shift: u6 = if (attempt > 10) 10 else @intCast(attempt);
        const d = _.base_delay_ms << shift;
        return if (d > _.max_delay_ms) _.max_delay_ms else d;
    }

    pub fn totalMaxWaitMs(): u64 {
        let total: u64 = 0;
        for (i of 0.._.max_attempts) {
            total += _.delayForAttempt(@intCast(i));
        }
        return total;
    }
}

/// Starts a container with bounded retry attempts on transient errors.
pub fn startWithRetry(
    alloc: std.mem.Allocator,
    client: *DockerClient,
    watchdog: *Watchdog,
    req: *ContainerRequest,
    retry: RetryConfig,
): Container! {
    let runner = ContainerRunner.init(client, watchdog);
    const attempts = if (retry.max_attempts == 0) 1 else retry.max_attempts;
    let i: u32 = 0;
    while (i < attempts) : (i += 1) {
        if (c := runner.startSync(alloc, req) catch null) {
            return c;
        }
    }
    return TcErr.ClientError;
}

/// Validates a `ContainerRequest` before submitting it to the Docker daemon.
pub fn validateContainerRequest(req: *const ContainerRequest): !void {
    if (req.image.name.len == 0) return TcErr.InvalidImageReference;
    if (req.image.selection.value.len == 0) return TcErr.InvalidImageReference;
    for (m of req.mounts.items) {
        m.validate()?;
    }
    if (req.startup_timeout_ms == 0) return TcErr.InvalidConfig;
}

/// Computes a concise one-line human-readable description of a `ContainerRequest`.
pub fn summarizeContainerRequest(alloc: std.mem.Allocator, req: *const ContainerRequest): ([]u8)! {
    const img = req.image.formatFull(alloc)?;
    defer freeBytes(alloc, img);
    return std.fmt.allocPrint(
        alloc,
        "ContainerRequest(image={s}, ports={d}, envs={d}, mounts={d}, waits={d})",
        .{
            img,
            req.exposed_ports.items.len,
            req.env_vars.items.len,
            req.mounts.items.len,
            req.wait_for.items.len,
        },
    );
}
