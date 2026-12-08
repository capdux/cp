// RecordLocation, RecordStatic, and Record for slog.
const std = @import("std");
import { Level, FilterLevel } from "./level.cp";
import { LogValue } from "./key.cp";
import { SingleKV, BorrowedKV } from "./kv.cp";

/// Source code location where a log record was emitted (mirrors `slog::RecordLocation`).
pub struct RecordLocation {
    file: []const u8,
    line: u32,
    column: u32,
    function: []const u8,
    module: []const u8,

    pub static fn init(
        file_path: []const u8,
        line_num: u32,
        col_num: u32,
        func_name: []const u8,
        mod_path: []const u8,
    ): RecordLocation {
        return RecordLocation {
            file: file_path,
            line: line_num,
            column: col_num,
            function: func_name,
            module: mod_path,
        };
    }

    pub static fn empty(): RecordLocation {
        return RecordLocation {
            file: "",
            line: 0,
            column: 0,
            function: "",
            module: "",
        };
    }

    pub fn isEmpty(): bool {
        return _.file.len == 0 && _.line == 0;
    }

    pub fn eql(other: RecordLocation): bool {
        return _.line == other.line
            && _.column == other.column
            && std.mem.eql(u8, _.file, other.file)
            && std.mem.eql(u8, _.function, other.function)
            && std.mem.eql(u8, _.module, other.module);
    }

    /// Format location as `"file:line:column"` (or `"file:line"` if column == 0).
    pub fn formatShort(alloc: std.mem.Allocator): ![]u8 {
        if (_.column > 0) {
            return try std.fmt.allocPrint(alloc, "{s}:{d}:{d}", .{ _.file, _.line, _.column });
        }
        return try std.fmt.allocPrint(alloc, "{s}:{d}", .{ _.file, _.line });
    }
}

/// Static metadata shared by all invocations of a single logging callsite
/// (mirrors `slog::RecordStatic`).
pub struct RecordStatic {
    location: RecordLocation,
    level: Level,
    tag: []const u8,

    pub static fn init(loc: RecordLocation, lv: Level, tag_str: []const u8): RecordStatic {
        return RecordStatic {
            location: loc,
            level: lv,
            tag: tag_str,
        };
    }

    pub static fn simple(lv: Level): RecordStatic {
        return RecordStatic {
            location: RecordLocation.empty(),
            level: lv,
            tag: "",
        };
    }
}

/// A single logging event carrying static metadata, message text, and statement-local KVs
/// (mirrors `slog::Record`).
pub struct Record {
    rstatic: RecordStatic,
    msg_text: []const u8,
    kv_list: BorrowedKV,

    pub static fn init(
        rstatic: RecordStatic,
        msg_text: []const u8,
        kv_list: BorrowedKV,
    ): Record {
        return Record {
            rstatic: rstatic,
            msg_text: msg_text,
            kv_list: kv_list,
        };
    }

    pub static fn simple(lv: Level, msg_text: []const u8, kvs: []const SingleKV): Record {
        return Record {
            rstatic: RecordStatic.simple(lv),
            msg_text: msg_text,
            kv_list: BorrowedKV.fromSlice(kvs),
        };
    }

    /// Get the logging severity level of this record.
    pub fn level(): Level {
        return _.rstatic.level;
    }

    /// Get the log message text.
    pub fn msg(): []const u8 {
        return _.msg_text;
    }

    /// Get the record tag (empty string if unset).
    pub fn tag(): []const u8 {
        return _.rstatic.tag;
    }

    /// Get the full source location metadata.
    pub fn location(): RecordLocation {
        return _.rstatic.location;
    }

    /// Get the source file path.
    pub fn file(): []const u8 {
        return _.rstatic.location.file;
    }

    /// Get the source line number.
    pub fn line(): u32 {
        return _.rstatic.location.line;
    }

    /// Get the source column number.
    pub fn column(): u32 {
        return _.rstatic.location.column;
    }

    /// Get the function name.
    pub fn function(): []const u8 {
        return _.rstatic.location.function;
    }

    /// Get the module path.
    pub fn module(): []const u8 {
        return _.rstatic.location.module;
    }

    /// Get the statement-local borrowed key-value pairs.
    pub fn kv(): BorrowedKV {
        return _.kv_list;
    }

    /// Number of statement-local key-value pairs.
    pub fn kvCount(): usize {
        return _.kv_list.len();
    }

    /// Look up a statement-local key-value pair by name.
    pub fn findKv(key_name: []const u8): LogValue? {
        return _.kv_list.find(key_name);
    }

    /// Returns `true` if this record's level is accepted by `filter_level`.
    pub fn isEnabledFor(filter_level: FilterLevel): bool {
        return filter_level.accepts(_.rstatic.level);
    }
}
