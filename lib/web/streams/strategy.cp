// Source: Absorbed from /data/dev/capsurf/_ref/moli/moli-streams | Synced: 2026-12-03
// ============================================================================
// packages/web-streams/src/strategy.cp — Queuing Strategies & Backpressure
// ============================================================================

const std = @import("std");
import { StreamError } from "./errors.cp";

pub type ChunkSizeFn = fn (chunk: []const u8) f64;

@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum QueuingStrategyKind {
    Count,
    ByteLength,
    Custom,
}

/// Validates a WHATWG Streams high water mark (unrestricted double >= 0, +inf allowed, NaN / < 0 rejected).
pub fn validateHighWaterMark(value: f64): f64 ! StreamError {
    if (std.math.isNan(value)) {
        return StreamError.InvalidHighWaterMark;
    }
    if (value < 0.0) {
        return StreamError.InvalidHighWaterMark;
    }
    return value;
}

/// Validates the numeric result of a queuing strategy size algorithm (finite and >= 0).
pub fn validateQueueSize(value: f64): f64 ! StreamError {
    if (!std.math.isFinite(value)) {
        return StreamError.InvalidChunkSize;
    }
    if (value < 0.0) {
        return StreamError.InvalidChunkSize;
    }
    return value;
}

pub struct QueuingStrategy {
    kind: QueuingStrategyKind = QueuingStrategyKind.Count,
    high_water_mark: f64 = 1.0,
    size_fn: ChunkSizeFn? = null,

    static fn count(high_water_mark: f64): QueuingStrategy ! StreamError {
        const hwm = validateHighWaterMark(high_water_mark)?;
        return QueuingStrategy{
            kind: QueuingStrategyKind.Count,
            high_water_mark: hwm,
            size_fn: null,
        };
    }

    static fn byteLength(high_water_mark: f64): QueuingStrategy ! StreamError {
        const hwm = validateHighWaterMark(high_water_mark)?;
        return QueuingStrategy{
            kind: QueuingStrategyKind.ByteLength,
            high_water_mark: hwm,
            size_fn: null,
        };
    }

    static fn custom(high_water_mark: f64, size_fn: ChunkSizeFn): QueuingStrategy ! StreamError {
        const hwm = validateHighWaterMark(high_water_mark)?;
        return QueuingStrategy{
            kind: QueuingStrategyKind.Custom,
            high_water_mark: hwm,
            size_fn: size_fn,
        };
    }

    fn size(chunk: []const u8): f64 ! StreamError {
        switch (_.kind) {
            QueuingStrategyKind.Count => return 1.0,
            QueuingStrategyKind.ByteLength => return f64(chunk.len),
            QueuingStrategyKind.Custom => {
                if (cb := _.size_fn) {
                    const raw = cb(chunk);
                    return validateQueueSize(raw);
                }
                return 1.0;
            },
        }
    }
}

/// WHATWG CountQueuingStrategy({ highWaterMark })
pub fn CountQueuingStrategy(high_water_mark: f64): QueuingStrategy ! StreamError {
    return QueuingStrategy.count(high_water_mark);
}

/// WHATWG ByteLengthQueuingStrategy({ highWaterMark })
pub fn ByteLengthQueuingStrategy(high_water_mark: f64): QueuingStrategy ! StreamError {
    return QueuingStrategy.byteLength(high_water_mark);
}

/// Point-in-time snapshot of a stream controller's queuing strategy and backpressure state.
@[Copy, Clone, PartialEq, Debug, Hash]
pub struct StrategySnapshot {
    high_water_mark: f64 = 1.0,
    queue_total_size: f64 = 0.0,

    static fn init(high_water_mark: f64, queue_total_size: f64): StrategySnapshot {
        return StrategySnapshot{
            high_water_mark: high_water_mark,
            queue_total_size: queue_total_size,
        };
    }

    fn desiredSize(): f64 {
        return _.high_water_mark - _.queue_total_size;
    }

    fn hasCapacity(): bool {
        return _.desiredSize() > 0.0;
    }

    fn appliesBackpressure(): bool {
        return _.desiredSize() <= 0.0;
    }
}

/// Checked queue total size arithmetic matching WHATWG Streams clamping semantics.
@[Copy, Clone, PartialEq, Debug, Hash]
pub struct QueueTotalSize {
    value: f64 = 0.0,

    static fn zero(): QueueTotalSize {
        return QueueTotalSize{ value: 0.0 };
    }

    static fn fromStored(v: f64): QueueTotalSize {
        return QueueTotalSize{ value: v };
    }

    fn accumulate(entry_size: f64): QueueTotalSize {
        return QueueTotalSize{ value: _.value + entry_size };
    }

    fn clampNonNegative(): QueueTotalSize {
        if (std.math.isNan(_.value) || _.value <= 0.0) {
            return QueueTotalSize{ value: 0.0 };
        }
        return QueueTotalSize{ value: _.value };
    }

    fn subtract(entry_size: f64): QueueTotalSize {
        const diff = _.value - entry_size;
        if (std.math.isNan(diff) || diff <= 0.0) {
            return QueueTotalSize{ value: 0.0 };
        }
        return QueueTotalSize{ value: diff };
    }
}
