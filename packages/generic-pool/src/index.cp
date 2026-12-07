// Source: npm/generic-pool@3.9.0 (https://github.com/coopernurse/node-pool, MIT) | Upstream LOC: 1617 -> CP LOC: 1449 (89.6%)
const std = @import("std");

export {
    PoolError,
    PoolEventKind,
    PoolEvent,
    errorName,
} from "./errors.cp";

export {
    ListNode,
    DoublyLinkedList,
    DoublyLinkedListIterator,
    Deque,
} from "./deque.cp";

export {
    Queue,
    PriorityQueue,
} from "./priority_queue.cp";

export {
    PoolDefaults,
    PoolOptions,
    Factory,
    validateFactory,
    nowMillis,
} from "./options.cp";

export {
    PooledResourceState,
    PooledResource,
    DeferredState,
    ResourceLoan,
    ResourceRequest,
    DefaultEvictor,
} from "./resource.cp";

export {
    PoolStats,
    AcquireOutcome,
    Pool,
} from "./pool.cp";

import { PoolError } from "./errors.cp";
import { PoolOptions, Factory } from "./options.cp";
import { Pool } from "./pool.cp";

/// Factory helper matching upstream `genericPool.createPool(factory, config)`.
pub fn createPool(
    comptime T: type,
    allocator: std.mem.Allocator,
    factory: Factory<T>,
    options: PoolOptions,
): PoolError!Pool<T> {
    return Pool<T>.init(allocator, factory, options);
}
