// Source: npm/before-after-hook@4.0.0 (https://github.com/gr2m/before-after-hook, Apache-2.0) | Upstream LOC: 137 -> CP LOC: 147 (107.3%)
const std = @import("std");

pub err HookError {
    MethodFailed,
    HookAborted,
}

pub enum HookKind {
    Before,
    After,
    OnError,
    Wrap,
}

pub struct HookEntry<Opts, Res> {
    pub id: u64;
    pub name: []const u8;
    pub kind: HookKind;
    pub before_fn: (*const fn (*Opts) anyerror!void)? = null;
    pub after_fn: (*const fn (*Res, *Opts) anyerror!void)? = null;
    pub error_fn: (*const fn (anyerror, *Opts) anyerror!Res)? = null;
    pub wrap_fn: (*const fn (*const fn (*Opts) anyerror!Res, *Opts) anyerror!Res)? = null;
}

pub struct HookCollection<Opts, Res> {
    pub allocator: std.mem.Allocator;
    pub entries: std.ArrayList(HookEntry<Opts, Res>);
    pub next_id: u64 = 1;

    pub static fn init(allocator: std.mem.Allocator): HookCollection<Opts, Res> {
        return HookCollection<Opts, Res> {
            allocator: allocator,
            entries: .empty,
            next_id: 1,
        };
    }

    pub fn deinit(*_) {
        _.entries.deinit(_.allocator);
    }

    pub fn before(*_, name: []const u8, cb: *const fn (*Opts) anyerror!void): u64! {
        const id = _.next_id;
        _.next_id += 1;
        try _.entries.append(_.allocator, HookEntry<Opts, Res> {
            id: id, name: name, kind: HookKind.Before, before_fn: cb,
        });
        return id;
    }

    pub fn after(*_, name: []const u8, cb: *const fn (*Res, *Opts) anyerror!void): u64! {
        const id = _.next_id;
        _.next_id += 1;
        try _.entries.append(_.allocator, HookEntry<Opts, Res> {
            id: id, name: name, kind: HookKind.After, after_fn: cb,
        });
        return id;
    }

    pub fn onError(*_, name: []const u8, cb: *const fn (anyerror, *Opts) anyerror!Res): u64! {
        const id = _.next_id;
        _.next_id += 1;
        try _.entries.append(_.allocator, HookEntry<Opts, Res> {
            id: id, name: name, kind: HookKind.OnError, error_fn: cb,
        });
        return id;
    }

    pub fn wrap(*_, name: []const u8, cb: *const fn (*const fn (*Opts) anyerror!Res, *Opts) anyerror!Res): u64! {
        const id = _.next_id;
        _.next_id += 1;
        try _.entries.append(_.allocator, HookEntry<Opts, Res> {
            id: id, name: name, kind: HookKind.Wrap, wrap_fn: cb,
        });
        return id;
    }

    pub fn remove(*_, name: []const u8, id: u64): bool {
        let i: usize = 0;
        while (i < _.entries.items.len) {
            const e = _.entries.items[i];
            if (e.id == id && std.mem.eql(u8, e.name, name)) {
                * = _.entries.orderedRemove(i);
                return true;
            }
            i += 1;
        }
        return false;
    }

    pub fn invoke(*_, name: []const u8, method: *const fn (*Opts) anyerror!Res, options: *Opts): Res! {
        let matched: std.ArrayList(usize) = .empty;
        defer matched.deinit(_.allocator);
        for (i of 0.._.entries.items.len) {
            if (std.mem.eql(u8, _.entries.items[i].name, name)) {
                try matched.append(_.allocator, i);
            }
        }
        return _.runChain(matched.items, matched.items.len, method, options);
    }

    fn runChain(*_, indices: []const usize, depth: usize, method: *const fn (*Opts) anyerror!Res, options: *Opts): Res! {
        if (depth == 0) return method(options);
        const entry = _.entries.items[indices[depth - 1]];
        switch (entry.kind) {
            .Before => {
                if (cb := entry.before_fn) try cb(options);
                return _.runChain(indices, depth - 1, method, options);
            },
            .After => {
                let res = try _.runChain(indices, depth - 1, method, options);
                if (cb := entry.after_fn) try cb(&res, options);
                return res;
            },
            .OnError => {
                return _.runChain(indices, depth - 1, method, options) catch e => {
                    if (cb := entry.error_fn) return cb(e, options);
                    return e;
                };
            },
            .Wrap => {
                if (cb := entry.wrap_fn) return cb(method, options);
                return _.runChain(indices, depth - 1, method, options);
            },
        }
    }
}

pub struct SingularHook<Opts, Res> {
    pub inner: HookCollection<Opts, Res>;
    pub static const NAME: []const u8 = "__singular__";

    pub static fn init(allocator: std.mem.Allocator): SingularHook<Opts, Res> {
        return SingularHook<Opts, Res> { inner: HookCollection<Opts, Res>.init(allocator) };
    }

    pub fn deinit(*_) { _.inner.deinit(); }
    pub fn before(*_, cb: *const fn (*Opts) anyerror!void): u64! { return _.inner.before(NAME, cb); }
    pub fn after(*_, cb: *const fn (*Res, *Opts) anyerror!void): u64! { return _.inner.after(NAME, cb); }
    pub fn onError(*_, cb: *const fn (anyerror, *Opts) anyerror!Res): u64! { return _.inner.onError(NAME, cb); }
    pub fn wrap(*_, cb: *const fn (*const fn (*Opts) anyerror!Res, *Opts) anyerror!Res): u64! { return _.inner.wrap(NAME, cb); }
    pub fn remove(*_, id: u64): bool { return _.inner.remove(NAME, id); }
    pub fn invoke(*_, method: *const fn (*Opts) anyerror!Res, options: *Opts): Res! {
        return _.inner.invoke(NAME, method, options);
    }
}
