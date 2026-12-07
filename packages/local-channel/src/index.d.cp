// Type definitions for CP

export class LocalWaker {
    callback: (&((&mut anyopaque)?) => void)?,
    ctx: (&mut anyopaque)?,
    woken_count: usize,
    fn init(): LocalWaker;
    fn register(_: auto, callback: &((&mut anyopaque)?) => void, ctx: (&mut anyopaque)?);
    fn wake(_: auto);
    fn isRegistered(): bool;
    fn wakeCount(): usize;
}

export fn Mpsc(comptime T: type): type;
