// packages/rocksdb/src/error.cp — RocksDB Error, ErrorKind, Status, CStrLike, CSlice, FFI util helpers

const std = @import("std");

pub const ROCKSDB_VERSION: []const u8 = "0.25.0";

pub enum ErrorKind {
    NotFound,
    Corruption,
    NotSupported,
    InvalidArgument,
    IOError,
    MergeInProgress,
    Incomplete,
    ShutdownInProgress,
    TimedOut,
    Aborted,
    Busy,
    Expired,
    TryAgain,
    CompactionTooLarge,
    ColumnFamilyDropped,
    Unknown,
}

pub fn errorKindName(kind: ErrorKind): []const u8 {
    switch (kind) {
        ErrorKind.NotFound => return "NotFound",
        ErrorKind.Corruption => return "Corruption",
        ErrorKind.NotSupported => return "NotSupported",
        ErrorKind.InvalidArgument => return "InvalidArgument",
        ErrorKind.IOError => return "IOError",
        ErrorKind.MergeInProgress => return "MergeInProgress",
        ErrorKind.Incomplete => return "Incomplete",
        ErrorKind.ShutdownInProgress => return "ShutdownInProgress",
        ErrorKind.TimedOut => return "TimedOut",
        ErrorKind.Aborted => return "Aborted",
        ErrorKind.Busy => return "Busy",
        ErrorKind.Expired => return "Expired",
        ErrorKind.TryAgain => return "TryAgain",
        ErrorKind.CompactionTooLarge => return "CompactionTooLarge",
        ErrorKind.ColumnFamilyDropped => return "ColumnFamilyDropped",
        ErrorKind.Unknown => return "Unknown",
    }
}

pub fn errorKindCode(kind: ErrorKind): u8 {
    switch (kind) {
        ErrorKind.NotFound => return 1,
        ErrorKind.Corruption => return 2,
        ErrorKind.NotSupported => return 3,
        ErrorKind.InvalidArgument => return 4,
        ErrorKind.IOError => return 5,
        ErrorKind.MergeInProgress => return 6,
        ErrorKind.Incomplete => return 7,
        ErrorKind.ShutdownInProgress => return 8,
        ErrorKind.TimedOut => return 9,
        ErrorKind.Aborted => return 10,
        ErrorKind.Busy => return 11,
        ErrorKind.Expired => return 12,
        ErrorKind.TryAgain => return 13,
        ErrorKind.CompactionTooLarge => return 14,
        ErrorKind.ColumnFamilyDropped => return 15,
        ErrorKind.Unknown => return 255,
    }
}

pub fn errorKindFromPrefix(msg: []const u8): ErrorKind {
    if (std.mem.startsWith(u8, msg, "NotFound:")) { return ErrorKind.NotFound; }
    if (std.mem.startsWith(u8, msg, "Corruption:")) { return ErrorKind.Corruption; }
    if (std.mem.startsWith(u8, msg, "Not implemented:")) { return ErrorKind.NotSupported; }
    if (std.mem.startsWith(u8, msg, "Invalid argument:")) { return ErrorKind.InvalidArgument; }
    if (std.mem.startsWith(u8, msg, "IO error:")) { return ErrorKind.IOError; }
    if (std.mem.startsWith(u8, msg, "Merge in progress:")) { return ErrorKind.MergeInProgress; }
    if (std.mem.startsWith(u8, msg, "Result incomplete:")) { return ErrorKind.Incomplete; }
    if (std.mem.startsWith(u8, msg, "Shutdown in progress:")) { return ErrorKind.ShutdownInProgress; }
    if (std.mem.startsWith(u8, msg, "Operation timed out:")) { return ErrorKind.TimedOut; }
    if (std.mem.startsWith(u8, msg, "Operation aborted:")) { return ErrorKind.Aborted; }
    if (std.mem.startsWith(u8, msg, "Resource busy:")) { return ErrorKind.Busy; }
    if (std.mem.startsWith(u8, msg, "Operation expired:")) { return ErrorKind.Expired; }
    if (std.mem.startsWith(u8, msg, "Operation failed. Try again.:")) { return ErrorKind.TryAgain; }
    if (std.mem.startsWith(u8, msg, "Compaction too large:")) { return ErrorKind.CompactionTooLarge; }
    if (std.mem.startsWith(u8, msg, "Column family dropped:")) { return ErrorKind.ColumnFamilyDropped; }
    return ErrorKind.Unknown;
}

pub struct RocksError {
    pub kind_val: ErrorKind;
    pub message: []const u8;
    pub subcode: u16;
    pub severity: u8;

    pub static fn init(msg: []const u8): RocksError {
        return RocksError {
            kind_val: errorKindFromPrefix(msg),
            message: msg,
            subcode: 0,
            severity: 0,
        };
    }

    pub static fn withKind(k: ErrorKind, msg: []const u8): RocksError {
        return RocksError {
            kind_val: k,
            message: msg,
            subcode: 0,
            severity: 0,
        };
    }

    pub static fn notFound(msg: []const u8): RocksError { return RocksError.withKind(ErrorKind.NotFound, msg); }
    pub static fn corruption(msg: []const u8): RocksError { return RocksError.withKind(ErrorKind.Corruption, msg); }
    pub static fn notSupported(msg: []const u8): RocksError { return RocksError.withKind(ErrorKind.NotSupported, msg); }
    pub static fn invalidArgument(msg: []const u8): RocksError { return RocksError.withKind(ErrorKind.InvalidArgument, msg); }
    pub static fn ioError(msg: []const u8): RocksError { return RocksError.withKind(ErrorKind.IOError, msg); }
    pub static fn busy(msg: []const u8): RocksError { return RocksError.withKind(ErrorKind.Busy, msg); }
    pub static fn timedOut(msg: []const u8): RocksError { return RocksError.withKind(ErrorKind.TimedOut, msg); }
    pub static fn aborted(msg: []const u8): RocksError { return RocksError.withKind(ErrorKind.Aborted, msg); }
    pub static fn expired(msg: []const u8): RocksError { return RocksError.withKind(ErrorKind.Expired, msg); }
    pub static fn tryAgain(msg: []const u8): RocksError { return RocksError.withKind(ErrorKind.TryAgain, msg); }
    pub static fn cfDropped(msg: []const u8): RocksError { return RocksError.withKind(ErrorKind.ColumnFamilyDropped, msg); }

    pub fn kind(): ErrorKind { return _.kind_val; }
    pub fn intoString(): []const u8 { return _.message; }
    pub fn asStr(): []const u8 { return _.message; }
    pub fn isNotFound(): bool { return _.kind_val == ErrorKind.NotFound; }
    pub fn isBusy(): bool { return _.kind_val == ErrorKind.Busy; }
    pub fn isTimedOut(): bool { return _.kind_val == ErrorKind.TimedOut; }
    pub fn isCorruption(): bool { return _.kind_val == ErrorKind.Corruption; }
    pub fn isIoError(): bool { return _.kind_val == ErrorKind.IOError; }
    pub fn isRetryable(): bool {
        return _.kind_val == ErrorKind.Busy || _.kind_val == ErrorKind.TryAgain || _.kind_val == ErrorKind.TimedOut;
    }
}

pub struct Status {
    pub ok_flag: bool;
    pub err_val: (RocksError)?;

    pub static fn ok(): Status { return Status { ok_flag: true, err_val: null }; }
    pub static fn fail(e: RocksError): Status { return Status { ok_flag: false, err_val: e }; }
    pub fn isOk(): bool { return _.ok_flag; }
    pub fn isErr(): bool { return !_.ok_flag; }
    pub fn errorKind(): (ErrorKind)? {
        if (e := _.err_val) { return e.kind(); }
        return null;
    }
}

pub struct CSlice {
    pub data: []const u8;

    pub static fn fromBytes(b: []const u8): CSlice { return CSlice { data: b }; }
    pub fn len(): usize { return _.data.len; }
    pub fn isEmpty(): bool { return _.data.len == 0; }
    pub fn asBytes(): []const u8 { return _.data; }
}

pub struct CStrLike {
    pub raw: []const u8;
    pub has_nul: bool;

    pub static fn fromStr(s: []const u8): CStrLike {
        let nul = s.len > 0 && s[s.len - 1] == 0;
        return CStrLike { raw: s, has_nul: nul };
    }

    pub fn asStr(): []const u8 {
        if (_.has_nul && _.raw.len > 0) { return _.raw[0.._.raw.len - 1]; }
        return _.raw;
    }

    pub fn len(): usize { return _.asStr().len; }
    pub fn isEmpty(): bool { return _.len() == 0; }
}

pub fn convertRocksdbError(raw_msg: ([]const u8)?): Status {
    if (m := raw_msg) {
        if (m.len == 0) { return Status.ok(); }
        return Status.fail(RocksError.init(m));
    }
    return Status.ok();
}

pub fn bytesCompare(a: []const u8, b: []const u8): i32 {
    let min_len = if (a.len < b.len) a.len else b.len;
    let i: usize = 0;
    while (i < min_len) {
        if (a[i] < b[i]) { return -1; }
        if (a[i] > b[i]) { return 1; }
        i += 1;
    }
    if (a.len < b.len) { return -1; }
    if (a.len > b.len) { return 1; }
    return 0;
}

pub fn bytesEqual(a: []const u8, b: []const u8): bool {
    return std.mem.eql(u8, a, b);
}

pub fn bytesStartsWith(haystack: []const u8, prefix: []const u8): bool {
    return std.mem.startsWith(u8, haystack, prefix);
}

pub fn fnv1aHash64(data: []const u8): u64 {
    let h: u64 = 14695981039346656037;
    let i: usize = 0;
    while (i < data.len) {
        h ^= @as(u64, data[i]);
        h *%= 1099511628211;
        i += 1;
    }
    return h;
}

pub fn crc32cCompute(data: []const u8): u32 {
    let crc: u32 = 0xFFFFFFFF;
    let i: usize = 0;
    while (i < data.len) {
        crc ^= @as(u32, data[i]);
        let b: u32 = 0;
        while (b < 8) {
            if ((crc & 1) != 0) {
                crc = (crc >> 1) ^ 0x82F63B78;
            } else {
                crc = crc >> 1;
            }
            b += 1;
        }
        i += 1;
    }
    return ~crc;
}

pub fn encodeVarint64(val: u64, out: *[10]u8): usize {
    let v = val;
    let idx: usize = 0;
    while (v >= 0x80) {
        out[idx] = @as(u8, @truncate((v & 0x7F) | 0x80));
        v >>= 7;
        idx += 1;
    }
    out[idx] = @as(u8, @truncate(v));
    return idx + 1;
}

pub fn decodeVarint64(buf: []const u8, consumed: *usize): u64 {
    let result: u64 = 0;
    let shift: u6 = 0;
    let i: usize = 0;
    while (i < buf.len && i < 10) {
        let byte = buf[i];
        result |= @as(u64, byte & 0x7F) << shift;
        i += 1;
        if ((byte & 0x80) == 0) {
            consumed.* = i;
            return result;
        }
        shift +%= 7;
    }
    consumed.* = i;
    return result;
}

pub fn encodeFixed64Le(val: u64, out: *[8]u8) {
    out[0] = @as(u8, @truncate(val));
    out[1] = @as(u8, @truncate(val >> 8));
    out[2] = @as(u8, @truncate(val >> 16));
    out[3] = @as(u8, @truncate(val >> 24));
    out[4] = @as(u8, @truncate(val >> 32));
    out[5] = @as(u8, @truncate(val >> 40));
    out[6] = @as(u8, @truncate(val >> 48));
    out[7] = @as(u8, @truncate(val >> 56));
}

pub fn decodeFixed64Le(buf: []const u8): u64 {
    if (buf.len < 8) { return 0; }
    return @as(u64, buf[0]) |
        (@as(u64, buf[1]) << 8) |
        (@as(u64, buf[2]) << 16) |
        (@as(u64, buf[3]) << 24) |
        (@as(u64, buf[4]) << 32) |
        (@as(u64, buf[5]) << 40) |
        (@as(u64, buf[6]) << 48) |
        (@as(u64, buf[7]) << 56);
}

pub fn encodeFixed32Le(val: u32, out: *[4]u8) {
    out[0] = @as(u8, @truncate(val));
    out[1] = @as(u8, @truncate(val >> 8));
    out[2] = @as(u8, @truncate(val >> 16));
    out[3] = @as(u8, @truncate(val >> 24));
}

pub fn decodeFixed32Le(buf: []const u8): u32 {
    if (buf.len < 4) { return 0; }
    return @as(u32, buf[0]) |
        (@as(u32, buf[1]) << 8) |
        (@as(u32, buf[2]) << 16) |
        (@as(u32, buf[3]) << 24);
}
