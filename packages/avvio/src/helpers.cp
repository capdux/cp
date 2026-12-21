// Upstream avvio/lib helpers: create-promise, validate-plugin, is-promise-like, is-bundled-or-typescript-plugin, debug, thenify
const std = @import("std");
import { strEq } from "cap:ascii";
import { ErrorCode, ErrorDetail, makePluginNotValid } from "./errors.cp";

/// Deferred promise state machine (port of avvio/lib/create-promise.js).
pub enum PromiseState {
    Pending,
    Resolved,
    Rejected,
}

pub struct DeferredPromise {
    state: PromiseState = .Pending,
    err_msg: ([]const u8)? = null,
    value_tag: i64 = 0,

    pub static fn create(): DeferredPromise {
        return DeferredPromise{};
    }

    pub fn resolve(*_, value_tag: i64) {
        if (_.state != .Pending) return;
        _.state = .Resolved;
        _.value_tag = value_tag;
    }

    pub fn reject(*_, reason: []const u8) {
        if (_.state != .Pending) return;
        _.state = .Rejected;
        _.err_msg = reason;
    }

    pub fn isPending(): bool {
        return _.state == .Pending;
    }

    pub fn isResolved(): bool {
        return _.state == .Resolved;
    }

    pub fn isRejected(): bool {
        return _.state == .Rejected;
    }
}

/// Plugin descriptor used for validation and ESM/TS default-export unwrapping
/// (port of avvio/lib/validate-plugin.js + is-bundled-or-typescript-plugin.js + is-promise-like.js).
pub enum PluginValueKind {
    Function,
    PromiseLike,
    EsmDefaultModule,
    Invalid,
}

pub struct PluginDescriptor {
    kind: PluginValueKind,
    type_name: []const u8 = "function",
    has_default_fn: bool = false,
    has_then: bool = false,
}

/// Returns true if the descriptor represents a thenable / Promise-like value.
pub fn isPromiseLike(desc: PluginDescriptor): bool {
    return desc.kind == .PromiseLike or desc.has_then;
}

/// Returns true if the descriptor is a transpiled TypeScript / CJS-ESM bundled plugin (`{ default: fn }`).
pub fn isBundledOrTypescriptPlugin(desc: PluginDescriptor): bool {
    return desc.kind == .EsmDefaultModule and desc.has_default_fn;
}

/// Validate a plugin descriptor (port of avvio/lib/validate-plugin.js).
pub fn validatePluginDescriptor(alloc: std.mem.Allocator, desc: PluginDescriptor): !ErrorDetail? {
    if (desc.kind == .Function or isPromiseLike(desc) or isBundledOrTypescriptPlugin(desc)) {
        return null;
    }
    return try makePluginNotValid(alloc, desc.type_name);
}

/// Structured debug logger (port of avvio/lib/debug.js).
pub struct DebugLogger {
    alloc: std.mem.Allocator,
    enabled: bool = false,
    entries: std.ArrayList([]u8),

    pub static fn init(alloc: std.mem.Allocator, enabled: bool): DebugLogger {
        return DebugLogger{
            alloc: alloc,
            enabled: enabled,
            entries: std.ArrayList([]u8).empty,
        };
    }

    pub fn deinit(*_) {
        for (i of 0.._.entries.items.len) {
            unsafe { _.alloc.free(_.entries.items[i]); }
        }
        _.entries.deinit(_.alloc);
    }

    pub fn log(*_, tag: []const u8, subject: []const u8): !void {
        if (!_.enabled) return;
        const line = try std.fmt.allocPrint(_.alloc, "avvio {s} {s}", .{ tag, subject });
        try _.entries.append(_.alloc, line);
    }

    pub fn count(): usize {
        return _.entries.items.len;
    }

    pub fn last(): ([]const u8)? {
        if (_.entries.items.len == 0) return null;
        return _.entries.items[_.entries.items.len - 1];
    }
}

/// Validate that none of the exposed hook names collide with existing attributes on a server object.
pub fn validateExposeKeys(
    existing_keys: []const []const u8,
    use_key: []const u8,
    after_key: []const u8,
    ready_key: []const u8,
    on_close_key: []const u8,
    close_key: []const u8,
): ([]const u8)? {
    const requested: [5][]const u8 = [ use_key, after_key, ready_key, on_close_key, close_key ];
    for (i of 0..requested.len) {
        for (j of 0..existing_keys.len) {
            if (strEq(requested[i], existing_keys[j])) {
                return requested[i];
            }
        }
    }
    return null;
}

/// Thenify state tracker (port of avvio/lib/thenify.js): guards against re-entrant `.then` resolution.
pub struct ThenifyGuard {
    in_then: bool = false,
    resolved: bool = false,

    pub fn begin(*_): bool {
        if (_.in_then) return false;
        _.in_then = true;
        return true;
    }

    pub fn finish(*_, ok: bool) {
        _.in_then = false;
        _.resolved = ok;
    }

    pub fn isActive(): bool {
        return _.in_then;
    }
}
