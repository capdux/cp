// arboard::daemon_sync — Linux background selection-owner daemon & persistence coordinator (src/platform/linux/x11.rs)
const std = @import("std");
import { ArboardError, ImageData, LinuxClipboardKind, PrivacyFlags, WaitConfig } from "./common.cp";

/// Lifecycle state of a Linux clipboard selection-serving daemon.
pub const DaemonState = enum {
    Idle,
    Serving,
    TakenOver,
    ShuttingDown,
    Stopped,

    pub fn label(): []const u8 {
        return switch (_) {
            .Idle => "idle",
            .Serving => "serving",
            .TakenOver => "taken_over",
            .ShuttingDown => "shutting_down",
            .Stopped => "stopped",
        };
    }
};

/// Serving policy corresponding to `arboard::platform::linux::x11::ServeRequests`.
pub const ServeRequests = enum {
    /// Serve selection requests indefinitely until another app takes ownership.
    Unlimited,
    /// Serve only up to `max_requests` requests, then exit.
    Only,
    /// Serve until a deadline expires.
    UntilDeadline,
};

/// Selection payload hosted by the background clipboard daemon.
pub struct HostedSelection {
    pub kind: LinuxClipboardKind,
    pub text: ([]u8)?,
    pub html: ([]u8)?,
    pub image: ImageData?,
    pub privacy: PrivacyFlags,
    pub requests_served: u64,
    pub max_requests: u64,

    pub static fn empty(kind: LinuxClipboardKind): HostedSelection {
        return .{
            .kind = kind,
            .text = null,
            .html = null,
            .image = null,
            .privacy = PrivacyFlags.none(),
            .requests_served = 0,
            .max_requests = 0,
        };
    }

    pub fn clear(*_, allocator: std.mem.Allocator) {
        if (t := _.text) {
            unsafe { allocator.free(t); }
            _.text = null;
        }
        if (h := _.html) {
            unsafe { allocator.free(h); }
            _.html = null;
        }
        if (_.image != null) {
            _.image.?.deinit(allocator);
            _.image = null;
        }
        _.privacy = PrivacyFlags.none();
    }

    pub fn hasContent(): bool {
        return _.text != null or _.html != null or _.image != null;
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.clear(allocator);
    }
}

/// Deterministic coordinator simulating `arboard`'s Linux selection-owner background server thread.
pub struct SelectionDaemon {
    pub state: DaemonState,
    pub policy: ServeRequests,
    pub wait_config: WaitConfig,
    pub hosted: HostedSelection,
    pub total_generations: u64,
    pub total_requests_served: u64,
    pub takeover_count: u64,

    pub static fn init(kind: LinuxClipboardKind): SelectionDaemon {
        return .{
            .state = .Idle,
            .policy = .Unlimited,
            .wait_config = .None,
            .hosted = HostedSelection.empty(kind),
            .total_generations = 0,
            .total_requests_served = 0,
            .takeover_count = 0,
        };
    }

    pub fn publishText(*_, allocator: std.mem.Allocator, text: []const u8, privacy: PrivacyFlags, policy: ServeRequests, max_reqs: u64): !void {
        if (_.state == .Stopped) return ArboardError.ClipboardNotSupported;
        _.hosted.clear(allocator);
        _.hosted.text = try unsafe { allocator.dupe(u8, text) };
        _.hosted.privacy = privacy;
        _.hosted.requests_served = 0;
        _.hosted.max_requests = max_reqs;
        _.policy = policy;
        _.state = .Serving;
        _.total_generations += 1;
    }

    pub fn publishImage(*_, allocator: std.mem.Allocator, img: ImageData, privacy: PrivacyFlags, policy: ServeRequests, max_reqs: u64): !void {
        if (_.state == .Stopped) return ArboardError.ClipboardNotSupported;
        _.hosted.clear(allocator);
        _.hosted.image = try img.clone(allocator);
        _.hosted.privacy = privacy;
        _.hosted.requests_served = 0;
        _.hosted.max_requests = max_reqs;
        _.policy = policy;
        _.state = .Serving;
        _.total_generations += 1;
    }

    /// Serve a single incoming `SelectionRequest` for UTF-8 text.
    pub fn serveTextRequest(*_, allocator: std.mem.Allocator): ![]u8 {
        if (_.state != .Serving) return ArboardError.ContentNotAvailable;
        const txt = _.hosted.text orelse return ArboardError.ContentNotAvailable;
        _.hosted.requests_served += 1;
        _.total_requests_served += 1;
        if (_.policy == .Only and _.hosted.max_requests > 0 and _.hosted.requests_served >= _.hosted.max_requests) {
            _.state = .Idle;
        }
        return try unsafe { allocator.dupe(u8, txt) };
    }

    /// Serve a single incoming `SelectionRequest` for RGBA image data.
    pub fn serveImageRequest(*_, allocator: std.mem.Allocator): !ImageData {
        if (_.state != .Serving) return ArboardError.ContentNotAvailable;
        const img = _.hosted.image orelse return ArboardError.ContentNotAvailable;
        _.hosted.requests_served += 1;
        _.total_requests_served += 1;
        if (_.policy == .Only and _.hosted.max_requests > 0 and _.hosted.requests_served >= _.hosted.max_requests) {
            _.state = .Idle;
        }
        return try img.clone(allocator);
    }

    /// Handle external selection takeover (`SelectionClear` event).
    pub fn onExternalTakeover(*_, allocator: std.mem.Allocator) {
        _.hosted.clear(allocator);
        _.state = .TakenOver;
        _.takeover_count += 1;
    }

    /// Gracefully shut down the daemon.
    pub fn shutdown(*_, allocator: std.mem.Allocator) {
        _.state = .ShuttingDown;
        _.hosted.clear(allocator);
        _.state = .Stopped;
    }

    pub fn isServing(): bool {
        return _.state == .Serving;
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.shutdown(allocator);
    }
}
