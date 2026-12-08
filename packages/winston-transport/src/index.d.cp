// Type definitions for CP

export class LogInfo {
    level: &[]u8,
    message: &[]u8,
    exception: bool,
    rejection: bool,
    meta: (&[]u8)?,
}

export class WriteChunk {
    chunk: LogInfo,
    completed: bool,
}

export class LevelMap {
    entries: std.StringHashMap(i32),
    fn init(allocator: std.mem.Allocator): LevelMap;
    fn npmDefaults(allocator: std.mem.Allocator): !LevelMap;
    fn syslogDefaults(allocator: std.mem.Allocator): !LevelMap;
    fn deinit(_: auto);
    fn set(_: auto, name: &[]u8, priority: i32): !void;
    fn get(name: &[]u8): i32?;
}

export class LoggerParent {
    level: (&[]u8)?,
    levels: &LevelMap,
}

export class TransportOptions {
    level: (&[]u8)?,
    handleExceptions: bool,
    handleRejections: bool,
    silent: bool,
    highWaterMark: usize,
    logFn: (&(&LogInfo, (&mut anyopaque)?) => void)?,
    logvFn: (&(&[]LogInfo, (&mut anyopaque)?) => void)?,
    formatFn: (&(&LogInfo, (&mut anyopaque)?) => LogInfo?)?,
    closeFn: (&((&mut anyopaque)?) => void)?,
    ctx: (&mut anyopaque)?,
}

export class TransportStream {
    level: (&[]u8)?,
    handleExceptions: bool,
    handleRejections: bool,
    silent: bool,
    highWaterMark: usize,
    levels: (&LevelMap)?,
    parent: (&LoggerParent)?,
    syncState: bool,
    logFn: (&(&LogInfo, (&mut anyopaque)?) => void)?,
    logvFn: (&(&[]LogInfo, (&mut anyopaque)?) => void)?,
    formatFn: (&(&LogInfo, (&mut anyopaque)?) => LogInfo?)?,
    closeFn: (&((&mut anyopaque)?) => void)?,
    ctx: (&mut anyopaque)?,
    closed: bool,
    fn init(opts: TransportOptions): TransportStream;
    fn onPipe(_: auto, logger: &LoggerParent);
    fn onUnpipe(_: auto, src: &LoggerParent);
    fn close(_: auto);
    fn effectiveLevel(): (&[]u8)?;
    fn levelAllowed(infoLevel: &[]u8): bool;
    fn accept(req: &WriteChunk): bool;
    fn write(_: auto, info: LogInfo): bool;
    fn writev(_: auto, allocator: std.mem.Allocator, chunks: &mut []WriteChunk): !usize;
    fn nop();
}

export class LegacyTransport {
    name: &[]u8,
    level: (&[]u8)?,
    handleExceptions: bool,
    logFn: &(&[]u8, &[]u8, &LogInfo, (&mut anyopaque)?) => void,
    closeFn: (&((&mut anyopaque)?) => void)?,
    ctx: (&mut anyopaque)?,
    errorAttached: bool,
}

export class LegacyTransportStream {
    base: TransportStream,
    transport: &mut LegacyTransport,
    deprecatedNoticed: bool,
    fn init(opts: TransportOptions, transport: &mut LegacyTransport): LegacyTransportStream;
    fn onPipe(_: auto, logger: &LoggerParent);
    fn write(_: auto, info: LogInfo): bool;
    fn writev(_: auto, chunks: &mut []WriteChunk): usize;
    fn close(_: auto);
}

