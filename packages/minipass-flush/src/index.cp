// Source: npm/minipass-flush@2.0.1 (https://github.com/isaacs/minipass-flush, BlueOak-1.0.0) | Upstream LOC: 48 -> CP LOC: 54 (112.5%)
import { MinipassStream } from "../../minipass/src/index.cp";

pub const FlushError = error{ MissingFlushFunction, FlushFailed };
pub type FlushFn = *const fn (f: *Flush, ctx: (*anyopaque)?) -> bool;

pub struct Flush {
    stream: MinipassStream,
    flush_fn: (FlushFn)?,
    ctx: (*anyopaque)?,
    flushing: bool,
    flushed: bool,
    failed: bool,

    pub static fn init(flush_fn: (FlushFn)?, ctx: (*anyopaque)?): !Flush {
        if (flush_fn == null) return FlushError.MissingFlushFunction;
        return Flush{
            stream: MinipassStream.new(),
            flush_fn: flush_fn,
            ctx: ctx,
            flushing: false,
            flushed: false,
            failed: false,
        };
    }

    pub fn write(*_, data: []const u8): bool {
        return _.stream.write(data);
    }

    pub fn read(*_, out: []u8): usize {
        return _.stream.read(out);
    }

    pub fn emitEnd(*_): !bool {
        if (_.flushed) return !_.failed;
        if (_.flushing) return true;
        _.flushing = true;
        const ok = _.flush_fn.?(_, _.ctx);
        _.flushed = true;
        _.flushing = false;
        if (!ok) {
            _.failed = true;
            return FlushError.FlushFailed;
        }
        _.stream.end();
        return true;
    }

    pub fn end(*_): !bool { return _.emitEnd(); }
    pub fn isFlushed(): bool { return _.flushed; }
    pub fn isEnded(): bool { return _.stream.isEnded(); }
    pub fn hasFailed(): bool { return _.failed; }
}
