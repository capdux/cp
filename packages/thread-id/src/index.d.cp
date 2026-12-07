// Type definitions for CP

export enum ThreadIdBackend {
    Posix,
    Darwin,
    Windows,
    WasmSingleThreaded,
    AtomicFallback
}

export fn activeBackend(): ThreadIdBackend;
export fn get(): usize;
export fn getInternal(): usize;
export fn getAtomicFallback(): usize;
export fn isSameThread(lhs: usize, rhs: usize): bool;
export class ThreadId {
    value: usize,
    fn current(): ThreadId;
    fn asUsize(): usize;
    fn eql(other: ThreadId): bool;
}

