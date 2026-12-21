// Builder types for `fern`: `Dispatch`, `SharedDispatch`, `Output`, `Panic`,
// `CompiledLogger`, and `logFile` helper.
//
// Ported from Rust `fern` v0.7.1 (`src/builders.rs`).
//
// `Dispatch` uses a fluent builder pattern:
// ```
// let d = Dispatch.init(alloc);
// try d.level(.info);
// try d.levelFor("noisy::crate", .warn);
// d.formatFn(myFormatter);
// try d.chain(Output.buffer(alloc, &out_buf, "\n"));
// let compiled = try d.intoLog();
// defer compiled.deinit();
// compiled.log(Record.init(.info, "app", "hello"));
// ```

const std = @import("std");
import {
    Level,
    LevelFilter,
    Metadata,
    Record,
    LogVTable,
    SetLoggerError,
    setGlobalLogger,
} from "./log_types";
import { InitError, FernError } from "./errors";
import { SyslogOutput, Formatter3164, Formatter5424 } from "./syslog";
import { DateBased, DateBasedConfig } from "./date_based";
import {
    ModuleLevelEntry,
    LevelConfiguration,
    FormatCallback,
    PlainFormatterFn,
    CtxFormatterFn,
    Formatter,
    PlainFilterFn,
    CtxFilterFn,
    Filter,
    StdoutOutput,
    StderrOutput,
    FileOutput,
    BufferOutput,
    ChannelOutput,
    LogCallbackFn,
    CallbackOutput,
    PanicOutput,
    NullOutput,
    SharedRuntimeDispatch,
    RuntimeOutput,
    RuntimeDispatch,
} from "./log_impl";

/// Marker struct representing a panic-on-log output (mirrors `fern::Panic`).
pub struct Panic {
    _marker: u0 = 0,

    pub static fn init(): Panic {
        return Panic {};
    }
}

/// Result of compiling a `Dispatch` via `intoLog()`.
///
/// Holds the computed global `max_level` (the highest verbosity accepted by any
/// branch of the dispatch tree) and the compiled `RuntimeDispatch` root.
pub struct CompiledLogger {
    alloc: std.mem.Allocator,
    max_level: LevelFilter,
    root: *RuntimeDispatch,

    /// Return the maximum `LevelFilter` accepted anywhere in this logger tree.
    pub fn maxLevel(): LevelFilter {
        return _.max_level;
    }

    /// Check whether `meta` is enabled by this compiled logger.
    pub fn enabled(meta: Metadata): bool {
        if (!_.max_level.allows(meta.level)) return false;
        return _.root.enabled(meta);
    }

    /// Emit `record` through the compiled dispatch tree.
    pub fn log(record: Record) {
        if (!_.max_level.allows(record.level())) return;
        _.root.log(record);
    }

    /// Flush all outputs in the compiled dispatch tree.
    pub fn flush() {
        _.root.flush();
    }

    /// Obtain a `LogVTable` referencing this compiled logger (valid as long as
    /// `CompiledLogger` remains alive).
    pub fn asVTable(): LogVTable {
        return _.root.asVTable();
    }

    /// Install this compiled logger as the process-wide global logger.
    /// Caller must keep `CompiledLogger` alive until `resetGlobalLogger()` is called.
    pub fn installGlobal(): !void {
        try setGlobalLogger(_.asVTable(), _.max_level);
    }

    /// Release all resources owned by this compiled logger.
    pub fn deinit(*_) {
        _.root.deinit();
        unsafe { _.alloc.destroy(_.root); }
    }
}

/// Shareable compiled `Dispatch` that can be chained into multiple parent
/// `Dispatch` builders (diamond DAG topology), mirroring `fern::SharedDispatch`.
pub struct SharedDispatch {
    inner: SharedRuntimeDispatch,
    max_level: LevelFilter,

    /// Clone a reference to this `SharedDispatch` (increments refcount).
    pub fn clone(): SharedDispatch {
        return SharedDispatch {
            inner: _.inner.cloneRef(),
            max_level: _.max_level,
        };
    }

    /// Return the maximum `LevelFilter` of this shared sub-tree.
    pub fn maxLevel(): LevelFilter {
        return _.max_level;
    }

    /// Query whether `meta` is enabled by this shared sub-tree.
    pub fn enabled(meta: Metadata): bool {
        return _.inner.enabled(meta);
    }

    /// Log directly to this shared sub-tree.
    pub fn log(record: Record) {
        _.inner.log(record);
    }

    /// Flush this shared sub-tree.
    pub fn flush() {
        _.inner.flush();
    }

    /// Release this reference (destroys the underlying dispatch when the last
    /// reference is dropped).
    pub fn deinit(*_) {
        _.inner.deinit();
    }
}

/// A configurable logging output that can be passed to `Dispatch.chain(...)`.
///
/// Mirrors Rust `fern::Output`: supports stdout, stderr, files, in-memory
/// buffers, message channels, custom callbacks, `LogVTable`s, syslog (RFC 3164
/// & RFC 5424), date-based rotating log files, child `Dispatch`es,
/// `SharedDispatch`es, `Panic`, and `Null` outputs.
pub struct Output {
    kind: OutputInner,
    line_sep: []const u8 = "\n",

    /// Create an output writing to stdout with line separator `line_sep` (default `"\n"`).
    pub static fn stdout(line_sep: []const u8): Output {
        return Output {
            kind: OutputInner { stdout_kind: {} },
            line_sep: line_sep,
        };
    }

    /// Create an output writing to stderr with line separator `line_sep` (default `"\n"`).
    pub static fn stderr(line_sep: []const u8): Output {
        return Output {
            kind: OutputInner { stderr_kind: {} },
            line_sep: line_sep,
        };
    }

    /// Create an output writing to an already-open POSIX file descriptor `fd`.
    /// When `owns_fd` is `true`, `fd` is closed when the compiled logger is deinited.
    pub static fn file(fd: i32, owns_fd: bool, line_sep: []const u8): Output {
        return Output {
            kind: OutputInner { file_kind: FileOutput { fd: fd, owns_fd: owns_fd, line_sep: line_sep } },
            line_sep: line_sep,
        };
    }

    /// Open `path` in create + append mode (`logFile`) and wrap it as an `Output`.
    pub static fn filePath(alloc: std.mem.Allocator, path: []const u8, line_sep: []const u8): !Output {
        const fd = try logFile(alloc, path);
        return Output.file(fd, true, line_sep);
    }

    /// Create an output appending formatted lines into an in-memory `ArrayList(u8)`.
    pub static fn buffer(
        alloc: std.mem.Allocator,
        buf: *std.ArrayList(u8),
        line_sep: []const u8,
    ): Output {
        return Output {
            kind: OutputInner {
                buffer_kind: BufferOutput {
                    alloc: alloc,
                    buf: buf,
                    line_sep: line_sep,
                },
            },
            line_sep: line_sep,
        };
    }

    /// Create an output pushing each formatted line as an owned string into `queue`
    /// (mirrors `mpsc::Sender<String>`).
    pub static fn channel(
        alloc: std.mem.Allocator,
        queue: *std.ArrayList([]u8),
        line_sep: []const u8,
    ): Output {
        return Output {
            kind: OutputInner {
                channel_kind: ChannelOutput {
                    alloc: alloc,
                    queue: queue,
                    line_sep: line_sep,
                },
            },
            line_sep: line_sep,
        };
    }

    /// Create an output invoking a custom callback `fn(*anyopaque, Record)` for
    /// every accepted record (mirrors `fern::Output::call`).
    pub static fn call(ctx: *anyopaque, callback: LogCallbackFn): Output {
        return Output {
            kind: OutputInner {
                callback_kind: CallbackOutput {
                    ctx: ctx,
                    callback: callback,
                },
            },
            line_sep: "\n",
        };
    }

    /// Create an output delegating to an existing `LogVTable` (mirrors `Box<dyn log::Log>`).
    pub static fn logger(vtable: LogVTable): Output {
        return Output {
            kind: OutputInner { vtable_kind: vtable },
            line_sep: "\n",
        };
    }

    /// Create an RFC 3164 syslog output (transfers ownership of heap-allocated `*SyslogOutput`).
    pub static fn syslog(sys_out: *SyslogOutput): Output {
        return Output {
            kind: OutputInner { syslog_kind: sys_out },
            line_sep: "\n",
        };
    }

    /// Create a date-based rotating file output (transfers ownership of `*DateBased`).
    pub static fn dateBased(db: *DateBased): Output {
        return Output {
            kind: OutputInner { date_based_kind: db },
            line_sep: db.config.line_sep,
        };
    }

    /// Wrap a child `Dispatch` builder as an `Output` so it can be chained.
    pub static fn dispatch(child: *Dispatch): Output {
        return Output {
            kind: OutputInner { dispatch_kind: child },
            line_sep: "\n",
        };
    }

    /// Wrap a `SharedDispatch` handle as an `Output` (clones a refcount handle).
    pub static fn sharedDispatch(shared: SharedDispatch): Output {
        return Output {
            kind: OutputInner { shared_dispatch_kind: shared.clone() },
            line_sep: "\n",
        };
    }

    /// Create an output that panics on every logged record (mirrors `fern::Panic`).
    pub static fn panicOutput(): Output {
        return Output {
            kind: OutputInner { panic_kind: PanicOutput {} },
            line_sep: "\n",
        };
    }

    /// Create a silent sink that discards all records (mirrors `Null`).
    pub static fn nullOutput(): Output {
        return Output {
            kind: OutputInner { null_kind: NullOutput {} },
            line_sep: "\n",
        };
    }

    /// Override the line separator on this `Output` (fluent builder helper).
    pub fn withLineSep(sep: []const u8): Output {
        let next = Output {
            kind: _.kind,
            line_sep: sep,
        };
        switch (next.kind) {
            .file_kind => |*f| f.line_sep = sep,
            .buffer_kind => |*b| b.line_sep = sep,
            .channel_kind => |*c| c.line_sep = sep,
            else => {},
        }
        return next;
    }
}

const OutputInner = union(enum) {
    stdout_kind: void,
    stderr_kind: void,
    file_kind: FileOutput,
    buffer_kind: BufferOutput,
    channel_kind: ChannelOutput,
    callback_kind: CallbackOutput,
    vtable_kind: LogVTable,
    syslog_kind: *SyslogOutput,
    date_based_kind: *DateBased,
    dispatch_kind: *Dispatch,
    shared_dispatch_kind: SharedDispatch,
    panic_kind: PanicOutput,
    null_kind: NullOutput,
};

/// Result of compiling a single `Output` into a `(max_level, RuntimeOutput)` pair.
const CompiledOutput = struct {
    max_level: LevelFilter,
    output: RuntimeOutput,
};

fn compileOutput(alloc: std.mem.Allocator, out: Output): !CompiledOutput {
    switch (out.kind) {
        .stdout_kind => return CompiledOutput {
            max_level: .trace,
            output: RuntimeOutput { stdout_out: StdoutOutput { line_sep: out.line_sep } },
        },
        .stderr_kind => return CompiledOutput {
            max_level: .trace,
            output: RuntimeOutput { stderr_out: StderrOutput { line_sep: out.line_sep } },
        },
        .file_kind => |f| return CompiledOutput {
            max_level: .trace,
            output: RuntimeOutput { file_out: f },
        },
        .buffer_kind => |b| return CompiledOutput {
            max_level: .trace,
            output: RuntimeOutput { buffer_out: b },
        },
        .channel_kind => |c| return CompiledOutput {
            max_level: .trace,
            output: RuntimeOutput { channel_out: c },
        },
        .callback_kind => |cb| return CompiledOutput {
            max_level: .trace,
            output: RuntimeOutput { callback_out: cb },
        },
        .vtable_kind => |vt| return CompiledOutput {
            max_level: .trace,
            output: RuntimeOutput { vtable_out: vt },
        },
        .syslog_kind => |s| return CompiledOutput {
            max_level: .trace,
            output: RuntimeOutput { syslog_out: s },
        },
        .date_based_kind => |db| return CompiledOutput {
            max_level: .trace,
            output: RuntimeOutput { date_based_out: db },
        },
        .dispatch_kind => |child| {
            const compiled = try child.intoRuntimeDispatch();
            unsafe { alloc.destroy(child); }
            return CompiledOutput {
                max_level: compiled.max_level,
                output: RuntimeOutput { dispatch_out: compiled.root },
            };
        },
        .shared_dispatch_kind => |sd| return CompiledOutput {
            max_level: sd.max_level,
            output: RuntimeOutput { shared_dispatch_out: sd.inner },
        },
        .panic_kind => |p| return CompiledOutput {
            max_level: .trace,
            output: RuntimeOutput { panic_out: p },
        },
        .null_kind => |n| return CompiledOutput {
            max_level: .off,
            output: RuntimeOutput { null_out: n },
        },
    }
}

/// The base dispatch configuration builder for `fern`.
///
/// A `Dispatch` tree controls:
/// - **Formatting** (`format` / `formatFn` / `formatCtx`)
/// - **Global & per-module level filtering** (`level`, `levelFor`)
/// - **Arbitrary metadata predicates** (`filter` / `filterFn` / `filterCtx`)
/// - **Chaining outputs & sub-dispatches** (`chain`, `chainDispatch`, `chainShared`)
///
/// Mirrors Rust `fern::Dispatch`.
pub struct Dispatch {
    alloc: std.mem.Allocator,
    formatter: Formatter? = null,
    outputs: std.ArrayList(Output) = std.ArrayList(Output).empty,
    default_level: LevelFilter = .trace,
    levels: std.ArrayList(ModuleLevelEntry) = std.ArrayList(ModuleLevelEntry).empty,
    filters: std.ArrayList(Filter) = std.ArrayList(Filter).empty,
    consumed: bool = false,

    /// Create a new empty `Dispatch` builder.
    ///
    /// By default:
    /// - `default_level` is `LevelFilter.trace` (accepts all levels)
    /// - no formatter is set (messages pass through unchanged)
    /// - no filters or outputs are attached
    pub static fn init(alloc: std.mem.Allocator): Dispatch {
        return Dispatch {
            alloc: alloc,
            formatter: null,
            outputs: std.ArrayList(Output).empty,
            default_level: .trace,
            levels: std.ArrayList(ModuleLevelEntry).empty,
            filters: std.ArrayList(Filter).empty,
            consumed: false,
        };
    }

    /// Allocate a `Dispatch` on the heap (convenient for passing to `chainDispatch`).
    pub static fn create(alloc: std.mem.Allocator): !*Dispatch {
        let ptr = try unsafe { alloc.create(Dispatch) };
        ptr.* = Dispatch.init(alloc);
        return ptr;
    }

    /// Set a `Formatter` on this `Dispatch`.
    /// Replaces any previously configured formatter on this node.
    pub fn format(*_, fmt: Formatter): *Dispatch {
        _.formatter = fmt;
        return _;
    }

    /// Set a stateless formatter function on this `Dispatch`.
    pub fn formatFn(*_, func: PlainFormatterFn): *Dispatch {
        _.formatter = Formatter.fromFn(func);
        return _;
    }

    /// Set a stateful formatter closure `(ctx, func)` on this `Dispatch`.
    pub fn formatCtx(*_, ctx: *anyopaque, func: CtxFormatterFn): *Dispatch {
        _.formatter = Formatter.fromCtx(ctx, func);
        return _;
    }

    /// Chain an `Output` into this `Dispatch`.
    /// All records accepted by this `Dispatch` are forwarded to every chained output.
    pub fn chain(*_, out: Output): !*Dispatch {
        try _.outputs.append(_.alloc, out);
        return _;
    }

    /// Chain a heap-allocated child `Dispatch` into this `Dispatch`.
    /// Ownership of `child` transfers to this `Dispatch`.
    pub fn chainDispatch(*_, child: *Dispatch): !*Dispatch {
        try _.outputs.append(_.alloc, Output.dispatch(child));
        return _;
    }

    /// Chain a `SharedDispatch` into this `Dispatch` (increments its refcount).
    pub fn chainShared(*_, shared: SharedDispatch): !*Dispatch {
        try _.outputs.append(_.alloc, Output.sharedDispatch(shared));
        return _;
    }

    /// Set the default minimum `LevelFilter` for modules not matched by `levelFor`.
    pub fn level(*_, lvl: LevelFilter): *Dispatch {
        _.default_level = lvl;
        return _;
    }

    /// Set an overriding `LevelFilter` for a specific target module prefix
    /// (e.g. `"hyper"`, `"hyper::http"`, `"my_app::db"`).
    ///
    /// If `module` was already configured on this `Dispatch`, its level is updated.
    pub fn levelFor(*_, module: []const u8, lvl: LevelFilter): !*Dispatch {
        for (i of 0.._.levels.items.len) {
            if (std.mem.eql(u8, _.levels.items[i].module, module)) {
                _.levels.items[i].level = lvl;
                return _;
            }
        }
        const duped = try unsafe { _.alloc.dupe(u8, module) };
        errdefer { unsafe { _.alloc.free(duped); } }
        try _.levels.append(_.alloc, ModuleLevelEntry {
            module: duped,
            level: lvl,
        });
        return _;
    }

    /// Add a custom metadata `Filter` predicate to this `Dispatch`.
    /// Multiple filters are combined with logical AND.
    pub fn filter(*_, flt: Filter): !*Dispatch {
        try _.filters.append(_.alloc, flt);
        return _;
    }

    /// Add a stateless metadata filter function to this `Dispatch`.
    pub fn filterFn(*_, func: PlainFilterFn): !*Dispatch {
        try _.filters.append(_.alloc, Filter.fromFn(func));
        return _;
    }

    /// Add a stateful metadata filter closure `(ctx, func)` to this `Dispatch`.
    pub fn filterCtx(*_, ctx: *anyopaque, func: CtxFilterFn): !*Dispatch {
        try _.filters.append(_.alloc, Filter.fromCtx(ctx, func));
        return _;
    }

    /// Returns `true` if this `Dispatch` has no chained outputs.
    pub fn isEmpty(): bool {
        return _.outputs.items.len == 0;
    }

    /// Return the number of chained outputs currently attached.
    pub fn outputCount(): usize {
        return _.outputs.items.len;
    }

    /// Return the number of per-module level overrides configured.
    pub fn levelOverrideCount(): usize {
        return _.levels.items.len;
    }

    /// Compile this `Dispatch` builder into an owned `CompiledLogger` containing
    /// the resolved `max_level` and `RuntimeDispatch` tree (mirrors `into_log`).
    pub fn intoLog(*_): !CompiledLogger {
        const res = try _.intoRuntimeDispatch();
        return CompiledLogger {
            alloc: _.alloc,
            max_level: res.max_level,
            root: res.root,
        };
    }

    /// Compile this `Dispatch` builder into a reference-counted `SharedDispatch`
    /// suitable for diamond DAG chaining (mirrors `into_shared`).
    pub fn intoShared(*_): !SharedDispatch {
        const res = try _.intoRuntimeDispatch();
        const shared_rt = try SharedRuntimeDispatch.init(_.alloc, res.root);
        return SharedDispatch {
            inner: shared_rt,
            max_level: res.max_level,
        };
    }

    /// Compile this `Dispatch` and install it as the process-wide global logger
    /// (mirrors `Dispatch::apply`).
    ///
    /// Returns the `CompiledLogger` handle (which owns the compiled tree and
    /// must be kept alive until `resetGlobalLogger()` + `deinit()`), or
    /// `SetLoggerError.LoggerAlreadySet` if a global logger is already set.
    pub fn apply(*_): !CompiledLogger {
        let compiled = try _.intoLog();
        errdefer compiled.deinit();
        try compiled.installGlobal();
        return compiled;
    }

    const CompiledRoot = struct {
        max_level: LevelFilter,
        root: *RuntimeDispatch,
    };

    fn intoRuntimeDispatch(*_): !CompiledRoot {
        _.consumed = true;

        let compiled_outputs = std.ArrayList(RuntimeOutput).empty;
        errdefer {
            for (i of 0..compiled_outputs.items.len) {
                compiled_outputs.items[i].deinit(_.alloc);
            }
            compiled_outputs.deinit(_.alloc);
        }

        let children_max: LevelFilter = .off;
        for (out of _.outputs.items) {
            const co = try compileOutput(_.alloc, out);
            children_max = children_max.maxWith(co.max_level);
            try compiled_outputs.append(_.alloc, co.output);
        }
        _.outputs.deinit(_.alloc);
        _.outputs = std.ArrayList(Output).empty;

        const level_entries = try _.levels.toOwnedSlice(_.alloc);
        let level_cfg = try LevelConfiguration.fromEntries(_.alloc, level_entries);
        errdefer level_cfg.deinit();

        const self_max = level_cfg.maxLevel(_.default_level);
        const effective_max = self_max.minWith(children_max);

        const filter_slice = try _.filters.toOwnedSlice(_.alloc);
        errdefer { unsafe { _.alloc.free(filter_slice); } }

        const out_slice = try compiled_outputs.toOwnedSlice(_.alloc);

        let root = try unsafe { _.alloc.create(RuntimeDispatch) };
        root.* = RuntimeDispatch {
            alloc: _.alloc,
            outputs: out_slice,
            default_level: _.default_level,
            levels: level_cfg,
            format: _.formatter,
            filters: filter_slice,
        };

        return CompiledRoot {
            max_level: effective_max,
            root: root,
        };
    }

    /// Clean up an unconsumed `Dispatch` builder. Safe to call after `intoLog()` /
    /// `intoShared()` / `apply()` (becomes a no-op once consumed).
    pub fn deinit(*_) {
        if (_.consumed) return;
        for (out of _.outputs.items) {
            switch (out.kind) {
                .file_kind => |f| {
                    let mut_f = f;
                    mut_f.deinit();
                },
                .syslog_kind => |s| {
                    s.deinit();
                    unsafe { _.alloc.destroy(s); }
                },
                .date_based_kind => |db| {
                    db.deinit();
                    unsafe { _.alloc.destroy(db); }
                },
                .dispatch_kind => |child| {
                    child.deinit();
                    unsafe { _.alloc.destroy(child); }
                },
                .shared_dispatch_kind => |sd| {
                    let mut_sd = sd;
                    mut_sd.deinit();
                },
                else => {},
            }
        }
        _.outputs.deinit(_.alloc);
        for (entry of _.levels.items) {
            unsafe { _.alloc.free(entry.module); }
        }
        _.levels.deinit(_.alloc);
        _.filters.deinit(_.alloc);
        _.consumed = true;
    }
}

/// Convenience helper for opening a log file in create + append mode (`0o644`).
///
/// Mirrors Rust `fern::log_file(path)`: creates the file if it does not exist
/// and appends to it if it already exists, returning its POSIX file descriptor.
pub fn logFile(alloc: std.mem.Allocator, path: []const u8): !i32 {
    return DateBasedConfig.openLogFile(alloc, path);
}
