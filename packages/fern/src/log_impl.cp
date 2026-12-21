// Runtime logging engine for `fern`: `LevelConfiguration`, `FormatCallback`,
// `Formatter`, `Filter`, `RuntimeOutput` backends, and `RuntimeDispatch`.
//
// Ported from Rust `fern` v0.7.1 (`src/log_impl.rs`).

const std = @import("std");
import { Level, LevelFilter, Metadata, Record, LogVTable } from "./log_types";
import { SyslogOutput } from "./syslog";
import { DateBased } from "./date_based";

/// Threshold above which `LevelConfiguration` switches from linear slice scan
/// (`minimal`) to hash map lookup (`many`), matching upstream `fern`'s benchmarked
/// threshold of 15 entries.
pub const LEVEL_MAP_THRESHOLD: usize = 15;

/// A single `(module_prefix, level_filter)` override pair.
pub struct ModuleLevelEntry {
    module: []u8,
    level: LevelFilter,
}

let empty_module_entries: [0]ModuleLevelEntry = [];

/// Mode tag for `LevelConfiguration`.
pub enum LevelConfigMode: u8 {
    just_default,
    minimal,
    many,
}

/// Optimized per-module `LevelFilter` lookup table.
///
/// Mirrors upstream `fern::log_impl::LevelConfiguration`:
/// - `just_default`: zero module overrides (fastest path)
/// - `minimal`: <= 15 overrides stored in a compact slice (cache-friendly scan)
/// - `many`: > 15 overrides stored in a `StringHashMap(LevelFilter)`
pub struct LevelConfiguration {
    alloc: std.mem.Allocator,
    mode: LevelConfigMode = .just_default,
    minimal_entries: []ModuleLevelEntry = &empty_module_entries,
    many_map: std.StringHashMap(LevelFilter)? = null,

    /// Construct an empty `LevelConfiguration` (`just_default`).
    pub static fn empty(alloc: std.mem.Allocator): LevelConfiguration {
        return LevelConfiguration {
            alloc: alloc,
            mode: .just_default,
            minimal_entries: &empty_module_entries,
            many_map: null,
        };
    }

    /// Build a `LevelConfiguration` from owned `(module, level)` pairs.
    /// Takes ownership of the `module` slices inside `entries`.
    pub static fn fromEntries(
        alloc: std.mem.Allocator,
        entries: []ModuleLevelEntry,
    ): !LevelConfiguration {
        if (entries.len == 0) {
            unsafe { alloc.free(entries); }
            return LevelConfiguration.empty(alloc);
        }
        if (entries.len <= LEVEL_MAP_THRESHOLD) {
            return LevelConfiguration {
                alloc: alloc,
                mode: .minimal,
                minimal_entries: entries,
                many_map: null,
            };
        }
        let map = std.StringHashMap(LevelFilter).init(alloc);
        errdefer {
            let kit = map.keyIterator();
            while (k := kit.next()) unsafe { alloc.free(k.*); }
            map.deinit();
        }
        for (entry of entries) {
            if (old := map.fetchPut(entry.module, entry.level) catch |e| {
                unsafe { alloc.free(entry.module); }
                return e;
            }) {
                unsafe { alloc.free(old.key); }
            }
        }
        unsafe { alloc.free(entries); }
        return LevelConfiguration {
            alloc: alloc,
            mode: .many,
            minimal_entries: &empty_module_entries,
            many_map: map,
        };
    }

    /// Look up the most specific `LevelFilter` matching `module`.
    ///
    /// First checks exact match on `module`, then walks backwards over `"::"`
    /// separators (e.g. `"hyper::http::h1"` -> `"hyper::http"` -> `"hyper"`),
    /// matching upstream `LevelConfiguration::find_module` byte-for-byte.
    pub fn findModule(module: []const u8): LevelFilter? {
        if (_.mode == .just_default) return null;

        if (exact := _.findExact(module)) {
            return exact;
        }

        let last_char_colon = false;
        let idx: usize = module.len;
        while (idx > 0) {
            idx -= 1;
            const ch = module[idx];
            if (last_char_colon) {
                last_char_colon = false;
                if (ch == ':') {
                    const sub_module = module[0..idx];
                    if (found := _.findExact(sub_module)) {
                        return found;
                    }
                }
            } else if (ch == ':') {
                last_char_colon = true;
            }
        }
        return null;
    }

    /// Exact-match lookup for `module` without prefix traversal.
    pub fn findExact(module: []const u8): LevelFilter? {
        switch (_.mode) {
            .just_default => return null,
            .minimal => {
                for (entry of _.minimal_entries) {
                    if (std.mem.eql(u8, entry.module, module)) {
                        return entry.level;
                    }
                }
                return null;
            },
            .many => {
                if (map := _.many_map) {
                    return map.get(module);
                }
                return null;
            },
        }
    }

    /// Compute the maximum `LevelFilter` across `default_level` and all overrides.
    pub fn maxLevel(default_level: LevelFilter): LevelFilter {
        let best = default_level;
        switch (_.mode) {
            .just_default => return best,
            .minimal => {
                for (entry of _.minimal_entries) {
                    best = best.maxWith(entry.level);
                }
                return best;
            },
            .many => {
                if (map := _.many_map) {
                    let vit = map.valueIterator();
                    while (lvl := vit.next()) {
                        best = best.maxWith(lvl.*);
                    }
                }
                return best;
            },
        }
    }

    /// Return the number of module-specific overrides stored.
    pub fn count(): usize {
        switch (_.mode) {
            .just_default => return 0,
            .minimal => return _.minimal_entries.len,
            .many => {
                if (map := _.many_map) return map.count();
                return 0;
            },
        }
    }

    /// Free all owned module strings and backing storage.
    pub fn deinit(*_) {
        switch (_.mode) {
            .just_default => {},
            .minimal => {
                for (entry of _.minimal_entries) {
                    unsafe { _.alloc.free(entry.module); }
                }
                unsafe { _.alloc.free(_.minimal_entries); }
                _.minimal_entries = &empty_module_entries;
            },
            .many => {
                if (map := _.many_map) {
                    let mut_map = map;
                    let kit = mut_map.keyIterator();
                    while (k := kit.next()) {
                        unsafe { _.alloc.free(k.*); }
                    }
                    mut_map.deinit();
                    _.many_map = null;
                }
            },
        }
        _.mode = .just_default;
    }
}

/// Callback passed into a `Formatter` function to finalize and dispatch the
/// formatted message without requiring the formatter to return an owned string.
///
/// Mirrors Rust `fern::FormatCallback`:
/// ```
/// fn myFmt(out: *FormatCallback, message: []const u8, record: Record) {
///     var buf: [256]u8 = undefined;
///     const line = std.fmt.bufPrint(&buf, "[{s}] {s}", .{record.level().asStr(), message}) catch message;
///     out.finish(line);
/// }
/// ```
pub struct FormatCallback {
    finished: bool = false,
    dispatch: *RuntimeDispatch,
    record: Record,

    /// Construct a `FormatCallback` bound to `dispatch` and `record`.
    pub static fn init(dispatch: *RuntimeDispatch, record: Record): FormatCallback {
        return FormatCallback {
            finished: false,
            dispatch: dispatch,
            record: record,
        };
    }

    /// Finish formatting and forward `formatted_message` to all child outputs
    /// of the enclosing `Dispatch`.
    ///
    /// If `finish` is called more than once on the same callback, subsequent
    /// calls are ignored to prevent duplicate log emission.
    pub fn finish(*_, formatted_message: []const u8) {
        if (_.finished) return;
        _.finished = true;
        const formatted_record = _.record.withBody(formatted_message);
        _.dispatch.finishLogging(formatted_record);
    }

    /// Format a message using `std.fmt.allocPrint` and immediately pass it to
    /// `finish`, freeing the temporary buffer afterwards.
    pub fn finishFmt(*_, alloc: std.mem.Allocator, comptime fmt_str: []const u8, args: anytype) {
        const formatted = std.fmt.allocPrint(alloc, fmt_str, args) catch {
            _.finish(_.record.args());
            return;
        };
        defer { unsafe { alloc.free(formatted); } }
        _.finish(formatted);
    }

    /// Returns `true` if `finish` has been invoked on this callback.
    pub fn wasFinished(): bool {
        return _.finished;
    }
}

/// Stateless formatter callback signature.
pub type PlainFormatterFn = *const fn (*FormatCallback, []const u8, Record) void;

/// Stateful formatter callback signature receiving an opaque user context pointer.
pub type CtxFormatterFn = *const fn (*anyopaque, *FormatCallback, []const u8, Record) void;

/// Formatter descriptor supporting both stateless function pointers and stateful
/// `(ctx, fn)` closures.
pub struct Formatter {
    plain_fn: PlainFormatterFn? = null,
    ctx_fn: CtxFormatterFn? = null,
    ctx: (*anyopaque)? = null,

    /// Construct a `Formatter` from a plain function pointer.
    pub static fn fromFn(func: PlainFormatterFn): Formatter {
        return Formatter { plain_fn: func };
    }

    /// Construct a `Formatter` from a context pointer and callback function.
    pub static fn fromCtx(ctx: *anyopaque, func: CtxFormatterFn): Formatter {
        return Formatter { ctx_fn: func, ctx: ctx };
    }

    /// Invoke the formatter with `callback`, `message`, and `record`.
    pub fn call(callback: *FormatCallback, message: []const u8, record: Record) {
        if (f := _.plain_fn) {
            f(callback, message, record);
            return;
        }
        if (cf := _.ctx_fn) {
            if (c := _.ctx) {
                cf(c, callback, message, record);
            }
        }
    }
}

/// Stateless metadata filter predicate signature.
pub type PlainFilterFn = *const fn (Metadata) bool;

/// Stateful metadata filter predicate signature receiving an opaque context pointer.
pub type CtxFilterFn = *const fn (*anyopaque, Metadata) bool;

/// Filter descriptor supporting both stateless and stateful predicates.
pub struct Filter {
    plain_fn: PlainFilterFn? = null,
    ctx_fn: CtxFilterFn? = null,
    ctx: (*anyopaque)? = null,

    /// Construct a `Filter` from a plain function pointer.
    pub static fn fromFn(func: PlainFilterFn): Filter {
        return Filter { plain_fn: func };
    }

    /// Construct a `Filter` from a context pointer and predicate function.
    pub static fn fromCtx(ctx: *anyopaque, func: CtxFilterFn): Filter {
        return Filter { ctx_fn: func, ctx: ctx };
    }

    /// Evaluate the filter predicate against `meta`.
    pub fn matches(meta: Metadata): bool {
        if (f := _.plain_fn) return f(meta);
        if (cf := _.ctx_fn) {
            if (c := _.ctx) return cf(c, meta);
        }
        return true;
    }
}

fn writeAllPosixFd(fd: i32, data: []const u8) {
    let written: usize = 0;
    while (written < data.len) {
        const n = std.c.write(fd, data.ptr + written, data.len - written);
        if (n <= 0) break;
        written += @as(usize, @intCast(n));
    }
}

/// Output backend writing formatted log lines to standard output (fd 1).
pub struct StdoutOutput {
    line_sep: []const u8 = "\n",

    pub fn enabled(_meta: Metadata): bool {
        * = _meta;
        return true;
    }

    pub fn log(record: Record) {
        writeAllPosixFd(1, record.args());
        writeAllPosixFd(1, _.line_sep);
    }

    pub fn flush() {}
}

/// Output backend writing formatted log lines to standard error (fd 2).
pub struct StderrOutput {
    line_sep: []const u8 = "\n",

    pub fn enabled(_meta: Metadata): bool {
        * = _meta;
        return true;
    }

    pub fn log(record: Record) {
        writeAllPosixFd(2, record.args());
        writeAllPosixFd(2, _.line_sep);
    }

    pub fn flush() {}
}

/// Output backend writing formatted log lines to an open POSIX file descriptor.
pub struct FileOutput {
    fd: i32,
    owns_fd: bool = true,
    line_sep: []const u8 = "\n",

    pub fn enabled(_meta: Metadata): bool {
        * = _meta;
        return true;
    }

    pub fn log(record: Record) {
        if (_.fd < 0) return;
        writeAllPosixFd(_.fd, record.args());
        writeAllPosixFd(_.fd, _.line_sep);
    }

    pub fn flush() {}

    pub fn deinit(*_) {
        if (_.owns_fd and _.fd >= 0) {
            * = std.c.close(_.fd);
            _.fd = -1;
        }
    }
}

/// In-memory byte buffer sink (`*std.ArrayList(u8)`) mirroring `Box<dyn Write>`.
pub struct BufferOutput {
    alloc: std.mem.Allocator,
    buf: *std.ArrayList(u8),
    line_sep: []const u8 = "\n",

    pub fn enabled(_meta: Metadata): bool {
        * = _meta;
        return true;
    }

    pub fn log(record: Record) {
        _.buf.appendSlice(_.alloc, record.args()) catch return;
        _.buf.appendSlice(_.alloc, _.line_sep) catch return;
    }

    pub fn flush() {}
}

/// In-memory message queue sink (`*std.ArrayList([]u8)`) mirroring `mpsc::Sender<String>`.
pub struct ChannelOutput {
    alloc: std.mem.Allocator,
    queue: *std.ArrayList([]u8),
    line_sep: []const u8 = "\n",

    pub fn enabled(_meta: Metadata): bool {
        * = _meta;
        return true;
    }

    pub fn log(record: Record) {
        const line = std.fmt.allocPrint(_.alloc, "{s}{s}", .{ record.args(), _.line_sep }) catch return;
        _.queue.append(_.alloc, line) catch {
            unsafe { _.alloc.free(line); }
        };
    }

    pub fn flush() {}
}

/// Custom callback sink mirroring `Box<dyn log::Log>` / `fern::Output::call`.
pub type LogCallbackFn = *const fn (*anyopaque, Record) void;

pub struct CallbackOutput {
    ctx: *anyopaque,
    callback: LogCallbackFn,

    pub fn enabled(_meta: Metadata): bool {
        * = _meta;
        return true;
    }

    pub fn log(record: Record) {
        _.callback(_.ctx, record);
    }

    pub fn flush() {}
}

/// Output backend that panics on every received log record (mirrors `fern::Panic`).
pub struct PanicOutput {
    _marker: u0 = 0,

    pub fn enabled(_meta: Metadata): bool {
        * = _meta;
        return true;
    }

    pub fn log(record: Record) {
        std.debug.panic("{s}", .{record.args()});
    }

    pub fn flush() {}
}

/// Output backend that discards all log records (mirrors `fern::log_impl::Null`).
pub struct NullOutput {
    _marker: u0 = 0,

    pub fn enabled(_meta: Metadata): bool {
        * = _meta;
        return false;
    }

    pub fn log(_record: Record) {
        * = _record;
    }

    pub fn flush() {}
}

/// Reference-counted handle to a compiled `RuntimeDispatch`, enabling diamond
/// DAG fan-out where multiple parent `Dispatch` nodes share one child logger
/// without duplicating state (mirrors `Arc<log_impl::Dispatch>` / `SharedDispatch`).
pub struct SharedRuntimeDispatch {
    alloc: std.mem.Allocator,
    ptr: *RuntimeDispatch,
    ref_count: *usize,

    pub static fn init(alloc: std.mem.Allocator, inner: *RuntimeDispatch): !SharedRuntimeDispatch {
        let rc = try unsafe { alloc.create(usize) };
        rc.* = 1;
        return SharedRuntimeDispatch {
            alloc: alloc,
            ptr: inner,
            ref_count: rc,
        };
    }

    pub fn cloneRef(): SharedRuntimeDispatch {
        _.ref_count.* += 1;
        return SharedRuntimeDispatch {
            alloc: _.alloc,
            ptr: _.ptr,
            ref_count: _.ref_count,
        };
    }

    pub fn enabled(meta: Metadata): bool {
        return _.ptr.enabled(meta);
    }

    pub fn log(record: Record) {
        _.ptr.log(record);
    }

    pub fn flush() {
        _.ptr.flush();
    }

    pub fn deinit(*_) {
        if (_.ref_count.* <= 1) {
            _.ptr.deinit();
            unsafe { _.alloc.destroy(_.ptr); }
            unsafe { _.alloc.destroy(_.ref_count); }
        } else {
            _.ref_count.* -= 1;
        }
    }
}

/// Tagged union of all compiled runtime output backends supported by `fern`.
pub union(enum) RuntimeOutput {
    stdout_out: StdoutOutput,
    stderr_out: StderrOutput,
    file_out: FileOutput,
    buffer_out: BufferOutput,
    channel_out: ChannelOutput,
    callback_out: CallbackOutput,
    vtable_out: LogVTable,
    syslog_out: *SyslogOutput,
    date_based_out: *DateBased,
    dispatch_out: *RuntimeDispatch,
    shared_dispatch_out: SharedRuntimeDispatch,
    panic_out: PanicOutput,
    null_out: NullOutput,

    /// Query whether this output accepts `meta`.
    pub fn enabled(meta: Metadata): bool {
        switch (_) {
            .stdout_out => |o| return o.enabled(meta),
            .stderr_out => |o| return o.enabled(meta),
            .file_out => |o| return o.enabled(meta),
            .buffer_out => |o| return o.enabled(meta),
            .channel_out => |o| return o.enabled(meta),
            .callback_out => |o| return o.enabled(meta),
            .vtable_out => |o| return o.enabled(meta),
            .syslog_out => return true,
            .date_based_out => return true,
            .dispatch_out => |d| return d.enabled(meta),
            .shared_dispatch_out => |sd| return sd.enabled(meta),
            .panic_out => |o| return o.enabled(meta),
            .null_out => |o| return o.enabled(meta),
        }
    }

    /// Emit `record` to this output backend.
    pub fn log(*_, record: Record) {
        switch (_.*) {
            .stdout_out => |o| o.log(record),
            .stderr_out => |o| o.log(record),
            .file_out => |o| o.log(record),
            .buffer_out => |o| o.log(record),
            .channel_out => |o| o.log(record),
            .callback_out => |o| o.log(record),
            .vtable_out => |o| o.log(record),
            .syslog_out => |s| s.logRecord(record),
            .date_based_out => |db| db.logRecord(record),
            .dispatch_out => |d| d.log(record),
            .shared_dispatch_out => |sd| sd.log(record),
            .panic_out => |o| o.log(record),
            .null_out => |o| o.log(record),
        }
    }

    /// Flush buffered data in this output backend.
    pub fn flush(*_) {
        switch (_.*) {
            .stdout_out => |o| o.flush(),
            .stderr_out => |o| o.flush(),
            .file_out => |o| o.flush(),
            .buffer_out => |o| o.flush(),
            .channel_out => |o| o.flush(),
            .callback_out => |o| o.flush(),
            .vtable_out => |o| o.flush(),
            .syslog_out => {},
            .date_based_out => |db| db.flush(),
            .dispatch_out => |d| d.flush(),
            .shared_dispatch_out => |sd| sd.flush(),
            .panic_out => |o| o.flush(),
            .null_out => |o| o.flush(),
        }
    }

    /// Release resources owned by this output backend.
    pub fn deinit(*_, alloc: std.mem.Allocator) {
        switch (_.*) {
            .file_out => |*f| f.deinit(),
            .syslog_out => |s| {
                s.deinit();
                unsafe { alloc.destroy(s); }
            },
            .date_based_out => |db| {
                db.deinit();
                unsafe { alloc.destroy(db); }
            },
            .dispatch_out => |d| {
                d.deinit();
                unsafe { alloc.destroy(d); }
            },
            .shared_dispatch_out => |*sd| sd.deinit(),
            else => {},
        }
    }
}

/// Compiled runtime logging dispatcher.
///
/// Evaluates level thresholds (`default_level` + `levels`), custom `filters`,
/// optional `format` callback, and forwards accepted records to all chained
/// `outputs`.
pub struct RuntimeDispatch {
    alloc: std.mem.Allocator,
    outputs: []RuntimeOutput,
    default_level: LevelFilter,
    levels: LevelConfiguration,
    format: Formatter?,
    filters: []Filter,

    /// Check whether `meta` passes this dispatch's own level & filter rules
    /// (without checking child outputs).
    pub fn baseEnabled(meta: Metadata): bool {
        const effective_level = _.levels.findModule(meta.target) orelse _.default_level;
        if (!effective_level.allows(meta.level)) {
            return false;
        }
        for (flt of _.filters) {
            if (!flt.matches(meta)) {
                return false;
            }
        }
        return true;
    }

    /// Check whether `meta` passes this dispatch AND at least one child output
    /// is enabled for `meta` (matching upstream `Dispatch::enabled`).
    pub fn enabled(meta: Metadata): bool {
        if (!_.baseEnabled(meta)) return false;
        for (out of _.outputs) {
            if (out.enabled(meta)) return true;
        }
        return false;
    }

    /// Process `record`: check `baseEnabled`, invoke `format` callback if
    /// configured, otherwise forward directly to `finishLogging`.
    pub fn log(*_, record: Record) {
        if (!_.baseEnabled(record.getMetadata())) {
            return;
        }
        if (fmt := _.format) {
            let cb = FormatCallback.init(_, record);
            fmt.call(&cb, record.args(), record);
        } else {
            _.finishLogging(record);
        }
    }

    /// Forward `record` to every chained child output.
    pub fn finishLogging(*_, record: Record) {
        for (i of 0.._.outputs.len) {
            _.outputs[i].log(record);
        }
    }

    /// Flush every chained child output.
    pub fn flush(*_) {
        for (i of 0.._.outputs.len) {
            _.outputs[i].flush();
        }
    }

    /// Create a `LogVTable` pointing to this `RuntimeDispatch` (for `apply()`).
    pub fn asVTable(*_): LogVTable {
        return LogVTable {
            ctx: unsafe { @ptrCast(_) },
            enabled_fn: runtimeDispatchVTableEnabled,
            log_fn: runtimeDispatchVTableLog,
            flush_fn: runtimeDispatchVTableFlush,
        };
    }

    /// Release all child outputs, filters, and level configuration.
    pub fn deinit(*_) {
        for (i of 0.._.outputs.len) {
            _.outputs[i].deinit(_.alloc);
        }
        unsafe { _.alloc.free(_.outputs); }
        unsafe { _.alloc.free(_.filters); }
        _.levels.deinit();
    }
}

fn runtimeDispatchVTableEnabled(ctx: *anyopaque, meta: Metadata): bool {
    const self: *RuntimeDispatch = unsafe { @ptrCast(@alignCast(ctx)) };
    return self.enabled(meta);
}

fn runtimeDispatchVTableLog(ctx: *anyopaque, record: Record) {
    const self: *RuntimeDispatch = unsafe { @ptrCast(@alignCast(ctx)) };
    self.log(record);
}

fn runtimeDispatchVTableFlush(ctx: *anyopaque) {
    const self: *RuntimeDispatch = unsafe { @ptrCast(@alignCast(ctx)) };
    self.flush();
}
