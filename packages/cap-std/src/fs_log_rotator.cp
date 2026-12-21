// Capability-confined size-based rolling log writer backed by `cap-std::fs::Dir`.
const std = @import("std");
import { CapIoError, OpenOptions } from "cap-primitives";
import { Dir } from "./fs_dir.cp";
import { File } from "./fs_file.cp";

/// Configuration for `RollingLogWriter`.
pub struct RollingLogConfig {
    base_name: []const u8 = "app.log";
    max_file_bytes: u64 = 1024 * 1024;
    max_backups: u32 = 3;

    pub static fn init(base_name: []const u8, max_file_bytes: u64, max_backups: u32): RollingLogConfig {
        return .{
            .base_name = base_name,
            .max_file_bytes = if (max_file_bytes == 0) 64 * 1024 else max_file_bytes,
            .max_backups = max_backups,
        };
    }
}

/// Append-only size-rotating log file confined strictly within a capability `Dir`.
pub struct RollingLogWriter {
    allocator: std.mem.Allocator;
    dir: Dir;
    config: RollingLogConfig;
    current_size: u64;
    rotations: u64;
    lines_written: u64;

    pub static fn init(allocator: std.mem.Allocator, dir: Dir, config: RollingLogConfig): RollingLogWriter! {
        let cur_size: u64 = 0;
        if (dir.isFile(config.base_name)) {
            const meta = try dir.metadata(config.base_name);
            cur_size = meta.size();
        }
        return .{
            .allocator = allocator,
            .dir = dir,
            .config = config,
            .current_size = cur_size,
            .rotations = 0,
            .lines_written = 0,
        };
    }

    pub fn currentBytes(): u64 {
        return _.current_size;
    }

    pub fn rotationCount(): u64 {
        return _.rotations;
    }

    pub fn lineCount(): u64 {
        return _.lines_written;
    }

    /// Rotate `base_name` -> `base_name.1` -> ... -> `base_name.<max_backups>`.
    pub fn rotate(*_): void! {
        if (_.config.max_backups == 0) {
            if (_.dir.exists(_.config.base_name)) {
                try _.dir.removeFile(_.config.base_name);
            }
            _.current_size = 0;
            _.rotations += 1;
            return;
        }

        // Remove oldest backup if present.
        const oldest = try std.fmt.allocPrint(_.allocator, "{s}.{d}", .{ _.config.base_name, _.config.max_backups });
        defer { unsafe { _.allocator.free(oldest); } }
        if (_.dir.exists(oldest)) {
            try _.dir.removeFile(oldest);
        }

        // Shift backups downward: (n-1) -> n ... 1 -> 2.
        let idx: u32 = _.config.max_backups;
        while (idx > 1) {
            const src_name = try std.fmt.allocPrint(_.allocator, "{s}.{d}", .{ _.config.base_name, idx - 1 });
            defer { unsafe { _.allocator.free(src_name); } }
            const dst_name = try std.fmt.allocPrint(_.allocator, "{s}.{d}", .{ _.config.base_name, idx });
            defer { unsafe { _.allocator.free(dst_name); } }
            if (_.dir.exists(src_name)) {
                try _.dir.rename(src_name, _.dir, dst_name);
            }
            idx -= 1;
        }

        // Move active log to .1
        if (_.dir.exists(_.config.base_name)) {
            const first_bak = try std.fmt.allocPrint(_.allocator, "{s}.1", .{_.config.base_name});
            defer { unsafe { _.allocator.free(first_bak); } }
            try _.dir.rename(_.config.base_name, _.dir, first_bak);
        }

        _.current_size = 0;
        _.rotations += 1;
    }

    /// Append raw bytes, triggering rotation beforehand if writing would exceed `max_file_bytes`.
    pub fn appendBytes(*_, data: []const u8): void! {
        if (_.current_size > 0 && _.current_size + @as(u64, @intCast(data.len)) > _.config.max_file_bytes) {
            try _.rotate();
        }
        let opts = OpenOptions.init();
        * = opts.setWrite(true).setAppend(true).setCreate(true);
        let f = try _.dir.openWith(_.config.base_name, opts);
        defer f.close();
        try f.writeAll(data);
        _.current_size += @as(u64, @intCast(data.len));
    }

    /// Append a single log line terminated with `\n`.
    pub fn writeLine(*_, line: []const u8): void! {
        const needed: u64 = @as(u64, @intCast(line.len)) + 1;
        if (_.current_size > 0 && _.current_size + needed > _.config.max_file_bytes) {
            try _.rotate();
        }
        let opts = OpenOptions.init();
        * = opts.setWrite(true).setAppend(true).setCreate(true);
        let f = try _.dir.openWith(_.config.base_name, opts);
        defer f.close();
        try f.writeAll(line);
        try f.writeAll("\n");
        _.current_size += needed;
        _.lines_written += 1;
    }
}
