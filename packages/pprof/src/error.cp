// Error types for pprof CPU profiler.
// Mirrors crates.io/pprof src/error.rs.

const std = @import("std");

pub const PprofErr = error{
    InvalidFrequency,
    ProfilerRunning,
    ProfilerNotRunning,
    CreatingError,
    IoError,
    FlamegraphError,
    ProtobufError,
    BacktraceError,
    InvalidAddress,
    OutOfMemory,
};

pub enum ErrorKind {
    None,
    InvalidFrequency,
    Running,
    NotRunning,
    CreatingError,
    IoError,
    FlamegraphError,
    ProtobufError,
    BacktraceError,
}

/// Rich diagnostic error for pprof profiling operations.
pub struct PprofError {
    pub kind: ErrorKind;
    buf: [256]u8;
    len: usize;

    pub static fn ok(): PprofError {
        return PprofError{
            .kind = .None,
            .buf = undefined,
            .len = 0,
        };
    }

    pub static fn init(kind: ErrorKind, msg: string): PprofError {
        let e = PprofError{
            .kind = kind,
            .buf = undefined,
            .len = 0,
        };
        const n = @min(msg.len, e.buf.len);
        std.mem.copyForwards(u8, e.buf[0..n], msg[0..n]);
        e.len = n;
        return e;
    }

    pub static fn invalidFrequency(freq: i32): PprofError {
        let e = PprofError.ok();
        e.kind = .InvalidFrequency;
        const s = std.fmt.bufPrint(&e.buf, "invalid sampling frequency: {d} Hz (must be > 0 and <= 1000000)", .{freq}) catch "invalid frequency";
        e.len = s.len;
        return e;
    }

    pub static fn alreadyRunning(): PprofError {
        return PprofError.init(.Running, "profiler is already running");
    }

    pub static fn notRunning(): PprofError {
        return PprofError.init(.NotRunning, "profiler is not running");
    }

    pub fn message(): string {
        return _.buf[0.._.len];
    }

    pub fn isOk(): bool {
        return _.kind == .None;
    }

    pub fn isErr(): bool {
        return _.kind != .None;
    }

    pub fn kindName(): string {
        return switch (_.kind) {
            .None => "none",
            .InvalidFrequency => "invalid frequency",
            .Running => "profiler already running",
            .NotRunning => "profiler not running",
            .CreatingError => "creating error",
            .IoError => "I/O error",
            .FlamegraphError => "flamegraph error",
            .ProtobufError => "protobuf error",
            .BacktraceError => "backtrace error",
        };
    }
}
