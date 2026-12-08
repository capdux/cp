// Event and EventData definitions and constructors.
const std = @import("std");
import { EventFilter, EventFlag, FilterFlag, Kevent } from "./constants.cp";
import { Ident, Vnode, Proc, ErrorKind, KqueueError, RawFd } from "./types.cp";

/// Event-specific data returned with an `Event`.
pub const EventData = union(enum) {
    /// Data relating to `Vnode` events.
    Vnode: Vnode,
    /// Data relating to process events.
    Proc: Proc,
    /// Number of bytes ready for reading from the watched descriptor.
    ReadReady: usize,
    /// File is ready for writing; buffer capacity/bytes available.
    WriteReady: usize,
    /// Number of times a watched signal was received.
    Signal: usize,
    /// Number of times a watched timer fired.
    Timer: usize,
    /// An error was received.
    Error: KqueueError,

    pub fn isError(): bool {
        return switch (_) {
            .Error => true,
            else => false,
        };
    }

    pub fn isVnode(): bool {
        return switch (_) {
            .Vnode => true,
            else => false,
        };
    }

    pub fn isProc(): bool {
        return switch (_) {
            .Proc => true,
            else => false,
        };
    }
};

/// An event returned from a `Watcher`.
pub const KqueueEvent = struct {
    /// The watched resource that triggered the event.
    ident: Ident,
    /// Event-specific payload.
    data: EventData,

    pub static fn create(ident: Ident, data: EventData): KqueueEvent {
        return KqueueEvent {
            ident: ident,
            data: data,
        };
    }

    pub static fn errorEvent(ident_fd: RawFd, kind: ErrorKind, message: []const u8): KqueueEvent {
        return KqueueEvent {
            ident: Ident.fd(ident_fd),
            data: EventData { .Error = KqueueError.new(kind, message) },
        };
    }

    pub fn isErr(): bool {
        return _.data.isError();
    }
};

pub const Event = KqueueEvent;
