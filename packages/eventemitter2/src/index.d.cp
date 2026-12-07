// Type definitions for CP

import { DEFAULT_MAX_LISTENERS, DEFAULT_DELIMITER, EVENT_NEW_LISTENER, EVENT_REMOVE_LISTENER, EVENT_ERROR, EmitterError, PayloadPair, EventPayload, AsyncOutcome, ListenerFn, AsyncListenerFn, FilterFn, EmitterOptions, ListenerOptions, ListenerEntry, AnyListenerEntry, ListenerHandle, MemoryLeakWarning, WaitForOptions, WaitForState, WaitForEntry, EventMapping, EmitAsyncResult } from "./types.cp";
import { TreeNode, ListenerTree, splitNamespace, joinNamespace, matchPattern } from "./tree.cp";
import { ForwardBinding, ForwardEmitFn, TargetObserver, ObserverManager, forwardTrampoline } from "./observer.cp";
import { EventEmitter2 } from "./emitter.cp";
export fn createEmitter(alloc: std.mem.Allocator): !EventEmitter2;
export fn onceEvent(emitter: &mut EventEmitter2, event: &[]u8, opts: WaitForOptions, now_ms: u64): !u64;
