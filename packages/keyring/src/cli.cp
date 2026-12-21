// Connections to available keyring stores (CLI / multi-backend selection API).
const std = @import("std");
import {
    KeyringError,
    StoreConfig,
    CredentialStore,
    setDefaultStore,
    unsetDefaultStore,
    getDefaultStoreName,
    setLastError,
} from "./core.cp";

pub const NAMED_STORES: [9][]const u8 = .{
    "android",
    "keychain",
    "keyutils",
    "protected",
    "sample",
    "secret-service",
    "dbus-secret-service",
    "sqlite",
    "windows",
};

fn asciiEqIgnoreCase(a: []const u8, b: []const u8): bool {
    return std.ascii.eqlIgnoreCase(a, b);
}

pub fn useNamedStore(allocator: std.mem.Allocator, name: []const u8): !void {
    let modifiers = std.StringHashMap([]const u8).init(allocator);
    defer modifiers.deinit();
    if (asciiEqIgnoreCase(name, "sample")) {
        modifiers.put("persist", "true") catch return KeyringError.OutOfMemory;
        try useSampleStore(allocator, &modifiers);
        return;
    }
    try useNamedStoreWithModifiers(allocator, name, &modifiers);
}

pub fn useNamedStoreWithModifiers(
    allocator: std.mem.Allocator,
    name: []const u8,
    modifiers: *const std.StringHashMap([]const u8),
): !void {
    if (asciiEqIgnoreCase(name, "android")) {
        try useAndroidNativeStore(allocator, modifiers);
        return;
    }
    if (asciiEqIgnoreCase(name, "keychain")) {
        try useAppleKeychainStore(allocator, modifiers);
        return;
    }
    if (asciiEqIgnoreCase(name, "keyutils")) {
        try useLinuxKeyutilsStore(allocator, modifiers);
        return;
    }
    if (asciiEqIgnoreCase(name, "protected")) {
        try useAppleProtectedStore(allocator, modifiers);
        return;
    }
    if (asciiEqIgnoreCase(name, "sample")) {
        try useSampleStore(allocator, modifiers);
        return;
    }
    if (asciiEqIgnoreCase(name, "secret-service") or asciiEqIgnoreCase(name, "zbus-secret-service")) {
        try useZbusSecretServiceStore(allocator, modifiers);
        return;
    }
    if (asciiEqIgnoreCase(name, "dbus-secret-service")) {
        try useDbusSecretServiceStore(allocator, modifiers);
        return;
    }
    if (asciiEqIgnoreCase(name, "sqlite")) {
        try useSqliteStore(allocator, modifiers);
        return;
    }
    if (asciiEqIgnoreCase(name, "windows")) {
        try useWindowsNativeStore(allocator, modifiers);
        return;
    }
    setLastError("Invalid", name, "must be one of: android, keychain, keyutils, protected, sample, secret-service, dbus-secret-service, sqlite, windows");
    return KeyringError.Invalid;
}

pub fn useNativeStore(allocator: std.mem.Allocator, prefer_secret_service: bool): !void {
    const os_tag = @import("builtin").os.tag;
    switch (os_tag) {
        .macos => try useNamedStore(allocator, "keychain"),
        .windows => try useNamedStore(allocator, "windows"),
        .linux => {
            if (prefer_secret_service) {
                try useNamedStore(allocator, "secret-service");
            } else {
                try useNamedStore(allocator, "keyutils");
            }
        },
        .freebsd, .openbsd => try useNamedStore(allocator, "secret-service"),
        else => try useNamedStore(allocator, "sample"),
    }
}

pub fn useSampleStore(allocator: std.mem.Allocator, config: *const std.StringHashMap([]const u8)): !void {
    const cfg = StoreConfig.fromModifiers(config);
    setDefaultStore(CredentialStore.init(allocator, "sample", cfg));
}

pub fn useAppleKeychainStore(allocator: std.mem.Allocator, config: *const std.StringHashMap([]const u8)): !void {
    const os_tag = @import("builtin").os.tag;
    if (os_tag == .macos) {
        const cfg = StoreConfig.fromModifiers(config);
        setDefaultStore(CredentialStore.init(allocator, "keychain", cfg));
        return;
    }
    setLastError("NotSupportedByStore", "keychain", "The macOS keychain is only available on macOS");
    return KeyringError.NotSupportedByStore;
}

pub fn useAppleProtectedStore(allocator: std.mem.Allocator, config: *const std.StringHashMap([]const u8)): !void {
    const os_tag = @import("builtin").os.tag;
    if (os_tag == .macos or os_tag == .ios) {
        const cfg = StoreConfig.fromModifiers(config);
        setDefaultStore(CredentialStore.init(allocator, "protected", cfg));
        return;
    }
    setLastError("NotSupportedByStore", "protected", "The macOS Protected Data store is only available on macOS/iOS");
    return KeyringError.NotSupportedByStore;
}

pub fn useLinuxKeyutilsStore(allocator: std.mem.Allocator, config: *const std.StringHashMap([]const u8)): !void {
    const os_tag = @import("builtin").os.tag;
    if (os_tag == .linux) {
        const cfg = StoreConfig.fromModifiers(config);
        setDefaultStore(CredentialStore.init(allocator, "keyutils", cfg));
        return;
    }
    setLastError("NotSupportedByStore", "keyutils", "The keyutils store is only available on Linux");
    return KeyringError.NotSupportedByStore;
}

pub fn useDbusSecretServiceStore(allocator: std.mem.Allocator, config: *const std.StringHashMap([]const u8)): !void {
    const os_tag = @import("builtin").os.tag;
    if (os_tag == .linux or os_tag == .freebsd or os_tag == .openbsd or os_tag == .netbsd) {
        const cfg = StoreConfig.fromModifiers(config);
        setDefaultStore(CredentialStore.init(allocator, "dbus-secret-service", cfg));
        return;
    }
    setLastError("NotSupportedByStore", "dbus-secret-service", "The dbus Secret Service store is only available on *nix operating systems");
    return KeyringError.NotSupportedByStore;
}

pub fn useZbusSecretServiceStore(allocator: std.mem.Allocator, config: *const std.StringHashMap([]const u8)): !void {
    const os_tag = @import("builtin").os.tag;
    if (os_tag == .linux or os_tag == .freebsd or os_tag == .openbsd or os_tag == .netbsd) {
        const cfg = StoreConfig.fromModifiers(config);
        setDefaultStore(CredentialStore.init(allocator, "zbus-secret-service", cfg));
        return;
    }
    setLastError("NotSupportedByStore", "zbus-secret-service", "The zbus Secret Service store is only available on *nix operating systems");
    return KeyringError.NotSupportedByStore;
}

pub fn useWindowsNativeStore(allocator: std.mem.Allocator, config: *const std.StringHashMap([]const u8)): !void {
    const os_tag = @import("builtin").os.tag;
    if (os_tag == .windows) {
        const cfg = StoreConfig.fromModifiers(config);
        setDefaultStore(CredentialStore.init(allocator, "windows", cfg));
        return;
    }
    setLastError("NotSupportedByStore", "windows", "The Windows credential store is only available on Windows");
    return KeyringError.NotSupportedByStore;
}

pub fn useAndroidNativeStore(allocator: std.mem.Allocator, config: *const std.StringHashMap([]const u8)): !void {
    * = allocator;
    * = config;
    setLastError("NotSupportedByStore", "android", "The Android native store is only available on Android");
    return KeyringError.NotSupportedByStore;
}

pub fn useSqliteStore(allocator: std.mem.Allocator, config: *const std.StringHashMap([]const u8)): !void {
    const os_tag = @import("builtin").os.tag;
    if (os_tag != .ios) {
        const cfg = StoreConfig.fromModifiers(config);
        setDefaultStore(CredentialStore.init(allocator, "sqlite", cfg));
        return;
    }
    setLastError("NotSupportedByStore", "sqlite", "The sqlite store is not available on iOS or Android");
    return KeyringError.NotSupportedByStore;
}

pub fn releaseStore() {
    unsetDefaultStore();
}

pub fn storeInfo(allocator: std.mem.Allocator): ![]u8 {
    if (name := getDefaultStoreName()) {
        return std.fmt.allocPrint(allocator, "Store({s})", .{name}) catch return KeyringError.OutOfMemory;
    }
    return unsafe { allocator.dupe(u8, "None") } catch return KeyringError.OutOfMemory;
}

pub fn internalize(allocator: std.mem.Allocator, config: (*const std.StringHashMap([]const u8))?): !std.StringHashMap([]const u8) {
    let out = std.StringHashMap([]const u8).init(allocator);
    if (cfg := config) {
        let it = cfg.iterator();
        while (entry := it.next()) {
            out.put(entry.key_ptr.*, entry.value_ptr.*) catch {
                out.deinit();
                return KeyringError.OutOfMemory;
            };
        }
    }
    return out;
}
