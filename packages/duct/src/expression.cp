// Expression AST and fluent builder API for commands, pipelines, and I/O redirections.
// Ported 1:1 from crates.io/duct@1.1.2 src/lib.rs (Expression, ExpressionInner, IoExpressionInner, cmd).

import {
    Output,
    IoValue,
    IoContext,
    OutputCaptureContext,
    BeforeSpawnFn,
    openPipeProtected,
    openFileRead,
    openFileWrite,
} from "./io_ctx.cp";
import { EnvMap, validateExecutablePath } from "./env_name.cp";
import {
    HandleNode,
    Handle,
    ReaderHandle,
    StdinWriterTask,
    stdinWriterEntry,
    spawnChildWithContext,
} from "./handle.cp";

const std = @import("std");
const c = std.c;

/// Kind of I/O or environment modifier applied to an `Expression` (`duct::IoExpressionInner`).
pub enum IoModifierKind {
    StdinBytes,
    StdinPath,
    StdinFd,
    StdinNull,
    StdoutPath,
    StdoutFd,
    StdoutNull,
    StdoutCapture,
    StdoutToStderr,
    StderrPath,
    StderrFd,
    StderrNull,
    StderrCapture,
    StderrToStdout,
    Dir,
    Env,
    EnvRemove,
    FullEnv,
    Unchecked,
    BeforeSpawn,
}

/// Discriminant for an `Expression` AST node (`duct::ExpressionInner`).
pub enum ExpressionKind {
    Cmd,
    Pipe,
    Io,
}

/// Heap-allocated, reference-counted-friendly expression node representing a command, pipeline, or modifier.
pub struct ExprNode {
    pub kind: ExpressionKind,
    pub allocator: std.mem.Allocator,
    pub program: []u8,
    pub args: std.ArrayListUnmanaged([]u8),
    pub left: (*ExprNode)?,
    pub right: (*ExprNode)?,
    pub inner: (*ExprNode)?,
    pub mod_kind: IoModifierKind,
    pub bytes_val: ([]u8)?,
    pub str_a: ([]u8)?,
    pub str_b: ([]u8)?,
    pub fd_val: i32,
    pub full_env_val: EnvMap?,
    pub before_spawn: BeforeSpawnFn?,
    pub before_spawn_ctx: (*anyopaque)?,

    pub static fn createCmd(allocator: std.mem.Allocator, program: []const u8, args: []const []const u8): !*ExprNode {
        * = try validateExecutablePath(program);
        let node = try allocator.create(ExprNode);
        errdefer allocator.destroy(node);
        const prog_dup = try allocator.dupe(u8, program);
        errdefer allocator.free(prog_dup);
        let arg_list = std.ArrayListUnmanaged([]u8).empty;
        errdefer {
            for (a of arg_list.items) allocator.free(a);
            arg_list.deinit(allocator);
        }
        for (a of args) {
            try arg_list.append(allocator, try allocator.dupe(u8, a));
        }
        node.* = ExprNode {
            kind: ExpressionKind.Cmd,
            allocator: allocator,
            program: prog_dup,
            args: arg_list,
            left: null,
            right: null,
            inner: null,
            mod_kind: IoModifierKind.Unchecked,
            bytes_val: null,
            str_a: null,
            str_b: null,
            fd_val: -1,
            full_env_val: null,
            before_spawn: null,
            before_spawn_ctx: null,
        };
        return node;
    }

    pub static fn createPipe(allocator: std.mem.Allocator, left: *ExprNode, right: *ExprNode): !*ExprNode {
        let node = try allocator.create(ExprNode);
        node.* = ExprNode {
            kind: ExpressionKind.Pipe,
            allocator: allocator,
            program: &.{},
            args: std.ArrayListUnmanaged([]u8).empty,
            left: left,
            right: right,
            inner: null,
            mod_kind: IoModifierKind.Unchecked,
            bytes_val: null,
            str_a: null,
            str_b: null,
            fd_val: -1,
            full_env_val: null,
            before_spawn: null,
            before_spawn_ctx: null,
        };
        return node;
    }

    pub static fn createIo(allocator: std.mem.Allocator, inner: *ExprNode, mod_kind: IoModifierKind): !*ExprNode {
        let node = try allocator.create(ExprNode);
        node.* = ExprNode {
            kind: ExpressionKind.Io,
            allocator: allocator,
            program: &.{},
            args: std.ArrayListUnmanaged([]u8).empty,
            left: null,
            right: null,
            inner: inner,
            mod_kind: mod_kind,
            bytes_val: null,
            str_a: null,
            str_b: null,
            fd_val: -1,
            full_env_val: null,
            before_spawn: null,
            before_spawn_ctx: null,
        };
        return node;
    }

    pub fn clone(allocator: std.mem.Allocator): !*ExprNode {
        switch (_.kind) {
            ExpressionKind.Cmd => {
                let raw_args = try allocator.alloc([]const u8, _.args.items.len);
                defer allocator.free(raw_args);
                let i: usize = 0;
                while (i < _.args.items.len) {
                    raw_args[i] = _.args.items[i];
                    i += 1;
                }
                return try ExprNode.createCmd(allocator, _.program, raw_args);
            },
            ExpressionKind.Pipe => {
                const l = try _.left.?.clone(allocator);
                errdefer l.deinit();
                const r = try _.right.?.clone(allocator);
                errdefer r.deinit();
                return try ExprNode.createPipe(allocator, l, r);
            },
            ExpressionKind.Io => {
                const inn = try _.inner.?.clone(allocator);
                errdefer inn.deinit();
                let node = try ExprNode.createIo(allocator, inn, _.mod_kind);
                errdefer node.deinit();
                if (b := _.bytes_val) node.bytes_val = try allocator.dupe(u8, b);
                if (sa := _.str_a) node.str_a = try allocator.dupe(u8, sa);
                if (sb := _.str_b) node.str_b = try allocator.dupe(u8, sb);
                node.fd_val = _.fd_val;
                if (fe := _.full_env_val) node.full_env_val = try fe.clone(allocator);
                node.before_spawn = _.before_spawn;
                node.before_spawn_ctx = _.before_spawn_ctx;
                return node;
            },
        }
    }

    pub fn deinit(*_) {
        const alloc = _.allocator;
        if (_.program.len > 0) alloc.free(_.program);
        for (a of _.args.items) alloc.free(a);
        _.args.deinit(alloc);
        if (l := _.left) l.deinit();
        if (r := _.right) r.deinit();
        if (inn := _.inner) inn.deinit();
        if (b := _.bytes_val) alloc.free(b);
        if (sa := _.str_a) alloc.free(sa);
        if (sb := _.str_b) alloc.free(sb);
        if (fe := _.full_env_val) {
            let m = fe;
            m.deinit();
        }
        alloc.destroy(_);
    }

    /// Recursively start this expression node under `ctx` (`duct::ExpressionInner::start`).
    pub fn start(ctx: *IoContext): !*HandleNode {
        switch (_.kind) {
            ExpressionKind.Cmd => {
                let raw_args = try ctx.allocator.alloc([]const u8, _.args.items.len);
                defer ctx.allocator.free(raw_args);
                let i: usize = 0;
                while (i < _.args.items.len) {
                    raw_args[i] = _.args.items[i];
                    i += 1;
                }
                const ch = try spawnChildWithContext(ctx.allocator, _.program, raw_args, ctx);
                return try HandleNode.fromChild(ctx.allocator, ch);
            },
            ExpressionKind.Pipe => {
                const pipe = try openPipeProtected();
                let left_ctx = try ctx.clone();
                defer left_ctx.deinit();
                left_ctx.stdout = IoValue.fromFd(pipe.write_fd, false);

                let right_ctx = try ctx.clone();
                defer right_ctx.deinit();
                right_ctx.stdin = IoValue.fromFd(pipe.read_fd, false);

                const left_handle = _.left.?.start(&left_ctx) catch |e| {
                    * = unsafe { c.close(pipe.read_fd) };
                    * = unsafe { c.close(pipe.write_fd) };
                    return e;
                };
                * = unsafe { c.close(pipe.write_fd) };

                const right_handle = _.right.?.start(&right_ctx) catch |e| {
                    * = unsafe { c.close(pipe.read_fd) };
                    left_handle.kill() catch {};
                    left_handle.deinit();
                    return e;
                };
                * = unsafe { c.close(pipe.read_fd) };

                return try HandleNode.fromPipe(ctx.allocator, left_handle, right_handle);
            },
            ExpressionKind.Io => {
                return try _.startIo(ctx);
            },
        }
    }

    fn startIo(ctx: *IoContext): !*HandleNode {
        let sub = try ctx.clone();
        defer sub.deinit();

        switch (_.mod_kind) {
            IoModifierKind.StdinBytes => {
                const pipe = try openPipeProtected();
                sub.stdin = IoValue.fromFd(pipe.read_fd, false);
                const inner_h = _.inner.?.start(&sub) catch |e| {
                    * = unsafe { c.close(pipe.read_fd) };
                    * = unsafe { c.close(pipe.write_fd) };
                    return e;
                };
                * = unsafe { c.close(pipe.read_fd) };

                const payload = if (b := _.bytes_val) try ctx.allocator.dupe(u8, b) else try ctx.allocator.dupe(u8, "");
                const task = StdinWriterTask { fd: pipe.write_fd, data: payload };
                const th = std.Thread.spawn(.{}, stdinWriterEntry, .{task}) catch {
                    stdinWriterEntry(task);
                    return try HandleNode.fromStdinBytes(ctx.allocator, inner_h, null, payload);
                };
                return try HandleNode.fromStdinBytes(ctx.allocator, inner_h, th, payload);
            },
            IoModifierKind.StdinPath => {
                const fd = try openFileRead(ctx.allocator, _.str_a.?);
                defer * = unsafe { c.close(fd) };
                sub.stdin = IoValue.fromFd(fd, false);
                return try _.inner.?.start(&sub);
            },
            IoModifierKind.StdinFd => {
                sub.stdin = IoValue.fromFd(_.fd_val, false);
                return try _.inner.?.start(&sub);
            },
            IoModifierKind.StdinNull => {
                sub.stdin = IoValue.nullStream();
                return try _.inner.?.start(&sub);
            },
            IoModifierKind.StdoutPath => {
                const fd = try openFileWrite(ctx.allocator, _.str_a.?);
                defer * = unsafe { c.close(fd) };
                sub.stdout = IoValue.fromFd(fd, false);
                return try _.inner.?.start(&sub);
            },
            IoModifierKind.StdoutFd => {
                sub.stdout = IoValue.fromFd(_.fd_val, false);
                return try _.inner.?.start(&sub);
            },
            IoModifierKind.StdoutNull => {
                sub.stdout = IoValue.nullStream();
                return try _.inner.?.start(&sub);
            },
            IoModifierKind.StdoutCapture => {
                sub.stdout = IoValue.capture();
                return try _.inner.?.start(&sub);
            },
            IoModifierKind.StdoutToStderr => {
                if (sub.stderr.kind == IoValueKind.Capture) {
                    const err_fd = try sub.capture_ctx.ensureStderrPipe();
                    sub.stderr = IoValue.fromFd(err_fd, false);
                }
                sub.stdout = sub.stderr;
                return try _.inner.?.start(&sub);
            },
            IoModifierKind.StderrPath => {
                const fd = try openFileWrite(ctx.allocator, _.str_a.?);
                defer * = unsafe { c.close(fd) };
                sub.stderr = IoValue.fromFd(fd, false);
                return try _.inner.?.start(&sub);
            },
            IoModifierKind.StderrFd => {
                sub.stderr = IoValue.fromFd(_.fd_val, false);
                return try _.inner.?.start(&sub);
            },
            IoModifierKind.StderrNull => {
                sub.stderr = IoValue.nullStream();
                return try _.inner.?.start(&sub);
            },
            IoModifierKind.StderrCapture => {
                sub.stderr = IoValue.capture();
                return try _.inner.?.start(&sub);
            },
            IoModifierKind.StderrToStdout => {
                if (sub.stdout.kind == IoValueKind.Capture) {
                    const out_fd = try sub.capture_ctx.ensureStdoutPipe();
                    sub.stdout = IoValue.fromFd(out_fd, false);
                }
                sub.stderr = sub.stdout;
                return try _.inner.?.start(&sub);
            },
            IoModifierKind.Dir => {
                sub.dir = _.str_a;
                return try _.inner.?.start(&sub);
            },
            IoModifierKind.Env => {
                try sub.env_overrides.set(_.str_a.?, _.str_b.?);
                return try _.inner.?.start(&sub);
            },
            IoModifierKind.EnvRemove => {
                try sub.addEnvRemoval(_.str_a.?);
                return try _.inner.?.start(&sub);
            },
            IoModifierKind.FullEnv => {
                if (fe := sub.full_env) {
                    let m = fe;
                    m.deinit();
                }
                sub.full_env = try _.full_env_val.?.clone(ctx.allocator);
                sub.env_overrides.clear();
                return try _.inner.?.start(&sub);
            },
            IoModifierKind.Unchecked => {
                sub.unchecked = true;
                const inner_h = try _.inner.?.start(&sub);
                return try HandleNode.fromUnchecked(ctx.allocator, inner_h);
            },
            IoModifierKind.BeforeSpawn => {
                sub.before_spawn = _.before_spawn;
                sub.before_spawn_ctx = _.before_spawn_ctx;
                return try _.inner.?.start(&sub);
            },
        }
    }
}

/// Composable command expression (`duct::Expression`).
/// Supports fluent pipelines, I/O redirections, env/dir overrides, `run()`, `read()`, `start()`, `reader()`.
pub struct Expression {
    pub allocator: std.mem.Allocator,
    pub root: *ExprNode,

    pub static fn init(allocator: std.mem.Allocator, root: *ExprNode): Expression {
        return Expression { allocator: allocator, root: root };
    }

    pub fn deinit(*_) {
        _.root.deinit();
    }

    pub fn clone(): !Expression {
        return Expression { allocator: _.allocator, root: try _.root.clone(_.allocator) };
    }

    /// Join this expression's stdout to `right`'s stdin (`duct::Expression::pipe`).
    pub fn pipe(right: Expression): !Expression {
        const l = try _.root.clone(_.allocator);
        errdefer l.deinit();
        const r = try right.root.clone(_.allocator);
        errdefer r.deinit();
        return Expression.init(_.allocator, try ExprNode.createPipe(_.allocator, l, r));
    }

    /// Feed an in-memory byte slice to the expression's stdin (`duct::Expression::stdin_bytes`).
    pub fn stdinBytes(bytes: []const u8): !Expression {
        const inn = try _.root.clone(_.allocator);
        errdefer inn.deinit();
        let node = try ExprNode.createIo(_.allocator, inn, IoModifierKind.StdinBytes);
        errdefer node.deinit();
        node.bytes_val = try _.allocator.dupe(u8, bytes);
        return Expression.init(_.allocator, node);
    }

    /// Redirect stdin from a file path (`duct::Expression::stdin_path`).
    pub fn stdinPath(path: []const u8): !Expression {
        const inn = try _.root.clone(_.allocator);
        errdefer inn.deinit();
        let node = try ExprNode.createIo(_.allocator, inn, IoModifierKind.StdinPath);
        errdefer node.deinit();
        node.str_a = try _.allocator.dupe(u8, path);
        return Expression.init(_.allocator, node);
    }

    /// Redirect stdin from an open file descriptor.
    pub fn stdinFd(fd: i32): !Expression {
        const inn = try _.root.clone(_.allocator);
        errdefer inn.deinit();
        let node = try ExprNode.createIo(_.allocator, inn, IoModifierKind.StdinFd);
        node.fd_val = fd;
        return Expression.init(_.allocator, node);
    }

    /// Redirect stdin from `/dev/null` (`duct::Expression::stdin_null`).
    pub fn stdinNull(): !Expression {
        const inn = try _.root.clone(_.allocator);
        errdefer inn.deinit();
        return Expression.init(_.allocator, try ExprNode.createIo(_.allocator, inn, IoModifierKind.StdinNull));
    }

    /// Redirect stdout to a file path (`duct::Expression::stdout_path`).
    pub fn stdoutPath(path: []const u8): !Expression {
        const inn = try _.root.clone(_.allocator);
        errdefer inn.deinit();
        let node = try ExprNode.createIo(_.allocator, inn, IoModifierKind.StdoutPath);
        errdefer node.deinit();
        node.str_a = try _.allocator.dupe(u8, path);
        return Expression.init(_.allocator, node);
    }

    /// Redirect stdout to an open file descriptor.
    pub fn stdoutFd(fd: i32): !Expression {
        const inn = try _.root.clone(_.allocator);
        errdefer inn.deinit();
        let node = try ExprNode.createIo(_.allocator, inn, IoModifierKind.StdoutFd);
        node.fd_val = fd;
        return Expression.init(_.allocator, node);
    }

    /// Redirect stdout to `/dev/null` (`duct::Expression::stdout_null`).
    pub fn stdoutNull(): !Expression {
        const inn = try _.root.clone(_.allocator);
        errdefer inn.deinit();
        return Expression.init(_.allocator, try ExprNode.createIo(_.allocator, inn, IoModifierKind.StdoutNull));
    }

    /// Capture stdout into `Output.stdout` (`duct::Expression::stdout_capture`).
    pub fn stdoutCapture(): !Expression {
        const inn = try _.root.clone(_.allocator);
        errdefer inn.deinit();
        return Expression.init(_.allocator, try ExprNode.createIo(_.allocator, inn, IoModifierKind.StdoutCapture));
    }

    /// Merge stdout into stderr (`duct::Expression::stdout_to_stderr`).
    pub fn stdoutToStderr(): !Expression {
        const inn = try _.root.clone(_.allocator);
        errdefer inn.deinit();
        return Expression.init(_.allocator, try ExprNode.createIo(_.allocator, inn, IoModifierKind.StdoutToStderr));
    }

    /// Redirect stderr to a file path (`duct::Expression::stderr_path`).
    pub fn stderrPath(path: []const u8): !Expression {
        const inn = try _.root.clone(_.allocator);
        errdefer inn.deinit();
        let node = try ExprNode.createIo(_.allocator, inn, IoModifierKind.StderrPath);
        errdefer node.deinit();
        node.str_a = try _.allocator.dupe(u8, path);
        return Expression.init(_.allocator, node);
    }

    /// Redirect stderr to an open file descriptor.
    pub fn stderrFd(fd: i32): !Expression {
        const inn = try _.root.clone(_.allocator);
        errdefer inn.deinit();
        let node = try ExprNode.createIo(_.allocator, inn, IoModifierKind.StderrFd);
        node.fd_val = fd;
        return Expression.init(_.allocator, node);
    }

    /// Redirect stderr to `/dev/null` (`duct::Expression::stderr_null`).
    pub fn stderrNull(): !Expression {
        const inn = try _.root.clone(_.allocator);
        errdefer inn.deinit();
        return Expression.init(_.allocator, try ExprNode.createIo(_.allocator, inn, IoModifierKind.StderrNull));
    }

    /// Capture stderr into `Output.stderr` (`duct::Expression::stderr_capture`).
    pub fn stderrCapture(): !Expression {
        const inn = try _.root.clone(_.allocator);
        errdefer inn.deinit();
        return Expression.init(_.allocator, try ExprNode.createIo(_.allocator, inn, IoModifierKind.StderrCapture));
    }

    /// Merge stderr into stdout (`duct::Expression::stderr_to_stdout`).
    pub fn stderrToStdout(): !Expression {
        const inn = try _.root.clone(_.allocator);
        errdefer inn.deinit();
        return Expression.init(_.allocator, try ExprNode.createIo(_.allocator, inn, IoModifierKind.StderrToStdout));
    }

    /// Set working directory (`duct::Expression::dir`).
    pub fn dir(path: []const u8): !Expression {
        const inn = try _.root.clone(_.allocator);
        errdefer inn.deinit();
        let node = try ExprNode.createIo(_.allocator, inn, IoModifierKind.Dir);
        errdefer node.deinit();
        node.str_a = try _.allocator.dupe(u8, path);
        return Expression.init(_.allocator, node);
    }

    /// Set a single environment variable (`duct::Expression::env`).
    pub fn env(key: []const u8, val: []const u8): !Expression {
        const inn = try _.root.clone(_.allocator);
        errdefer inn.deinit();
        let node = try ExprNode.createIo(_.allocator, inn, IoModifierKind.Env);
        errdefer node.deinit();
        node.str_a = try _.allocator.dupe(u8, key);
        node.str_b = try _.allocator.dupe(u8, val);
        return Expression.init(_.allocator, node);
    }

    /// Remove a single environment variable (`duct::Expression::env_remove`).
    pub fn envRemove(key: []const u8): !Expression {
        const inn = try _.root.clone(_.allocator);
        errdefer inn.deinit();
        let node = try ExprNode.createIo(_.allocator, inn, IoModifierKind.EnvRemove);
        errdefer node.deinit();
        node.str_a = try _.allocator.dupe(u8, key);
        return Expression.init(_.allocator, node);
    }

    /// Replace the entire child environment (`duct::Expression::full_env`).
    pub fn fullEnv(map: *const EnvMap): !Expression {
        const inn = try _.root.clone(_.allocator);
        errdefer inn.deinit();
        let node = try ExprNode.createIo(_.allocator, inn, IoModifierKind.FullEnv);
        errdefer node.deinit();
        node.full_env_val = try map.clone(_.allocator);
        return Expression.init(_.allocator, node);
    }

    /// Prevent non-zero exit status from returning an error (`duct::Expression::unchecked`).
    pub fn unchecked(): !Expression {
        const inn = try _.root.clone(_.allocator);
        errdefer inn.deinit();
        return Expression.init(_.allocator, try ExprNode.createIo(_.allocator, inn, IoModifierKind.Unchecked));
    }

    /// Register a `before_spawn` callback hook (`duct::Expression::before_spawn`).
    pub fn beforeSpawn(hook: BeforeSpawnFn, ctx: (*anyopaque)?): !Expression {
        const inn = try _.root.clone(_.allocator);
        errdefer inn.deinit();
        let node = try ExprNode.createIo(_.allocator, inn, IoModifierKind.BeforeSpawn);
        node.before_spawn = hook;
        node.before_spawn_ctx = ctx;
        return Expression.init(_.allocator, node);
    }

    /// Start the expression asynchronously and return a `Handle` (`duct::Expression::start`).
    pub fn start(): !Handle {
        let cap = OutputCaptureContext.init();
        let ctx = IoContext.init(_.allocator, &cap);
        defer ctx.deinit();
        const node = _.root.start(&ctx) catch |e| {
            cap.closeAll();
            return e;
        };
        cap.closeWriteEnds();
        return Handle.init(_.allocator, node, cap.stdout_read_fd, cap.stderr_read_fd);
    }

    /// Execute the expression to completion and return `Output` (`duct::Expression::run`).
    pub fn run(): !Output {
        let h = try _.start();
        defer h.deinit();
        return try h.wait();
    }

    /// Execute the expression, capture stdout, trim trailing `\r\n` / `\n`, and return UTF-8 string (`duct::Expression::read`).
    pub fn read(): ![]u8 {
        let cap_expr = try _.stdoutCapture();
        defer cap_expr.deinit();
        let out = try cap_expr.run();
        defer out.deinit();
        let slice: []const u8 = out.stdout;
        while (slice.len > 0 and (slice[slice.len - 1] == '\n' or slice[slice.len - 1] == '\r')) {
            slice = slice[0 .. slice.len - 1];
        }
        return try _.allocator.dupe(u8, slice);
    }

    /// Start the expression with a streaming `ReaderHandle` attached to its stdout (`duct::Expression::reader`).
    pub fn reader(): !ReaderHandle {
        const pp = try openPipeProtected();
        let cap = OutputCaptureContext.init();
        let ctx = IoContext.init(_.allocator, &cap);
        defer ctx.deinit();
        ctx.stdout = IoValue.fromFd(pp.write_fd, false);
        const node = _.root.start(&ctx) catch |e| {
            * = unsafe { c.close(pp.read_fd) };
            * = unsafe { c.close(pp.write_fd) };
            cap.closeAll();
            return e;
        };
        * = unsafe { c.close(pp.write_fd) };
        cap.closeWriteEnds();
        const h = Handle.init(_.allocator, node, cap.stdout_read_fd, cap.stderr_read_fd);
        return ReaderHandle.init(h, pp.read_fd);
    }
}

/// Construct a command `Expression` (`duct::cmd(program, args)`).
pub fn cmd(allocator: std.mem.Allocator, program: []const u8, args: []const []const u8): !Expression {
    const node = try ExprNode.createCmd(allocator, program, args);
    return Expression.init(allocator, node);
}
