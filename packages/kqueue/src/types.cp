// Core types for kqueue: Ident, Vnode, Proc, KqueueOpts, ErrorKind, KqueueError.
const std = @import("std");

pub const RawFd = i32;
pub const PidT = i32;

/// Error kinds matching `std::io::ErrorKind` used by kqueue.
pub const ErrorKind = enum {
    NotFound,
    PermissionDenied,
    InvalidInput,
    InvalidData,
    TimedOut,
    Interrupted,
    Unsupported,
    Other,
};

/// Structured I/O error returned by kqueue operations and error events.
pub const KqueueError = struct {
    kind: ErrorKind,
    os_code: i32,
    message: []const u8,

    pub static fn new(kind: ErrorKind, message: []const u8): KqueueError {
        return KqueueError {
            kind: kind,
            os_code: 0,
            message: message,
        };
    }

    pub static fn fromOsCode(code: i32): KqueueError {
        const kind: ErrorKind = switch (code) {
            2 => .NotFound,
            1, 13 => .PermissionDenied,
            22 => .InvalidInput,
            4 => .Interrupted,
            110 => .TimedOut,
            38 => .Unsupported,
            else => .Other,
        };
        return KqueueError {
            kind: kind,
            os_code: code,
            message: "os error",
        };
    }
};

/// Error set for fallible kqueue operations.
pub const KqueueErrorSet = error{
    InvalidIdent,
    InvalidEventCount,
    NotFound,
    FileOpenFailed,
    KqueueCreateFailed,
    KeventFailed,
    OutOfMemory,
};

/// Filename ident payload.
pub const FilenameIdent = struct {
    fd: RawFd,
    name: []const u8,
};

/// The watched object that fired the event.
pub const Ident = union(enum) {
    Filename: FilenameIdent,
    Fd: RawFd,
    Pid: PidT,
    Signal: i32,
    Timer: i32,

    pub static fn filename(raw_fd: RawFd, name: []const u8): Ident {
        return Ident { .Filename = FilenameIdent { fd: raw_fd, name: name } };
    }

    pub static fn fd(raw_fd: RawFd): Ident {
        return Ident { .Fd = raw_fd };
    }

    pub static fn pid(p: PidT): Ident {
        return Ident { .Pid = p };
    }

    pub static fn signal(sig: i32): Ident {
        return Ident { .Signal = sig };
    }

    pub static fn timer(id: i32): Ident {
        return Ident { .Timer = id };
    }

    /// Converts the Ident to its underlying i32 identifier value.
    pub fn toI32(): i32 {
        return switch (_) {
            .Filename => _.Filename.fd,
            .Fd => _.Fd,
            .Pid => _.Pid,
            .Signal => _.Signal,
            .Timer => _.Timer,
        };
    }

    /// Attempts to convert the Ident into a non-negative `usize` for `kevent.ident`.
    pub fn tryToUsize(): !usize {
        const raw = _.toI32();
        if (raw < 0) {
            return error.InvalidIdent;
        }
        return @intCast(raw);
    }

    /// Discriminant tag as u8 for hashing and equality.
    pub fn tagCode(): u8 {
        return switch (_) {
            .Filename => 0,
            .Fd => 1,
            .Pid => 2,
            .Signal => 3,
            .Timer => 4,
        };
    }

    /// Equality matches upstream Rust `PartialEq<Ident>`:
    /// `Filename` compares by name only (ignoring fd); all others compare tag + i32 value.
    pub fn eql(other: Ident): bool {
        return switch (_) {
            .Filename => switch (other) {
                .Filename => std.mem.eql(u8, _.Filename.name, other.Filename.name),
                else => false,
            },
            else => _.tagCode() == other.tagCode() and _.toI32() == other.toI32(),
        };
    }

    /// Deterministic hash matching upstream `Hash for Ident`.
    pub fn hash(): u64 {
        let h = std.hash.Wyhash.init(0);
        switch (_) {
            .Filename => h.update(_.Filename.name),
            else => {
                const v = _.toI32();
                h.update(std.mem.asBytes(&v));
            },
        }
        const tag: [1]u8 = [_.tagCode()];
        h.update(&tag);
        return h.final();
    }
};

/// Vnode events (OS-specific, see `kqueue(2)`).
pub const Vnode = enum {
    Delete,
    Write,
    Extend,
    Truncate,
    Attrib,
    Link,
    Rename,
    Revoke,
    Open,
    CloseWrite,
    Close,
    Read,

    pub fn name(): []const u8 {
        return switch (_) {
            .Delete => "Delete",
            .Write => "Write",
            .Extend => "Extend",
            .Truncate => "Truncate",
            .Attrib => "Attrib",
            .Link => "Link",
            .Rename => "Rename",
            .Revoke => "Revoke",
            .Open => "Open",
            .CloseWrite => "CloseWrite",
            .Close => "Close",
            .Read => "Read",
        };
    }
};

/// Process events (OS-specific, see `kqueue(2)`).
pub const Proc = union(enum) {
    Exit: usize,
    Fork: void,
    Exec: void,
    Track: PidT,
    Trackerr: void,
    Child: PidT,

    pub fn eql(other: Proc): bool {
        return switch (_) {
            .Exit => switch (other) { .Exit => _.Exit == other.Exit, else => false },
            .Fork => switch (other) { .Fork => true, else => false },
            .Exec => switch (other) { .Exec => true, else => false },
            .Track => switch (other) { .Track => _.Track == other.Track, else => false },
            .Trackerr => switch (other) { .Trackerr => true, else => false },
            .Child => switch (other) { .Child => _.Child == other.Child, else => false },
        };
    }
};

/// Options for a `Watcher`.
pub const KqueueOpts = struct {
    /// Clear state on watched objects (`EV_CLEAR`).
    clear: bool,

    pub static fn default(): KqueueOpts {
        return KqueueOpts { clear: true };
    }
};
