const std = @import("std");
import { strEq } from "cap:ascii";
import { EventPayload, EventMapping, EmitterError } from "./types.cp";

pub type ForwardEmitFn = *const fn ((*anyopaque)?, []const u8, EventPayload) void;

/// Context block owned by an ObserverLink to forward a single event from a target
/// emitter back to the host emitter under an optional mapped/prefixed event name.
pub struct ForwardBinding {
    host_ptr: (*anyopaque)?,
    forward_fn: ForwardEmitFn,
    source_event: []u8,
    target_event: []u8,
    listener_id: u64,
}

/// Callback registered on a target emitter that forwards the emitted payload to the host.
pub fn forwardTrampoline(ctx: (*anyopaque)?, _: []const u8, payload: EventPayload) {
    const raw = ctx orelse return;
    const binding: *ForwardBinding = unsafe { @ptrCast(@alignCast(raw)) };
    binding.forward_fn(binding.host_ptr, binding.target_event, payload);
}

/// Represents an active `listenTo` observation link against a target emitter.
pub struct TargetObserver {
    alloc: std.mem.Allocator,
    target_ptr: (*anyopaque)?,
    bindings: std.ArrayListUnmanaged(*ForwardBinding) = .empty,

    pub static fn init(alloc: std.mem.Allocator, target_ptr: (*anyopaque)?): TargetObserver {
        return TargetObserver {
            alloc: alloc,
            target_ptr: target_ptr,
        };
    }

    pub fn deinit(*_) {
        for (b of _.bindings.items) {
            unsafe { _.alloc.free(b.source_event); }
            unsafe { _.alloc.free(b.target_event); }
            unsafe { _.alloc.destroy(b); }
        }
        _.bindings.deinit(_.alloc);
    }

    pub fn addBinding(
        *_,
        host_ptr: (*anyopaque)?,
        forward_fn: ForwardEmitFn,
        source_event: []const u8,
        target_event: []const u8,
    ): !*ForwardBinding {
        let b = try unsafe { _.alloc.create(ForwardBinding) };
        errdefer { unsafe { _.alloc.destroy(b); } }
        const src_dup = try unsafe { _.alloc.dupe(u8, source_event) };
        errdefer { unsafe { _.alloc.free(src_dup); } }
        const dst_dup = try unsafe { _.alloc.dupe(u8, target_event) };
        errdefer { unsafe { _.alloc.free(dst_dup); } }
        b.* = ForwardBinding {
            host_ptr: host_ptr,
            forward_fn: forward_fn,
            source_event: src_dup,
            target_event: dst_dup,
            listener_id: 0,
        };
        try _.bindings.append(_.alloc, b);
        return b;
    }

    pub fn removeBindingsForEvent(*_, event_filter: ([]const u8)?, removed_ids: *std.ArrayListUnmanaged(u64)): !void {
        let i: usize = 0;
        while (i < _.bindings.items.len) {
            const b = _.bindings.items[i];
            const matches = if (ev := event_filter) (strEq(b.source_event, ev) || strEq(b.target_event, ev)) else true;
            if (matches) {
                try removed_ids.append(_.alloc, b.listener_id);
                unsafe { _.alloc.free(b.source_event); }
                unsafe { _.alloc.free(b.target_event); }
                unsafe { _.alloc.destroy(b); }
                * = _.bindings.orderedRemove(i);
            } else {
                i += 1;
            }
        }
    }

    pub fn isEmpty(): bool {
        return _.bindings.items.len == 0;
    }

    pub fn bindingCount(): usize {
        return _.bindings.items.len;
    }
}

/// Manages all `TargetObserver` instances for an `EventEmitter2` (mirrors `listenTo` / `stopListeningTo`).
pub struct ObserverManager {
    alloc: std.mem.Allocator,
    observers: std.ArrayListUnmanaged(TargetObserver) = .empty,

    pub static fn init(alloc: std.mem.Allocator): ObserverManager {
        return ObserverManager { alloc: alloc };
    }

    pub fn deinit(*_) {
        for (i of 0.._.observers.items.len) {
            _.observers.items[i].deinit();
        }
        _.observers.deinit(_.alloc);
    }

    pub fn findTargetIndex(target_ptr: (*anyopaque)?): usize? {
        for (i of 0.._.observers.items.len) {
            if (_.observers.items[i].target_ptr == target_ptr) return i;
        }
        return null;
    }

    pub fn getOrCreateObserver(*_, target_ptr: (*anyopaque)?): !*TargetObserver {
        if (idx := _.findTargetIndex(target_ptr)) {
            return &_.observers.items[idx];
        }
        try _.observers.append(_.alloc, TargetObserver.init(_.alloc, target_ptr));
        return &_.observers.items[_.observers.items.len - 1];
    }

    pub fn removeObserverIfEmpty(*_, target_ptr: (*anyopaque)?) {
        if (idx := _.findTargetIndex(target_ptr)) {
            if (_.observers.items[idx].isEmpty()) {
                _.observers.items[idx].deinit();
                * = _.observers.orderedRemove(idx);
            }
        }
    }

    pub fn observerCount(): usize {
        return _.observers.items.len;
    }

    pub fn totalBindings(): usize {
        let total: usize = 0;
        for (obs of _.observers.items) {
            total += obs.bindingCount();
        }
        return total;
    }

    /// Formats a prefixed event name (`prefix + delimiter + name`) when prefix is non-empty.
    pub static fn formatMappedEvent(
        alloc: std.mem.Allocator,
        base_name: []const u8,
        prefix: ([]const u8)?,
        delimiter: []const u8,
    ): ![]u8 {
        if (p := prefix) {
            if (p.len > 0) {
                return try std.fmt.allocPrint(alloc, "{s}{s}{s}", .{ p, delimiter, base_name });
            }
        }
        return try unsafe { alloc.dupe(u8, base_name) };
    }

    /// Builds a slice of `EventMapping` where source and target event names are identical.
    pub static fn identityMappings(alloc: std.mem.Allocator, events: []const []const u8): ![]EventMapping {
        let out = try unsafe { alloc.alloc(EventMapping, events.len) };
        for (i of 0..events.len) {
            out[i] = EventMapping {
                source_event: events[i],
                target_event: events[i],
            };
        }
        return out;
    }
}
