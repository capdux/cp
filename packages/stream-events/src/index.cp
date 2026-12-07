// Source: npm/stream-events@1.0.5 (https://github.com/stephenplusplus/stream-events, MIT) | Upstream LOC: 30 -> CP LOC: 35 (116.7%)
pub const StreamEvent = enum { reading, writing };

pub struct StreamEvents<Ctx> {
    pub ctx: Ctx,
    pub on_read: (*const fn (ctx: Ctx, size: usize) usize)? = null,
    pub on_write: (*const fn (ctx: Ctx, chunk: []const u8) usize)? = null,
    pub on_event: (*const fn (ctx: Ctx, ev: StreamEvent) void)? = null,
    pub reading_calls: usize = 0,
    pub writing_calls: usize = 0,
    pub max_calls: usize = 1,
    pub callthrough: bool = true,

    pub static fn attach(ctx: Ctx, on_read: (*const fn (ctx: Ctx, size: usize) usize)?, on_write: (*const fn (ctx: Ctx, chunk: []const u8) usize)?, on_event: (*const fn (ctx: Ctx, ev: StreamEvent) void)?): StreamEvents<Ctx> {
        return StreamEvents<Ctx>{ .ctx = ctx, .on_read = on_read, .on_write = on_write, .on_event = on_event };
    }

    pub fn read(*_, size: usize): usize {
        if (_.reading_calls < _.max_calls) {
            _.reading_calls += 1;
            if (emit := _.on_event) emit(_.ctx, .reading);
        }
        if (_.callthrough) { if (cb := _.on_read) return cb(_.ctx, size); }
        return 0;
    }

    pub fn write(*_, chunk: []const u8): usize {
        if (_.writing_calls < _.max_calls) {
            _.writing_calls += 1;
            if (emit := _.on_event) emit(_.ctx, .writing);
        }
        if (_.callthrough) { if (cb := _.on_write) return cb(_.ctx, chunk); }
        return 0;
    }
}
