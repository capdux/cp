// PooledResource, PooledResourceState, ResourceLoan, Deferred/ResourceRequest, and DefaultEvictor
// Ported from lib/PooledResourceStateEnum.js, lib/PooledResource.js,
// lib/ResourceLoan.js, lib/Deferred.js, lib/ResourceRequest.js, and lib/DefaultEvictor.js
import { PoolError } from "./errors.cp";
import { PoolOptions } from "./options.cp";

pub enum PooledResourceState {
    allocated,
    idle,
    invalid,
    returning,
    validation,
}

/// Wrapper tracking lifecycle timestamps and state for a single pooled resource.
pub struct PooledResource<T> {
    id: u64,
    obj: T,
    state: PooledResourceState,
    creation_time_ms: i64,
    last_return_time_ms: i64?,
    last_borrow_time_ms: i64?,
    last_idle_time_ms: i64?,
    borrow_count: u64,

    pub static fn init(id: u64, resource: T, now_ms: i64): PooledResource<T> {
        return PooledResource<T>{
            id: id,
            obj: resource,
            state: PooledResourceState.idle,
            creation_time_ms: now_ms,
            last_return_time_ms: null,
            last_borrow_time_ms: null,
            last_idle_time_ms: now_ms,
            borrow_count: 0,
        };
    }

    pub fn allocate(*_, now_ms: i64) {
        _.last_borrow_time_ms = now_ms;
        _.borrow_count += 1;
        _.state = PooledResourceState.allocated;
    }

    pub fn deallocate(*_, now_ms: i64) {
        _.last_return_time_ms = now_ms;
        _.state = PooledResourceState.idle;
    }

    pub fn invalidate(*_) {
        _.state = PooledResourceState.invalid;
    }

    pub fn markValidation(*_) {
        _.state = PooledResourceState.validation;
    }

    pub fn markIdle(*_, now_ms: i64) {
        _.last_idle_time_ms = now_ms;
        _.state = PooledResourceState.idle;
    }

    pub fn markReturning(*_) {
        _.state = PooledResourceState.returning;
    }

    pub fn isIdle(): bool {
        return _.state == PooledResourceState.idle;
    }

    pub fn isAllocated(): bool {
        return _.state == PooledResourceState.allocated;
    }

    pub fn idleDurationMs(now_ms: i64): i64 {
        const since_ms = _.last_idle_time_ms ?? _.creation_time_ms;
        if (now_ms <= since_ms) return 0;
        return now_ms - since_ms;
    }
}

pub enum DeferredState {
    pending,
    resolved,
    rejected,
}

/// Tracks an active resource loan from the pool to a client (mirrors lib/ResourceLoan.js).
pub struct ResourceLoan<T> {
    resource_id: u64,
    obj: T,
    creation_timestamp_ms: i64,
    state: DeferredState,

    pub static fn init(resource_id: u64, obj: T, now_ms: i64): ResourceLoan<T> {
        return ResourceLoan<T>{
            resource_id: resource_id,
            obj: obj,
            creation_timestamp_ms: now_ms,
            state: DeferredState.pending,
        };
    }

    pub fn resolve(*_) {
        if (_.state == DeferredState.pending) {
            _.state = DeferredState.resolved;
        }
    }

    pub fn reject(*_) {
        if (_.state == DeferredState.pending) {
            _.state = DeferredState.rejected;
        }
    }

    pub fn isActive(): bool {
        return _.state == DeferredState.pending;
    }
}

/// Represents a queued client waiting for a resource, with optional acquire TTL.
/// Mirrors `Deferred` + `ResourceRequest` from lib/Deferred.js and lib/ResourceRequest.js.
pub struct ResourceRequest<T> {
    id: u64,
    priority: usize,
    creation_timestamp_ms: i64,
    ttl_ms: i64?,
    state: DeferredState,
    resolved_value: T?,
    reject_error: PoolError?,

    pub static fn init(id: u64, priority: usize, ttl_ms: i64?, now_ms: i64): PoolError!ResourceRequest<T> {
        if (ttl := ttl_ms) {
            if (ttl <= 0) return err.InvalidTimeout;
        }
        return ResourceRequest<T>{
            id: id,
            priority: priority,
            creation_timestamp_ms: now_ms,
            ttl_ms: ttl_ms,
            state: DeferredState.pending,
            resolved_value: null,
            reject_error: null,
        };
    }

    pub fn isPending(): bool {
        return _.state == DeferredState.pending;
    }

    pub fn isResolved(): bool {
        return _.state == DeferredState.resolved;
    }

    pub fn isRejected(): bool {
        return _.state == DeferredState.rejected;
    }

    pub fn isExpired(now_ms: i64): bool {
        if (_.state != DeferredState.pending) return false;
        if (ttl := _.ttl_ms) {
            return (now_ms - _.creation_timestamp_ms) >= ttl;
        }
        return false;
    }

    pub fn resolve(*_, value: T) {
        if (_.state != DeferredState.pending) return;
        _.state = DeferredState.resolved;
        _.resolved_value = value;
    }

    pub fn reject(*_, reason: PoolError) {
        if (_.state != DeferredState.pending) return;
        _.state = DeferredState.rejected;
        _.reject_error = reason;
    }

    pub fn fireTimeout(*_) {
        _.reject(PoolError.TimeoutError);
    }

    pub fn result(): PoolError!T {
        return switch (_.state) {
            DeferredState.pending => return err.RequestPending,
            DeferredState.resolved => return _.resolved_value.?,
            DeferredState.rejected => return _.reject_error ?? PoolError.TimeoutError,
        };
    }
}

/// Default idle eviction policy (mirrors lib/DefaultEvictor.js).
pub struct DefaultEvictor {
    pub static fn shouldEvict(
        config: PoolOptions,
        idle_time: i64,
        available_objects_count: usize,
    ): bool {
        if (
            config.soft_idle_timeout_ms > 0 &&
            config.soft_idle_timeout_ms < idle_time &&
            config.min < available_objects_count
        ) {
            return true;
        }
        if (config.idle_timeout_ms < idle_time) {
            return true;
        }
        return false;
    }
}
