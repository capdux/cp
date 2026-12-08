// Extended formatters, PushFnValueSerializer, ANSI terminal formatting,
// and RUST_LOG-style module level filtering for slog.
const std = @import("std");
import { trim } from "cap:ascii";
import { Level, FilterLevel, SlogError } from "./level.cp";
import { Key, LogValue, appendJsonEscapedString } from "./key.cp";
import { SingleKV, OwnedKVList } from "./kv.cp";
import { Record } from "./record.cp";
import { Drain } from "./drain.cp";

// --- 1. PushFnValueSerializer & PushFnValue (mirrors `slog::PushFnValue`) ---

/// Single-use serializer handle passed into a `PushFnValue` callback
/// (mirrors `slog::PushFnValueSerializer`).
pub struct PushFnValueSerializer {
    emitted_value: LogValue?,
    was_called: bool,

    pub static fn init(): PushFnValueSerializer {
        return PushFnValueSerializer {
            emitted_value: null,
            was_called: false,
        };
    }

    /// Emit the computed value once.
    pub fn emit(*_, val: LogValue): !void {
        if (_.was_called) {
            return SlogError.SerializationError;
        }
        _.was_called = true;
        _.emitted_value = val;
    }

    /// Emit a string value.
    pub fn emitStr(*_, s: []const u8): !void {
        try _.emit(LogValue.fromStr(s));
    }

    /// Emit an `i64` value.
    pub fn emitI64(*_, v: i64): !void {
        try _.emit(LogValue.fromI64(v));
    }

    /// Emit a `u64` value.
    pub fn emitU64(*_, v: u64): !void {
        try _.emit(LogValue.fromU64(v));
    }

    /// Emit a `bool` value.
    pub fn emitBool(*_, v: bool): !void {
        try _.emit(LogValue.fromBool(v));
    }

    /// Return the emitted value (or `LogValue.none()` if not emitted).
    pub fn finish(): LogValue {
        return _.emitted_value orelse LogValue.none();
    }
}

pub type PushValueCallback = *const fn(rec: Record, ser: *PushFnValueSerializer, ctx: usize) !void;

/// Lazy push-based value generator (mirrors `slog::PushFnValue`).
pub struct PushFnValue {
    cb: PushValueCallback,
    ctx: usize,

    pub static fn init(cb: PushValueCallback, ctx: usize): PushFnValue {
        return PushFnValue { cb: cb, ctx: ctx };
    }

    pub fn evaluate(rec: Record): !LogValue {
        let ser = PushFnValueSerializer.init();
        try _.cb(rec, &ser, _.ctx);
        return ser.finish();
    }
}

// --- 2. Compact & Terminal ANSI Formatters ---

/// ANSI escape codes for terminal log level highlighting.
pub const ANSI_RESET: []const u8 = "\x1b[0m";
pub const ANSI_BOLD_RED: []const u8 = "\x1b[1;31m";
pub const ANSI_RED: []const u8 = "\x1b[31m";
pub const ANSI_YELLOW: []const u8 = "\x1b[33m";
pub const ANSI_GREEN: []const u8 = "\x1b[32m";
pub const ANSI_CYAN: []const u8 = "\x1b[36m";
pub const ANSI_DIM: []const u8 = "\x1b[2m";

/// Return the ANSI color prefix for a given `Level`.
pub fn levelAnsiColor(lv: Level): []const u8 {
    if (lv == Level.critical) { return ANSI_BOLD_RED; }
    if (lv == Level.err) { return ANSI_RED; }
    if (lv == Level.warning) { return ANSI_YELLOW; }
    if (lv == Level.info) { return ANSI_GREEN; }
    if (lv == Level.debug) { return ANSI_CYAN; }
    return ANSI_DIM;
}

/// Format a `Record` + `OwnedKVList` in compact human-readable form:
/// `[INFO] message (k1=v1, k2=v2)\n`.
pub fn formatCompact(
    alloc: std.mem.Allocator,
    rec: Record,
    logger_kvs: OwnedKVList,
    use_color: bool,
): ![]u8 {
    let out = std.ArrayListUnmanaged(u8).empty;
    errdefer out.deinit(alloc);

    if (use_color) {
        try out.appendSlice(alloc, levelAnsiColor(rec.level()));
    }
    try out.append(alloc, '[');
    try out.appendSlice(alloc, rec.level().asShortStr());
    try out.append(alloc, ']');
    if (use_color) {
        try out.appendSlice(alloc, ANSI_RESET);
    }
    try out.append(alloc, ' ');
    if (rec.tag().len > 0) {
        try out.append(alloc, '(');
        try out.appendSlice(alloc, rec.tag());
        try out.appendSlice(alloc, ") ");
    }
    try out.appendSlice(alloc, rec.msg());

    let first = true;
    const total_kvs = logger_kvs.len() + rec.kvCount();
    if (total_kvs > 0) {
        try out.appendSlice(alloc, " {");
        for (kv of logger_kvs.asSlice()) {
            if (!first) {
                try out.appendSlice(alloc, ", ");
            }
            first = false;
            try out.appendSlice(alloc, kv.key.asStr());
            try out.append(alloc, '=');
            const vtxt = try kv.value.formatText(alloc);
            defer alloc.free(vtxt);
            try out.appendSlice(alloc, vtxt);
        }
        for (kv of rec.kv().items) {
            if (!first) {
                try out.appendSlice(alloc, ", ");
            }
            first = false;
            try out.appendSlice(alloc, kv.key.asStr());
            try out.append(alloc, '=');
            const vtxt = try kv.value.formatText(alloc);
            defer alloc.free(vtxt);
            try out.appendSlice(alloc, vtxt);
        }
        try out.append(alloc, '}');
    }
    try out.append(alloc, '\n');
    return try out.toOwnedSlice(alloc);
}

/// Format a `Record` + `OwnedKVList` as pretty-printed multi-line JSON.
pub fn formatJsonPretty(
    alloc: std.mem.Allocator,
    rec: Record,
    logger_kvs: OwnedKVList,
): ![]u8 {
    let out = std.ArrayListUnmanaged(u8).empty;
    errdefer out.deinit(alloc);

    try out.appendSlice(alloc, "{\n  \"level\": ");
    try appendJsonEscapedString(alloc, &out, rec.level().asStr());
    try out.appendSlice(alloc, ",\n  \"msg\": ");
    try appendJsonEscapedString(alloc, &out, rec.msg());

    if (rec.tag().len > 0) {
        try out.appendSlice(alloc, ",\n  \"tag\": ");
        try appendJsonEscapedString(alloc, &out, rec.tag());
    }
    if (rec.module().len > 0) {
        try out.appendSlice(alloc, ",\n  \"module\": ");
        try appendJsonEscapedString(alloc, &out, rec.module());
    }
    if (rec.file().len > 0) {
        try out.appendSlice(alloc, ",\n  \"file\": ");
        try appendJsonEscapedString(alloc, &out, rec.file());
        const lstr = try std.fmt.allocPrint(alloc, ",\n  \"line\": {d}", .{ rec.line() });
        defer alloc.free(lstr);
        try out.appendSlice(alloc, lstr);
    }

    for (kv of logger_kvs.asSlice()) {
        try out.appendSlice(alloc, ",\n  ");
        try appendJsonEscapedString(alloc, &out, kv.key.asStr());
        try out.appendSlice(alloc, ": ");
        try kv.value.appendJson(alloc, &out);
    }
    for (kv of rec.kv().items) {
        try out.appendSlice(alloc, ",\n  ");
        try appendJsonEscapedString(alloc, &out, kv.key.asStr());
        try out.appendSlice(alloc, ": ");
        try kv.value.appendJson(alloc, &out);
    }
    try out.appendSlice(alloc, "\n}\n");
    return try out.toOwnedSlice(alloc);
}

// --- 3. EnvLevelSpec & ModuleLevelFilter (RUST_LOG-style per-module filtering) ---

/// A single module-prefix filter rule (`"net::http" -> FilterLevel.debug`).
pub struct ModuleRule {
    module_prefix: []u8,
    max_level: FilterLevel,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        alloc.free(_.module_prefix);
    }
}

/// Parses and evaluates `RUST_LOG`-style specifications such as:
/// `"info,my_app::db=debug,my_app::noise=off"`.
pub struct EnvFilterSpec {
    default_level: FilterLevel,
    rules: std.ArrayListUnmanaged(ModuleRule),

    pub static fn init(default_level: FilterLevel): EnvFilterSpec {
        return EnvFilterSpec {
            default_level: default_level,
            rules: std.ArrayListUnmanaged(ModuleRule).empty,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        for (i of 0.._.rules.items.len) {
            _.rules.items[i].deinit(alloc);
        }
        _.rules.deinit(alloc);
    }

    /// Parse a comma-separated filter directive string.
    pub static fn parse(alloc: std.mem.Allocator, spec: []const u8): !EnvFilterSpec {
        let out = EnvFilterSpec.init(FilterLevel.info);
        errdefer out.deinit(alloc);

        let pos: usize = 0;
        while (pos < spec.len) {
            let end = pos;
            while (end < spec.len && spec[end] != ',') {
                end += 1;
            }
            const token = trim(spec[pos..end]);
            pos = if (end < spec.len) end + 1 else spec.len;

            if (token.len == 0) {
                continue;
            }
            // Check for `module=level`
            let eq_idx: usize? = null;
            let k: usize = 0;
            while (k < token.len) {
                if (token[k] == '=') {
                    eq_idx = k;
                    break;
                }
                k += 1;
            }
            if (ei := eq_idx) {
                const mod_part = trim(token[0..ei]);
                const lv_part = trim(token[ei + 1..]);
                if (fl := FilterLevel.fromStr(lv_part)) {
                    if (mod_part.len == 0) {
                        out.default_level = fl;
                    } else {
                        try out.addRule(alloc, mod_part, fl);
                    }
                }
            } else {
                if (fl := FilterLevel.fromStr(token)) {
                    out.default_level = fl;
                } else {
                    try out.addRule(alloc, token, FilterLevel.trace);
                }
            }
        }
        return out;
    }

    /// Add a module prefix rule, keeping longer (more specific) prefixes first.
    pub fn addRule(*_, alloc: std.mem.Allocator, module_prefix: []const u8, level: FilterLevel): !void {
        const dup = try alloc.dupe(u8, module_prefix);
        errdefer alloc.free(dup);
        const new_rule = ModuleRule {
            module_prefix: dup,
            max_level: level,
        };
        let insert_at: usize = _.rules.items.len;
        let i: usize = 0;
        while (i < _.rules.items.len) {
            if (new_rule.module_prefix.len > _.rules.items[i].module_prefix.len) {
                insert_at = i;
                break;
            }
            i += 1;
        }
        try _.rules.insert(alloc, insert_at, new_rule);
    }

    /// Return the effective `FilterLevel` for `module_path` (most specific prefix wins).
    pub fn levelForModule(module_path: []const u8): FilterLevel {
        for (rule of _.rules.items) {
            if (std.mem.eql(u8, module_path, rule.module_prefix)) {
                return rule.max_level;
            }
            if (std.mem.startsWith(u8, module_path, rule.module_prefix)
                && module_path.len > rule.module_prefix.len + 1
                && module_path[rule.module_prefix.len] == ':'
                && module_path[rule.module_prefix.len + 1] == ':')
            {
                return rule.max_level;
            }
        }
        return _.default_level;
    }

    /// Returns `true` if a record with `(module_path, level)` is accepted.
    pub fn accepts(module_path: []const u8, level: Level): bool {
        return _.levelForModule(module_path).accepts(level);
    }

    pub fn ruleCount(): usize {
        return _.rules.items.len;
    }
}

/// Drain wrapper applying an `EnvFilterSpec` to each record's `module()`.
pub struct ModuleLevelFilter {
    inner: Drain,
    spec: EnvFilterSpec,

    pub static fn init(inner: Drain, spec: EnvFilterSpec): ModuleLevelFilter {
        return ModuleLevelFilter { inner: inner, spec: spec };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.spec.deinit(alloc);
    }

    pub fn log(alloc: std.mem.Allocator, rec: Record, kvs: OwnedKVList): !void {
        if (_.spec.accepts(rec.module(), rec.level())) {
            try _.inner.log(alloc, rec, kvs);
        }
    }

    pub fn isEnabled(level: Level): bool {
        return _.inner.isEnabled(level);
    }

    pub fn flush(): !void {
        try _.inner.flush();
    }

    pub fn asDrain(*_): Drain {
        let ptr_addr: usize = 0;
        unsafe {
            ptr_addr = @intFromPtr(_);
        }
        return Drain.init(ptr_addr, modFilterLog, modFilterEnabled, modFilterFlush);
    }
}

fn modFilterLog(ctx: usize, alloc: std.mem.Allocator, rec: Record, kvs: OwnedKVList): !void {
    let self_ptr: *ModuleLevelFilter = undefined;
    unsafe {
        self_ptr = @ptrFromInt(ctx);
    }
    try self_ptr.log(alloc, rec, kvs);
}

fn modFilterEnabled(ctx: usize, level: Level): bool {
    let self_ptr: *ModuleLevelFilter = undefined;
    unsafe {
        self_ptr = @ptrFromInt(ctx);
    }
    return self_ptr.isEnabled(level);
}

fn modFilterFlush(ctx: usize): !void {
    let self_ptr: *ModuleLevelFilter = undefined;
    unsafe {
        self_ptr = @ptrFromInt(ctx);
    }
    try self_ptr.flush();
}
