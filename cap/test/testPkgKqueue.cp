// cap/test/testPkgKqueue.cp — Comprehensive tests for `kqueue`
const std = @import("std");
import { expect } from "cap:test";
import {
    EventFilter,
    EventFlag,
    FilterFlag,
    Kevent,
    ErrorKind,
    KqueueError,
    Ident,
    Vnode,
    Proc,
    KqueueOpts,
    Duration,
    durationToTimespec,
    timespecToDuration,
    EventData,
    KqueueEvent,
    Watcher,
} from "kqueue";

fn main(): !void {
    const alloc = std.heap.page_allocator;

    // 1. Constants and bitflags
    {
        expect(EventFilter.EVFILT_READ.toRaw() == -1);
        expect(EventFilter.fromRaw(-4).? == .EVFILT_VNODE);
        expect(EventFilter.fromRaw(999) == null);
        expect(std.mem.eql(u8, EventFilter.EVFILT_PROC.name(), "EVFILT_PROC"));

        const f1 = EventFlag.EV_ADD.bitOr(EventFlag.EV_CLEAR);
        expect(f1.contains(EventFlag.EV_ADD));
        expect(f1.contains(EventFlag.EV_CLEAR));
        expect(!f1.contains(EventFlag.EV_DELETE));

        const ff = FilterFlag.NOTE_WRITE.bitOr(FilterFlag.NOTE_EXTEND);
        expect(ff.contains(FilterFlag.NOTE_WRITE));
        expect(ff.contains(FilterFlag.NOTE_EXTEND));
        expect(!ff.contains(FilterFlag.NOTE_DELETE));
    }

    // 2. Ident equality, hashing, and tryToUsize
    {
        const a = Ident.fd(5);
        const b = Ident.pid(5);
        const c = Ident.fd(5);
        expect(!a.eql(b));
        expect(a.eql(c));
        expect(a.hash() == c.hash());

        const f1 = Ident.filename(5, "foo.txt");
        const f2 = Ident.filename(9, "foo.txt");
        const f3 = Ident.filename(5, "bar.txt");
        expect(f1.eql(f2));
        expect(!f1.eql(f3));
        expect(f1.hash() == f2.hash());

        expect((Ident.pid(42).tryToUsize()?) == 42);
        const bad_ok = blk: {
            * = Ident.signal(-1).tryToUsize() catch (e) {
                break :blk e == error.InvalidIdent;
            };
            break :blk false;
        };
        expect(bad_ok);
    }

    // 3. Duration <-> Timespec conversion
    {
        const d = Duration.new(4, 20);
        const ts = durationToTimespec(d)?;
        expect(ts.tv_sec == 4 and ts.tv_nsec == 20);
        const d2 = timespecToDuration(ts)?;
        expect(d2.asSecs() == 4 and d2.subsecNanos() == 20);

        const ov_ok = blk: {
            * = durationToTimespec(Duration.new(@as(u64, @intCast(std.math.maxInt(i64))) + 1, 0)) catch (e) {
                break :blk e == error.Overflow;
            };
            break :blk false;
        };
        expect(ov_ok);
    }

    // 4. Watcher lifecycle, add/remove, watch(), poll(), decoalescing
    {
        let w = Watcher.new(alloc)?;
        defer w.deinit();

        expect(!w.isStarted());
        expect(w.poll(null) == null);

        w.addFd(10, .EVFILT_VNODE, FilterFlag.NOTE_WRITE.bitOr(FilterFlag.NOTE_EXTEND))?;
        w.addPid(1234, .EVFILT_PROC, FilterFlag.NOTE_FORK.bitOr(FilterFlag.NOTE_EXIT))?;
        expect(w.watchCount() == 2);

        * = w.disableClears();
        expect(!w.opts.clear);
        w.watch()?;
        expect(w.isStarted());

        // Inject coalesced VNODE event (WRITE + EXTEND)
        w.injectKevent(Kevent.new(
            10,
            .EVFILT_VNODE,
            EventFlag.EV_ADD,
            FilterFlag.NOTE_WRITE.bitOr(FilterFlag.NOTE_EXTEND),
        ))?;

        const ev1 = w.poll(null).?;
        expect(ev1.ident.eql(Ident.fd(10)));
        expect(ev1.data.isVnode());
        switch (ev1.data) {
            .Vnode => expect(ev1.data.Vnode == .Write),
            else => expect(false),
        }

        // Second decoalesced event comes from decoalesced_events queue
        const ev2 = w.poll(null).?;
        expect(ev2.ident.eql(Ident.fd(10)));
        switch (ev2.data) {
            .Vnode => expect(ev2.data.Vnode == .Extend),
            else => expect(false),
        }

        // Inject coalesced PROC event (FORK + EXIT)
        w.injectKevent(Kevent.withData(
            1234,
            .EVFILT_PROC,
            EventFlag.empty(),
            FilterFlag.NOTE_FORK.bitOr(FilterFlag.NOTE_EXIT),
            7,
        ))?;

        const pev1 = w.poll(Duration.fromMillis(1)).?;
        expect(pev1.ident.eql(Ident.pid(1234)));
        switch (pev1.data) {
            .Proc => expect(pev1.data.Proc.eql(.Fork)),
            else => expect(false),
        }

        // Prune remaining decoalesced event via removePid
        w.removePid(1234, .EVFILT_PROC)?;
        expect(w.poll(Duration.zero()) == null);

        // Unwatched fd produces error event
        const err_ev = w.decodeKevent(Kevent.new(999, .EVFILT_READ, EventFlag.empty(), FilterFlag.empty()));
        expect(err_ev.isErr());

        // Error decoding
        const os_err_ev = w.decodeError(Kevent.new(10, .EVFILT_VNODE, EventFlag.empty(), FilterFlag.empty()), 2);
        expect(os_err_ev.isErr());
        expect(os_err_ev.ident.eql(Ident.fd(10)));

        w.removeFd(10, .EVFILT_VNODE)?;
        expect(w.watchCount() == 0);
    }

    // 5. Real filename watch on /dev/null
    {
        let w = Watcher.new(alloc)?;
        defer w.deinit();
        w.addFilename("/dev/null", .EVFILT_VNODE, FilterFlag.NOTE_WRITE)?;
        expect(w.watchCount() == 1);
        w.watch()?;
        w.removeFilename("/dev/null", .EVFILT_VNODE)?;
        expect(w.watchCount() == 0);
    }
}
