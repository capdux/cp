// Tests for gix-credentials (crates.io/gix-credentials@0.43.0)
const std = @import("std");
import { test, expect, expectEqual } from "cap:test";
import {
    Capability,
    Context,
    ContextOptions,
    Credentials,
    Program,
    ProgramKind,
    MainAction,
    Action,
    NextAction,
    Cascade,
    quoteSingle,
    parseGitBool,
    runHelperMain,
} from "gix-credentials";

fn mockCredentialInvoker(
    allocator: std.mem.Allocator,
    program: Program,
    action_arg: []const u8,
    stdin_bytes: []const u8,
): (([]u8)?)! {
    * = stdin_bytes;
    if (!std.mem.eql(u8, action_arg, "get")) return null;
    switch (program.kind) {
        .external_name => |name| {
            if (std.mem.eql(u8, name, "first-partial")) {
                return try allocator.dupe(u8, "username=alice\n");
            }
            if (std.mem.eql(u8, name, "second-secret")) {
                return try allocator.dupe(u8, "password=s3cr3t\n");
            }
            if (std.mem.eql(u8, name, "quitter")) {
                return try allocator.dupe(u8, "quit=true\n");
            }
            if (std.mem.eql(u8, name, "bearer-helper")) {
                return try allocator.dupe(u8, "capability[]=authtype\nauthtype=Bearer\ncredential=tok_123\nephemeral=1\n");
            }
        },
        else => {},
    }
    return null;
}

fn sampleMainHandler(allocator: std.mem.Allocator, act: MainAction, ctx: *Context): bool! {
    if (act == .get) {
        try ctx.setUsername(allocator, "bot");
        try ctx.setPassword(allocator, "pw");
        return true;
    }
    return false;
}

test("gix-credentials: Context wire serialization, deserialization & protect_protocol", () => {
    const alloc = std.testing.allocator;
    let ctx = Context.default();
    defer ctx.deinit(alloc);

    try ctx.enableAuthtype(alloc);
    try ctx.setProtocol(alloc, "https");
    try ctx.setHost(alloc, "github.com");
    try ctx.setUsername(alloc, "octocat");
    try ctx.setPassword(alloc, "ghp_secret");
    try ctx.setAuthtype(alloc, "Bearer");
    try ctx.setCredential(alloc, "tok_xyz");
    ctx.ephemeral = true;
    ctx.password_expiry_utc = 1900000000;

    const wire = try ctx.toBytes(alloc);
    defer alloc.free(wire);

    let decoded = try Context.fromBytes(alloc, wire, ContextOptions.default());
    defer decoded.deinit(alloc);

    expect(decoded.supportsAuthtype()).toBe(true);
    expect(decoded.hasCompleteCredentials()).toBe(true);
    expect(std.mem.eql(u8, decoded.protocol.?, "https")).toBe(true);
    expect(std.mem.eql(u8, decoded.host.?, "github.com")).toBe(true);
    expect(std.mem.eql(u8, decoded.username.?, "octocat")).toBe(true);
    expect(std.mem.eql(u8, decoded.password.?, "ghp_secret")).toBe(true);
    expect(std.mem.eql(u8, decoded.authtype.?, "Bearer")).toBe(true);
    expect(std.mem.eql(u8, decoded.credential.?, "tok_xyz")).toBe(true);
    expectEqual(decoded.ephemeral.?, true);
    expectEqual(decoded.password_expiry_utc.?, @as(i64, 1900000000));

    // CR injection must be rejected when protect_protocol is true
    const bad = Context.fromBytes(alloc, "host=example.com\r\n", ContextOptions.default());
    expect(bad == error.InvalidProtocolValue).toBe(true);

    // Redaction replaces secrets
    let red = try decoded.redacted(alloc);
    defer red.deinit(alloc);
    expect(std.mem.eql(u8, red.password.?, "<redacted>")).toBe(true);
    expect(std.mem.eql(u8, red.credential.?, "<redacted>")).toBe(true);
});

test("gix-credentials: URL destructuring, toUrl, toPrompt, and Program parsing", () => {
    const alloc = std.testing.allocator;
    let ctx = try Context.fromUrl(alloc, "https://alice:pw@example.com:8443/org/repo.git", ContextOptions.default());
    defer ctx.deinit(alloc);

    try ctx.destructureUrlInPlace(alloc, false);
    expect(std.mem.eql(u8, ctx.protocol.?, "https")).toBe(true);
    expect(std.mem.eql(u8, ctx.host.?, "example.com:8443")).toBe(true);
    expect(std.mem.eql(u8, ctx.username.?, "alice")).toBe(true);
    expect(std.mem.eql(u8, ctx.password.?, "pw")).toBe(true);
    expect(ctx.path == null).toBe(true);

    const url_out = (try ctx.toUrl(alloc)).?;
    defer alloc.free(url_out);
    expect(std.mem.eql(u8, url_out, "https://alice@example.com:8443")).toBe(true);

    const prompt = try ctx.toPrompt(alloc, "Password");
    defer alloc.free(prompt);
    expect(std.mem.eql(u8, prompt, "Password for https://alice@example.com:8443: ")).toBe(true);

    let p_shell = try Program.fromCustomDefinition(alloc, "!f() { echo username=x; }; f");
    defer p_shell.deinit(alloc);
    expect(p_shell.kind.isExternal()).toBe(true);

    let p_abs = try Program.fromCustomDefinition(alloc, "/usr/local/bin/my-helper --flag");
    defer p_abs.deinit(alloc);
    const cmd_str = try p_abs.formatCommandLine(alloc, "git", "get");
    defer alloc.free(cmd_str);
    expect(std.mem.eql(u8, cmd_str, "/usr/local/bin/my-helper --flag get")).toBe(true);

    const q = try quoteSingle(alloc, "a'b");
    defer alloc.free(q);
    expect(std.mem.eql(u8, q, "'a'\\''b'")).toBe(true);
    expectEqual(parseGitBool("yes").?, true);
    expectEqual(parseGitBool("off").?, false);
});

test("gix-credentials: Cascade multi-helper merge, quit handling, NextAction & runHelperMain", () => {
    const alloc = std.testing.allocator;
    let cascade = Cascade.default();
    defer cascade.deinit(alloc);

    try cascade.addProgram(alloc, try Program.fromCustomDefinition(alloc, "first-partial"));
    try cascade.addProgram(alloc, try Program.fromCustomDefinition(alloc, "second-secret"));

    let action = try Action.getForUrl(alloc, "https://example.com/repo.git");
    defer action.deinit(alloc);

    let outcome_opt = try cascade.invokeWithHandler(alloc, &action, 1700000000, mockCredentialInvoker);
    expect(outcome_opt != null).toBe(true);
    let outcome = outcome_opt.?;
    defer outcome.deinit(alloc);

    switch (outcome.credentials) {
        .username_password => |up| {
            expect(std.mem.eql(u8, up.username, "alice")).toBe(true);
            expect(std.mem.eql(u8, up.password, "s3cr3t")).toBe(true);
        },
        .encoded => expect(false).toBe(true),
    }

    let store_action = try outcome.next.store(alloc);
    defer store_action.deinit(alloc);
    expect(std.mem.eql(u8, store_action.asArg(true), "store")).toBe(true);
    expect(std.mem.eql(u8, store_action.asArg(false), "approve")).toBe(true);

    // Custom helper main dispatch
    let main_res = try runHelperMain(alloc, "get", "protocol=https\nhost=example.com\n\n", ContextOptions.default(), sampleMainHandler);
    defer main_res.deinit(alloc);
    expectEqual(main_res.action, MainAction.get);
    expect(main_res.output != null).toBe(true);
    expect(std.mem.indexOf(u8, main_res.output.?, "username=bot\n") != null).toBe(true);
});
