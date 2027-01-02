// Container lifecycle finite state machine with transition audit trail and restart tracking.

const std = @import("std");
import { OwnedBytes, ManagedVec } from "cap:col";
import { TcErr } from "./error.cp";
import { ContainerStatus } from "./client.cp";

fn dupeBytes(alloc: std.mem.Allocator, s: []const u8): ([]u8)! {
    let b = OwnedBytes.fromSlice(alloc, s)?;
    return b.toOwnedSlice();
}

fn freeBytes(alloc: std.mem.Allocator, s: []u8) {
    if (s.len == 0) return;
    let b = OwnedBytes{ alloc: alloc, buf: s, len: s.len, items: s };
    b.deinit();
}

pub struct LifecycleTransition {
    from_state: ContainerStatus = .Created,
    to_state: ContainerStatus = .Running,
    at_ms: i64 = 0,
    reason: []u8 = [],

    pub static fn init(alloc: std.mem.Allocator, from_state: ContainerStatus, to_state: ContainerStatus, at_ms: i64, reason: []const u8): LifecycleTransition! {
        return LifecycleTransition{
            from_state: from_state,
            to_state: to_state,
            at_ms: at_ms,
            reason: dupeBytes(alloc, reason)?,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        freeBytes(alloc, _.reason);
    }
}

/// Validates legal Docker container state transitions and records an immutable
/// audit history for each container instance.
pub struct LifecycleStateMachine {
    current: ContainerStatus = .Created,
    restart_count: u32 = 0,
    max_restarts: u32 = 0,
    history: ManagedVec<LifecycleTransition> = ManagedVec<LifecycleTransition>.init(std.heap.page_allocator),

    pub static fn init(max_restarts: u32): LifecycleStateMachine {
        return LifecycleStateMachine{
            current: .Created,
            restart_count: 0,
            max_restarts: max_restarts,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        for (*tr of _.history.items) tr.deinit(alloc);
        _.history.deinit();
    }

    pub static fn isLegalTransition(from_state: ContainerStatus, to_state: ContainerStatus): bool {
        return switch (from_state) {
            .Created => to_state == .Running || to_state == .Removed,
            .Running => to_state == .Paused || to_state == .Exited || to_state == .Removed,
            .Paused => to_state == .Running || to_state == .Exited || to_state == .Removed,
            .Exited => to_state == .Running || to_state == .Removed,
            .Removed => false,
        };
    }

    pub fn transition(*_, alloc: std.mem.Allocator, to: ContainerStatus, at_ms: i64, reason: []const u8): !void {
        if (!LifecycleStateMachine.isLegalTransition(_.current, to)) {
            return TcErr.ContainerNotRunning;
        }
        if (_.current == .Exited && to == .Running) {
            _.restart_count += 1;
        }
        if (_.history.buf.len == 0) _.history.alloc = alloc;
        _.history.push(LifecycleTransition.init(alloc, _.current, to, at_ms, reason)?)?;
        _.current = to;
    }

    pub fn canRestart(): bool {
        return _.current == .Exited && (_.max_restarts == 0 || _.restart_count < _.max_restarts);
    }

    pub fn transitionCount(): usize { return _.history.items.len; }
}
