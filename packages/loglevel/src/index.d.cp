// Type definitions for CP

export fn levelName(lvl: LogLevel): &[]u8;
export fn parseLevel(name: &[]u8): LogLevel ! LevelError;
export fn levelFromNum(n: u8): LogLevel ! LevelError;
export fn normalizeLevel(input: &[]u8): LogLevel ! LevelError;
export fn noopLogFn(_ctx: (&mut anyopaque)?, _method_name: &[]u8, _level: LogLevel, _logger_name: (&[]u8)?, _msg: &[]u8);
export fn defaultLogFn(_ctx: (&mut anyopaque)?, method_name: &[]u8, _level: LogLevel, logger_name: (&[]u8)?, msg: &[]u8);
export fn defaultMethodFactory(_method_name: &[]u8, _level: LogLevel, _logger_name: (&[]u8)?): LogFn;
export class PersistenceStore {
    alloc: std.mem.Allocator,
    map: std.StringHashMap([]u8),
    fn init(alloc: std.mem.Allocator): PersistenceStore;
    fn deinit(_: auto);
    fn get(key: &[]u8): (&[]u8)?;
    fn set(_: auto, key: &[]u8, value: &[]u8): !void;
    fn remove(_: auto, key: &[]u8);
}

export class Logger {
    name: (&[]u8)?,
    inherited_level: LogLevel,
    default_level: LogLevel?,
    user_level: LogLevel?,
    method_factory: MethodFactory,
    ctx: (&mut anyopaque)?,
    store: (&mut PersistenceStore)?,
    handlers: [5]LogFn,
    fn init(name: (&[]u8)?, inherited_level: LogLevel, factory: MethodFactory, ctx: (&mut anyopaque)?, store: (&mut PersistenceStore)?): Logger;
    fn formatStorageKey(buf: []u8): (&[]u8)?;
    fn persistLevelIfPossible(_: auto, lvl: LogLevel);
    fn getPersistedLevel(): LogLevel?;
    fn clearPersistedLevel(_: auto);
    fn getLevel(): LogLevel;
    fn isEnabled(lvl: LogLevel): bool;
    fn replaceLoggingMethods(_: auto);
    fn setLevel(_: auto, level: LogLevel, persist: bool);
    fn setLevelByName(_: auto, level_str: &[]u8, persist: bool): void ! LevelError;
    fn setDefaultLevel(_: auto, level: LogLevel);
    fn setDefaultLevelByName(_: auto, level_str: &[]u8): void ! LevelError;
    fn resetLevel(_: auto);
    fn enableAll(_: auto, persist: bool);
    fn disableAll(_: auto, persist: bool);
    fn setMethodFactory(_: auto, factory: MethodFactory);
    fn rebuild(_: auto, parent_level: LogLevel?);
    fn trace(msg: &[]u8);
    fn debug(msg: &[]u8);
    fn log(msg: &[]u8);
    fn info(msg: &[]u8);
    fn warn(msg: &[]u8);
    fn err(msg: &[]u8);
}

export class LogRegistry {
    alloc: std.mem.Allocator,
    store: PersistenceStore,
    root: Logger,
    loggers: std.StringHashMap(*Logger),
    fn init(alloc: std.mem.Allocator, factory: MethodFactory, ctx: (&mut anyopaque)?): !&mut LogRegistry;
    fn deinit(_: auto);
    fn getLogger(_: auto, name: &[]u8): !&mut Logger;
    fn loggerCount(): usize;
    fn getLevel(): LogLevel;
    fn setLevel(_: auto, level: LogLevel, persist: bool);
    fn setLevelByName(_: auto, level_str: &[]u8, persist: bool): void ! LevelError;
    fn setDefaultLevel(_: auto, level: LogLevel);
    fn resetLevel(_: auto);
    fn enableAll(_: auto, persist: bool);
    fn disableAll(_: auto, persist: bool);
    fn setMethodFactory(_: auto, factory: MethodFactory);
    fn rebuild(_: auto);
    fn trace(msg: &[]u8);
    fn debug(msg: &[]u8);
    fn log(msg: &[]u8);
    fn info(msg: &[]u8);
    fn warn(msg: &[]u8);
    fn err(msg: &[]u8);
}

