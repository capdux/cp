// Type definitions for CP

export error HookError { MethodFailed, HookAborted }

export enum HookKind {
    Before,
    After,
    OnError,
    Wrap
}

export class HookEntry {
    id: u64,
    name: &[]u8,
    kind: HookKind,
    before_fn: (&(&mut Opts) => void ! AnyErr)?,
    after_fn: (&(&mut Res, &mut Opts) => void ! AnyErr)?,
    error_fn: (&(anyerror, &mut Opts) => Res ! AnyErr)?,
    wrap_fn: (&(&(&mut Opts) => Res ! AnyErr, &mut Opts) => Res ! AnyErr)?,
}

export class HookCollection {
    allocator: std.mem.Allocator,
    entries: std.ArrayList(HookEntry<Opts, Res>),
    next_id: u64,
    fn init(allocator: std.mem.Allocator): HookCollection<Opts, Res>;
    fn deinit(_: auto);
    fn before(_: auto, name: &[]u8, cb: &(&mut Opts) => void ! AnyErr): !u64;
    fn after(_: auto, name: &[]u8, cb: &(&mut Res, &mut Opts) => void ! AnyErr): !u64;
    fn onError(_: auto, name: &[]u8, cb: &(anyerror, &mut Opts) => Res ! AnyErr): !u64;
    fn wrap(_: auto, name: &[]u8, cb: &(&(&mut Opts) => Res ! AnyErr, &mut Opts) => Res ! AnyErr): !u64;
    fn remove(_: auto, name: &[]u8, id: u64): bool;
    fn invoke(_: auto, name: &[]u8, method: &(&mut Opts) => Res ! AnyErr, options: &mut Opts): !Res;
    fn runChain(_: auto, indices: &[]usize, depth: usize, method: &(&mut Opts) => Res ! AnyErr, options: &mut Opts): !Res;
}

export class SingularHook {
    inner: HookCollection<Opts, Res>,
    fn init(allocator: std.mem.Allocator): SingularHook<Opts, Res>;
    fn deinit(_: auto);
    fn before(_: auto, cb: &(&mut Opts) => void ! AnyErr): !u64;
    fn after(_: auto, cb: &(&mut Res, &mut Opts) => void ! AnyErr): !u64;
    fn onError(_: auto, cb: &(anyerror, &mut Opts) => Res ! AnyErr): !u64;
    fn wrap(_: auto, cb: &(&(&mut Opts) => Res ! AnyErr, &mut Opts) => Res ! AnyErr): !u64;
    fn remove(_: auto, id: u64): bool;
    fn invoke(_: auto, method: &(&mut Opts) => Res ! AnyErr, options: &mut Opts): !Res;
}

