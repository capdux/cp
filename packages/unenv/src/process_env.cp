// packages/unenv/src/process_env.cp
// Node.js `process` shim (runtime/node/process) and `async_hooks` shim
// (AsyncHook, AsyncLocalStorage, AsyncResource).

const std = @import("std");

pub const EnvKV = struct {
    key: []u8,
    value: []u8,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.key); }
        unsafe { alloc.free(_.value); }
    }
};

pub const MemoryUsage = struct {
    rss: usize = 0,
    heapTotal: usize = 0,
    heapUsed: usize = 0,
    external: usize = 0,
    arrayBuffers: usize = 0,
};

pub const ProcessVersions = struct {
    node: []const u8 = "20.11.0",
    v8: []const u8 = "0.0.0",
    uv: []const u8 = "0.0.0",
    zlib: []const u8 = "0.0.0",
    openssl: []const u8 = "0.0.0",
    unenv: []const u8 = "1.10.0",
};

pub struct ProcessShim {
    alloc: std.mem.Allocator,
    env: std.ArrayList(EnvKV),
    argv: std.ArrayList([]u8),
    _cwd: []u8,
    title: []u8,
    pid: i32 = 1000,
    ppid: i32 = 1,
    exitCode: i32 = 0,
    platform: []const u8 = "linux",
    arch: []const u8 = "x64",
    version: []const u8 = "v20.11.0",
    versions: ProcessVersions = .{},
    _umask: u32 = 0o022,
    start_ns: i128 = 0,
    next_tick_queue: std.ArrayList(u32),

    pub static fn init(alloc: std.mem.Allocator): !ProcessShim {
        return .{
            alloc: alloc,
            env: .empty,
            argv: .empty,
            _cwd: try unsafe { alloc.dupe(u8, "/") },
            title: try unsafe { alloc.dupe(u8, "unenv") },
            pid: 1000,
            ppid: 1,
            exitCode: 0,
            platform: "linux",
            arch: "x64",
            version: "v20.11.0",
            versions: .{},
            _umask: 0o022,
            start_ns: 0,
            next_tick_queue: .empty,
        };
    }

    pub fn deinit(*_) {
        for (*e of _.env.items) e.deinit(_.alloc);
        _.env.deinit(_.alloc);
        for (a of _.argv.items) unsafe { _.alloc.free(a); }
        _.argv.deinit(_.alloc);
        unsafe { _.alloc.free(_._cwd); }
        unsafe { _.alloc.free(_.title); }
        _.next_tick_queue.deinit(_.alloc);
    }

    pub fn setEnv(*_, key: []const u8, value: []const u8): !void {
        for (*e of _.env.items) {
            if (std.mem.eql(u8, e.key, key)) {
                unsafe { _.alloc.free(e.value); }
                e.value = try unsafe { _.alloc.dupe(u8, value) };
                return;
            }
        }
        const k = try unsafe { _.alloc.dupe(u8, key) };
        errdefer { unsafe { _.alloc.free(k); } }
        const v = try unsafe { _.alloc.dupe(u8, value) };
        try _.env.append(_.alloc, .{ key: k, value: v });
    }

    pub fn getEnv(key: []const u8): ([]const u8)? {
        for (e of _.env.items) {
            if (std.mem.eql(u8, e.key, key)) return e.value;
        }
        return null;
    }

    pub fn deleteEnv(*_, key: []const u8): bool {
        let i: usize = 0;
        while (i < _.env.items.len) {
            if (std.mem.eql(u8, _.env.items[i].key, key)) {
                _.env.items[i].deinit(_.alloc);
                * = _.env.orderedRemove(i);
                return true;
            }
            i += 1;
        }
        return false;
    }

    pub fn cwd(): []const u8 {
        return _._cwd;
    }

    pub fn chdir(*_, dir: []const u8): !void {
        const next = try unsafe { _.alloc.dupe(u8, dir) };
        unsafe { _.alloc.free(_._cwd); }
        _._cwd = next;
    }

    pub fn umask(*_, mask: u32?): u32 {
        const prev = _._umask;
        if (m := mask) _._umask = m;
        return prev;
    }

    pub fn nextTick(*_, task_tag: u32): !void {
        try _.next_tick_queue.append(_.alloc, task_tag);
    }

    pub fn drainNextTicks(*_): usize {
        const n = _.next_tick_queue.items.len;
        _.next_tick_queue.clearRetainingCapacity();
        return n;
    }

    pub fn hrtimeBigint(now_ns: i128): u64 {
        const diff = now_ns - _.start_ns;
        return if (diff > 0) @intCast(diff) else 0;
    }

    pub fn memoryUsage(): MemoryUsage {
        return .{};
    }
}

pub struct AsyncHook {
    id: u64 = 1,
    enabled: bool = false,
    init_calls: u64 = 0,
    before_calls: u64 = 0,
    after_calls: u64 = 0,
    destroy_calls: u64 = 0,

    pub static fn create(id: u64): AsyncHook {
        return .{ id: id, enabled: false };
    }

    pub fn enable(*_): *AsyncHook {
        _.enabled = true;
        return _;
    }

    pub fn disable(*_): *AsyncHook {
        _.enabled = false;
        return _;
    }

    pub fn triggerInit(*_) {
        if (_.enabled) _.init_calls += 1;
    }

    pub fn triggerBefore(*_) {
        if (_.enabled) _.before_calls += 1;
    }

    pub fn triggerAfter(*_) {
        if (_.enabled) _.after_calls += 1;
    }

    pub fn triggerDestroy(*_) {
        if (_.enabled) _.destroy_calls += 1;
    }
}

pub struct AsyncLocalStorage {
    alloc: std.mem.Allocator,
    stack: std.ArrayList([]u8),
    enabled: bool = true,

    pub static fn init(alloc: std.mem.Allocator): AsyncLocalStorage {
        return .{ alloc: alloc, stack: .empty, enabled: true };
    }

    pub fn deinit(*_) {
        for (s of _.stack.items) unsafe { _.alloc.free(s); }
        _.stack.deinit(_.alloc);
    }

    pub fn enterWith(*_, store: []const u8): !void {
        _.enabled = true;
        if (_.stack.items.len > 0) {
            const top = _.stack.items.len - 1;
            unsafe { _.alloc.free(_.stack.items[top]); }
            _.stack.items[top] = try unsafe { _.alloc.dupe(u8, store) };
        } else {
            try _.stack.append(_.alloc, try unsafe { _.alloc.dupe(u8, store) });
        }
    }

    pub fn runEnter(*_, store: []const u8): !void {
        _.enabled = true;
        try _.stack.append(_.alloc, try unsafe { _.alloc.dupe(u8, store) });
    }

    pub fn runExit(*_) {
        if (_.stack.items.len > 0) {
            const last = _.stack.pop().?;
            unsafe { _.alloc.free(last); }
        }
    }

    pub fn getStore(): ([]const u8)? {
        if (!_.enabled or _.stack.items.len == 0) return null;
        return _.stack.items[_.stack.items.len - 1];
    }

    pub fn disable(*_) {
        _.enabled = false;
        for (s of _.stack.items) unsafe { _.alloc.free(s); }
        _.stack.clearRetainingCapacity();
    }
}

pub struct AsyncResource {
    alloc: std.mem.Allocator,
    resource_type: []u8,
    async_id: u64,
    trigger_async_id: u64,
    destroyed: bool = false,

    pub static fn init(alloc: std.mem.Allocator, resource_type: []const u8, async_id: u64, trigger_id: u64): !AsyncResource {
        return .{
            alloc: alloc,
            resource_type: try unsafe { alloc.dupe(u8, resource_type) },
            async_id: async_id,
            trigger_async_id: trigger_id,
            destroyed: false,
        };
    }

    pub fn deinit(*_) {
        unsafe { _.alloc.free(_.resource_type); }
    }

    pub fn asyncId(): u64 {
        return _.async_id;
    }

    pub fn triggerAsyncId(): u64 {
        return _.trigger_async_id;
    }

    pub fn emitDestroy(*_): *AsyncResource {
        _.destroyed = true;
        return _;
    }
}
