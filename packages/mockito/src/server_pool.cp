// packages/mockito/src/server_pool.cp
// Thread-safe reusable pool of mockito `Server` instances with `ServerGuard`.
const std = @import("std");
const builtin = @import("builtin");
import mutexMod from "cap:sync/mutex";
const Mutex = mutexMod.Mutex;
import { Server, ServerOpts } from "./server.cp";

pub const DEFAULT_POOL_SIZE: usize = if (builtin.os.tag == .macos) 20 else 50;

/// Guard handle around a pooled `Server` that resets and recycles it on `release()`.
pub struct ServerGuard {
    pool: *ServerPool,
    server_opt: Server?,

    pub fn server(*_): *Server {
        return &_.server_opt.?;
    }

    /// Reset and return the server back to its owning `ServerPool`.
    pub fn release(*_) {
        if (_.server_opt != null) {
            _.server_opt.?.reset();
            _.pool.recycle(&_.server_opt.?);
            _.server_opt = null;
        }
    }

    pub fn deinit(*_) {
        _.release();
    }
}

/// Reusable pool of `Server` instances bounded by `max_size`.
pub struct ServerPool {
    mutex: Mutex = .{},
    free_list: std.ArrayList(Server),
    max_size: usize,
    active_count: usize = 0,
    next_port: u16 = 18100,
    alloc: std.mem.Allocator,

    pub static fn init(alloc: std.mem.Allocator, max_size: usize): ServerPool {
        return ServerPool{
            .free_list = .empty,
            .max_size = if (max_size == 0) DEFAULT_POOL_SIZE else max_size,
            .active_count = 0,
            .next_port = 18100,
            .alloc = alloc,
        };
    }

    pub fn deinit(*_) {
        _.mutex.lock();
        defer _.mutex.unlock();
        for (*s of _.free_list.items) s.deinit();
        _.free_list.deinit(_.alloc);
    }

    /// Acquire a `ServerGuard` from the pool, reusing a recycled server or creating a new one.
    pub fn acquire(*_): !ServerGuard {
        _.mutex.lock();
        defer _.mutex.unlock();
        if (_.active_count >= _.max_size) {
            return error.ServerBusy;
        }
        _.active_count += 1;
        if (_.free_list.items.len > 0) {
            const recycled = _.free_list.pop().?;
            return ServerGuard{ .pool = _, .server_opt = recycled };
        }
        const port_num = _.next_port;
        _.next_port += 1;
        const srv = Server.newWithOpts(_.alloc, ServerOpts{ .port = port_num }) catch |e| {
            _.active_count -= 1;
            return e;
        };
        return ServerGuard{ .pool = _, .server_opt = srv };
    }

    pub fn recycle(*_, srv: *Server) {
        _.mutex.lock();
        defer _.mutex.unlock();
        if (_.active_count > 0) {
            _.active_count -= 1;
        }
        _.free_list.append(_.alloc, srv.*) catch {
            srv.deinit();
        };
    }

    pub fn availableCount(*_): usize {
        _.mutex.lock();
        defer _.mutex.unlock();
        return _.free_list.items.len;
    }

    pub fn activeCount(*_): usize {
        _.mutex.lock();
        defer _.mutex.unlock();
        return _.active_count;
    }

    pub fn maxSize(): usize {
        return _.max_size;
    }
}
