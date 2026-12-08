// Simple all-in-one password/secret manager (v1 compatibility API).
const std = @import("std");
import {
    KeyringError,
    StoreConfig,
    CredentialStore,
    setDefaultStore,
    hasDefaultStore,
    getDefaultStorePtr,
    setLastError,
} from "./core.cp";

let g_v1_initialized: bool = false;
let g_v1_init_ok: bool = false;

fn initCredentialStore(): !void {
    if (g_v1_initialized) {
        if (g_v1_init_ok) {
            return;
        }
        return KeyringError.Invalid;
    }
    g_v1_initialized = true;
    const os_tag = @import("builtin").os.tag;
    const store_name: []const u8 = switch (os_tag) {
        .macos => "apple-keychain",
        .windows => "windows-credential-manager",
        .linux, .freebsd, .openbsd, .netbsd => "secret-service",
        else => {
            g_v1_init_ok = false;
            setLastError("Invalid", "platform", "must be macOS, Windows, or a non-iOS, non-Android *nix variant");
            return KeyringError.Invalid;
        },
    };
    if (!hasDefaultStore()) {
        const store = CredentialStore.init(std.heap.page_allocator, store_name, StoreConfig.default());
        setDefaultStore(store);
    }
    g_v1_init_ok = true;
}

pub fn resetV1InitState() {
    g_v1_initialized = false;
    g_v1_init_ok = false;
}

pub struct Entry {
    pub service: []const u8,
    pub username: []const u8,

    pub static fn init(service: []const u8, username: []const u8): !Entry {
        if (service.len == 0 or username.len == 0) {
            setLastError("Invalid", "entry", "service and username must be non-empty");
            return KeyringError.Invalid;
        }
        initCredentialStore() catch {
            return KeyringError.NoDefaultStore;
        };
        if (!hasDefaultStore()) {
            return KeyringError.NoDefaultStore;
        }
        return Entry{
            .service = service,
            .username = username,
        };
    }

    pub static fn storeStatus(): !void {
        try initCredentialStore();
    }

    pub fn setPassword(password: []const u8): !void {
        const store = getDefaultStorePtr() orelse return KeyringError.NoDefaultStore;
        try store.setSecret(_.service, _.username, password, true);
    }

    pub fn setSecret(secret: []const u8): !void {
        const store = getDefaultStorePtr() orelse return KeyringError.NoDefaultStore;
        try store.setSecret(_.service, _.username, secret, false);
    }

    pub fn getPassword(allocator: std.mem.Allocator): ![]u8 {
        const store = getDefaultStorePtr() orelse return KeyringError.NoDefaultStore;
        return store.getPassword(allocator, _.service, _.username);
    }

    pub fn getSecret(allocator: std.mem.Allocator): ![]u8 {
        const store = getDefaultStorePtr() orelse return KeyringError.NoDefaultStore;
        return store.getSecret(allocator, _.service, _.username);
    }

    pub fn deleteCredential(): !void {
        const store = getDefaultStorePtr() orelse return KeyringError.NoDefaultStore;
        try store.deleteCredential(_.service, _.username);
    }
}
