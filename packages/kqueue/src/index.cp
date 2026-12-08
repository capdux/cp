// Source: crates.io/kqueue@1.2.1 (https://gitlab.com/rust-kqueue/rust-kqueue, MIT) | Upstream LOC: 1031 -> CP LOC: 1209 (117.3%)
//
// High-level kqueue(2) event notification watcher interface ported to pure CP.

export {
    EventFilter,
    EventFlag,
    FilterFlag,
    Kevent,
} from "./constants.cp";

export {
    RawFd,
    PidT,
    ErrorKind,
    KqueueError,
    KqueueErrorSet,
    Ident,
    Vnode,
    Proc,
    KqueueOpts,
} from "./types.cp";

export {
    TimeError,
    Duration,
    Timespec,
    durationToTimespec,
    timespecToDuration,
} from "./time.cp";

export {
    EventData,
    KqueueEvent,
    Event,
} from "./event.cp";

export {
    handleProcEvent,
} from "./os/proc.cp";

export {
    handleVnodeEvent,
} from "./os/vnode.cp";

export {
    Watched,
    EventIter,
    Watcher,
} from "./watcher.cp";
