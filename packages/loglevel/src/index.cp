// Source: npm/loglevel@1.9.2 (https://github.com/pimterry/loglevel, MIT) | Upstream LOC: 357 -> CP LOC: 366 (102.5%)
const std = @import("std");

pub const LogLevel = enum(u8) {
    TRACE = 0,
    DEBUG = 1,
    INFO = 2,
    WARN = 3,
    ERROR = 4,
    SILENT = 5,
};

pub const levels = struct {
    pub const TRACE: LogLevel = LogLevel.TRACE;
    pub const DEBUG: LogLevel = LogLevel.DEBUG;
    pub const INFO: LogLevel = LogLevel.INFO;
    pub const WARN: LogLevel = LogLevel.WARN;
    pub const ERROR: LogLevel = LogLevel.ERROR;
    pub const SILENT: LogLevel = LogLevel.SILENT;
};

pub const LogMethod = enum(u8) {
    trace = 0,
    debug = 1,
    info = 2,
    warn = 3,
    err = 4,
};

pub const LevelError = error {
    InvalidLevel,
    EmptyLoggerName,
};

pub const LOG_METHOD_NAMES: [5][]const u8 = ["trace", "debug", "info", "warn", "error"];

pub fn levelName(lvl: LogLevel): []const u8 {
    return switch (lvl) {
        LogLevel.TRACE => "TRACE",
        LogLevel.DEBUG => "DEBUG",
        LogLevel.INFO => "INFO",
        LogLevel.WARN => "WARN",
        LogLevel.ERROR => "ERROR",
        LogLevel.SILENT => "SILENT",
    };
}

pub fn parseLevel(name: []const u8): LevelError!LogLevel {
    if (std.ascii.eqlIgnoreCase(name, "trace")) return LogLevel.TRACE;
    if (std.ascii.eqlIgnoreCase(name, "debug")) return LogLevel.DEBUG;
    if (std.ascii.eqlIgnoreCase(name, "info")) return LogLevel.INFO;
    if (std.ascii.eqlIgnoreCase(name, "warn")) return LogLevel.WARN;
    if (std.ascii.eqlIgnoreCase(name, "error")) return LogLevel.ERROR;
    if (std.ascii.eqlIgnoreCase(name, "silent")) return LogLevel.SILENT;
    return LevelError.InvalidLevel;
}

pub fn levelFromNum(n: u8): LevelError!LogLevel {
    return switch (n) {
        0 => LogLevel.TRACE,
        1 => LogLevel.DEBUG,
        2 => LogLevel.INFO,
        3 => LogLevel.WARN,
        4 => LogLevel.ERROR,
        5 => LogLevel.SILENT,
        else => LevelError.InvalidLevel,
    };
}

pub fn normalizeLevel(input: []const u8): LevelError!LogLevel {
    if (input.len == 1 && input[0] >= '0' && input[0] <= '5') {
        return try levelFromNum(input[0] - '0');
    }
    return try parseLevel(input);
}

pub type LogFn = *const fn (
    ctx: (*anyopaque)?,
    method_name: []const u8,
    level: LogLevel,
    logger_name: ([]const u8)?,
    msg: []const u8,
) void;

pub type MethodFactory = *const fn (
    method_name: []const u8,
    level: LogLevel,
    logger_name: ([]const u8)?,
) LogFn;

pub fn noopLogFn(
    _ctx: (*anyopaque)?,
    _method_name: []const u8,
    _level: LogLevel,
    _logger_name: ([]const u8)?,
    _msg: []const u8,
) {}

pub fn defaultLogFn(
    _ctx: (*anyopaque)?,
    method_name: []const u8,
    _level: LogLevel,
    logger_name: ([]const u8)?,
    msg: []const u8,
) {
    if (lname := logger_name) {
        std.debug.print("[{s}] {s}: {s}\n", .{ method_name, lname, msg });
    } else {
        std.debug.print("[{s}] {s}\n", .{ method_name, msg });
    }
}

pub fn defaultMethodFactory(
    _method_name: []const u8,
    _level: LogLevel,
    _logger_name: ([]const u8)?,
): LogFn {
    return defaultLogFn;
}

/// In-memory persistence store modeling localStorage / cookie storage for `loglevel[:<name>]`.
pub struct PersistenceStore {
    pub alloc: std.mem.Allocator,
    pub map: std.StringHashMap([]u8),

    pub static fn init(alloc: std.mem.Allocator): PersistenceStore {
        return PersistenceStore {
            alloc: alloc,
            map: std.StringHashMap([]u8).init(alloc),
        };
    }

    pub fn deinit(*_) {
        let it = _.map.iterator();
        while (entry := it.next()) {
            unsafe { _.alloc.free(entry.key_ptr.*); }
            unsafe { _.alloc.free(entry.value_ptr.*); }
        }
        _.map.deinit();
    }

    pub fn get(key: []const u8): ([]const u8)? {
        return _.map.get(key);
    }

    pub fn set(*_, key: []const u8, value: []const u8): !void {
        if (entry := _.map.getEntry(key)) {
            const new_val = try unsafe { _.alloc.dupe(u8, value) };
            unsafe { _.alloc.free(entry.value_ptr.*); }
            entry.value_ptr.* = new_val;
            return;
        }
        const k_dup = try unsafe { _.alloc.dupe(u8, key) };
        errdefer { unsafe { _.alloc.free(k_dup); } }
        const v_dup = try unsafe { _.alloc.dupe(u8, value) };
        errdefer { unsafe { _.alloc.free(v_dup); } }
        try _.map.put(k_dup, v_dup);
    }

    pub fn remove(*_, key: []const u8) {
        if (kv := _.map.fetchRemove(key)) {
            unsafe { _.alloc.free(kv.key); }
            unsafe { _.alloc.free(kv.value); }
        }
    }
}

pub struct Logger {
    pub name: ([]const u8)?,
    pub inherited_level: LogLevel,
    pub default_level: LogLevel?,
    pub user_level: LogLevel?,
    pub method_factory: MethodFactory,
    pub ctx: (*anyopaque)?,
    pub store: (*PersistenceStore)?,
    pub handlers: [5]LogFn,

    pub static fn init(
        name: ([]const u8)?,
        inherited_level: LogLevel,
        factory: MethodFactory,
        ctx: (*anyopaque)?,
        store: (*PersistenceStore)?,
    ): Logger {
        let logger = Logger {
            name: name,
            inherited_level: inherited_level,
            default_level: null,
            user_level: null,
            method_factory: factory,
            ctx: ctx,
            store: store,
            handlers: [noopLogFn, noopLogFn, noopLogFn, noopLogFn, noopLogFn],
        };
        if (persisted := logger.getPersistedLevel()) {
            logger.user_level = persisted;
        }
        logger.replaceLoggingMethods();
        return logger;
    }

    pub fn formatStorageKey(buf: []u8): ([]const u8)? {
        if (lname := _.name) {
            return std.fmt.bufPrint(buf, "loglevel:{s}", .{lname}) catch return null;
        }
        return std.fmt.bufPrint(buf, "loglevel", .{}) catch return null;
    }

    pub fn persistLevelIfPossible(*_, lvl: LogLevel) {
        let st = _.store ?? return;
        let buf: [256]u8 = undefined;
        const key = _.formatStorageKey(&buf) ?? return;
        st.set(key, levelName(lvl)) catch {};
    }

    pub fn getPersistedLevel(): LogLevel? {
        const st = _.store ?? return null;
        let buf: [256]u8 = undefined;
        const key = _.formatStorageKey(&buf) ?? return null;
        const raw = st.get(key) ?? return null;
        return parseLevel(raw) catch return null;
    }

    pub fn clearPersistedLevel(*_) {
        let st = _.store ?? return;
        let buf: [256]u8 = undefined;
        const key = _.formatStorageKey(&buf) ?? return;
        st.remove(key);
    }

    pub fn getLevel(): LogLevel {
        if (u := _.user_level) return u;
        if (d := _.default_level) return d;
        return _.inherited_level;
    }

    pub fn isEnabled(lvl: LogLevel): bool {
        return @intFromEnum(lvl) >= @intFromEnum(_.getLevel());
    }

    pub fn replaceLoggingMethods(*_) {
        const cur = @intFromEnum(_.getLevel());
        for (i of 0..5) {
            if (i < cur) {
                _.handlers[i] = noopLogFn;
            } else {
                _.handlers[i] = _.method_factory(LOG_METHOD_NAMES[i], _.getLevel(), _.name);
            }
        }
    }

    pub fn setLevel(*_, level: LogLevel, persist: bool) {
        _.user_level = level;
        if (persist) _.persistLevelIfPossible(level);
        _.replaceLoggingMethods();
    }

    pub fn setLevelByName(*_, level_str: []const u8, persist: bool): LevelError!void {
        const lvl = try normalizeLevel(level_str);
        _.setLevel(lvl, persist);
    }

    pub fn setDefaultLevel(*_, level: LogLevel) {
        _.default_level = level;
        if (_.getPersistedLevel() == null) _.setLevel(level, false);
    }

    pub fn setDefaultLevelByName(*_, level_str: []const u8): LevelError!void {
        const lvl = try normalizeLevel(level_str);
        _.setDefaultLevel(lvl);
    }

    pub fn resetLevel(*_) {
        _.user_level = null;
        _.clearPersistedLevel();
        _.replaceLoggingMethods();
    }

    pub fn enableAll(*_, persist: bool) { _.setLevel(LogLevel.TRACE, persist); }
    pub fn disableAll(*_, persist: bool) { _.setLevel(LogLevel.SILENT, persist); }

    pub fn setMethodFactory(*_, factory: MethodFactory) {
        _.method_factory = factory;
        _.replaceLoggingMethods();
    }

    pub fn rebuild(*_, parent_level: LogLevel?) {
        if (p := parent_level) _.inherited_level = p;
        _.replaceLoggingMethods();
    }

    pub fn trace(msg: []const u8) { const f = _.handlers[0]; f(_.ctx, "trace", _.getLevel(), _.name, msg); }
    pub fn debug(msg: []const u8) { const f = _.handlers[1]; f(_.ctx, "debug", _.getLevel(), _.name, msg); }
    pub fn log(msg: []const u8) { _.debug(msg); }
    pub fn info(msg: []const u8) { const f = _.handlers[2]; f(_.ctx, "info", _.getLevel(), _.name, msg); }
    pub fn warn(msg: []const u8) { const f = _.handlers[3]; f(_.ctx, "warn", _.getLevel(), _.name, msg); }
    pub fn err(msg: []const u8) { const f = _.handlers[4]; f(_.ctx, "error", _.getLevel(), _.name, msg); }
}

/// Top-level loglevel registry owning the default root logger, named child loggers,
/// and shared persistence store.
pub struct LogRegistry {
    pub alloc: std.mem.Allocator,
    pub store: PersistenceStore,
    pub root: Logger,
    pub loggers: std.StringHashMap(*Logger),

    pub static fn init(alloc: std.mem.Allocator, factory: MethodFactory, ctx: (*anyopaque)?): !*LogRegistry {
        let reg = try unsafe { alloc.create(LogRegistry) };
        reg.alloc = alloc;
        reg.store = PersistenceStore.init(alloc);
        reg.loggers = std.StringHashMap(*Logger).init(alloc);
        reg.root = Logger.init(null, LogLevel.WARN, factory, ctx, &reg.store);
        return reg;
    }

    pub fn deinit(*_) {
        let it = _.loggers.iterator();
        while (entry := it.next()) {
            unsafe { _.alloc.free(entry.key_ptr.*); }
            unsafe { _.alloc.destroy(entry.value_ptr.*); }
        }
        _.loggers.deinit();
        _.store.deinit();
        const alloc = _.alloc;
        unsafe { alloc.destroy(_); }
    }

    pub fn getLogger(*_, name: []const u8): !*Logger {
        if (name.len == 0) return LevelError.EmptyLoggerName;
        if (existing := _.loggers.get(name)) return existing;
        const key = try unsafe { _.alloc.dupe(u8, name) };
        errdefer { unsafe { _.alloc.free(key); } }
        let child = try unsafe { _.alloc.create(Logger) };
        errdefer { unsafe { _.alloc.destroy(child); } }
        child.* = Logger.init(key, _.root.getLevel(), _.root.method_factory, _.root.ctx, &_.store);
        try _.loggers.put(key, child);
        return child;
    }

    pub fn loggerCount(): usize { return _.loggers.count(); }
    pub fn getLevel(): LogLevel { return _.root.getLevel(); }
    pub fn setLevel(*_, level: LogLevel, persist: bool) { _.root.setLevel(level, persist); }
    pub fn setLevelByName(*_, level_str: []const u8, persist: bool): LevelError!void { try _.root.setLevelByName(level_str, persist); }
    pub fn setDefaultLevel(*_, level: LogLevel) { _.root.setDefaultLevel(level); }
    pub fn resetLevel(*_) { _.root.resetLevel(); }
    pub fn enableAll(*_, persist: bool) { _.root.enableAll(persist); }
    pub fn disableAll(*_, persist: bool) { _.root.disableAll(persist); }
    pub fn setMethodFactory(*_, factory: MethodFactory) { _.root.setMethodFactory(factory); }

    pub fn rebuild(*_) {
        _.root.rebuild(null);
        const root_lvl = _.root.getLevel();
        let it = _.loggers.valueIterator();
        while (child_ptr := it.next()) {
            child_ptr.*.rebuild(root_lvl);
        }
    }

    pub fn trace(msg: []const u8) { _.root.trace(msg); }
    pub fn debug(msg: []const u8) { _.root.debug(msg); }
    pub fn log(msg: []const u8) { _.root.log(msg); }
    pub fn info(msg: []const u8) { _.root.info(msg); }
    pub fn warn(msg: []const u8) { _.root.warn(msg); }
    pub fn err(msg: []const u8) { _.root.err(msg); }
}
