// Process event (EVFILT_PROC) flag decoalescing.
const std = @import("std");
import { FilterFlag, Kevent } from "../constants.cp";
import { Ident, Proc, PidT } from "../types.cp";
import { KqueueEvent, EventData } from "../event.cp";

const ProcKind = enum {
    Fork,
    Exec,
    Track,
    Trackerr,
    Child,
    Exit,
};

const ProcFlagEntry = struct {
    flag: FilterFlag,
    kind: ProcKind,
};

const PROC_FLAGS: [6]ProcFlagEntry = [
    ProcFlagEntry { flag: FilterFlag.NOTE_FORK, kind: .Fork },
    ProcFlagEntry { flag: FilterFlag.NOTE_EXEC, kind: .Exec },
    ProcFlagEntry { flag: FilterFlag.NOTE_TRACK, kind: .Track },
    ProcFlagEntry { flag: FilterFlag.NOTE_TRACKERR, kind: .Trackerr },
    ProcFlagEntry { flag: FilterFlag.NOTE_CHILD, kind: .Child },
    ProcFlagEntry { flag: FilterFlag.NOTE_EXIT, kind: .Exit },
];

fn buildProc(kind: ProcKind, data: i64): Proc {
    return switch (kind) {
        .Fork => .Fork,
        .Exec => .Exec,
        .Track => Proc { .Track = @intCast(@as(i32, @truncate(data))) },
        .Trackerr => .Trackerr,
        .Child => Proc { .Child = @intCast(@as(i32, @truncate(data))) },
        .Exit => Proc { .Exit = @intCast(@as(u64, @bitCast(data))) },
    };
}

/// Decoalesces a `Kevent` with `EVFILT_PROC` into one or more `KqueueEvent`s.
/// Returns the first decoded event, pushing any additional events onto `decoalesced`.
pub fn handleProcEvent(
    ev: Kevent,
    ident: Ident,
    decoalesced: *std.ArrayListUnmanaged(KqueueEvent),
    allocator: std.mem.Allocator,
): KqueueEvent? {
    let ret: KqueueEvent? = null;

    for (entry in PROC_FLAGS) {
        if (ev.fflags.contains(entry.flag)) {
            const proc_val = buildProc(entry.kind, ev.data);
            const event = KqueueEvent.create(ident, EventData { .Proc = proc_val });
            if (ret == null) {
                ret = event;
            } else {
                decoalesced.append(allocator, event) catch {};
            }
        }
    }

    return ret;
}
