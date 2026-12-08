// Vnode event (EVFILT_VNODE) flag decoalescing.
const std = @import("std");
import { FilterFlag, Kevent } from "../constants.cp";
import { Ident, Vnode } from "../types.cp";
import { KqueueEvent, EventData } from "../event.cp";

const VnodeFlagEntry = struct {
    flag: FilterFlag,
    vnode: Vnode,
};

const VNODE_FLAGS: [12]VnodeFlagEntry = [
    VnodeFlagEntry { flag: FilterFlag.NOTE_WRITE, vnode: .Write },
    VnodeFlagEntry { flag: FilterFlag.NOTE_EXTEND, vnode: .Extend },
    VnodeFlagEntry { flag: FilterFlag.NOTE_ATTRIB, vnode: .Attrib },
    VnodeFlagEntry { flag: FilterFlag.NOTE_LINK, vnode: .Link },
    VnodeFlagEntry { flag: FilterFlag.NOTE_RENAME, vnode: .Rename },
    VnodeFlagEntry { flag: FilterFlag.NOTE_REVOKE, vnode: .Revoke },
    VnodeFlagEntry { flag: FilterFlag.NOTE_CLOSE_WRITE, vnode: .CloseWrite },
    VnodeFlagEntry { flag: FilterFlag.NOTE_CLOSE, vnode: .Close },
    VnodeFlagEntry { flag: FilterFlag.NOTE_OPEN, vnode: .Open },
    VnodeFlagEntry { flag: FilterFlag.NOTE_READ, vnode: .Read },
    VnodeFlagEntry { flag: FilterFlag.NOTE_TRUNCATE, vnode: .Truncate },
    VnodeFlagEntry { flag: FilterFlag.NOTE_DELETE, vnode: .Delete },
];

/// Decoalesces a `Kevent` with `EVFILT_VNODE` into one or more `KqueueEvent`s.
/// Returns the first decoded event, pushing any additional events onto `decoalesced`.
pub fn handleVnodeEvent(
    ev: Kevent,
    ident: Ident,
    decoalesced: *std.ArrayListUnmanaged(KqueueEvent),
    allocator: std.mem.Allocator,
): KqueueEvent? {
    let ret: KqueueEvent? = null;

    for (entry in VNODE_FLAGS) {
        if (ev.fflags.contains(entry.flag)) {
            const event = KqueueEvent.create(ident, EventData { .Vnode = entry.vnode });
            if (ret == null) {
                ret = event;
            } else {
                decoalesced.append(allocator, event) catch {};
            }
        }
    }

    return ret;
}
