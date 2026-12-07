// Source: npm/eventemitter2@6.4.9 (https://github.com/hij1nx/EventEmitter2, MIT) | Upstream LOC: 1630 -> CP LOC: 1536 (94.2%)
const std = @import("std");

import {
    DEFAULT_MAX_LISTENERS,
    DEFAULT_DELIMITER,
    EVENT_NEW_LISTENER,
    EVENT_REMOVE_LISTENER,
    EVENT_ERROR,
    EmitterError,
    PayloadPair,
    EventPayload,
    AsyncOutcome,
    ListenerFn,
    AsyncListenerFn,
    FilterFn,
    EmitterOptions,
    ListenerOptions,
    ListenerEntry,
    AnyListenerEntry,
    ListenerHandle,
    MemoryLeakWarning,
    WaitForOptions,
    WaitForState,
    WaitForEntry,
    EventMapping,
    EmitAsyncResult,
} from "./types.cp";

import {
    TreeNode,
    ListenerTree,
    splitNamespace,
    joinNamespace,
    matchPattern,
} from "./tree.cp";

import {
    ForwardBinding,
    ForwardEmitFn,
    TargetObserver,
    ObserverManager,
    forwardTrampoline,
} from "./observer.cp";

import { EventEmitter2 } from "./emitter.cp";

pub {
    DEFAULT_MAX_LISTENERS,
    DEFAULT_DELIMITER,
    EVENT_NEW_LISTENER,
    EVENT_REMOVE_LISTENER,
    EVENT_ERROR,
    EmitterError,
    PayloadPair,
    EventPayload,
    AsyncOutcome,
    ListenerFn,
    AsyncListenerFn,
    FilterFn,
    EmitterOptions,
    ListenerOptions,
    ListenerEntry,
    AnyListenerEntry,
    ListenerHandle,
    MemoryLeakWarning,
    WaitForOptions,
    WaitForState,
    WaitForEntry,
    EventMapping,
    EmitAsyncResult,
    TreeNode,
    ListenerTree,
    splitNamespace,
    joinNamespace,
    matchPattern,
    ForwardBinding,
    ForwardEmitFn,
    TargetObserver,
    ObserverManager,
    forwardTrampoline,
    EventEmitter2,
};

/// Creates a new `EventEmitter2` instance with default options.
pub fn createEmitter(alloc: std.mem.Allocator): !EventEmitter2 {
    return try EventEmitter2.init(alloc, EmitterOptions {});
}

/// Standalone `EventEmitter2.once(emitter, event, opts)` helper mirroring upstream `once()`.
pub fn onceEvent(emitter: *EventEmitter2, event: []const u8, opts: WaitForOptions, now_ms: u64): !u64 {
    return try emitter.waitFor(event, opts, now_ms);
}
