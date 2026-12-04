// Source: crates.io/log v0.4.29 (https://github.com/rust-lang/log)
// 1:1 CP port of `log` v0.4.29 core facade (`Level`, `LevelFilter`, `Metadata`,
// `MetadataBuilder`, `Record`, `RecordBuilder`, `Log` trait, `SetLoggerError`,
// `ParseLevelError`, `GlobalLogger`, `KVs` trait, `__private_api`, and all 20
// `macros.rs` `macro_rules!`: `log!`, `__log!`, `error!`, `warn!`, `info!`,
// `debug!`, `trace!`, `log_enabled!`, `__log_enabled!`, `__log_logger!`,
// `__log_key!` x2, `__log_value!` x2, `__log_value_sval!` x2,
// `__log_value_serde!` x2, `__log_value_error!` x2).

const std = @import("std");
import { Key, Value, KvPair, KvSliceSource, asDebug, asDisplay, asError, asSerde, asSval } from "./kv.cp";

/// Compile-time feature gate mirroring `#[cfg(feature = "std")]`.
const FEATURE_STD: bool = true;

/// Compile-time feature gate mirroring `#[cfg(feature = "kv")]`.
const FEATURE_KV: bool = true;

/// Compile-time feature gate mirroring `#[cfg(feature = "kv_std")]`.
const FEATURE_KV_STD: bool = true;

/// Compile-time feature gate mirroring `#[cfg(feature = "kv_serde")]`.
const FEATURE_KV_SERDE: bool = true;

/// Compile-time feature gate mirroring `#[cfg(feature = "kv_sval")]`.
const FEATURE_KV_SVAL: bool = true;

/// Compile-time static maximum log level (`log::STATIC_MAX_LEVEL`).
pub const STATIC_MAX_LEVEL: LevelFilter = .Trace;

// ============================================================================
// `Level` & `LevelFilter` (`log-0.4.29/src/lib.rs:475-790`)
// ============================================================================

/// Error returned when parsing an invalid level string (`log::ParseLevelError`).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct ParseLevelError {
    /// Human-readable error message.
    pub message: []const u8 = "attempted to convert a string that doesn't match an existing log level",

    /// Construct a default `ParseLevelError`.
    pub static fn new(): ParseLevelError {
        return ParseLevelError{};
    }
}

/// Error returned by `setLogger` if a global logger was already installed
/// (`log::SetLoggerError`).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct SetLoggerError {
    /// Human-readable error message.
    pub message: []const u8 = "attempted to set a logger after the logging system was already initialized",

    /// Construct a default `SetLoggerError`.
    pub static fn new(): SetLoggerError {
        return SetLoggerError{};
    }
}

/// An enum representing the available verbosity levels of the logger (`log::Level`).
///
/// Typical usage includes: checking if a certain `Level` is enabled with
/// `logEnabled`, specifying the `Level` of `logRecord`, and comparing a `Level`
/// directly to a `LevelFilter`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum Level: u8 {
    /// Designates very serious errors.
    Error = 1,
    /// Designates hazardous situations.
    Warn = 2,
    /// Designates useful information.
    Info = 3,
    /// Designates lower priority information.
    Debug = 4,
    /// Designates very low priority, often extremely verbose, information.
    Trace = 5,

    /// Returns the most verbose logging level (`Level::max`).
    pub static fn max(): Level {
        return .Trace;
    }

    /// Converts the `Level` to the equivalent `LevelFilter` (`Level::to_level_filter`).
    pub fn toLevelFilter(): LevelFilter {
        switch (_) {
            .Error => return .Error,
            .Warn => return .Warn,
            .Info => return .Info,
            .Debug => return .Debug,
            .Trace => return .Trace,
        }
    }

    /// Returns the uppercase string representation of the `Level` (`Level::as_str`).
    pub fn asStr(): []const u8 {
        switch (_) {
            .Error => return "ERROR",
            .Warn => return "WARN",
            .Info => return "INFO",
            .Debug => return "DEBUG",
            .Trace => return "TRACE",
        }
    }

    /// Parses a `Level` case-insensitively (`FromStr for Level`).
    pub static fn fromStr(s: []const u8): Level? {
        if (std.ascii.eqlIgnoreCase(s, "error")) {
            return .Error;
        }
        if (std.ascii.eqlIgnoreCase(s, "warn")) {
            return .Warn;
        }
        if (std.ascii.eqlIgnoreCase(s, "info")) {
            return .Info;
        }
        if (std.ascii.eqlIgnoreCase(s, "debug")) {
            return .Debug;
        }
        if (std.ascii.eqlIgnoreCase(s, "trace")) {
            return .Trace;
        }
        return null;
    }

    /// Returns the next more severe `Level`, saturating at `Level.Error`
    /// (`Level::increment_severity`).
    pub fn incrementSeverity(): Level {
        switch (_) {
            .Error => return .Error,
            .Warn => return .Error,
            .Info => return .Warn,
            .Debug => return .Info,
            .Trace => return .Debug,
        }
    }

    /// Returns the next less severe `Level`, saturating at `Level.Trace`
    /// (`Level::decrement_severity`).
    pub fn decrementSeverity(): Level {
        switch (_) {
            .Error => return .Warn,
            .Warn => return .Info,
            .Info => return .Debug,
            .Debug => return .Trace,
            .Trace => return .Trace,
        }
    }

    /// Returns `true` if `self` is allowed under `filter` (`level <= filter`).
    pub fn isEnabledFor(filter: LevelFilter): bool {
        return (@intFromEnum(_) as u8) <= (@intFromEnum(filter) as u8);
    }
}

/// An enum representing the available verbosity level filters of the logger
/// (`log::LevelFilter`).
///
/// A `LevelFilter` may be compared directly to a `Level`. Use this type to get
/// and set the maximum log level with `maxLevel` and `setMaxLevel`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum LevelFilter: u8 {
    /// A level lower than all log levels.
    Off = 0,
    /// Corresponds to the `Error` log level.
    Error = 1,
    /// Corresponds to the `Warn` log level.
    Warn = 2,
    /// Corresponds to the `Info` log level.
    Info = 3,
    /// Corresponds to the `Debug` log level.
    Debug = 4,
    /// Corresponds to the `Trace` log level.
    Trace = 5,

    /// Returns the most verbose logging level filter (`LevelFilter::max`).
    pub static fn max(): LevelFilter {
        return .Trace;
    }

    /// Converts `self` to the equivalent `Level`, or `null` if `Off`
    /// (`LevelFilter::to_level`).
    pub fn toLevel(): Level? {
        switch (_) {
            .Off => return null,
            .Error => return .Error,
            .Warn => return .Warn,
            .Info => return .Info,
            .Debug => return .Debug,
            .Trace => return .Trace,
        }
    }

    /// Returns the uppercase string representation of the `LevelFilter`
    /// (`LevelFilter::as_str`).
    pub fn asStr(): []const u8 {
        switch (_) {
            .Off => return "OFF",
            .Error => return "ERROR",
            .Warn => return "WARN",
            .Info => return "INFO",
            .Debug => return "DEBUG",
            .Trace => return "TRACE",
        }
    }

    /// Parses a `LevelFilter` case-insensitively (`FromStr for LevelFilter`).
    pub static fn fromStr(s: []const u8): LevelFilter? {
        if (std.ascii.eqlIgnoreCase(s, "off")) {
            return .Off;
        }
        if (lvl := Level.fromStr(s)) {
            return lvl.toLevelFilter();
        }
        return null;
    }

    /// Returns the next more severe `LevelFilter`, saturating at `Off`
    /// (`LevelFilter::increment_severity`).
    pub fn incrementSeverity(): LevelFilter {
        switch (_) {
            .Off => return .Off,
            .Error => return .Off,
            .Warn => return .Error,
            .Info => return .Warn,
            .Debug => return .Info,
            .Trace => return .Debug,
        }
    }

    /// Returns the next less severe `LevelFilter`, saturating at `Trace`
    /// (`LevelFilter::decrement_severity`).
    pub fn decrementSeverity(): LevelFilter {
        switch (_) {
            .Off => return .Error,
            .Error => return .Warn,
            .Warn => return .Info,
            .Info => return .Debug,
            .Debug => return .Trace,
            .Trace => return .Trace,
        }
    }

    /// Returns `true` if `level` passes this filter (`level <= self`).
    pub fn allows(level: Level): bool {
        return (@intFromEnum(level) as u8) <= (@intFromEnum(_) as u8);
    }
}

// ============================================================================
// `Metadata` & `MetadataBuilder` (`log-0.4.29/src/lib.rs:1120-1240`)
// ============================================================================

/// Metadata about a log message (`log::Metadata<'a>`).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct Metadata {
    /// Verbosity level of the message.
    pub level_val: Level = .Info,
    /// Target module/subsystem name.
    pub target_val: []const u8 = "",

    /// Returns a new `MetadataBuilder` (`Metadata::builder`).
    pub static fn builder(): MetadataBuilder {
        return MetadataBuilder.new();
    }

    /// The verbosity level of the message (`Metadata::level`).
    pub fn level(): Level {
        return _.level_val;
    }

    /// The name of the target of the directive (`Metadata::target`).
    pub fn target(): []const u8 {
        return _.target_val;
    }
}

/// Builder for `Metadata` (`log::MetadataBuilder<'a>`).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct MetadataBuilder {
    /// In-progress metadata value.
    pub meta: Metadata = Metadata{},

    /// Construct a new `MetadataBuilder` (`MetadataBuilder::new`).
    pub static fn new(): MetadataBuilder {
        return MetadataBuilder{ meta: Metadata{} };
    }

    /// Setter for `Metadata.level` (`MetadataBuilder::level`).
    pub fn withLevel(*_, lvl: Level): *MetadataBuilder {
        _.meta.level_val = lvl;
        return _;
    }

    /// Setter for `Metadata.target` (`MetadataBuilder::target`).
    pub fn withTarget(*_, target: []const u8): *MetadataBuilder {
        _.meta.target_val = target;
        return _;
    }

    /// Build the final `Metadata` (`MetadataBuilder::build`).
    pub fn build(): Metadata {
        return _.meta;
    }
}

// ============================================================================
// `Record` & `RecordBuilder` (`log-0.4.29/src/lib.rs:842-1115`)
// ============================================================================

/// The "payload" of a log message (`log::Record<'a>`).
///
/// `Record` carries the `Metadata` (level + target), formatted message text,
/// optional source location (`module_path`, `file`, `line`), and optional
/// structured key-value pairs (`log::kv::Source`).
@[Copy, Clone, Debug]
pub struct Record {
    /// Log metadata (level and target).
    pub meta: Metadata = Metadata{},
    /// Formatted log message payload.
    pub args_val: []const u8 = "",
    /// Optional module path where the log originated.
    pub module_path_val: ([]const u8)? = null,
    /// Optional source file path where the log originated.
    pub file_val: ([]const u8)? = null,
    /// Optional source line number where the log originated.
    pub line_val: u32? = null,
    /// Optional structured key-value pairs (`#[cfg(feature = "kv")]`).
    pub kvs: []const KvPair = &.{},

    /// Returns a new `RecordBuilder` (`Record::builder`).
    pub static fn builder(): RecordBuilder {
        return RecordBuilder.new();
    }

    /// The message body (`Record::args`).
    pub fn args(): []const u8 {
        return _.args_val;
    }

    /// Metadata about the log directive (`Record::metadata`).
    pub fn metadata(): Metadata {
        return _.meta;
    }

    /// The verbosity level of the message (`Record::level`).
    pub fn level(): Level {
        return _.meta.level();
    }

    /// The name of the target of the directive (`Record::target`).
    pub fn target(): []const u8 {
        return _.meta.target();
    }

    /// The module path of the message (`Record::module_path`).
    pub fn modulePath(): ([]const u8)? {
        return _.module_path_val;
    }

    /// The source file containing the message (`Record::file`).
    pub fn file(): ([]const u8)? {
        return _.file_val;
    }

    /// The line containing the message (`Record::line`).
    pub fn line(): u32? {
        return _.line_val;
    }

    /// The structured key-values associated with this record (`Record::key_values`).
    @cfg(FEATURE_KV)
    pub fn keyValues(): KvSliceSource {
        return KvSliceSource.fromSlice(_.kvs);
    }

    /// Create a `RecordBuilder` pre-populated with this record's fields (`Record::to_builder`).
    pub fn toBuilder(): RecordBuilder {
        return RecordBuilder{ record: _ };
    }
}

/// Builder for `Record` (`log::RecordBuilder<'a>`).
@[Copy, Clone, Debug]
pub struct RecordBuilder {
    /// In-progress record value.
    pub record: Record = Record{},

    /// Construct a new `RecordBuilder` (`RecordBuilder::new`).
    pub static fn new(): RecordBuilder {
        return RecordBuilder{ record: Record{} };
    }

    /// Set the message text (`RecordBuilder::args`).
    pub fn withArgs(*_, args: []const u8): *RecordBuilder {
        _.record.args_val = args;
        return _;
    }

    /// Set the `Metadata` (`RecordBuilder::metadata`).
    pub fn withMetadata(*_, meta: Metadata): *RecordBuilder {
        _.record.meta = meta;
        return _;
    }

    /// Set the `Level` (`RecordBuilder::level`).
    pub fn withLevel(*_, lvl: Level): *RecordBuilder {
        _.record.meta.level_val = lvl;
        return _;
    }

    /// Set the target (`RecordBuilder::target`).
    pub fn withTarget(*_, target: []const u8): *RecordBuilder {
        _.record.meta.target_val = target;
        return _;
    }

    /// Set the module path (`RecordBuilder::module_path`).
    pub fn withModulePath(*_, path: ([]const u8)?): *RecordBuilder {
        _.record.module_path_val = path;
        return _;
    }

    /// Set the file path (`RecordBuilder::file`).
    pub fn withFile(*_, path: ([]const u8)?): *RecordBuilder {
        _.record.file_val = path;
        return _;
    }

    /// Set the source line number (`RecordBuilder::line`).
    pub fn withLine(*_, line: u32?): *RecordBuilder {
        _.record.line_val = line;
        return _;
    }

    /// Attach structured key-value pairs (`RecordBuilder::key_values`).
    @cfg(FEATURE_KV)
    pub fn withKeyValues(*_, kvs: []const KvPair): *RecordBuilder {
        _.record.kvs = kvs;
        return _;
    }

    /// Build the final `Record` (`RecordBuilder::build`).
    pub fn build(): Record {
        return _.record;
    }
}

// ============================================================================
// `Log` Trait, `KVs` Trait, `NopLogger`, `GlobalLogger` (`log-0.4.29/src/lib.rs`)
// ============================================================================

/// A trait encapsulating the operations required of a logger (`log::Log`).
pub trait Log {
    /// Determines if a log message with the specified `metadata` would be logged.
    fn enabled(metadata: Metadata): bool;

    /// Logs the `Record`.
    fn log(*_, record: Record);

    /// Flushes any buffered records.
    fn flush(*_);
}

/// Private helper trait abstracting key-value collections passed to `log!`
/// (`log::__private_api::KVs`).
pub trait KVs {
    /// Number of key-value pairs attached to this log call.
    fn kvCount(): usize;

    /// Slice view of the key-value pairs.
    fn kvSlice(): []const KvPair;
}

impl KVs for KvSliceSource {
    pub fn kvCount(): usize {
        return _.pairs.len;
    }

    pub fn kvSlice(): []const KvPair {
        return _.pairs;
    }
}

/// A no-op logger that discards all records (`log::NopLogger`).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct NopLogger {
    _unused: u8 = 0,

    /// Construct a `NopLogger`.
    pub static fn new(): NopLogger {
        return NopLogger{};
    }
}

impl Log for NopLogger {
    pub fn enabled(metadata: Metadata): bool {
        * = metadata;
        return false;
    }

    pub fn log(*_, record: Record) {
        * = record;
    }

    pub fn flush(*_) {}
}

/// Maximum number of records stored in `CaptureLogger`.
pub const CAPTURE_LOGGER_CAP: usize = 64;

/// Global facade state mirroring `log::__private_api::GlobalLogger`, `max_level`,
/// and `set_max_level`.
pub struct GlobalLogger {
    /// Active global level filter.
    pub filter: LevelFilter = .Off,
    /// Total number of records accepted by this logger.
    pub logged_count: usize = 0,
    /// Total number of `flush()` calls received.
    pub flush_count: usize = 0,
    /// Most recently logged record, if any.
    pub last_record: Record? = null,

    /// Construct a `GlobalLogger` with initial filter `filter`.
    pub static fn new(filter: LevelFilter): GlobalLogger {
        return GlobalLogger{
            filter: filter,
            logged_count: 0,
            flush_count: 0,
            last_record: null,
        };
    }

    /// Return the active maximum log level filter (`log::max_level`).
    pub fn maxLevel(): LevelFilter {
        return _.filter;
    }

    /// Set the active maximum log level filter (`log::set_max_level`).
    pub fn setMaxLevel(*_, filter: LevelFilter) {
        _.filter = filter;
    }

    /// Reset counters and clear `last_record`.
    pub fn clear(*_) {
        _.logged_count = 0;
        _.flush_count = 0;
        _.last_record = null;
    }
}

impl Log for GlobalLogger {
    pub fn enabled(metadata: Metadata): bool {
        return _.filter.allows(metadata.level());
    }

    pub fn log(*_, record: Record) {
        if (!_.enabled(record.metadata())) {
            return;
        }
        _.logged_count += 1;
        _.last_record = record;
    }

    pub fn flush(*_) {
        _.flush_count += 1;
    }
}

// ============================================================================
// Migrated `log-0.4.29/src/macros.rs` (All 20 Macro Rules) & `__private_api`
// ============================================================================

/// Resolve the logger instance (migrated `__log_logger!`).
pub fn logLogger(logger: *GlobalLogger): *GlobalLogger {
    return logger;
}

/// Check whether a log level + target is enabled on `logger`
/// (migrated `log_enabled!` & `__log_enabled!`).
pub fn logEnabled(logger: *GlobalLogger, level: Level, target: []const u8): bool {
    if (!STATIC_MAX_LEVEL.allows(level)) {
        return false;
    }
    if (!logger.maxLevel().allows(level)) {
        return false;
    }
    const meta = Metadata{ level_val: level, target_val: target };
    return logger.enabled(meta);
}

/// Core dispatch routine (migrated `log!` & `__log!`).
pub fn logRecord(
    logger: *GlobalLogger,
    level: Level,
    target: []const u8,
    args: []const u8,
    kvs: []const KvPair,
    module_path: ([]const u8)?,
    file: ([]const u8)?,
    line: u32?,
) {
    if (!logEnabled(logger, level, target)) {
        return;
    }
    const rec = Record{
        meta: Metadata{ level_val: level, target_val: target },
        args_val: args,
        module_path_val: module_path,
        file_val: file,
        line_val: line,
        kvs: kvs,
    };
    logger.log(rec);
}

/// Log a message at the `Error` level (migrated `error!`).
pub fn logError(logger: *GlobalLogger, target: []const u8, msg: []const u8, kvs: []const KvPair) {
    logRecord(logger, .Error, target, msg, kvs, null, null, null);
}

/// Log a message at the `Warn` level (migrated `warn!`).
pub fn logWarn(logger: *GlobalLogger, target: []const u8, msg: []const u8, kvs: []const KvPair) {
    logRecord(logger, .Warn, target, msg, kvs, null, null, null);
}

/// Log a message at the `Info` level (migrated `info!`).
pub fn logInfo(logger: *GlobalLogger, target: []const u8, msg: []const u8, kvs: []const KvPair) {
    logRecord(logger, .Info, target, msg, kvs, null, null, null);
}

/// Log a message at the `Debug` level (migrated `debug!`).
pub fn logDebug(logger: *GlobalLogger, target: []const u8, msg: []const u8, kvs: []const KvPair) {
    logRecord(logger, .Debug, target, msg, kvs, null, null, null);
}

/// Log a message at the `Trace` level (migrated `trace!`).
pub fn logTrace(logger: *GlobalLogger, target: []const u8, msg: []const u8, kvs: []const KvPair) {
    logRecord(logger, .Trace, target, msg, kvs, null, null, null);
}

/// Construct a structured `Key` from a string literal or identifier (migrated `__log_key!`).
@cfg(FEATURE_KV)
pub fn logKey(name: []const u8): Key {
    return Key.fromStr(name);
}

/// Capture a plain `Value` for structured logging (migrated `__log_value!` & `capture_to_value`).
@cfg(FEATURE_KV)
pub fn logValue(val: Value): Value {
    return val;
}

/// Capture a `Debug` value (migrated `__log_value!(v:?)` & `capture_debug`).
@cfg(FEATURE_KV)
pub fn captureDebug(repr: []const u8): Value {
    return asDebug(repr);
}

/// Capture a `Display` value (migrated `__log_value!(v:%)` & `capture_display`).
@cfg(FEATURE_KV)
pub fn captureDisplay(repr: []const u8): Value {
    return asDisplay(repr);
}

/// Capture an `Error` value (migrated `__log_value_error!` & `capture_error`).
@cfg(FEATURE_KV_STD)
pub fn logValueError(msg: []const u8): Value {
    return asError(msg);
}

/// Capture a `serde` value (migrated `__log_value_serde!` & `capture_serde`).
@cfg(FEATURE_KV_SERDE)
pub fn logValueSerde(repr: []const u8): Value {
    return asSerde(repr);
}

/// Capture an `sval` value (migrated `__log_value_sval!` & `capture_sval`).
@cfg(FEATURE_KV_SVAL)
pub fn logValueSval(repr: []const u8): Value {
    return asSval(repr);
}
