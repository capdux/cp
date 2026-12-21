// Source: Absorbed from /data/dev/bun/src/event_loop/AnyEventLoop.cp | Synced: 2026-11-23T21:43:11Z
// lib/event/file_poll.cp
// Cross-platform I/O file descriptor poller based on std.os.linux.poll

const std = @import("std");

pub struct PollEvents {
    pub const Readable: u32 = 1;
    pub const Writable: u32 = 2;
    pub const Error: u32 = 4;
    pub const Hup: u32 = 8;
}

pub type PollCallback = fn(fd: i32, events: u32, ctx: *!?);

pub struct FilePollRegistration {
    pub fd: i32 = -1;
    pub events: u32 = 0;
    pub callback: PollCallback = undefined;
    pub ctx: *!? = null;
    pub removed: bool = false;
}

pub class PollEngine {
    regs: []FilePollRegistration = [];
    poll_fds: []std.os.linux.pollfd = [];
    capacity: usize = 0;
    len: usize = 0;
    in_poll: bool = false;
    has_pending_unwatch: bool = false;

    pub static fn init(): *PollEngine {
        let pe = unsafe { std.heap.page_allocator.create(PollEngine) } catch unreachable;
        pe.capacity = 32;
        pe.len = 0;
        pe.in_poll = false;
        pe.has_pending_unwatch = false;
        pe.regs = unsafe { std.heap.page_allocator.alloc(FilePollRegistration, 32) } catch unreachable;
        pe.poll_fds = unsafe { std.heap.page_allocator.alloc(std.os.linux.pollfd, 32) } catch unreachable;
        return pe;
    }

    pub fn count(): usize {
        if (!_.has_pending_unwatch) return _.len;
        let active: usize = 0;
        for (i of 0.._.len) {
            if (!_.regs[i].removed) active += 1;
        }
        return active;
    }

    pub fn register(*_, fd: i32, events: u32, cb: PollCallback, ctx: *!?): bool {
        // If already registered, update (also revives a deferred-unwatched slot in the same poll round)
        for (i of 0.._.len) {
            if (_.regs[i].fd == fd) {
                _.regs[i].events = events;
                _.regs[i].callback = cb;
                _.regs[i].ctx = ctx;
                _.regs[i].removed = false;
                let z_events: i16 = 0;
                if ((events & PollEvents.Readable) != 0) z_events |= std.os.linux.POLL.IN;
                if ((events & PollEvents.Writable) != 0) z_events |= std.os.linux.POLL.OUT;
                _.poll_fds[i].events = z_events;
                return true;
            }
        }

        if (_.len >= _.capacity) {
            const new_cap = _.capacity * 2;
            let new_regs = unsafe { std.heap.page_allocator.alloc(FilePollRegistration, new_cap) } catch unreachable;
            let new_fds = unsafe { std.heap.page_allocator.alloc(std.os.linux.pollfd, new_cap) } catch unreachable;
            for (i of 0.._.len) {
                new_regs[i] = _.regs[i];
                new_fds[i] = _.poll_fds[i];
            }
            unsafe { std.heap.page_allocator.free(_.regs); }
            unsafe { std.heap.page_allocator.free(_.poll_fds); }
            _.regs = new_regs;
            _.poll_fds = new_fds;
            _.capacity = new_cap;
        }

        const idx = _.len;
        _.len += 1;
        _.regs[idx].fd = fd;
        _.regs[idx].events = events;
        _.regs[idx].callback = cb;
        _.regs[idx].ctx = ctx;
        _.regs[idx].removed = false;

        let z_events: i16 = 0;
        if ((events & PollEvents.Readable) != 0) z_events |= std.os.linux.POLL.IN;
        if ((events & PollEvents.Writable) != 0) z_events |= std.os.linux.POLL.OUT;

        _.poll_fds[idx].fd = fd;
        _.poll_fds[idx].events = z_events;
        _.poll_fds[idx].revents = 0;
        return true;
    }

    pub fn unregister(*_, fd: i32): bool {
        if (_.len == 0) return false;
        for (i of 0.._.len) {
            if (_.regs[i].fd == fd) {
                if (_.in_poll) {
                    if (_.regs[i].removed) return false;
                    _.regs[i].removed = true;
                    _.poll_fds[i].revents = 0;
                    _.has_pending_unwatch = true;
                    return true;
                }
                _.len -= 1;
                if (i < _.len) {
                    _.regs[i] = _.regs[_.len];
                    _.poll_fds[i] = _.poll_fds[_.len];
                }
                return true;
            }
        }
        return false;
    }

    fn compactRemoved(*_) {
        if (!_.has_pending_unwatch) return;
        let i: usize = 0;
        while (i < _.len) {
            if (_.regs[i].removed) {
                _.len -= 1;
                if (i < _.len) {
                    _.regs[i] = _.regs[_.len];
                    _.poll_fds[i] = _.poll_fds[_.len];
                }
            } else {
                i += 1;
            }
        }
        _.has_pending_unwatch = false;
    }

    pub fn poll(*_, timeout_ms: i32): usize {
        if (_.len == 0) return 0;

        const poll_len = _.len;
        let slice = _.poll_fds[0..poll_len];
        for (i of 0..poll_len) {
            slice[i].revents = 0;
        }

        const rc = std.os.linux.poll(slice.ptr, slice.len, timeout_ms);
        const ready_count: usize = if (@as(isize, @bitCast(rc)) < 0) 0 else rc;
        if (ready_count == 0) return 0;

        _.in_poll = true;
        defer {
            _.in_poll = false;
            _.compactRemoved();
        }

        let dispatched: usize = 0;
        let i: usize = 0;
        while (i < poll_len) {
            if (!_.regs[i].removed) {
                const revents = _.poll_fds[i].revents;
                if (revents != 0) {
                    let flags: u32 = 0;
                    if ((revents & std.os.linux.POLL.IN) != 0) flags |= PollEvents.Readable;
                    if ((revents & std.os.linux.POLL.OUT) != 0) flags |= PollEvents.Writable;
                    if ((revents & std.os.linux.POLL.ERR) != 0) flags |= PollEvents.Error;
                    if ((revents & std.os.linux.POLL.HUP) != 0) flags |= PollEvents.Hup;

                    const reg = _.regs[i];
                    reg.callback(reg.fd, flags, reg.ctx);
                    dispatched += 1;
                }
            }
            i += 1;
        }
        return dispatched;
    }
}
