// Helper actions, NextAction, Outcome, Cascade orchestration, and protocol result conversion.
const std = @import("std");
const builtin = @import("builtin");
import { Capability, Context, ContextOptions, Credentials } from "./protocol.cp";
import { Program, ProgramKind } from "./program.cp";

/// The action to perform by a credential helper.
pub union(enum) Action {
    get: Context,
    store: []u8,
    erase: []u8,

    pub static fn getForUrl(allocator: std.mem.Allocator, url_str: []const u8): Action! {
        return Action { .get = try Context.fromUrl(allocator, url_str, ContextOptions.default()) };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        switch (_.*) {
            .get => |*ctx| ctx.deinit(allocator),
            .store => |buf| unsafe { allocator.free(buf) },
            .erase => |buf| unsafe { allocator.free(buf) },
        }
    }

    pub fn payload(): ([]const u8)? {
        return switch (_.*) {
            .get => null,
            .store => |buf| buf,
            .erase => |buf| buf,
        };
    }

    pub fn context(): (*const Context)? {
        return switch (_.*) {
            .get => |*ctx| ctx,
            .store, .erase => null,
        };
    }

    pub fn contextMut(*_): (*Context)? {
        return switch (_.*) {
            .get => |*ctx| ctx,
            .store, .erase => null,
        };
    }

    pub fn expectsOutput(): bool {
        return switch (_.*) {
            .get => true,
            .store, .erase => false,
        };
    }

    pub fn asArg(is_external: bool): []const u8 {
        return switch (_.*) {
            .get => if (is_external) "get" else "fill",
            .store => if (is_external) "store" else "approve",
            .erase => if (is_external) "erase" else "reject",
        };
    }
}

/// Handle to approve (`store`) or reject (`erase`) credentials from a prior `get` action.
pub struct NextAction {
    pub previous_output: []u8,
    pub options: ContextOptions,

    pub static fn fromContext(allocator: std.mem.Allocator, ctx: Context): NextAction! {
        const bytes = try ctx.toBytes(allocator);
        return NextAction {
            previous_output: bytes,
            options: ctx.options,
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        unsafe { allocator.free(_.previous_output); }
    }

    pub fn clone(allocator: std.mem.Allocator): NextAction! {
        return NextAction {
            previous_output: try unsafe { allocator.dupe(u8, _.previous_output) },
            options: _.options,
        };
    }

    pub fn toContext(allocator: std.mem.Allocator): Context! {
        return Context.fromBytes(allocator, _.previous_output, _.options);
    }

    pub fn store(allocator: std.mem.Allocator): Action! {
        return Action { .store = try unsafe { allocator.dupe(u8, _.previous_output) } };
    }

    pub fn erase(allocator: std.mem.Allocator): Action! {
        return Action { .erase = try unsafe { allocator.dupe(u8, _.previous_output) } };
    }
}

/// Raw outcome returned from a helper invocation before credential completeness check.
pub struct HelperOutcome {
    pub username: ([]u8)?,
    pub password: ([]u8)?,
    pub authtype: ([]u8)?,
    pub credential: ([]u8)?,
    pub oauth_refresh_token: ([]u8)?,
    pub quit: bool,
    pub next: NextAction,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        if (s := _.username) unsafe { allocator.free(s); }
        if (s := _.password) unsafe { allocator.free(s); }
        if (s := _.authtype) unsafe { allocator.free(s); }
        if (s := _.credential) unsafe { allocator.free(s); }
        if (s := _.oauth_refresh_token) unsafe { allocator.free(s); }
        _.next.deinit(allocator);
    }

    /// Consume either `(authtype, credential)` (preferred) or `(username, password)`.
    pub fn consumeCredentials(*_): Credentials? {
        if (_.authtype != null and _.credential != null) {
            const at = _.authtype.?;
            const cr = _.credential.?;
            const rt = _.oauth_refresh_token;
            _.authtype = null;
            _.credential = null;
            _.oauth_refresh_token = null;
            return Credentials {
                .encoded = .{
                    .authtype = at,
                    .credential = cr,
                    .oauth_refresh_token = rt,
                },
            };
        }
        if (_.username != null and _.password != null) {
            const u = _.username.?;
            const p = _.password.?;
            const rt = _.oauth_refresh_token;
            _.username = null;
            _.password = null;
            _.oauth_refresh_token = null;
            return Credentials {
                .username_password = .{
                    .username = u,
                    .password = p,
                    .oauth_refresh_token = rt,
                },
            };
        }
        return null;
    }
}

/// Top-level protocol outcome containing complete credentials and a `NextAction`.
pub struct Outcome {
    pub credentials: Credentials,
    pub next: NextAction,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.credentials.deinit(allocator);
        _.next.deinit(allocator);
    }
}

/// Convert a helper outcome and action into a validated protocol `Outcome`.
pub fn helperOutcomeToResult(allocator: std.mem.Allocator, outcome_opt: *(HelperOutcome?), action: Action): (Outcome?)! {
    switch (action) {
        .get => {
            if (outcome_opt.* == null) return error.CredentialsMissing;
            let outcome = &outcome_opt.*.?;
            if (creds := outcome.consumeCredentials()) {
                const next = try outcome.next.clone(allocator);
                outcome.deinit(allocator);
                outcome_opt.* = null;
                return Outcome {
                    credentials: creds,
                    next: next,
                };
            }
            const was_quit = outcome.quit;
            outcome.deinit(allocator);
            outcome_opt.* = null;
            if (was_quit) return error.Cancelled;
            return error.CredentialsMissing;
        },
        .store, .erase => {
            if (outcome_opt.* != null) {
                let outcome = &outcome_opt.*.?;
                outcome.deinit(allocator);
                outcome_opt.* = null;
            }
            return null;
        },
    }
}

/// Prompt mode for fallback interactive credential prompting.
pub enum PromptMode {
    disable,
    visible,
    hidden,
}

/// Options controlling fallback interactive prompting in `Cascade`.
pub struct PromptOptions {
    pub mode: PromptMode,

    pub static fn disabled(): PromptOptions {
        return PromptOptions { mode: .disable };
    }
}

/// Callback type for invoking a single credential helper program with wire stdin bytes.
/// Returns `null` when the helper produces no output (e.g. store/erase or empty get),
/// or an owned slice of wire stdout bytes.
pub type HelperInvokerFn = *const fn (
    allocator: std.mem.Allocator,
    program: Program,
    action_arg: []const u8,
    stdin_bytes: []const u8,
) anyerror!(([]u8)?);

/// A cascade of credential helper programs executed in order.
pub struct Cascade {
    pub programs: std.ArrayList(Program),
    pub stderr: bool,
    pub use_http_path: bool,
    pub context_options: ContextOptions,
    pub query_user_only: bool,

    pub static fn default(): Cascade {
        return Cascade {
            programs: std.ArrayList(Program).empty,
            stderr: true,
            use_http_path: false,
            context_options: ContextOptions.default(),
            query_user_only: false,
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        for (i of 0.._.programs.items.len) {
            _.programs.items[i].deinit(allocator);
        }
        _.programs.deinit(allocator);
    }

    /// Returns the default platform credential helper name, if any.
    pub static fn platformBuiltin(allocator: std.mem.Allocator): ([]Program)! {
        const name_opt: ([]const u8)? = if (builtin.os.tag == .macos)
            "osxkeychain"
        else if (builtin.os.tag == .linux)
            "libsecret"
        else if (builtin.os.tag == .windows)
            "manager-core"
        else
            null;

        if (name := name_opt) {
            let out = try unsafe { allocator.alloc(Program, 1) };
            out[0] = Program.fromKind(ProgramKind {
                .external_name = try unsafe { allocator.dupe(u8, name) },
            });
            return out;
        }
        return try unsafe { allocator.alloc(Program, 0) };
    }

    pub fn addProgram(*_, allocator: std.mem.Allocator, program: Program)! {
        try _.programs.append(allocator, program);
    }

    pub fn setUseHttpPath(*_, toggle: bool) {
        _.use_http_path = toggle;
    }

    pub fn setQueryUserOnly(*_, toggle: bool) {
        _.query_user_only = toggle;
    }

    /// Runs the cascade over `action` using the supplied `invoker` backend and `now_utc_seconds`
    /// for OAuth token expiry checking.
    pub fn invokeWithHandler(
        *_,
        allocator: std.mem.Allocator,
        action: *Action,
        now_utc_seconds: i64,
        invoker: HelperInvokerFn,
    ): (Outcome?)! {
        if (ctx := action.contextMut()) {
            ctx.options = _.context_options;
            if (_.query_user_only) {
                ctx.disableAuthtype(allocator);
            }
            // Validate context even if no helpers are configured.
            let sink = std.ArrayList(u8).empty;
            defer sink.deinit(allocator);
            try ctx.writeTo(allocator, &sink);

            try ctx.destructureUrlInPlace(allocator, _.use_http_path);
            if (_.query_user_only and ctx.password == null) {
                try ctx.setPassword(allocator, "");
            }
            // Take url after destructuring (helpers receive structured fields).
            if (u := ctx.url) {
                unsafe { allocator.free(u); }
                ctx.url = null;
            }
        }

        for (i of 0.._.programs.items.len) {
            let prog = &_.programs.items[i];
            prog.stderr = _.stderr;
            const action_arg = action.asArg(prog.kind.isExternal());

            let stdin_buf: []u8 = undefined;
            if (ctx := action.context()) {
                stdin_buf = try ctx.toBytes(allocator);
            } else if (pl := action.payload()) {
                stdin_buf = try unsafe { allocator.dupe(u8, pl) };
            } else {
                stdin_buf = try unsafe { allocator.alloc(u8, 0) };
            }
            defer { unsafe { allocator.free(stdin_buf); } }

            const stdout_opt = invoker(allocator, prog.*, action_arg, stdin_buf) catch |e| {
                if (e == error.HelperFailed) continue;
                if (action.context() != null) return e;
                continue;
            };

            if (stdout := stdout_opt) {
                defer { unsafe { allocator.free(stdout); } }
                let parsed = try Context.fromBytes(allocator, stdout, _.context_options);
                defer parsed.deinit(allocator);

                if (dst := action.contextMut()) {
                    try mergeHelperContext(allocator, dst, &parsed, _.use_http_path, now_utc_seconds);
                    if (dst.hasCompleteCredentials()) break;
                    if (q := parsed.quit) {
                        if (q) {
                            dst.quit = true;
                            break;
                        }
                    }
                }
            }
        }

        if (ctx := action.contextMut()) {
            if (ctx.hasCompleteCredentials()) {
                ctx.clearWwwAuthenticate(allocator);
            }
            let h_outcome = HelperOutcome {
                username: if (v := ctx.username) try unsafe { allocator.dupe(u8, v) } else null,
                password: if (v := ctx.password) try unsafe { allocator.dupe(u8, v) } else null,
                authtype: if (ctx.supportsAuthtype()) (if (v := ctx.authtype) try unsafe { allocator.dupe(u8, v) } else null) else null,
                credential: if (ctx.supportsAuthtype()) (if (v := ctx.credential) try unsafe { allocator.dupe(u8, v) } else null) else null,
                oauth_refresh_token: if (v := ctx.oauth_refresh_token) try unsafe { allocator.dupe(u8, v) } else null,
                quit: ctx.quit orelse false,
                next: try NextAction.fromContext(allocator, ctx.*),
            };
            let h_opt: HelperOutcome? = h_outcome;
            return helperOutcomeToResult(allocator, &h_opt, action.*);
        }
        let empty_opt: HelperOutcome? = null;
        return helperOutcomeToResult(allocator, &empty_opt, action.*);
    }
}

fn mergeHelperContext(
    allocator: std.mem.Allocator,
    dst: *Context,
    src: *Context,
    use_http_path: bool,
    now_utc_seconds: i64,
)! {
    if (dst.supportsAuthtype()) {
        if (v := src.authtype) try dst.setAuthtype(allocator, v);
        if (v := src.credential) try dst.setCredential(allocator, v);
        if (v := src.ephemeral) dst.ephemeral = v;
    }
    if (v := src.path) try dst.setPath(allocator, v);
    if (v := src.password_expiry_utc) dst.password_expiry_utc = v;
    if (v := src.protocol) try dst.setProtocol(allocator, v);
    if (v := src.host) try dst.setHost(allocator, v);
    if (v := src.username) try dst.setUsername(allocator, v);
    if (v := src.password) try dst.setPassword(allocator, v);
    if (v := src.oauth_refresh_token) try dst.setOauthRefreshToken(allocator, v);

    if (u := src.url) {
        if (old := dst.url) unsafe { allocator.free(old); }
        dst.url = try unsafe { allocator.dupe(u8, u) };
        try dst.destructureUrlInPlace(allocator, use_http_path);
        if (taken := dst.url) {
            unsafe { allocator.free(taken); }
            dst.url = null;
        }
    }

    if (expiry := dst.password_expiry_utc) {
        if (expiry < now_utc_seconds) {
            dst.password_expiry_utc = null;
            dst.clearSecrets(allocator);
            if (at := dst.authtype) {
                unsafe { allocator.free(at); }
                dst.authtype = null;
            }
            dst.ephemeral = null;
        }
    }
}
