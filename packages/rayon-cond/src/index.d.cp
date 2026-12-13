// Type definitions for CP

export error CondError { OutOfMemory, LengthMismatch, InvalidStep, ThreadSpawnFailed }

export enum ExecMode {
    Parallel,
    Serial
}

export enum Ordering {
    Less,
    Equal,
    Greater
}

export fn Either(comptime L: type, comptime R: type): type;
export fn EnumerateItem(comptime T: type): type;
export fn Pair(comptime A: type, comptime B: type): type;
export class ParallelConfig {
    min_parallel_len: usize,
    max_threads: usize,
    fn defaults(): ParallelConfig;
    fn effectiveThreads(len: usize): usize;
}

export fn compareDefault(comptime T: type, a: T, b: T): Ordering;
export fn execForEach(comptime T: type, items: &[]T, mode: ExecMode, config: ParallelConfig, op: &(T) => void);
export fn execMapInto(comptime T: type, comptime R: type, items: &[]T, out: []R, mode: ExecMode, config: ParallelConfig, map_op: &(T) => R);
export fn execUpdateInPlace(comptime T: type, items: []T, mode: ExecMode, config: ParallelConfig, update_op: &(&mut T) => void);
export fn execReduce(comptime T: type, items: &[]T, mode: ExecMode, config: ParallelConfig, identity: &() => T, op: &(T, T) => T): T;
export fn CondIterator(comptime T: type): type;
