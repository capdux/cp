// Type definitions for CP

export fn durationToTimespec(d: Duration): !Timespec;
export fn timespecToDuration(ts: Timespec): !Duration;
export fn handleProcEvent(ev: Kevent, ident: Ident, decoalesced: &mut std.ArrayListUnmanaged(KqueueEvent), allocator: std.mem.Allocator): KqueueEvent?;
export fn handleVnodeEvent(ev: Kevent, ident: Ident, decoalesced: &mut std.ArrayListUnmanaged(KqueueEvent), allocator: std.mem.Allocator): KqueueEvent?;
