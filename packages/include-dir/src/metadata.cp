// Basic timestamp metadata for an embedded file (seconds + nanoseconds since UNIX_EPOCH).
const std = @import("std");

pub struct Duration {
    pub secs: u64,
    pub nanos: u32,

    pub static fn fromSecs(secs: u64): Duration {
        return Duration{ .secs = secs, .nanos = 0 };
    }

    pub static fn fromMillis(millis: u64): Duration {
        return Duration{
            .secs = millis / 1000,
            .nanos = @intCast((millis % 1000) * 1_000_000),
        };
    }

    pub static fn new(secs: u64, nanos: u32): Duration {
        const extra_secs: u64 = @intCast(nanos / 1_000_000_000);
        const rem_nanos: u32 = nanos % 1_000_000_000;
        return Duration{
            .secs = secs + extra_secs,
            .nanos = rem_nanos,
        };
    }

    pub fn asSecs(): u64 {
        return _.secs;
    }

    pub fn subsecNanos(): u32 {
        return _.nanos;
    }

    pub fn eql(other: Duration): bool {
        return _.secs == other.secs and _.nanos == other.nanos;
    }
}

pub struct Metadata {
    pub accessed_dur: Duration,
    pub created_dur: Duration,
    pub modified_dur: Duration,

    pub static fn new(accessed_dur: Duration, created_dur: Duration, modified_dur: Duration): Metadata {
        return Metadata{
            .accessed_dur = accessed_dur,
            .created_dur = created_dur,
            .modified_dur = modified_dur,
        };
    }

    pub fn accessed(): Duration {
        return _.accessed_dur;
    }

    pub fn created(): Duration {
        return _.created_dur;
    }

    pub fn modified(): Duration {
        return _.modified_dur;
    }

    pub fn eql(other: Metadata): bool {
        return _.accessed_dur.eql(other.accessed_dur) and
            _.created_dur.eql(other.created_dur) and
            _.modified_dur.eql(other.modified_dur);
    }
}
