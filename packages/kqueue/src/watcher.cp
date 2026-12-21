// Watcher implementation with kqueue(2) semantics, decoalescing queue, and cross-platform backend.
const std = @import("std");
import { ManagedVec } from "cap:col";

const builtin = @import("builtin");
import { EventFilter, EventFlag, FilterFlag, Kevent } from "./constants.cp";
import { Ident, Vnode, Proc, KqueueOpts, ErrorKind, KqueueError, KqueueErrorSet, RawFd, PidT } from "./types.cp";
import { Duration, Timespec, durationToTimespec } from "./time.cp";
import { KqueueEvent, EventData } from "./event.cp";
import { handleProcEvent } from "./os/proc.cp";
import { handleVnodeEvent } from "./os/vnode.cp";

/// Entry stored in the watcher's registry of watched objects.
pub const Watched = struct {
    ident: Ident,
    filter: EventFilter,
    flags: FilterFlag,
    owns_name: bool,
    owns_fd: bool,
};

/// Blocking/polling iterator over events from a `Watcher`.
pub const EventIter = struct {
    watcher: *Watcher,

    pub fn next(*_): KqueueEvent? {
        if (!_.watcher.started) {
            return null;
        }
        return _.watcher.getEvent(null);
    }
};

/// Watches one or more resources (files, file descriptors, processes, timers, signals)
/// using kqueue(2) semantics.
pub const Watcher = struct {
    allocator: std.mem.Allocator,
    watched: std.ArrayListUnmanaged(Watched),
    decoalesced_events: std.ArrayListUnmanaged(KqueueEvent),
    pending_kevents: std.ArrayListUnmanaged(Kevent),
    queue_fd: RawFd,
    started: bool,
    opts: KqueueOpts,

    /// Creates a new `Watcher` with default `KqueueOpts` (`clear = true`).
    pub static fn new(allocator: std.mem.Allocator): !Watcher {
        const qfd = createQueueFd() catch return error.KqueueCreateFailed;
        return Watcher {
            allocator: allocator,
            watched: std.ArrayListUnmanaged(Watched).empty,
            decoalesced_events: std.ArrayListUnmanaged(KqueueEvent).empty,
            pending_kevents: std.ArrayListUnmanaged(Kevent).empty,
            queue_fd: qfd,
            started: false,
            opts: KqueueOpts.default(),
        };
    }

    fn releaseWatched(*_, entry: Watched) {
        if (entry.owns_fd) {
            switch (entry.ident) {
                .Filename => {
                    if (entry.ident.Filename.fd >= 0) closeRawFd(entry.ident.Filename.fd);
                },
                else => {},
            }
        }
        if (entry.owns_name) {
            switch (entry.ident) {
                .Filename => unsafe { _.allocator.free(entry.ident.Filename.name) },
                else => {},
            }
        }
    }

    /// Releases all resources, closing owned filename descriptors and the queue fd.
    pub fn deinit(*_) {
        for (entry in _.watched.items) {
            _.releaseWatched(entry);
        }
        _.watched.deinit(_.allocator);
        _.decoalesced_events.deinit(_.allocator);
        _.pending_kevents.deinit(_.allocator);
        if (_.queue_fd >= 0) {
            closeRawFd(_.queue_fd);
            _.queue_fd = -1;
        }
    }

    /// Returns the underlying queue file descriptor (kqueue fd on BSD/macOS, epoll fd on Linux).
    pub fn asRawFd(): RawFd {
        return _.queue_fd;
    }

    /// Returns whether `watch()` has been called.
    pub fn isStarted(): bool {
        return _.started;
    }

    /// Returns the number of currently registered watches.
    pub fn watchCount(): usize {
        return _.watched.items.len;
    }

    /// Disables the `EV_CLEAR` flag on new watches registered via `watch()`.
    pub fn disableClears(*_): *Watcher {
        _.opts.clear = false;
        return _;
    }

    /// Prunes any decoalesced events belonging to `ident`.
    pub fn prune(*_, ident: Ident) {
        let write_idx: usize = 0;
        let i: usize = 0;
        while (i < _.decoalesced_events.items.len) {
            const ev = _.decoalesced_events.items[i];
            if (!ev.ident.eql(ident)) {
                _.decoalesced_events.items[write_idx] = ev;
                write_idx += 1;
            }
            i += 1;
        }
        _.decoalesced_events.items.len = write_idx;
    }

    fn findWatchedIndex(ident: Ident, filter: EventFilter): usize? {
        let i: usize = 0;
        while (i < _.watched.items.len) {
            const entry = _.watched.items[i];
            if (entry.filter == filter and entry.ident.eql(ident)) {
                return i;
            }
            i += 1;
        }
        return null;
    }

    /// Finds the `Ident` associated with a file descriptor (`Fd` or `Filename`).
    pub fn findFileIdent(fd: RawFd): Ident? {
        for (entry in _.watched.items) {
            switch (entry.ident) {
                .Fd => {
                    if (entry.ident.Fd == fd) {
                        return Ident.fd(fd);
                    }
                },
                .Filename => {
                    if (entry.ident.Filename.fd == fd) {
                        return Ident.filename(entry.ident.Filename.fd, entry.ident.Filename.name);
                    }
                },
                else => {},
            }
        }
        return null;
    }

    /// Adds a `pid` to the `Watcher`.
    pub fn addPid(*_, pid: PidT, filter: EventFilter, flags: FilterFlag): !void {
        const ident = Ident.pid(pid);
        _.prune(ident);
        if (idx := _.findWatchedIndex(ident, filter)) {
            _.watched.items[idx].flags = flags;
            return;
        }
        _.watched.append(_.allocator, Watched {
            ident: ident,
            filter: filter,
            flags: flags,
            owns_name: false,
            owns_fd: false,
        }) catch return error.OutOfMemory;
    }

    /// Opens `filename` and adds it to the `Watcher`.
    pub fn addFilename(*_, filename: []const u8, filter: EventFilter, flags: FilterFlag): !void {
        const fd = openPathReadOnly(filename) catch return error.FileOpenFailed;
        const owned_name = unsafe { _.allocator.dupe(u8, filename) } catch {
            closeRawFd(fd);
            return error.OutOfMemory;
        };
        const ident = Ident.filename(fd, owned_name);

        if (idx := _.findWatchedIndex(ident, filter)) {
            _.releaseWatched(_.watched.items[idx]);
            _.watched.items[idx] = Watched {
                ident: ident,
                filter: filter,
                flags: flags,
                owns_name: true,
                owns_fd: true,
            };
            _.prune(ident);
            return;
        }

        _.prune(ident);
        _.watched.append(_.allocator, Watched {
            ident: ident,
            filter: filter,
            flags: flags,
            owns_name: true,
            owns_fd: true,
        }) catch {
            closeRawFd(fd);
            unsafe { _.allocator.free(owned_name); }
            return error.OutOfMemory;
        };
    }

    /// Adds a raw file descriptor to the `Watcher`.
    pub fn addFd(*_, fd: RawFd, filter: EventFilter, flags: FilterFlag): !void {
        const ident = Ident.fd(fd);
        _.prune(ident);
        if (idx := _.findWatchedIndex(ident, filter)) {
            _.watched.items[idx].flags = flags;
            return;
        }
        _.watched.append(_.allocator, Watched {
            ident: ident,
            filter: filter,
            flags: flags,
            owns_name: false,
            owns_fd: false,
        }) catch return error.OutOfMemory;
    }

    /// Adds an open `std.fs.File` handle to the `Watcher`.
    pub fn addFile(*_, file_fd: RawFd, filter: EventFilter, flags: FilterFlag): !void {
        _.addFd(file_fd, filter, flags)?;
    }

    /// Removes a watched `pid`.
    pub fn removePid(*_, pid: PidT, filter: EventFilter): !void {
        const ident = Ident.pid(pid);
        if (idx := _.findWatchedIndex(ident, filter)) {
            * = _.watched.orderedRemove(idx);
        }
        _.prune(ident);
        * = ident.tryToUsize()?;
    }

    /// Removes a watched `filename`, closing its owned descriptor.
    pub fn removeFilename(*_, filename: []const u8, filter: EventFilter): !void {
        const probe = Ident.filename(0, filename);
        const idx = _.findWatchedIndex(probe, filter) orelse return error.NotFound;
        const removed = _.watched.orderedRemove(idx);
        _.prune(removed.ident);
        _.releaseWatched(removed);
    }

    /// Removes a watched file descriptor.
    pub fn removeFd(*_, fd: RawFd, filter: EventFilter): !void {
        const ident = Ident.fd(fd);
        if (idx := _.findWatchedIndex(ident, filter)) {
            * = _.watched.orderedRemove(idx);
        }
        _.prune(ident);
        * = ident.tryToUsize()?;
    }

    /// Removes a watched file handle.
    pub fn removeFile(*_, file_fd: RawFd, filter: EventFilter): !void {
        _.removeFd(file_fd, filter)?;
    }

    /// Commits all registered watches to the event queue and starts listening.
    pub fn watch(*_): !void {
        let kevs = ManagedVec<Kevent>.init(_.allocator);

        const ev_flags = if (_.opts.clear)
            EventFlag.EV_ADD.bitOr(EventFlag.EV_CLEAR)
        else
            EventFlag.EV_ADD;

        for (entry in _.watched.items) {
            const ident_usize = entry.ident.tryToUsize()?;
            kevs.push(Kevent.new(
                ident_usize,
                entry.filter,
                ev_flags,
                entry.flags,
            )) catch return error.OutOfMemory;
        }

        if (kevs.items.len > @as(usize, @intCast(std.math.maxInt(i32)))) {
            return error.InvalidEventCount;
        }

        _.registerPlatformEvents(kevs.items)?;
        _.started = true;
    }

    /// Injects a raw `Kevent` into the pending queue (useful for cross-platform testing and user events).
    pub fn injectKevent(*_, ev: Kevent): !void {
        _.pending_kevents.append(_.allocator, ev) catch return error.OutOfMemory;
    }

    /// Decodes a raw `Kevent` into a high-level `KqueueEvent`, decoalescing multi-flag vnode/proc events.
    pub fn decodeKevent(*_, ev: Kevent): KqueueEvent {
        const max_i32: usize = @intCast(std.math.maxInt(i32));
        if (ev.ident > max_i32) {
            return KqueueEvent.errorEvent(-1, .InvalidData, "received invalid ident");
        }
        const raw_ident: i32 = @intCast(ev.ident);

        const ident: Ident = switch (ev.filter) {
            .EVFILT_READ, .EVFILT_WRITE, .EVFILT_VNODE => blk: {
                if (found := _.findFileIdent(raw_ident)) {
                    break :blk found;
                }
                return KqueueEvent.errorEvent(raw_ident, .NotFound, "received event for unwatched fd");
            },
            .EVFILT_SIGNAL => Ident.signal(raw_ident),
            .EVFILT_TIMER => Ident.timer(raw_ident),
            .EVFILT_PROC => Ident.pid(raw_ident),
            else => return KqueueEvent.errorEvent(raw_ident, .InvalidData, "eventfilter not supported"),
        };

        const data_usize: usize = @intCast(@as(u64, @bitCast(ev.data)));
        const data: EventData = switch (ev.filter) {
            .EVFILT_READ => EventData { .ReadReady = data_usize },
            .EVFILT_WRITE => EventData { .WriteReady = data_usize },
            .EVFILT_SIGNAL => EventData { .Signal = data_usize },
            .EVFILT_TIMER => EventData { .Timer = data_usize },
            .EVFILT_PROC => {
                if (proc_ev := handleProcEvent(ev, ident, &_.decoalesced_events, _.allocator)) {
                    return proc_ev;
                }
                return KqueueEvent.create(ident, EventData { .Error = KqueueError.new(.InvalidData, "proc filterflag not supported") });
            },
            .EVFILT_VNODE => {
                if (vnode_ev := handleVnodeEvent(ev, ident, &_.decoalesced_events, _.allocator)) {
                    return vnode_ev;
                }
                return KqueueEvent.create(ident, EventData { .Error = KqueueError.new(.InvalidData, "vnode filterflag not supported") });
            },
            else => EventData { .Error = KqueueError.new(.InvalidData, "eventfilter not supported") },
        };

        return KqueueEvent.create(ident, data);
    }

    /// Constructs an error `KqueueEvent` from a failed `kevent(2)` call.
    pub fn decodeError(*_, ev: Kevent, os_code: i32): KqueueEvent {
        const err = KqueueError.fromOsCode(os_code);
        const max_i32: usize = @intCast(std.math.maxInt(i32));
        const raw_ident: i32 = if (ev.ident <= max_i32) @intCast(ev.ident) else -1;

        const ident: Ident = switch (ev.filter) {
            .EVFILT_READ, .EVFILT_WRITE, .EVFILT_VNODE => blk: {
                if (found := _.findFileIdent(raw_ident)) {
                    break :blk found;
                }
                return KqueueEvent.errorEvent(raw_ident, err.kind, "received event for unwatched fd while reporting OS error");
            },
            .EVFILT_SIGNAL => Ident.signal(raw_ident),
            .EVFILT_TIMER => Ident.timer(raw_ident),
            .EVFILT_PROC => Ident.pid(raw_ident),
            else => return KqueueEvent.errorEvent(raw_ident, err.kind, "eventfilter not supported while reporting OS error"),
        };

        return KqueueEvent.create(ident, EventData { .Error = err });
    }

    /// Retrieves the next event, optionally waiting up to `timeout`.
    pub fn getEvent(*_, timeout: Duration?): KqueueEvent? {
        if (!_.started) {
            return null;
        }
        if (_.decoalesced_events.items.len > 0) {
            return _.decoalesced_events.orderedRemove(0);
        }
        if (_.pending_kevents.items.len > 0) {
            const kev = _.pending_kevents.orderedRemove(0);
            return _.decodeKevent(kev);
        }
        if (kev := _.pollPlatformEvent(timeout)) {
            return _.decodeKevent(kev);
        }
        return null;
    }

    /// Polls for a new event with an optional timeout. If `timeout` is `null`, returns immediately.
    pub fn poll(*_, timeout: Duration?): KqueueEvent? {
        if (t := timeout) {
            return _.getEvent(t);
        }
        return _.getEvent(Duration.zero());
    }

    /// Polls for a new event; if `timeout` is `null`, blocks until an event arrives.
    pub fn pollForever(*_, timeout: Duration?): KqueueEvent? {
        if (timeout != null) {
            return _.poll(timeout);
        }
        return _.getEvent(null);
    }

    /// Creates an `EventIter` over this `Watcher`.
    pub fn iter(*_): EventIter {
        return EventIter { watcher: _ };
    }

    fn registerPlatformEvents(*_, kevs: []const Kevent): !void {
        if (comptime builtin.os.tag == .linux) {
            if (_.queue_fd < 0) return;
            for (kev in kevs) {
                if (kev.filter == .EVFILT_READ or kev.filter == .EVFILT_WRITE) {
                    const fd: i32 = @intCast(kev.ident);
                    let ev: std.os.linux.epoll_event = undefined;
                    ev.events = if (kev.filter == .EVFILT_READ) std.os.linux.EPOLL.IN else std.os.linux.EPOLL.OUT;
                    const EpollData = std.os.linux.epoll_data;
                    ev.data = EpollData { fd: fd };
                    // Attempt ADD, fallback to MOD if already registered; ignore EPERM for regular files
                    const rc = std.os.linux.epoll_ctl(_.queue_fd, std.os.linux.EPOLL.CTL_ADD, fd, &ev);
                    if (@as(isize, @bitCast(rc)) < 0) {
                        * = std.os.linux.epoll_ctl(_.queue_fd, std.os.linux.EPOLL.CTL_MOD, fd, &ev);
                    }
                }
            }
            return;
        }
    }

    fn pollPlatformEvent(*_, timeout: Duration?): Kevent? {
        if (comptime builtin.os.tag == .linux) {
            if (_.queue_fd < 0) return null;
            let evs: [1]std.os.linux.epoll_event = undefined;
            const timeout_ms: i32 = if (t := timeout) blk: {
                const ms = t.asMillis();
                break :blk if (ms > @as(u64, @intCast(std.math.maxInt(i32)))) std.math.maxInt(i32) else @intCast(ms);
            } else -1;
            const n_raw = std.os.linux.epoll_wait(_.queue_fd, &evs, 1, timeout_ms);
            const n: isize = @bitCast(n_raw);
            if (n <= 0) return null;
            const fd = evs[0].data.fd;
            const filter: EventFilter = if ((evs[0].events & std.os.linux.EPOLL.IN) != 0)
                .EVFILT_READ
            else
                .EVFILT_WRITE;
            return Kevent.withData(@intCast(fd), filter, EventFlag.empty(), FilterFlag.empty(), 1);
        }
        return null;
    }
};

fn closeRawFd(fd: RawFd) {
    if (comptime builtin.os.tag == .linux) {
        * = std.os.linux.close(fd);
    }
}

fn createQueueFd(): !RawFd {
    if (comptime builtin.os.tag == .linux) {
        const rc = std.os.linux.epoll_create1(std.os.linux.EPOLL.CLOEXEC);
        const signed: isize = @bitCast(rc);
        if (signed < 0) return error.KqueueCreateFailed;
        return @intCast(signed);
    }
    return -1;
}

fn openPathReadOnly(path: []const u8): !RawFd {
    if (comptime builtin.os.tag == .linux) {
        let buf: [4096]u8 = undefined;
        if (path.len >= buf.len) return error.FileOpenFailed;
        @memcpy(buf[0..path.len], path);
        buf[path.len] = 0;
        let open_flags: std.os.linux.O = std.mem.zeroes(std.os.linux.O);
        open_flags.ACCMODE = .RDONLY;
        open_flags.CLOEXEC = true;
        const rc = unsafe {
            std.os.linux.openat(std.os.linux.AT.FDCWD, @ptrCast(&buf[0]), open_flags, 0)
        };
        const signed: isize = @bitCast(rc);
        if (signed < 0) return error.FileOpenFailed;
        return @intCast(signed);
    }
    return error.FileOpenFailed;
}
