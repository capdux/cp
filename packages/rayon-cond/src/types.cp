// Core supporting types for rayon-cond: Either, Ordering, ExecMode, ParallelConfig, and pairs.

pub err CondError {
    OutOfMemory,
    LengthMismatch,
    InvalidStep,
    ThreadSpawnFailed,
}

pub enum ExecMode {
    Parallel,
    Serial,
}

pub enum Ordering {
    Less,
    Equal,
    Greater,

    pub fn isLt(): bool {
        return _ == Ordering.Less;
    }

    pub fn isEq(): bool {
        return _ == Ordering.Equal;
    }

    pub fn isGt(): bool {
        return _ == Ordering.Greater;
    }

    pub fn reverse(): Ordering {
        match (_) {
            .Less => return Ordering.Greater,
            .Equal => return Ordering.Equal,
            .Greater => return Ordering.Less,
        }
    }
}

pub fn Either(comptime L: type, comptime R: type): type {
    return union(enum) {
        left: L,
        right: R,

        pub fn isLeft(): bool {
            match (_) {
                .left => return true,
                .right => return false,
            }
        }

        pub fn isRight(): bool {
            match (_) {
                .left => return false,
                .right => return true,
            }
        }

        pub fn leftVal(): L? {
            match (_) {
                .left(v) => return v,
                .right => return null,
            }
        }

        pub fn rightVal(): R? {
            match (_) {
                .left => return null,
                .right(v) => return v,
            }
        }
    };
}

pub fn EnumerateItem(comptime T: type): type {
    return struct {
        index: usize,
        value: T,
    };
}

pub fn Pair(comptime A: type, comptime B: type): type {
    return struct {
        first: A,
        second: B,
    };
}

pub struct ParallelConfig {
    pub min_parallel_len: usize = 64,
    pub max_threads: usize = 4,

    pub static fn defaults(): ParallelConfig {
        return ParallelConfig{ min_parallel_len: 64, max_threads: 4 };
    }

    pub fn effectiveThreads(len: usize): usize {
        if (len < _.min_parallel_len) return 1;
        const cap: usize = if (_.max_threads == 0) 4 else _.max_threads;
        if (cap <= 1) return 1;
        const by_len: usize = (len + _.min_parallel_len - 1) / _.min_parallel_len;
        return if (by_len < cap) by_len else cap;
    }
}

pub fn compareDefault(comptime T: type, a: T, b: T): Ordering {
    if (a < b) return Ordering.Less;
    if (a > b) return Ordering.Greater;
    return Ordering.Equal;
}
