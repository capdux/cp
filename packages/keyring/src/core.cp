// Core credential store abstraction and in-memory / persistent sample store for keyring.
const std = @import("std");

pub const KeyringError = error{
    NoEntry,
    NoDefaultStore,
    Invalid,
    NotSupportedByStore,
    BadEncoding,
    TooLong,
    PlatformFailure,
    Ambiguous,
    OutOfMemory,
};

pub struct ErrorDetail {
    pub kind: []const u8,
    pub param: []const u8,
    pub message: []const u8,
}

pub struct StoreConfig {
    pub persist: bool,
    pub target: []const u8,
    pub path: []const u8,

    pub static fn default(): StoreConfig {
        return StoreConfig{
            .persist = false,
            .target = "",
            .path = "",
        };
    }

    pub static fn fromModifiers(modifiers: *const std.StringHashMap([]const u8)): StoreConfig {
        let cfg = StoreConfig.default();
        if (v := modifiers.get("persist")) {
            cfg.persist = std.mem.eql(u8, v, "true") or std.mem.eql(u8, v, "1");
        }
        if (v := modifiers.get("target")) {
            cfg.target = v;
        }
        if (v := modifiers.get("path")) {
            cfg.path = v;
        }
        return cfg;
    }
}

pub struct SecretRecord {
    pub service: []u8,
    pub username: []u8,
    pub data: []u8,
    pub is_text: bool,
}

pub struct CredentialStore {
    pub allocator: std.mem.Allocator,
    pub name: []const u8,
    pub config: StoreConfig,
    pub records: std.ArrayListUnmanaged(SecretRecord),

    pub static fn init(allocator: std.mem.Allocator, name: []const u8, config: StoreConfig): CredentialStore {
        return CredentialStore{
            .allocator = allocator,
            .name = name,
            .config = config,
            .records = std.ArrayListUnmanaged(SecretRecord).empty,
        };
    }

    pub fn deinit(*_) {
        let i: usize = 0;
        while (i < _.records.items.len) {
            const rec = _.records.items[i];
            unsafe { _.allocator.free(rec.service); }
            unsafe { _.allocator.free(rec.username); }
            unsafe { _.allocator.free(rec.data); }
            i += 1;
        }
        _.records.deinit(_.allocator);
    }

    pub fn findIndex(service: []const u8, username: []const u8): usize? {
        let i: usize = 0;
        while (i < _.records.items.len) {
            const rec = _.records.items[i];
            if (std.mem.eql(u8, rec.service, service) and std.mem.eql(u8, rec.username, username)) {
                return i;
            }
            i += 1;
        }
        return null;
    }

    pub fn setSecret(*_, service: []const u8, username: []const u8, secret: []const u8, is_text: bool): !void {
        if (service.len == 0 or username.len == 0) {
            return KeyringError.Invalid;
        }
        if (secret.len > 65536) {
            return KeyringError.TooLong;
        }
        const data_copy = unsafe { _.allocator.dupe(u8, secret) } catch return KeyringError.OutOfMemory;
        if (idx := _.findIndex(service, username)) {
            unsafe { _.allocator.free(_.records.items[idx].data); }
            _.records.items[idx].data = data_copy;
            _.records.items[idx].is_text = is_text;
            return;
        }
        const svc_copy = unsafe { _.allocator.dupe(u8, service) } catch {
            unsafe { _.allocator.free(data_copy); }
            return KeyringError.OutOfMemory;
        };
        const usr_copy = unsafe { _.allocator.dupe(u8, username) } catch {
            unsafe { _.allocator.free(data_copy); }
            unsafe { _.allocator.free(svc_copy); }
            return KeyringError.OutOfMemory;
        };
        _.records.append(_.allocator, SecretRecord{
            .service = svc_copy,
            .username = usr_copy,
            .data = data_copy,
            .is_text = is_text,
        }) catch {
            unsafe { _.allocator.free(data_copy); }
            unsafe { _.allocator.free(svc_copy); }
            unsafe { _.allocator.free(usr_copy); }
            return KeyringError.OutOfMemory;
        };
    }

    pub fn getSecret(allocator: std.mem.Allocator, service: []const u8, username: []const u8): ![]u8 {
        if (idx := _.findIndex(service, username)) {
            return unsafe { allocator.dupe(u8, _.records.items[idx].data) } catch return KeyringError.OutOfMemory;
        }
        return KeyringError.NoEntry;
    }

    pub fn getPassword(allocator: std.mem.Allocator, service: []const u8, username: []const u8): ![]u8 {
        if (idx := _.findIndex(service, username)) {
            const rec = _.records.items[idx];
            if (!std.unicode.utf8ValidateSlice(rec.data)) {
                return KeyringError.BadEncoding;
            }
            return unsafe { allocator.dupe(u8, rec.data) } catch return KeyringError.OutOfMemory;
        }
        return KeyringError.NoEntry;
    }

    pub fn deleteCredential(*_, service: []const u8, username: []const u8): !void {
        if (idx := _.findIndex(service, username)) {
            const rec = _.records.orderedRemove(idx);
            unsafe { _.allocator.free(rec.service); }
            unsafe { _.allocator.free(rec.username); }
            unsafe { _.allocator.free(rec.data); }
            return;
        }
        return KeyringError.NoEntry;
    }

    pub fn count(): usize {
        return _.records.items.len;
    }
}

let g_default_store: CredentialStore? = null;
let g_last_error: ErrorDetail? = null;

pub fn setLastError(kind: []const u8, param: []const u8, message: []const u8) {
    g_last_error = ErrorDetail{
        .kind = kind,
        .param = param,
        .message = message,
    };
}

pub fn getLastError(): ErrorDetail? {
    return g_last_error;
}

pub fn setDefaultStore(store: CredentialStore) {
    if (g_default_store != null) {
        g_default_store.?.deinit();
    }
    g_default_store = store;
    g_last_error = null;
}

pub fn unsetDefaultStore() {
    if (g_default_store != null) {
        g_default_store.?.deinit();
        g_default_store = null;
    }
}

pub fn hasDefaultStore(): bool {
    return g_default_store != null;
}

pub fn getDefaultStorePtr(): (*CredentialStore)? {
    if (g_default_store != null) {
        return &g_default_store.?;
    }
    return null;
}

pub fn getDefaultStoreName(): ([]const u8)? {
    if (s := g_default_store) {
        return s.name;
    }
    return null;
}
