// kqueue_sys constants and kevent structure definitions.
const std = @import("std");

/// Event filter types corresponding to `EVFILT_*` constants in `sys/event.h`.
pub const EventFilter = enum(i16) {
    EVFILT_READ = -1,
    EVFILT_WRITE = -2,
    EVFILT_AIO = -3,
    EVFILT_VNODE = -4,
    EVFILT_PROC = -5,
    EVFILT_SIGNAL = -6,
    EVFILT_TIMER = -7,
    EVFILT_MACHPORT = -8,
    EVFILT_FS = -9,
    EVFILT_USER = -10,
    EVFILT_VM = -12,
    EVFILT_EXCEPT = -15,
    EVFILT_SYSCOUNT = 17,

    pub fn toRaw(): i16 {
        return @intFromEnum(_);
    }

    pub static fn fromRaw(raw: i16): EventFilter? {
        return switch (raw) {
            -1 => .EVFILT_READ,
            -2 => .EVFILT_WRITE,
            -3 => .EVFILT_AIO,
            -4 => .EVFILT_VNODE,
            -5 => .EVFILT_PROC,
            -6 => .EVFILT_SIGNAL,
            -7 => .EVFILT_TIMER,
            -8 => .EVFILT_MACHPORT,
            -9 => .EVFILT_FS,
            -10 => .EVFILT_USER,
            -12 => .EVFILT_VM,
            -15 => .EVFILT_EXCEPT,
            17 => .EVFILT_SYSCOUNT,
            else => null,
        };
    }

    pub fn name(): []const u8 {
        return switch (_) {
            .EVFILT_READ => "EVFILT_READ",
            .EVFILT_WRITE => "EVFILT_WRITE",
            .EVFILT_AIO => "EVFILT_AIO",
            .EVFILT_VNODE => "EVFILT_VNODE",
            .EVFILT_PROC => "EVFILT_PROC",
            .EVFILT_SIGNAL => "EVFILT_SIGNAL",
            .EVFILT_TIMER => "EVFILT_TIMER",
            .EVFILT_MACHPORT => "EVFILT_MACHPORT",
            .EVFILT_FS => "EVFILT_FS",
            .EVFILT_USER => "EVFILT_USER",
            .EVFILT_VM => "EVFILT_VM",
            .EVFILT_EXCEPT => "EVFILT_EXCEPT",
            .EVFILT_SYSCOUNT => "EVFILT_SYSCOUNT",
        };
    }
};

/// Event action flags corresponding to `EV_*` bitflags.
pub const EventFlag = struct {
    bits: u16,

    pub const EV_ADD = EventFlag { bits: 0x0001 };
    pub const EV_DELETE = EventFlag { bits: 0x0002 };
    pub const EV_ENABLE = EventFlag { bits: 0x0004 };
    pub const EV_DISABLE = EventFlag { bits: 0x0008 };
    pub const EV_ONESHOT = EventFlag { bits: 0x0010 };
    pub const EV_CLEAR = EventFlag { bits: 0x0020 };
    pub const EV_RECEIPT = EventFlag { bits: 0x0040 };
    pub const EV_DISPATCH = EventFlag { bits: 0x0080 };
    pub const EV_FLAG0 = EventFlag { bits: 0x1000 };
    pub const EV_FLAG1 = EventFlag { bits: 0x2000 };
    pub const EV_EOF = EventFlag { bits: 0x8000 };
    pub const EV_ERROR = EventFlag { bits: 0x4000 };

    pub static fn empty(): EventFlag {
        return EventFlag { bits: 0 };
    }

    pub static fn all(): EventFlag {
        return EventFlag { bits: 0xF0FF };
    }

    pub static fn fromBits(bits: u16): EventFlag {
        return EventFlag { bits: bits };
    }

    pub fn isEmpty(): bool { return _.bits == 0; }
    pub fn contains(other: EventFlag): bool { return (_.bits & other.bits) == other.bits; }
    pub fn bitOr(other: EventFlag): EventFlag { return EventFlag { bits: _.bits | other.bits }; }
    pub fn bitAnd(other: EventFlag): EventFlag { return EventFlag { bits: _.bits & other.bits }; }
    pub fn eql(other: EventFlag): bool { return _.bits == other.bits; }
};

/// Filter-specific flags corresponding to `NOTE_*` bitflags.
pub const FilterFlag = struct {
    bits: u32,

    // Vnode notes
    pub const NOTE_DELETE = FilterFlag { bits: 0x00000001 };
    pub const NOTE_WRITE = FilterFlag { bits: 0x00000002 };
    pub const NOTE_EXTEND = FilterFlag { bits: 0x00000004 };
    pub const NOTE_ATTRIB = FilterFlag { bits: 0x00000008 };
    pub const NOTE_LINK = FilterFlag { bits: 0x00000010 };
    pub const NOTE_RENAME = FilterFlag { bits: 0x00000020 };
    pub const NOTE_REVOKE = FilterFlag { bits: 0x00000040 };
    pub const NOTE_NONE = FilterFlag { bits: 0x00000080 };
    pub const NOTE_OPEN = FilterFlag { bits: 0x00000100 };
    pub const NOTE_CLOSE = FilterFlag { bits: 0x00000200 };
    pub const NOTE_CLOSE_WRITE = FilterFlag { bits: 0x00000400 };
    pub const NOTE_READ = FilterFlag { bits: 0x00000800 };
    pub const NOTE_TRUNCATE = FilterFlag { bits: 0x00001000 };

    // Process notes
    pub const NOTE_EXIT = FilterFlag { bits: 0x80000000 };
    pub const NOTE_FORK = FilterFlag { bits: 0x40000000 };
    pub const NOTE_EXEC = FilterFlag { bits: 0x20000000 };
    pub const NOTE_TRACK = FilterFlag { bits: 0x00000001 };
    pub const NOTE_TRACKERR = FilterFlag { bits: 0x00000002 };
    pub const NOTE_CHILD = FilterFlag { bits: 0x00000004 };

    // Read/Write/Timer notes
    pub const NOTE_LOWAT = FilterFlag { bits: 0x00000001 };
    pub const NOTE_SECONDS = FilterFlag { bits: 0x00000001 };
    pub const NOTE_USECONDS = FilterFlag { bits: 0x00000002 };
    pub const NOTE_NSECONDS = FilterFlag { bits: 0x00000004 };
    pub const NOTE_ABSOLUTE = FilterFlag { bits: 0x00000008 };

    pub static fn empty(): FilterFlag {
        return FilterFlag { bits: 0 };
    }

    pub static fn all(): FilterFlag {
        return FilterFlag { bits: 0xFFFFFFFF };
    }

    pub static fn fromBits(bits: u32): FilterFlag {
        return FilterFlag { bits: bits };
    }

    pub fn isEmpty(): bool { return _.bits == 0; }
    pub fn contains(other: FilterFlag): bool { return (_.bits & other.bits) == other.bits; }
    pub fn bitOr(other: FilterFlag): FilterFlag { return FilterFlag { bits: _.bits | other.bits }; }
    pub fn bitAnd(other: FilterFlag): FilterFlag { return FilterFlag { bits: _.bits & other.bits }; }
    pub fn eql(other: FilterFlag): bool { return _.bits == other.bits; }
};

/// Cross-platform representation of `struct kevent`.
pub const Kevent = struct {
    ident: usize,
    filter: EventFilter,
    flags: EventFlag,
    fflags: FilterFlag,
    data: i64,
    udata: usize,

    pub static fn new(
        ident: usize,
        filter: EventFilter,
        flags: EventFlag,
        fflags: FilterFlag,
    ): Kevent {
        return Kevent {
            ident: ident,
            filter: filter,
            flags: flags,
            fflags: fflags,
            data: 0,
            udata: 0,
        };
    }

    pub static fn withData(
        ident: usize,
        filter: EventFilter,
        flags: EventFlag,
        fflags: FilterFlag,
        data: i64,
    ): Kevent {
        return Kevent {
            ident: ident,
            filter: filter,
            flags: flags,
            fflags: fflags,
            data: data,
            udata: 0,
        };
    }
};
