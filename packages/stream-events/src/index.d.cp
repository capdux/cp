// Type definitions for CP

export class StreamEvents {
    ctx: Ctx,
    on_read: (&(Ctx, usize) => usize)?,
    on_write: (&(Ctx, &[]u8) => usize)?,
    on_event: (&(Ctx, StreamEvent) => void)?,
    reading_calls: usize,
    writing_calls: usize,
    max_calls: usize,
    callthrough: bool,
    fn attach(ctx: Ctx, on_read: (&(Ctx, usize) => usize)?, on_write: (&(Ctx, &[]u8) => usize)?, on_event: (&(Ctx, StreamEvent) => void)?): StreamEvents<Ctx>;
    fn read(_: auto, size: usize): usize;
    fn write(_: auto, chunk: &[]u8): usize;
}

