// Core generic resource pool implementation (ported from lib/Pool.js)
const std = @import("std");
import { PoolError, PoolEvent, PoolEventKind } from "./errors.cp";
import { Deque } from "./deque.cp";
import { PriorityQueue } from "./priority_queue.cp";
import { PoolOptions, Factory, validateFactory, nowMillis } from "./options.cp";
import {
    PooledResource,
    PooledResourceState,
    ResourceLoan,
    ResourceRequest,
    DefaultEvictor,
} from "./resource.cp";

pub struct PoolStats {
    created: u64 = 0,
    destroyed: u64 = 0,
    acquired: u64 = 0,
    released: u64 = 0,
    evicted: u64 = 0,
    timed_out: u64 = 0,
    validation_failed: u64 = 0,
}

/// Outcome of an `acquireOrEnqueue` call: either an immediately lent resource or a queued request ID.
pub struct AcquireOutcome<T> {
    resource: T?,
    request_id: u64?,

    pub fn isImmediate(): bool {
        return _.resource != null;
    }

    pub fn isQueued(): bool {
        return _.request_id != null;
    }
}

/// Generic resource pool supporting min/max capacity, priority queuing, FIFO/LIFO reuse,
/// borrow/return validation, idle eviction, drain, and clear (mirrors npm/generic-pool Pool).
pub struct Pool<T> {
    allocator: std.mem.Allocator,
    config: PoolOptions,
    factory: Factory<T>,
    all_objects: std.ArrayList(PooledResource<T>),
    available_objects: Deque<u64>,
    borrowed_loans: std.ArrayList(ResourceLoan<T>),
    waiting_clients: PriorityQueue<u64>,
    requests: std.ArrayList(ResourceRequest<T>),
    events: std.ArrayList(PoolEvent),
    stats_data: PoolStats,
    next_resource_id: u64,
    next_request_id: u64,
    started: bool,
    draining: bool,
    evictor_active: bool,
    last_eviction_ms: i64,

    pub static fn init(
        allocator: std.mem.Allocator,
        factory: Factory<T>,
        raw_options: PoolOptions,
    ): PoolError!Pool<T> {
        const cfg = raw_options.normalized();
        cfg.validate()?;
        validateFactory(T, factory, cfg)?;

        let waiting = PriorityQueue<u64>.init(allocator, cfg.priority_range) catch return err.OutOfMemory;
        errdefer waiting.deinit();

        let pool = Pool<T>{
            allocator: allocator,
            config: cfg,
            factory: factory,
            all_objects: .empty,
            available_objects: Deque<u64>.init(allocator),
            borrowed_loans: .empty,
            waiting_clients: waiting,
            requests: .empty,
            events: .empty,
            stats_data: PoolStats{},
            next_resource_id: 1,
            next_request_id: 1,
            started: false,
            draining: false,
            evictor_active: false,
            last_eviction_ms: 0,
        };

        if (cfg.autostart) {
            pool.start()?;
        }
        return pool;
    }

    pub fn deinit(*_) {
        // Destroy any remaining resources cleanly
        for (i of 0.._.all_objects.items.len) {
            _.factory.destroy(_.all_objects.items[i].obj);
            _.stats_data.destroyed += 1;
        }
        _.all_objects.deinit(_.allocator);
        _.available_objects.deinit();
        _.borrowed_loans.deinit(_.allocator);
        _.waiting_clients.deinit();
        _.requests.deinit(_.allocator);
        _.events.deinit(_.allocator);
    }

    // ------------------------------------------------------------------------
    // Internal helpers
    // ------------------------------------------------------------------------

    fn recordEvent(*_, kind: PoolEventKind, now_ms: i64, detail: []const u8) {
        _.events.append(_.allocator, PoolEvent{
            kind: kind,
            timestamp_ms: now_ms,
            detail: detail,
        }) catch {};
    }

    fn findObjectIndex(res_id: u64): usize? {
        for (i of 0.._.all_objects.items.len) {
            if (_.all_objects.items[i].id == res_id) return i;
        }
        return null;
    }

    fn findRequestIndex(req_id: u64): usize? {
        for (i of 0.._.requests.items.len) {
            if (_.requests.items[i].id == req_id) return i;
        }
        return null;
    }

    fn findLoanIndexByValue(resource: T): usize? {
        for (i of 0.._.borrowed_loans.items.len) {
            if (_.borrowed_loans.items[i].isActive() && std.meta.eql(_.borrowed_loans.items[i].obj, resource)) {
                return i;
            }
        }
        return null;
    }

    fn removeObjectById(*_, res_id: u64): T? {
        if (idx := _.findObjectIndex(res_id)) {
            const removed = _.all_objects.swapRemove(idx);
            return removed.obj;
        }
        return null;
    }

    fn destroyResourceById(*_, res_id: u64) {
        if (idx := _.findObjectIndex(res_id)) {
            _.all_objects.items[idx].invalidate();
            const removed = _.all_objects.swapRemove(idx);
            _.factory.destroy(removed.obj);
            _.stats_data.destroyed += 1;
        }
    }

    fn popAvailableId(*_): u64? {
        if (_.config.fifo) {
            return _.available_objects.shift();
        }
        return _.available_objects.pop();
    }

    fn addAvailableId(*_, res_id: u64, now_ms: i64): PoolError!void {
        if (idx := _.findObjectIndex(res_id)) {
            _.all_objects.items[idx].markIdle(now_ms);
        }
        _.available_objects.push(res_id) catch return err.OutOfMemory;
    }

    fn createResource(*_, now_ms: i64): PoolError!u64 {
        const obj = _.factory.create() catch |e| {
            _.recordEvent(PoolEventKind.factory_create_error, now_ms, "factory.create failed");
            return e;
        };
        const res_id = _.next_resource_id;
        _.next_resource_id += 1;
        const pooled = PooledResource<T>.init(res_id, obj, now_ms);
        _.all_objects.append(_.allocator, pooled) catch {
            _.factory.destroy(obj);
            return err.OutOfMemory;
        };
        _.stats_data.created += 1;
        return res_id;
    }

    fn loanResource(*_, res_id: u64, now_ms: i64): PoolError!T {
        const idx = _.findObjectIndex(res_id) ?? return err.ResourceNotBorrowed;
        _.all_objects.items[idx].allocate(now_ms);
        const obj = _.all_objects.items[idx].obj;
        _.borrowed_loans.append(_.allocator, ResourceLoan<T>.init(res_id, obj, now_ms)) catch return err.OutOfMemory;
        _.stats_data.acquired += 1;
        return obj;
    }

    fn ensureMinimum(*_, now_ms: i64): PoolError!void {
        if (_.draining) return;
        while (_.all_objects.items.len < _.config.min) {
            const res_id = _.createResource(now_ms)?;
            _.addAvailableId(res_id, now_ms)?;
        }
    }

    /// Dispatches available or newly created resources to pending waiting clients in priority order.
    fn dispense(*_, now_ms: i64) {
        _.expireWaitingRequests(now_ms);

        while (!_.waiting_clients.isEmpty()) {
            const req_id = _.waiting_clients.head() ?? break;
            const req_idx_opt = _.findRequestIndex(req_id);
            if (req_idx_opt == null) {
                * = _.waiting_clients.dequeue();
                continue;
            }
            const req_idx = req_idx_opt.?;
            if (!_.requests.items[req_idx].isPending()) {
                * = _.waiting_clients.dequeue();
                continue;
            }

            // Try to satisfy from idle pool first
            let dispatched = false;
            while (avail_id := _.popAvailableId()) {
                const obj_idx = _.findObjectIndex(avail_id) ?? continue;
                if (_.config.test_on_borrow) {
                    _.all_objects.items[obj_idx].markValidation();
                    if (!_.factory.validate(_.all_objects.items[obj_idx].obj)) {
                        _.stats_data.validation_failed += 1;
                        _.destroyResourceById(avail_id);
                        continue;
                    }
                }
                * = _.waiting_clients.dequeue();
                const lent = _.loanResource(avail_id, now_ms) catch {
                    _.requests.items[req_idx].reject(PoolError.OutOfMemory);
                    break;
                };
                _.requests.items[req_idx].resolve(lent);
                dispatched = true;
                break;
            }
            if (dispatched) continue;

            // Otherwise create a new resource if below max and not draining
            if (!_.draining && _.all_objects.items.len < _.config.max) {
                const new_id = _.createResource(now_ms) catch |e| {
                    * = _.waiting_clients.dequeue();
                    _.requests.items[req_idx].reject(e);
                    continue;
                };
                * = _.waiting_clients.dequeue();
                const lent = _.loanResource(new_id, now_ms) catch {
                    _.destroyResourceById(new_id);
                    _.requests.items[req_idx].reject(PoolError.OutOfMemory);
                    continue;
                };
                _.requests.items[req_idx].resolve(lent);
                continue;
            }

            // At max capacity and no idle resources available; stop dispensing
            break;
        }
    }

    // ------------------------------------------------------------------------
    // Public lifecycle API
    // ------------------------------------------------------------------------

    /// Starts the pool, creating up to `min` initial resources and enabling eviction.
    pub fn start(*_): PoolError!void {
        if (_.draining || _.started) return;
        _.started = true;
        if (_.config.eviction_run_interval_ms > 0) {
            _.evictor_active = true;
            _.last_eviction_ms = nowMillis();
        }
        _.ensureMinimum(nowMillis())?;
    }

    /// Acquires a resource immediately if available or creatable; otherwise returns `PoolError.TimeoutError`
    /// or `PoolError.PoolDraining`. For queued waiting with priority, use `acquireOrEnqueue`.
    pub fn acquire(*_, priority: usize): PoolError!T {
        return _.acquireAt(priority, nowMillis());
    }

    pub fn acquireAt(*_, priority: usize, now_ms: i64): PoolError!T {
        if (!_.started && !_.config.autostart) {
            _.start()?;
        }
        if (_.draining) return err.PoolDraining;
        * = priority;

        _.expireWaitingRequests(now_ms);

        // Try idle objects first (FIFO or LIFO according to config.fifo)
        while (avail_id := _.popAvailableId()) {
            const obj_idx = _.findObjectIndex(avail_id) ?? continue;
            if (_.config.test_on_borrow) {
                _.all_objects.items[obj_idx].markValidation();
                if (!_.factory.validate(_.all_objects.items[obj_idx].obj)) {
                    _.stats_data.validation_failed += 1;
                    _.destroyResourceById(avail_id);
                    continue;
                }
            }
            return _.loanResource(avail_id, now_ms);
        }

        // Create a new resource if under max capacity
        if (_.all_objects.items.len < _.config.max) {
            const new_id = _.createResource(now_ms)?;
            return _.loanResource(new_id, now_ms);
        }

        return err.TimeoutError;
    }

    /// Acquires a resource immediately if available/creatable, OR enqueues a prioritized
    /// `ResourceRequest<T>` into the waiting queue if the pool is at `max` capacity.
    pub fn acquireOrEnqueue(*_, priority: usize, now_ms: i64): PoolError!AcquireOutcome<T> {
        if (!_.started && !_.config.autostart) {
            _.start()?;
        }
        if (_.draining) return err.PoolDraining;

        _.expireWaitingRequests(now_ms);

        // Only serve immediately if no higher/equal waiting clients are already queued
        if (_.waiting_clients.isEmpty()) {
            while (avail_id := _.popAvailableId()) {
                const obj_idx = _.findObjectIndex(avail_id) ?? continue;
                if (_.config.test_on_borrow) {
                    _.all_objects.items[obj_idx].markValidation();
                    if (!_.factory.validate(_.all_objects.items[obj_idx].obj)) {
                        _.stats_data.validation_failed += 1;
                        _.destroyResourceById(avail_id);
                        continue;
                    }
                }
                const lent = _.loanResource(avail_id, now_ms)?;
                return AcquireOutcome<T>{ resource: lent, request_id: null };
            }

            if (_.all_objects.items.len < _.config.max) {
                const new_id = _.createResource(now_ms)?;
                const lent = _.loanResource(new_id, now_ms)?;
                return AcquireOutcome<T>{ resource: lent, request_id: null };
            }
        }

        // Enforce maxWaitingClients limit
        if (max_wait := _.config.max_waiting_clients) {
            if (_.pending() >= max_wait) {
                return err.MaxWaitingClientsExceeded;
            }
        }

        const req_id = _.next_request_id;
        _.next_request_id += 1;
        const req = ResourceRequest<T>.init(req_id, priority, _.config.acquire_timeout_ms, now_ms)?;
        _.requests.append(_.allocator, req) catch return err.OutOfMemory;
        _.waiting_clients.enqueue(req_id, priority) catch {
            * = _.requests.pop();
            return err.OutOfMemory;
        };
        return AcquireOutcome<T>{ resource: null, request_id: req_id };
    }

    /// Polls a previously queued request ID for its resolved resource or rejection error.
    pub fn pollRequest(*_, req_id: u64): PoolError!T {
        const idx = _.findRequestIndex(req_id) ?? return err.RequestNotFound;
        return _.requests.items[idx].result();
    }

    /// Returns true if `resource` is currently lent out by this pool.
    pub fn isBorrowedResource(resource: T): bool {
        return _.findLoanIndexByValue(resource) != null;
    }

    /// Releases a borrowed resource back to the pool, running `testOnReturn` if enabled,
    /// and immediately dispatching it to the highest-priority waiting client if any.
    pub fn release(*_, resource: T): PoolError!void {
        _.releaseAt(resource, nowMillis())?;
    }

    pub fn releaseAt(*_, resource: T, now_ms: i64): PoolError!void {
        const loan_idx = _.findLoanIndexByValue(resource) ?? return err.ResourceNotBorrowed;
        const loan = _.borrowed_loans.swapRemove(loan_idx);
        const res_id = loan.resource_id;
        _.stats_data.released += 1;

        const obj_idx = _.findObjectIndex(res_id) ?? return;
        _.all_objects.items[obj_idx].markReturning();

        if (_.config.test_on_return) {
            if (!_.factory.validate(_.all_objects.items[obj_idx].obj)) {
                _.stats_data.validation_failed += 1;
                _.destroyResourceById(res_id);
                _.ensureMinimum(now_ms) catch {};
                _.dispense(now_ms);
                return;
            }
        }

        _.all_objects.items[obj_idx].deallocate(now_ms);
        _.addAvailableId(res_id, now_ms)?;
        _.dispense(now_ms);
    }

    /// Destroys a currently borrowed resource instead of returning it to the idle queue.
    pub fn destroy(*_, resource: T): PoolError!void {
        _.destroyAt(resource, nowMillis())?;
    }

    pub fn destroyAt(*_, resource: T, now_ms: i64): PoolError!void {
        const loan_idx = _.findLoanIndexByValue(resource) ?? return err.ResourceNotBorrowed;
        const loan = _.borrowed_loans.swapRemove(loan_idx);
        _.destroyResourceById(loan.resource_id);
        _.ensureMinimum(now_ms) catch {};
        _.dispense(now_ms);
    }

    /// Runs an idle eviction sweep at `now_ms` (mirrors `Pool._evict()`), checking up to
    /// `num_tests_per_eviction_run` oldest idle objects and returning the number evicted.
    pub fn evict(*_, now_ms: i64): usize {
        const avail_count = _.available_objects.len();
        if (avail_count == 0) {
            _.last_eviction_ms = now_ms;
            return 0;
        }
        const tests_to_run = if (_.config.num_tests_per_eviction_run < avail_count)
            _.config.num_tests_per_eviction_run
        else
            avail_count;

        let evicted_count: usize = 0;
        let checked: usize = 0;
        while (checked < tests_to_run) {
            checked += 1;
            const res_id = _.available_objects.shift() ?? break;
            const obj_idx = _.findObjectIndex(res_id) ?? continue;
            const current_avail = _.available_objects.len() + 1;
            const idle_ms = _.all_objects.items[obj_idx].idleDurationMs(now_ms);
            if (DefaultEvictor.shouldEvict(_.config, idle_ms, current_avail)) {
                _.destroyResourceById(res_id);
                _.stats_data.evicted += 1;
                evicted_count += 1;
                _.recordEvent(PoolEventKind.resource_evicted, now_ms, "idle resource evicted");
            } else {
                // Keep resource in idle queue (back of queue so next sweep inspects others)
                _.available_objects.push(res_id) catch {};
            }
        }

        _.last_eviction_ms = now_ms;
        if (evicted_count > 0 && !_.draining) {
            _.ensureMinimum(now_ms) catch {};
        }
        return evicted_count;
    }

    /// Checks if the configured `eviction_run_interval_ms` has elapsed and runs `evict` if due.
    pub fn maybeEvict(*_, now_ms: i64): usize {
        if (!_.evictor_active || _.config.eviction_run_interval_ms <= 0) return 0;
        if (now_ms - _.last_eviction_ms >= _.config.eviction_run_interval_ms) {
            return _.evict(now_ms);
        }
        return 0;
    }

    /// Expires any pending waiting requests whose `acquire_timeout_ms` has elapsed.
    pub fn expireWaitingRequests(*_, now_ms: i64): usize {
        let expired: usize = 0;
        for (i of 0.._.requests.items.len) {
            if (_.requests.items[i].isExpired(now_ms)) {
                _.requests.items[i].fireTimeout();
                _.stats_data.timed_out += 1;
                expired += 1;
                _.recordEvent(PoolEventKind.request_timed_out, now_ms, "acquire timed out");
            }
        }
        return expired;
    }

    /// Puts the pool into draining mode: no new acquires are accepted, evictor stops,
    /// and returns true when all borrowed resources are returned and waiting requests settled.
    pub fn drain(*_): bool {
        _.draining = true;
        _.evictor_active = false;
        const settled = _.allResourceRequestsSettled() && _.allResourcesReturned();
        if (settled) {
            _.recordEvent(PoolEventKind.pool_drained, nowMillis(), "pool drained");
        }
        return settled;
    }

    pub fn allResourceRequestsSettled(): bool {
        for (i of 0.._.requests.items.len) {
            if (_.requests.items[i].isPending()) return false;
        }
        return true;
    }

    pub fn allResourcesReturned(): bool {
        return _.borrowed_loans.items.len == 0;
    }

    /// Destroys all currently idle resources in the pool (mirrors `Pool.clear()`).
    pub fn clear(*_): usize {
        _.evictor_active = false;
        let destroyed_now: usize = 0;
        while (res_id := _.available_objects.shift()) {
            _.destroyResourceById(res_id);
            destroyed_now += 1;
        }
        _.recordEvent(PoolEventKind.pool_cleared, nowMillis(), "pool cleared");
        return destroyed_now;
    }

    /// Returns true if the pool is ready to satisfy an acquire immediately without waiting.
    pub fn ready(): bool {
        if (_.draining) return false;
        return _.available() > 0 || _.size() < _.config.max;
    }

    // ------------------------------------------------------------------------
    // Introspection getters (mirroring upstream Pool.js getters)
    // ------------------------------------------------------------------------

    pub fn size(): usize {
        return _.all_objects.items.len;
    }

    pub fn available(): usize {
        return _.available_objects.len();
    }

    pub fn borrowed(): usize {
        return _.borrowed_loans.items.len;
    }

    pub fn pending(): usize {
        let count: usize = 0;
        for (i of 0.._.requests.items.len) {
            if (_.requests.items[i].isPending()) count += 1;
        }
        return count;
    }

    pub fn max(): usize {
        return _.config.max;
    }

    pub fn min(): usize {
        return _.config.min;
    }

    pub fn spareResourceCapacity(): usize {
        if (_.all_objects.items.len >= _.config.max) return 0;
        return _.config.max - _.all_objects.items.len;
    }

    pub fn isDraining(): bool {
        return _.draining;
    }

    pub fn stats(): PoolStats {
        return _.stats_data;
    }

    pub fn eventCount(): usize {
        return _.events.items.len;
    }
}
