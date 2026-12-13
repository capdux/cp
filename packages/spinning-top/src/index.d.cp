// Type definitions for CP

export class Spin {
    spins: usize,
    fn init(): Spin;
    fn relax(_: auto);
    fn reset(_: auto);
    fn spinCount(): usize;
}

export class Backoff {
    step: u8,
    total_hints: usize,
    fn init(): Backoff;
    fn relax(_: auto);
    fn reset(_: auto);
    fn isCompleted(): bool;
    fn currentStep(): u8;
    fn totalHints(): usize;
}

export fn RawSpinlock(comptime R: type): type;
export fn MappedSpinlockGuard(comptime R: type, comptime U: type): type;
export fn SpinlockWith(comptime R: type, comptime T: type): type;
export fn Spinlock(comptime T: type): type;
export fn BackoffSpinlock(comptime T: type): type;
export fn RawRwSpinlock(comptime R: type): type;
export fn RwSpinlockWith(comptime R: type, comptime T: type): type;
export fn RwSpinlock(comptime T: type): type;
export fn BackoffRwSpinlock(comptime T: type): type;
