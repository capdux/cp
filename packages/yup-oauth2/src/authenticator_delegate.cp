// Delegate abstractions and DeviceAuthResponse for Device and Installed OAuth2 flows

const std = @import("std");
import { AuthError, OAuthErr } from "./error.cp";
import { jsonGetString, jsonGetI64, nowUnixSec, parseJsonValue } from "./helper.cp";

pub const DEFAULT_DEVICE_POLL_INTERVAL_SECS: u64 = 5;

/// Contains state of a pending OAuth2 Device Authorization Grant request (RFC 8628 §3.2).
pub struct DeviceAuthResponse {
    device_code: []u8 = [],
    user_code: []u8 = [],
    verification_uri: []u8 = [],
    expires_at: i64 = 0,
    interval_secs: u64 = DEFAULT_DEVICE_POLL_INTERVAL_SECS,

    /// Supports both standard `verification_uri` and Google's legacy `verification_url`.
    static fn fromJsonAt(alloc: std.mem.Allocator, json_data: []const u8, now_unix_sec: i64): DeviceAuthResponse! {
        let arena = std.heap.ArenaAllocator.init(alloc);
        defer arena.deinit();
        const root = parseJsonValue(arena.allocator(), json_data)?;
        if (root != .object) return OAuthErr.JsonError;
        if (ae := AuthError.fromJsonValue(alloc, root)?) {
            let tmp = ae;
            tmp.deinit(alloc);
            return OAuthErr.AuthError;
        }

        const device_code = jsonGetString(root, "device_code") ?? return OAuthErr.JsonError;
        const user_code = jsonGetString(root, "user_code") ?? return OAuthErr.JsonError;
        const ver_uri = jsonGetString(root, "verification_uri") ?? jsonGetString(root, "verification_url") ?? return OAuthErr.JsonError;
        const expires_in = jsonGetI64(root, "expires_in") ?? return OAuthErr.JsonError;
        const interval_secs: u64 = if (iv := jsonGetI64(root, "interval")) (if (iv > 0) @intCast(iv) else DEFAULT_DEVICE_POLL_INTERVAL_SECS) else DEFAULT_DEVICE_POLL_INTERVAL_SECS;

        const dc = unsafe { alloc.dupe(u8, device_code) }?;
        errdefer { unsafe { alloc.free(dc); } }
        const uc = unsafe { alloc.dupe(u8, user_code) }?;
        errdefer { unsafe { alloc.free(uc); } }
        return DeviceAuthResponse{
            device_code: dc,
            user_code: uc,
            verification_uri: unsafe { alloc.dupe(u8, ver_uri) }?,
            expires_at: now_unix_sec + expires_in,
            interval_secs: interval_secs,
        };
    }

    static fn fromJson(alloc: std.mem.Allocator, json_data: []const u8): DeviceAuthResponse! {
        return DeviceAuthResponse.fromJsonAt(alloc, json_data, nowUnixSec());
    }

    fn isExpiredAt(now_unix_sec: i64): bool { return now_unix_sec >= _.expires_at; }
    fn isExpired(): bool { return _.isExpiredAt(nowUnixSec()); }

    fn formatInstructions(alloc: std.mem.Allocator): ([]u8)! {
        return std.fmt.allocPrint(alloc, "Please enter {s} at {s} and grant access to this application", .{ _.user_code, _.verification_uri });
    }

    fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.device_code.len > 0) unsafe { alloc.free(_.device_code); }
        if (_.user_code.len > 0) unsafe { alloc.free(_.user_code); }
        if (_.verification_uri.len > 0) unsafe { alloc.free(_.verification_uri); }
        _.device_code = [];
        _.user_code = [];
        _.verification_uri = [];
    }
}

pub struct DefaultDeviceFlowDelegate {
    silent: bool = false,

    static fn init(): DefaultDeviceFlowDelegate { return DefaultDeviceFlowDelegate{ silent: false }; }
    static fn initSilent(): DefaultDeviceFlowDelegate { return DefaultDeviceFlowDelegate{ silent: true }; }

    fn presentUserCode(alloc: std.mem.Allocator, resp: DeviceAuthResponse): ([]u8)! {
        const msg = resp.formatInstructions(alloc)?;
        if (!_.silent) std.debug.print("{s}\n", .{msg});
        return msg;
    }
}

pub struct DeviceFlowDelegate {
    silent: bool = true,
    last_presented_code: ([]u8)? = null,
    last_presented_uri: ([]u8)? = null,
    present_count: usize = 0,

    static fn initDefault(): DeviceFlowDelegate { return DeviceFlowDelegate{ silent: true }; }
    static fn initVerbose(): DeviceFlowDelegate { return DeviceFlowDelegate{ silent: false }; }

    fn presentUserCode(*_, alloc: std.mem.Allocator, resp: DeviceAuthResponse): ! {
        if (c := _.last_presented_code) unsafe { alloc.free(c); }
        if (u := _.last_presented_uri) unsafe { alloc.free(u); }
        _.last_presented_code = unsafe { alloc.dupe(u8, resp.user_code) }?;
        _.last_presented_uri = unsafe { alloc.dupe(u8, resp.verification_uri) }?;
        _.present_count += 1;
        if (!_.silent) {
            const msg = resp.formatInstructions(alloc)?;
            defer { unsafe { alloc.free(msg); } }
            std.debug.print("{s}\n", .{msg});
        }
    }

    fn deinit(*_, alloc: std.mem.Allocator) {
        if (c := _.last_presented_code) unsafe { alloc.free(c); }
        if (u := _.last_presented_uri) unsafe { alloc.free(u); }
        _.last_presented_code = null;
        _.last_presented_uri = null;
    }
}

pub struct DefaultInstalledFlowDelegate {
    silent: bool = true,
    static fn init(): DefaultInstalledFlowDelegate { return DefaultInstalledFlowDelegate{}; }
    fn redirectUri(): ([]const u8)? { return null; }
}

pub struct DefaultInstalledFlowDelegateWithRedirectUri {
    uri: []u8 = [],

    static fn init(alloc: std.mem.Allocator, uri: []const u8): DefaultInstalledFlowDelegateWithRedirectUri! {
        return DefaultInstalledFlowDelegateWithRedirectUri{ uri: unsafe { alloc.dupe(u8, uri) }? };
    }

    fn redirectUri(): ([]const u8)? { return if (_.uri.len > 0) _.uri else null; }
    fn deinit(*_, alloc: std.mem.Allocator) { if (_.uri.len > 0) unsafe { alloc.free(_.uri); } _.uri = []; }
}

pub struct InstalledFlowDelegate {
    custom_redirect_uri: ([]u8)? = null,
    canned_auth_code: ([]u8)? = null,
    last_presented_url: ([]u8)? = null,
    last_needed_code: bool = false,
    present_count: usize = 0,
    silent: bool = true,

    static fn initDefault(): InstalledFlowDelegate { return InstalledFlowDelegate{}; }

    static fn withRedirectUri(alloc: std.mem.Allocator, uri: []const u8): InstalledFlowDelegate! {
        return InstalledFlowDelegate{ custom_redirect_uri: unsafe { alloc.dupe(u8, uri) }? };
    }

    static fn withInteractiveCode(alloc: std.mem.Allocator, code: []const u8): InstalledFlowDelegate! {
        return InstalledFlowDelegate{ canned_auth_code: unsafe { alloc.dupe(u8, code) }? };
    }

    fn redirectUri(): ([]const u8)? {
        if (u := _.custom_redirect_uri) return u;
        return null;
    }

    fn setCustomRedirectUri(*_, alloc: std.mem.Allocator, uri: []const u8): ! {
        if (old := _.custom_redirect_uri) unsafe { alloc.free(old); }
        _.custom_redirect_uri = unsafe { alloc.dupe(u8, uri) }?;
    }

    fn setCannedAuthCode(*_, alloc: std.mem.Allocator, code: []const u8): ! {
        if (old := _.canned_auth_code) unsafe { alloc.free(old); }
        _.canned_auth_code = unsafe { alloc.dupe(u8, code) }?;
    }

    fn presentUserUrl(*_, alloc: std.mem.Allocator, url: []const u8, need_code: bool): ([]u8)! {
        if (old := _.last_presented_url) unsafe { alloc.free(old); }
        _.last_presented_url = unsafe { alloc.dupe(u8, url) }?;
        _.last_needed_code = need_code;
        _.present_count += 1;
        if (!_.silent) std.debug.print("Please direct your browser to {s}\n", .{url});
        if (need_code) {
            if (code := _.canned_auth_code) return unsafe { alloc.dupe(u8, code) };
            return OAuthErr.UserError;
        }
        return unsafe { alloc.alloc(u8, 0) };
    }

    fn deinit(*_, alloc: std.mem.Allocator) {
        if (u := _.custom_redirect_uri) unsafe { alloc.free(u); }
        if (c := _.canned_auth_code) unsafe { alloc.free(c); }
        if (p := _.last_presented_url) unsafe { alloc.free(p); }
        _.custom_redirect_uri = null;
        _.canned_auth_code = null;
        _.last_presented_url = null;
    }
}

pub struct AuthenticatorDelegate {
    device: DeviceFlowDelegate = DeviceFlowDelegate.initDefault(),
    installed: InstalledFlowDelegate = InstalledFlowDelegate.initDefault(),

    static fn initDefault(): AuthenticatorDelegate { return AuthenticatorDelegate{}; }
    fn deinit(*_, alloc: std.mem.Allocator) { _.device.deinit(alloc); _.installed.deinit(alloc); }
}
