// @agent/browser/networkIdle — CDP Network-Idle State Machine
//
// Tracks in-flight Network.* requests while filtering out Web Worker fetches
// (`loader_id == ""`), out-of-process cross-site iframes (`Page.frameDetached`
// with `reason == "swap"`), and non-blocking long-lived resource types
// (`WebSocket`, `EventSource`, `Media`, `Ping`, `Manifest`), plus stale
// long-poll cutoff evaluation.
//
// 100% Pure-CP, Zero-FFI, Zero `unsafe`, Strict-RAII (`~init()` / `deinit()`), 0 leaks.

const std = @import("std");
import { OwnedBytes, ManagedVec } from "cap:col";

pub const DEFAULT_IDLE_TIMEOUT_MS: i64 = 10_000;
pub const DEFAULT_IDLE_WINDOW_MS: i64 = 500;
pub const DEFAULT_STALE_REQUEST_MS: i64 = 1_500;

pub err NetworkIdleError {
    OutOfMemory,
}

pub enum IdleVerdict: u8 {
    Waiting = 0,
    IdleReached = 1,
    TimedOut = 2,

    pub fn asStr(): []const u8 {
        return switch (_) {
            .Waiting => "waiting",
            .IdleReached => "idle_reached",
            .TimedOut => "timed_out",
        };
    }
}

fn toLowerAscii(c: u8): u8 {
    if (c >= 'A' && c <= 'Z') return c + 32;
    return c;
}

fn eqlIgnoreCase(a: []const u8, b: []const u8): bool {
    if (a.len != b.len) return false;
    let i: usize = 0;
    while (i < a.len) : (i += 1) {
        if (toLowerAscii(a[i]) != toLowerAscii(b[i])) return false;
    }
    return true;
}

/// Returns true for CDP resource types that should not block network-idle
/// settlement (persistent streams, media playback, beacons, and manifests).
pub fn isIgnoredResourceType(resource_type: []const u8): bool {
    if (resource_type.len == 0) return false;
    return eqlIgnoreCase(resource_type, "WebSocket")
        || eqlIgnoreCase(resource_type, "EventSource")
        || eqlIgnoreCase(resource_type, "Media")
        || eqlIgnoreCase(resource_type, "Ping")
        || eqlIgnoreCase(resource_type, "Manifest");
}

struct InflightRequest {
    request_id: OwnedBytes,
    frame_id: OwnedBytes,
    started_ms: i64 = 0,

    fn deinit(*_) {
        _.request_id.deinit();
        _.frame_id.deinit();
    }
}

/// Deterministic, zero-leak CDP network-idle state machine for SPA workflows.
pub struct NetworkIdleTracker {
    alloc: std.mem.Allocator,
    started_ms: i64,
    last_activity_ms: i64,
    timeout_ms: i64,
    idle_window_ms: i64,
    inflight: ManagedVec<InflightRequest>,
    remote_frames: ManagedVec<OwnedBytes>,
    active: bool = false,

    pub static fn init(
        alloc: std.mem.Allocator,
        started_ms: i64,
        timeout_ms: i64,
        idle_window_ms: i64,
    ): NetworkIdleTracker {
        return NetworkIdleTracker {
            alloc: alloc,
            started_ms: started_ms,
            last_activity_ms: started_ms,
            timeout_ms: if (timeout_ms > 0) timeout_ms else DEFAULT_IDLE_TIMEOUT_MS,
            idle_window_ms: if (idle_window_ms > 0) idle_window_ms else DEFAULT_IDLE_WINDOW_MS,
            inflight: ManagedVec<InflightRequest>.init(alloc),
            remote_frames: ManagedVec<OwnedBytes>.init(alloc),
            active: true,
        };
    }

    ~init() {
        if (_.active) {
            let i: usize = 0;
            while (i < _.inflight.items.len) : (i += 1) {
                let req = *_.inflight.items[i];
                req.deinit();
            }
            _.inflight.deinit();

            let j: usize = 0;
            while (j < _.remote_frames.items.len) : (j += 1) {
                let rf = *_.remote_frames.items[j];
                rf.deinit();
            }
            _.remote_frames.deinit();
            _.active = false;
        }
    }

    pub fn deinit(*_) {
        _.~init();
    }

    pub fn reset(*_, started_ms: i64) {
        let i: usize = 0;
        while (i < _.inflight.items.len) : (i += 1) {
            let req = *_.inflight.items[i];
            req.deinit();
        }
        _.inflight.clearRetainingCapacity();

        let j: usize = 0;
        while (j < _.remote_frames.items.len) : (j += 1) {
            let rf = *_.remote_frames.items[j];
            rf.deinit();
        }
        _.remote_frames.clearRetainingCapacity();

        _.started_ms = started_ms;
        _.last_activity_ms = started_ms;
    }

    pub fn inflightCount(): usize {
        return _.inflight.items.len;
    }

    /// Counts in-flight requests younger than `stale_ms` (filtering out
    /// background long-polls or analytics streams).
    pub fn activeInflightCount(now_ms: i64, stale_ms: i64): usize {
        if (stale_ms <= 0) return _.inflight.items.len;
        let count: usize = 0;
        let i: usize = 0;
        while (i < _.inflight.items.len) : (i += 1) {
            if ((now_ms - _.inflight.items[i].started_ms) < stale_ms) {
                count += 1;
            }
        }
        return count;
    }

    pub fn remoteFrameCount(): usize {
        return _.remote_frames.items.len;
    }

    fn isRemoteFrame(frame_id: []const u8): bool {
        if (frame_id.len == 0) return false;
        let i: usize = 0;
        while (i < _.remote_frames.items.len) : (i += 1) {
            if (std.mem.eql(u8, _.remote_frames.items[i].asSlice(), frame_id)) {
                return true;
            }
        }
        return false;
    }

    fn addRemoteFrame(*_, frame_id: []const u8): void! {
        if (frame_id.len == 0 || _.isRemoteFrame(frame_id)) return;
        let owned = OwnedBytes.fromSlice(_.alloc, frame_id) catch return NetworkIdleError.OutOfMemory;
        errdefer owned.deinit();
        _.remote_frames.push(move owned) catch return NetworkIdleError.OutOfMemory;
    }

    fn removeRemoteFrame(*_, frame_id: []const u8) {
        let i: usize = 0;
        while (i < _.remote_frames.items.len) : (i += 1) {
            if (std.mem.eql(u8, _.remote_frames.items[i].asSlice(), frame_id)) {
                if (removed := _.remote_frames.orderedRemove(i)) {
                    let owned = removed;
                    owned.deinit();
                }
                return;
            }
        }
    }

    fn removeInflightByRequestId(*_, request_id: []const u8) {
        let i: usize = 0;
        while (i < _.inflight.items.len) : (i += 1) {
            if (std.mem.eql(u8, _.inflight.items[i].request_id.asSlice(), request_id)) {
                if (removed := _.inflight.orderedRemove(i)) {
                    let owned = removed;
                    owned.deinit();
                }
                return;
            }
        }
    }

    fn purgeInflightForFrame(*_, frame_id: []const u8) {
        let i: usize = 0;
        while (i < _.inflight.items.len) {
            if (std.mem.eql(u8, _.inflight.items[i].frame_id.asSlice(), frame_id)) {
                if (removed := _.inflight.orderedRemove(i)) {
                    let owned = removed;
                    owned.deinit();
                }
            } else {
                i += 1;
            }
        }
    }

    /// Feeds a structured CDP event into the network-idle tracker.
    pub fn onCdpEvent(
        *_,
        method: []const u8,
        request_id: []const u8,
        frame_id: []const u8,
        loader_id: []const u8,
        detach_reason: []const u8,
        now_ms: i64,
    ): void! {
        return _.onCdpEventWithType(
            method,
            request_id,
            frame_id,
            loader_id,
            "",
            detach_reason,
            now_ms,
        );
    }

    /// Feeds a structured CDP event including `resource_type` (e.g. `"XHR"`, `"Fetch"`,
    /// `"WebSocket"`, `"EventSource"`, `"Media"`, `"Ping"`, `"Manifest"`).
    pub fn onCdpEventWithType(
        *_,
        method: []const u8,
        request_id: []const u8,
        frame_id: []const u8,
        loader_id: []const u8,
        resource_type: []const u8,
        detach_reason: []const u8,
        now_ms: i64,
    ): void! {
        if (std.mem.eql(u8, method, "Network.requestWillBeSent")) {
            // Skip Web Worker fetches (`loaderId == ""`), out-of-process cross-site iframes,
            // and persistent/non-blocking resource types (WebSocket/EventSource/Media/Ping/Manifest).
            if (
                loader_id.len > 0
                && !_.isRemoteFrame(frame_id)
                && request_id.len > 0
                && !isIgnoredResourceType(resource_type)
            ) {
                _.removeInflightByRequestId(request_id);
                let rid = OwnedBytes.fromSlice(_.alloc, request_id) catch return NetworkIdleError.OutOfMemory;
                errdefer rid.deinit();
                let fid = OwnedBytes.fromSlice(_.alloc, frame_id) catch return NetworkIdleError.OutOfMemory;
                errdefer fid.deinit();
                _.inflight.push(InflightRequest {
                    request_id: move rid,
                    frame_id: move fid,
                    started_ms: now_ms,
                }) catch return NetworkIdleError.OutOfMemory;
            }
            if (!isIgnoredResourceType(resource_type)) {
                _.last_activity_ms = now_ms;
            }
            return;
        }

        if (
            std.mem.eql(u8, method, "Network.loadingFinished")
            || std.mem.eql(u8, method, "Network.loadingFailed")
        ) {
            _.removeInflightByRequestId(request_id);
            _.last_activity_ms = now_ms;
            return;
        }

        if (method.len >= 8 && std.mem.eql(u8, method[0..8], "Network.")) {
            _.last_activity_ms = now_ms;
            return;
        }

        if (std.mem.eql(u8, method, "Page.frameDetached") && std.mem.eql(u8, detach_reason, "swap")) {
            _.addRemoteFrame(frame_id)?;
            _.purgeInflightForFrame(frame_id);
            return;
        }

        if (std.mem.eql(u8, method, "Page.frameAttached")) {
            _.removeRemoteFrame(frame_id);
            return;
        }
    }

    /// Evaluates whether the page has reached network idle or exceeded timeout at `now_ms`.
    pub fn evaluate(now_ms: i64): IdleVerdict {
        if (_.inflight.items.len == 0 && (now_ms - _.last_activity_ms) >= _.idle_window_ms) {
            return IdleVerdict.IdleReached;
        }
        if ((now_ms - _.started_ms) >= _.timeout_ms) {
            return IdleVerdict.TimedOut;
        }
        return IdleVerdict.Waiting;
    }

    /// Evaluates network idle while ignoring requests older than `stale_ms`
    /// (preventing long-poll or analytics connections from stalling settlement).
    pub fn evaluateWithStaleCutoff(now_ms: i64, stale_ms: i64): IdleVerdict {
        const fresh_inflight = _.activeInflightCount(now_ms, stale_ms);
        if (fresh_inflight == 0 && (now_ms - _.last_activity_ms) >= _.idle_window_ms) {
            return IdleVerdict.IdleReached;
        }
        if ((now_ms - _.started_ms) >= _.timeout_ms) {
            return IdleVerdict.TimedOut;
        }
        return IdleVerdict.Waiting;
    }
}
