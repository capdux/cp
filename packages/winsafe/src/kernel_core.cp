// winsafe::kernel — WString (UTF-16LE), SysError (ERROR), SYSTEMTIME, FILETIME, MEMORYSTATUSEX, and Kernel handles
// Ported from crates.io/winsafe@0.0.29/src/kernel/
const std = @import("std");

pub const WinSafeError = error{
    SysError,
    HResultError,
    InvalidHandle,
    NullPointer,
    BufferTooSmall,
    InvalidGuid,
    KeyNotFound,
    ValueNotFound,
    ControlNotFound,
    InvalidState,
    OutOfMemory,
};

pub const ERROR_SUCCESS: u32 = 0;
pub const ERROR_FILE_NOT_FOUND: u32 = 2;
pub const ERROR_PATH_NOT_FOUND: u32 = 3;
pub const ERROR_ACCESS_DENIED: u32 = 5;
pub const ERROR_INVALID_HANDLE: u32 = 6;
pub const ERROR_NOT_ENOUGH_MEMORY: u32 = 8;
pub const ERROR_INVALID_DATA: u32 = 13;
pub const ERROR_OUTOFMEMORY: u32 = 14;
pub const ERROR_INVALID_PARAMETER: u32 = 87;
pub const ERROR_INSUFFICIENT_BUFFER: u32 = 122;
pub const ERROR_ALREADY_EXISTS: u32 = 183;
pub const ERROR_MORE_DATA: u32 = 234;
pub const ERROR_NO_MORE_ITEMS: u32 = 259;

/// Strongly-typed Win32 system error code (`winsafe::co::ERROR`).
pub struct SysError {
    pub code: u32,

    pub static fn ok(): SysError {
        return SysError { code: ERROR_SUCCESS };
    }

    pub static fn fromRaw(code: u32): SysError {
        return SysError { code: code };
    }

    pub fn isOk(): bool {
        return _.code == ERROR_SUCCESS;
    }

    pub fn toHResult(): i32 {
        if (_.code == 0) return 0;
        const low: u32 = _.code & 0xFFFF;
        const raw: u32 = 0x80070000 | low;
        return @bitCast(raw);
    }

    pub fn formatMessage(): []const u8 {
        return switch (_.code) {
            ERROR_SUCCESS => "The operation completed successfully.",
            ERROR_FILE_NOT_FOUND => "The system cannot find the file specified.",
            ERROR_PATH_NOT_FOUND => "The system cannot find the path specified.",
            ERROR_ACCESS_DENIED => "Access is denied.",
            ERROR_INVALID_HANDLE => "The handle is invalid.",
            ERROR_NOT_ENOUGH_MEMORY => "Not enough memory resources are available.",
            ERROR_INVALID_PARAMETER => "The parameter is incorrect.",
            ERROR_INSUFFICIENT_BUFFER => "The data area passed to a system call is too small.",
            ERROR_ALREADY_EXISTS => "Cannot create a file when that file already exists.",
            ERROR_MORE_DATA => "More data is available.",
            ERROR_NO_MORE_ITEMS => "No more data is available.",
            else => "Win32 system error.",
        };
    }
}

/// Safe UTF-16LE null-terminated wide string buffer (`winsafe::WString`).
pub struct WString {
    pub units: std.ArrayList(u16),

    pub static fn init(): WString {
        return WString { units: .empty };
    }

    pub static fn fromStr(allocator: std.mem.Allocator, s: []const u8): !WString {
        let out = WString.init();
        errdefer out.deinit(allocator);
        let i: usize = 0;
        while (i < s.len) {
            const b0 = s[i];
            let cp: u32 = 0;
            let step: usize = 1;
            if (b0 < 0x80) {
                cp = @as(u32, b0);
            } else if ((b0 & 0xE0) == 0xC0 and i + 1 < s.len) {
                cp = (@as(u32, b0 & 0x1F) << 6) | @as(u32, s[i + 1] & 0x3F);
                step = 2;
            } else if ((b0 & 0xF0) == 0xE0 and i + 2 < s.len) {
                cp = (@as(u32, b0 & 0x0F) << 12) | (@as(u32, s[i + 1] & 0x3F) << 6) | @as(u32, s[i + 2] & 0x3F);
                step = 3;
            } else if ((b0 & 0xF8) == 0xF0 and i + 3 < s.len) {
                cp = (@as(u32, b0 & 0x07) << 18) | (@as(u32, s[i + 1] & 0x3F) << 12) | (@as(u32, s[i + 2] & 0x3F) << 6) | @as(u32, s[i + 3] & 0x3F);
                step = 4;
            } else {
                cp = 0xFFFD;
            }
            if (cp <= 0xFFFF) {
                try out.units.append(allocator, @truncate(cp));
            } else {
                const adj = cp - 0x10000;
                try out.units.append(allocator, @truncate(0xD800 + (adj >> 10)));
                try out.units.append(allocator, @truncate(0xDC00 + (adj & 0x3FF)));
            }
            i += step;
        }
        try out.units.append(allocator, 0);
        return out;
    }

    pub static fn newAllocBuf(allocator: std.mem.Allocator, num_chars: usize): !WString {
        let out = WString.init();
        errdefer out.deinit(allocator);
        try out.units.resize(allocator, num_chars);
        @memset(out.units.items, 0);
        return out;
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.units.deinit(allocator);
    }

    pub fn strLen(): usize {
        let i: usize = 0;
        while (i < _.units.items.len) : (i += 1) {
            if (_.units.items[i] == 0) return i;
        }
        return _.units.items.len;
    }

    pub fn bufSize(): usize {
        return _.units.items.len;
    }

    pub fn toString(allocator: std.mem.Allocator): ![]u8 {
        const active = _.units.items[0.._.strLen()];
        let out: std.ArrayList(u8) = .empty;
        errdefer out.deinit(allocator);
        let i: usize = 0;
        while (i < active.len) {
            const u = active[i];
            let cp: u32 = 0;
            if (u >= 0xD800 and u <= 0xDBFF and i + 1 < active.len and active[i + 1] >= 0xDC00 and active[i + 1] <= 0xDFFF) {
                cp = 0x10000 + (@as(u32, u - 0xD800) << 10) + @as(u32, active[i + 1] - 0xDC00);
                i += 2;
            } else {
                cp = @as(u32, u);
                i += 1;
            }
            if (cp < 0x80) {
                try out.append(allocator, @truncate(cp));
            } else if (cp < 0x800) {
                try out.append(allocator, @truncate(0xC0 | (cp >> 6)));
                try out.append(allocator, @truncate(0x80 | (cp & 0x3F)));
            } else if (cp < 0x10000) {
                try out.append(allocator, @truncate(0xE0 | (cp >> 12)));
                try out.append(allocator, @truncate(0x80 | ((cp >> 6) & 0x3F)));
                try out.append(allocator, @truncate(0x80 | (cp & 0x3F)));
            } else {
                try out.append(allocator, @truncate(0xF0 | (cp >> 18)));
                try out.append(allocator, @truncate(0x80 | ((cp >> 12) & 0x3F)));
                try out.append(allocator, @truncate(0x80 | ((cp >> 6) & 0x3F)));
                try out.append(allocator, @truncate(0x80 | (cp & 0x3F)));
            }
        }
        return out.toOwnedSlice(allocator);
    }
}

/// Win32 `SYSTEMTIME` struct.
pub struct SYSTEMTIME {
    pub wYear: u16,
    pub wMonth: u16,
    pub wDayOfWeek: u16,
    pub wDay: u16,
    pub wHour: u16,
    pub wMinute: u16,
    pub wSecond: u16,
    pub wMilliseconds: u16,

    pub static fn init(year: u16, month: u16, day: u16, hour: u16, minute: u16, second: u16): SYSTEMTIME {
        return SYSTEMTIME {
            wYear: year,
            wMonth: month,
            wDayOfWeek: 0,
            wDay: day,
            wHour: hour,
            wMinute: minute,
            wSecond: second,
            wMilliseconds: 0,
        };
    }

    pub fn formatIso8601(allocator: std.mem.Allocator): ![]u8 {
        return std.fmt.allocPrint(
            allocator,
            "{d:0>4}-{d:0>2}-{d:0>2}T{d:0>2}:{d:0>2}:{d:0>2}",
            .{ _.wYear, _.wMonth, _.wDay, _.wHour, _.wMinute, _.wSecond },
        );
    }
}

/// Win32 `FILETIME` (100-nanosecond intervals since January 1, 1601 UTC).
pub struct FILETIME {
    pub dwLowDateTime: u32,
    pub dwHighDateTime: u32,

    pub static fn fromU64(ticks: u64): FILETIME {
        return FILETIME {
            dwLowDateTime: @truncate(ticks & 0xFFFFFFFF),
            dwHighDateTime: @truncate(ticks >> 32),
        };
    }

    pub fn toU64(): u64 {
        return (@as(u64, _.dwHighDateTime) << 32) | @as(u64, _.dwLowDateTime);
    }

    /// Convert FILETIME to Unix epoch seconds (Jan 1, 1970 UTC).
    pub fn toUnixSeconds(): i64 {
        const EPOCH_DIFF_100NS: u64 = 116444736000000000;
        const ticks = _.toU64();
        if (ticks < EPOCH_DIFF_100NS) return 0;
        return @intCast((ticks - EPOCH_DIFF_100NS) / 10000000);
    }
}

/// Win32 `HFILE`, `HINSTANCE`, `HPROCESS`, `HTHREAD` strongly-typed handle wrappers.
pub struct HFILE {
    pub raw: usize,
    pub static fn invalid(): HFILE { return HFILE { raw: 0 }; }
    pub fn isValid(): bool { return _.raw != 0; }
}

pub struct HINSTANCE {
    pub raw: usize,
    pub static fn nullHandle(): HINSTANCE { return HINSTANCE { raw: 0 }; }
    pub fn isValid(): bool { return _.raw != 0; }
}

pub struct HPROCESS {
    pub raw: usize,
    pub pid: u32,
    pub static fn current(pid: u32): HPROCESS { return HPROCESS { raw: 0xFFFFFFFFFFFFFFFF, pid: pid }; }
    pub fn isValid(): bool { return _.raw != 0; }
}

pub struct HTHREAD {
    pub raw: usize,
    pub tid: u32,
    pub static fn current(tid: u32): HTHREAD { return HTHREAD { raw: 0xFFFFFFFFFFFFFFFE, tid: tid }; }
    pub fn isValid(): bool { return _.raw != 0; }
}
