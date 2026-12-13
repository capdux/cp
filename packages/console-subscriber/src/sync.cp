// Synchronization primitives and command/flush signaling (src/sync.rs).

const std = @import("std");

/// Lock state for `SyncMutex` and `SyncRwLock` wrappers mirroring `src/sync.rs`.
pub struct SyncMutex {
    locked: bool = false,
    acquisitions: u64 = 0,
    contentions: u64 = 0,

    pub static fn init(): SyncMutex {
        return SyncMutex{};
    }

    pub fn tryLock(*_): bool {
        if (_.locked) {
            _.contentions += 1;
            return false;
        }
        _.locked = true;
        _.acquisitions += 1;
        return true;
    }

    pub fn unlock(*_) {
        _.locked = false;
    }

    pub fn isLocked(): bool {
        return _.locked;
    }

    pub fn acquisitionCount(): u64 {
        return _.acquisitions;
    }

    pub fn contentionCount(): u64 {
        return _.contentions;
    }
}

/// Reader-writer lock state tracker mirroring `src/sync.rs::RwLock`.
pub struct SyncRwLock {
    readers: u32 = 0,
    writer: bool = false,
    read_ops: u64 = 0,
    write_ops: u64 = 0,

    pub static fn init(): SyncRwLock {
        return SyncRwLock{};
    }

    pub fn tryRead(*_): bool {
        if (_.writer) return false;
        _.readers += 1;
        _.read_ops += 1;
        return true;
    }

    pub fn releaseRead(*_) {
        if (_.readers > 0) _.readers -= 1;
    }

    pub fn tryWrite(*_): bool {
        if (_.writer || _.readers > 0) return false;
        _.writer = true;
        _.write_ops += 1;
        return true;
    }

    pub fn releaseWrite(*_) {
        _.writer = false;
    }

    pub fn activeReaders(): u32 {
        return _.readers;
    }

    pub fn hasWriter(): bool {
        return _.writer;
    }
}

/// Cooperative flush coordination flag between `ConsoleLayer` producers and
/// the `Aggregator` consumer (mirrors `aggregator::Flush`).
pub struct FlushSignal {
    triggered: bool = false,
    flush_count: u64 = 0,
    high_watermark_hits: u64 = 0,

    pub static fn init(): FlushSignal {
        return FlushSignal{};
    }

    /// Trigger an immediate flush (e.g. when the event buffer approaches capacity).
    pub fn trigger(*_) {
        if (!_.triggered) {
            _.triggered = true;
            _.high_watermark_hits += 1;
        }
    }

    /// Check whether a flush has been requested and clear the flag.
    pub fn takeTriggered(*_): bool {
        const was = _.triggered;
        if (was) {
            _.triggered = false;
            _.flush_count += 1;
        }
        return was;
    }

    pub fn isPending(): bool {
        return _.triggered;
    }

    pub fn flushCount(): u64 {
        return _.flush_count;
    }
}

/// Commands dispatched from gRPC `Server` RPC handlers to the `Aggregator`.
pub enum AggregatorCommandTag: u8 {
    InstrumentWatch,
    TaskDetailsWatch,
    StateWatch,
    Pause,
    Resume,
}

pub struct AggregatorCommand {
    tag: AggregatorCommandTag = .Pause,
    subscriber_id: u64 = 0,
    target_task_id: u64 = 0,

    pub static fn pause(): AggregatorCommand {
        return AggregatorCommand{ tag: .Pause };
    }

    pub static fn resumeCmd(): AggregatorCommand {
        return AggregatorCommand{ tag: .Resume };
    }

    pub static fn watchUpdates(subscriber_id: u64): AggregatorCommand {
        return AggregatorCommand{ tag: .InstrumentWatch, subscriber_id: subscriber_id };
    }

    pub static fn watchTaskDetails(subscriber_id: u64, task_id: u64): AggregatorCommand {
        return AggregatorCommand{
            tag: .TaskDetailsWatch,
            subscriber_id: subscriber_id,
            target_task_id: task_id,
        };
    }

    pub static fn watchState(subscriber_id: u64): AggregatorCommand {
        return AggregatorCommand{ tag: .StateWatch, subscriber_id: subscriber_id };
    }
}

/// FIFO command queue connecting `Server` RPC endpoints to `Aggregator`.
pub struct CommandQueue {
    items_list: std.ArrayList(AggregatorCommand) = std.ArrayList(AggregatorCommand).empty,
    capacity: usize = 256,
    dropped: u64 = 0,

    pub static fn init(capacity: usize): CommandQueue {
        return CommandQueue{ capacity: if (capacity == 0) 1 else capacity };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.items_list.deinit(alloc);
    }

    pub fn push(*_, alloc: std.mem.Allocator, cmd: AggregatorCommand): bool! {
        if (_.items_list.items.len >= _.capacity) {
            _.dropped += 1;
            return false;
        }
        _.items_list.append(alloc, cmd)?;
        return true;
    }

    pub fn pop(*_): AggregatorCommand? {
        if (_.items_list.items.len == 0) return null;
        return _.items_list.orderedRemove(0);
    }

    pub fn len(): usize {
        return _.items_list.items.len;
    }

    pub fn isEmpty(): bool {
        return _.items_list.items.len == 0;
    }
}
