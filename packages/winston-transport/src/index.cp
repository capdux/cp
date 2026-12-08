// Source: npm/winston-transport@4.9.0 (https://github.com/winstonjs/winston-transport, MIT) | Upstream LOC: 337 -> CP LOC: 291 (86.4%)
const std = @import("std");

pub struct LogInfo {
    pub level: []const u8,
    pub message: []const u8,
    pub exception: bool = false,
    pub rejection: bool = false,
    pub meta: ([]const u8)? = null,
}

pub struct WriteChunk {
    pub chunk: LogInfo,
    pub completed: bool = false,
}

pub struct LevelMap {
    pub entries: std.StringHashMap(i32),

    pub static fn init(allocator: std.mem.Allocator): LevelMap {
        return LevelMap { entries: std.StringHashMap(i32).init(allocator) };
    }

    pub static fn npmDefaults(allocator: std.mem.Allocator): !LevelMap {
        let m = LevelMap.init(allocator);
        try m.set("error", 0);
        try m.set("warn", 1);
        try m.set("info", 2);
        try m.set("http", 3);
        try m.set("verbose", 4);
        try m.set("debug", 5);
        try m.set("silly", 6);
        return m;
    }

    pub static fn syslogDefaults(allocator: std.mem.Allocator): !LevelMap {
        let m = LevelMap.init(allocator);
        try m.set("emerg", 0);
        try m.set("alert", 1);
        try m.set("crit", 2);
        try m.set("error", 3);
        try m.set("warning", 4);
        try m.set("notice", 5);
        try m.set("info", 6);
        try m.set("debug", 7);
        return m;
    }

    pub fn deinit(*_) {
        _.entries.deinit();
    }

    pub fn set(*_, name: []const u8, priority: i32): !void {
        try _.entries.put(name, priority);
    }

    pub fn get(name: []const u8): i32? {
        return _.entries.get(name);
    }
}

pub struct LoggerParent {
    pub level: ([]const u8)? = null,
    pub levels: *const LevelMap,
}

pub struct TransportOptions {
    pub level: ([]const u8)? = null,
    pub handleExceptions: bool = false,
    pub handleRejections: bool = false,
    pub silent: bool = false,
    pub highWaterMark: usize = 16,
    pub logFn: (*const fn (*const LogInfo, (*anyopaque)?) void)? = null,
    pub logvFn: (*const fn ([]const LogInfo, (*anyopaque)?) void)? = null,
    pub formatFn: (*const fn (*const LogInfo, (*anyopaque)?) LogInfo?)? = null,
    pub closeFn: (*const fn ((*anyopaque)?) void)? = null,
    pub ctx: (*anyopaque)? = null,
}

pub struct TransportStream {
    pub level: ([]const u8)?,
    pub handleExceptions: bool,
    pub handleRejections: bool,
    pub silent: bool,
    pub highWaterMark: usize,
    pub levels: (*const LevelMap)?,
    pub parent: (*const LoggerParent)?,
    pub syncState: bool,
    pub logFn: (*const fn (*const LogInfo, (*anyopaque)?) void)?,
    pub logvFn: (*const fn ([]const LogInfo, (*anyopaque)?) void)?,
    pub formatFn: (*const fn (*const LogInfo, (*anyopaque)?) LogInfo?)?,
    pub closeFn: (*const fn ((*anyopaque)?) void)?,
    pub ctx: (*anyopaque)?,
    pub closed: bool,

    pub static fn init(opts: TransportOptions): TransportStream {
        return TransportStream {
            level: opts.level,
            handleExceptions: opts.handleExceptions,
            handleRejections: opts.handleRejections,
            silent: opts.silent,
            highWaterMark: opts.highWaterMark,
            levels: null,
            parent: null,
            syncState: true,
            logFn: opts.logFn,
            logvFn: opts.logvFn,
            formatFn: opts.formatFn,
            closeFn: opts.closeFn,
            ctx: opts.ctx,
            closed: false,
        };
    }

    pub fn onPipe(*_, logger: *const LoggerParent) {
        _.levels = logger.levels;
        _.parent = logger;
    }

    pub fn onUnpipe(*_, src: *const LoggerParent) {
        if (p := _.parent) {
            if (p == src) {
                _.parent = null;
                _.close();
            }
        }
    }

    pub fn close(*_) {
        if (_.closed) return;
        _.closed = true;
        if (cfn := _.closeFn) {
            cfn(_.ctx);
        }
    }

    fn effectiveLevel(): ([]const u8)? {
        if (l := _.level) return l;
        if (p := _.parent) return p.level;
        return null;
    }

    fn levelAllowed(infoLevel: []const u8): bool {
        const eff = _.effectiveLevel() orelse return true;
        const lvls = _.levels orelse return true;
        const maxPri = lvls.get(eff) orelse return true;
        const curPri = lvls.get(infoLevel) orelse return false;
        return maxPri >= curPri;
    }

    pub fn accept(req: *const WriteChunk): bool {
        const info = req.chunk;
        if (_.silent) return false;
        if (info.exception || _.levelAllowed(info.level)) {
            if (_.handleExceptions || !info.exception) {
                return true;
            }
        }
        return false;
    }

    pub fn write(*_, info: LogInfo): bool {
        if (_.silent || (info.exception && !_.handleExceptions)) {
            return false;
        }
        if (_.levelAllowed(info.level)) {
            if (fmtFn := _.formatFn) {
                const transformed = fmtFn(&info, _.ctx) orelse return false;
                if (lfn := _.logFn) {
                    lfn(&transformed, _.ctx);
                    return true;
                }
                return false;
            }
            if (lfn := _.logFn) {
                lfn(&info, _.ctx);
                return true;
            }
            return false;
        }
        _.syncState = false;
        return false;
    }

    pub fn writev(*_, allocator: std.mem.Allocator, chunks: *[]WriteChunk): !usize {
        if (lvfn := _.logvFn) {
            let infos = std.ArrayList(LogInfo).empty;
            defer infos.deinit(allocator);
            for (i of 0..chunks.len) {
                const u = @as(usize, @intCast(i));
                if (_.accept(&chunks[u])) {
                    try infos.append(allocator, chunks[u].chunk);
                    chunks[u].completed = true;
                }
            }
            if (infos.items.len == 0) return 0;
            lvfn(infos.items, _.ctx);
            return infos.items.len;
        }

        let written: usize = 0;
        for (i of 0..chunks.len) {
            const u = @as(usize, @intCast(i));
            if (!_.accept(&chunks[u])) continue;
            if (fmtFn := _.formatFn) {
                if (transformed := fmtFn(&chunks[u].chunk, _.ctx)) {
                    if (lfn := _.logFn) {
                        lfn(&transformed, _.ctx);
                        written += 1;
                    }
                }
                chunks[u].completed = true;
            } else {
                if (lfn := _.logFn) {
                    lfn(&chunks[u].chunk, _.ctx);
                    written += 1;
                }
                chunks[u].completed = true;
            }
        }
        return written;
    }

    pub fn nop() {}
}

pub struct LegacyTransport {
    pub name: []const u8,
    pub level: ([]const u8)? = null,
    pub handleExceptions: bool = false,
    pub logFn: *const fn ([]const u8, []const u8, *const LogInfo, (*anyopaque)?) void,
    pub closeFn: (*const fn ((*anyopaque)?) void)? = null,
    pub ctx: (*anyopaque)? = null,
    pub errorAttached: bool = false,
}

pub struct LegacyTransportStream {
    pub base: TransportStream,
    pub transport: *LegacyTransport,
    pub deprecatedNoticed: bool,

    pub static fn init(opts: TransportOptions, transport: *LegacyTransport): LegacyTransportStream {
        let base = TransportStream.init(opts);
        if (base.level == null) base.level = transport.level;
        if (!base.handleExceptions) base.handleExceptions = transport.handleExceptions;
        transport.errorAttached = true;
        return LegacyTransportStream {
            base: base,
            transport: transport,
            deprecatedNoticed: true,
        };
    }

    pub fn onPipe(*_, logger: *const LoggerParent) {
        _.base.onPipe(logger);
    }

    pub fn write(*_, info: LogInfo): bool {
        if (_.base.silent || (info.exception && !_.base.handleExceptions)) {
            return false;
        }
        if (_.base.levelAllowed(info.level)) {
            const lfn = _.transport.logFn;
            lfn(info.level, info.message, &info, _.transport.ctx);
            return true;
        }
        return false;
    }

    pub fn writev(*_, chunks: *[]WriteChunk): usize {
        let written: usize = 0;
        const lfn = _.transport.logFn;
        for (i of 0..chunks.len) {
            const u = @as(usize, @intCast(i));
            if (_.base.accept(&chunks[u])) {
                lfn(chunks[u].chunk.level, chunks[u].chunk.message, &chunks[u].chunk, _.transport.ctx);
                chunks[u].completed = true;
                written += 1;
            }
        }
        return written;
    }

    pub fn close(*_) {
        if (cfn := _.transport.closeFn) {
            cfn(_.transport.ctx);
        }
        _.transport.errorAttached = false;
        _.base.close();
    }
}
