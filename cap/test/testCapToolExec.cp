// End-to-end test suite for @cap/tool-exec
// Covers guarded tool registration, @cap/json-schema argument validation & LLM repair hints,
// @cap/sandbox-policy workspace path & shell command guard, UTF-8-safe middle-out output capping,
// ToolCallTrace telemetry, and zero-leak DebugAllocator RAII (~init / deinit).

const std = @import("std");
import { test, expect, expect_eq } from "cap:test";

import {
    ApprovalMode,
    SandboxMode,
} from "@cap/sandbox-policy";

import {
    DEFAULT_MAX_OUTPUT_BYTES,
    ToolExecError,
    ToolExecKind,
    ToolExecStatus,
    ToolHandlerResult,
    ToolExecSpec,
    ToolExecDispatcher,
    toolExecKindToString,
    toolExecStatusToString,
    truncateUtf8MiddleOut,
} from "@cap/tool-exec";

// ============================================================================
// Test Handlers
// ============================================================================

fn readFileHandler(ctx: usize, args_json: []const u8, alloc: std.mem.Allocator): ToolHandlerResult {
    const out = std.fmt.allocPrint(alloc, "ctx={d};read_ok:{s}", .{ctx, args_json}) catch {
        return ToolHandlerResult.errEmpty();
    };
    return ToolHandlerResult.okOwned(out);
}

fn writeFileHandler(ctx: usize, args_json: []const u8, alloc: std.mem.Allocator): ToolHandlerResult {
    const _unused = ctx;
    const out = std.fmt.allocPrint(alloc, "wrote:{s}", .{args_json}) catch {
        return ToolHandlerResult.errEmpty();
    };
    return ToolHandlerResult.okOwned(out);
}

fn shellHandler(ctx: usize, args_json: []const u8, alloc: std.mem.Allocator): ToolHandlerResult {
    const _unused = ctx;
    const out = std.fmt.allocPrint(alloc, "ran:{s}", .{args_json}) catch {
        return ToolHandlerResult.errEmpty();
    };
    return ToolHandlerResult.okOwned(out);
}

fn failingHandler(ctx: usize, args_json: []const u8, alloc: std.mem.Allocator): ToolHandlerResult {
    const _unused1 = ctx;
    const _unused2 = args_json;
    return ToolHandlerResult.errCopy(alloc, "backend I/O timeout") catch {
        return ToolHandlerResult.errEmpty();
    };
}

fn bigUtf8Handler(ctx: usize, args_json: []const u8, alloc: std.mem.Allocator): ToolHandlerResult {
    const _unused1 = ctx;
    const _unused2 = args_json;
    // Construct a payload with ASCII + 3-byte CJK + 4-byte emoji repeating across boundaries
    let buf: std.ArrayListUnmanaged(u8) = .empty;
    errdefer buf.deinit(alloc);
    let i: usize = 0;
    while (i < 16) {
        buf.appendSlice(alloc, "HEAD_中文字段🚀_") catch {
            buf.deinit(alloc);
            return ToolHandlerResult.errEmpty();
        };
        i += 1;
    }
    const owned = buf.toOwnedSlice(alloc) catch {
        buf.deinit(alloc);
        return ToolHandlerResult.errEmpty();
    };
    return ToolHandlerResult.okOwned(owned);
}

const READ_FILE_SCHEMA: []const u8 =
    "{\"type\":\"object\",\"properties\":{\"path\":{\"type\":\"string\",\"minLength\":1},\"limit\":{\"type\":\"integer\",\"minimum\":1,\"maximum\":1000}},\"required\":[\"path\"],\"additionalProperties\":false}";

const SHELL_SCHEMA: []const u8 =
    "{\"type\":\"object\",\"properties\":{\"cmd\":{\"type\":\"string\",\"minLength\":1}},\"required\":[\"cmd\"]}";

// ============================================================================
// Tests
// ============================================================================

test("1. @cap/tool-exec — Happy-path validated execution, ToolCallTrace recording, ToolNotFound & HandlerError", () => {
    const alloc = std.heap.page_allocator;
    expect_eq(DEFAULT_MAX_OUTPUT_BYTES, 16384 as usize);
    expect(std.mem.eql(u8, toolExecKindToString(ToolExecKind.ReadOnly), "read-only")).toBe(true);
    expect(std.mem.eql(u8, toolExecStatusToString(ToolExecStatus.Succeeded), "succeeded")).toBe(true);

    let disp = ToolExecDispatcher.init(
        alloc,
        "/data/ws/app",
        SandboxMode.WorkspaceWrite,
        ApprovalMode.OnRequest,
    )?;
    defer disp.deinit();

    disp.registerTool(ToolExecSpec {
        name: "read_file",
        description: "Reads a workspace file",
        input_schema_json: READ_FILE_SCHEMA,
        kind: ToolExecKind.ReadOnly,
        max_output_bytes: DEFAULT_MAX_OUTPUT_BYTES,
        handler: readFileHandler,
        ctx: 77,
    })?;

    disp.registerTool(ToolExecSpec {
        name: "flaky_tool",
        description: "Simulates handler failure",
        input_schema_json: "{\"type\":\"object\"}",
        kind: ToolExecKind.ReadOnly,
        handler: failingHandler,
        ctx: 0,
    })?;

    expect_eq(disp.toolCount(), 2 as usize);
    expect(disp.hasTool("read_file")).toBe(true);
    expect(disp.hasTool("missing")).toBe(false);

    // 1a. Valid dispatch within workspace
    let ok = disp.dispatch(
        alloc,
        "read_file",
        "{\"path\":\"src/main.cp\",\"limit\":50}",
        "src/main.cp",
        null,
        1700000001000,
    )?;
    defer ok.deinit();

    expect(ok.isOk()).toBe(true);
    expect(ok.status == ToolExecStatus.Succeeded).toBe(true);
    expect(ok.truncated).toBe(false);
    expect(std.mem.indexOf(u8, ok.output, "ctx=77;read_ok:") != null).toBe(true);
    expect_eq(ok.raw_output_bytes, ok.output.len);

    // 1b. Unknown tool -> ToolNotFound
    let missing = disp.dispatch(alloc, "no_such_tool", "{}", null, null, 1700000002000)?;
    defer missing.deinit();
    expect(missing.isOk()).toBe(false);
    expect(missing.status == ToolExecStatus.ToolNotFound).toBe(true);
    expect(std.mem.indexOf(u8, missing.error_message, "no_such_tool") != null).toBe(true);

    // 1c. Handler returns error -> HandlerError
    let failed = disp.dispatch(alloc, "flaky_tool", "{}", null, null, 1700000003000)?;
    defer failed.deinit();
    expect(failed.status == ToolExecStatus.HandlerError).toBe(true);
    expect(std.mem.eql(u8, failed.error_message, "backend I/O timeout")).toBe(true);

    // Verify ToolCallTrace telemetry
    expect_eq(disp.traceCount(), 3 as usize);
    const traces = disp.traceItems();
    expect(std.mem.eql(u8, traces[0].tool_name, "read_file")).toBe(true);
    expect(traces[0].status == ToolExecStatus.Succeeded).toBe(true);
    expect_eq(traces[0].timestamp_ms, 1700000001000 as i64);
    expect_eq(traces[0].raw_output_bytes, ok.output.len);
    expect(traces[0].truncated).toBe(false);

    expect(std.mem.eql(u8, traces[1].tool_name, "no_such_tool")).toBe(true);
    expect(traces[1].status == ToolExecStatus.ToolNotFound).toBe(true);

    expect(std.mem.eql(u8, traces[2].tool_name, "flaky_tool")).toBe(true);
    expect(traces[2].status == ToolExecStatus.HandlerError).toBe(true);
});

test("2. @cap/tool-exec — @cap/json-schema argument rejection returns SchemaInvalid with LLM repair hints", () => {
    const alloc = std.heap.page_allocator;
    let disp = ToolExecDispatcher.init(
        alloc,
        "/data/ws/app",
        SandboxMode.WorkspaceWrite,
        ApprovalMode.OnRequest,
    )?;
    defer disp.deinit();

    disp.registerTool(ToolExecSpec {
        name: "read_file",
        description: "Reads a workspace file",
        input_schema_json: READ_FILE_SCHEMA,
        kind: ToolExecKind.ReadOnly,
        handler: readFileHandler,
        ctx: 1,
    })?;

    // Missing required `path`, wrong type for `limit`, unknown extra property `foo`
    let bad = disp.dispatch(
        alloc,
        "read_file",
        "{\"limit\":\"not-an-int\",\"foo\":true}",
        null,
        null,
        1700000010000,
    )?;
    defer bad.deinit();

    expect(bad.isOk()).toBe(false);
    expect(bad.status == ToolExecStatus.SchemaInvalid).toBe(true);
    expect(bad.error_message.len > 0).toBe(true);
    // Compact LLM repair hints should reference the offending field/keyword
    expect(std.mem.indexOf(u8, bad.error_message, "path") != null).toBe(true);
    expect(std.mem.indexOf(u8, bad.error_message, "limit") != null).toBe(true);

    // Malformed JSON should also cleanly return SchemaInvalid
    let malformed = disp.dispatch(alloc, "read_file", "{not valid json", null, null, 1700000011000)?;
    defer malformed.deinit();
    expect(malformed.status == ToolExecStatus.SchemaInvalid).toBe(true);
    expect(std.mem.indexOf(u8, malformed.error_message, "Invalid JSON") != null).toBe(true);

    expect_eq(disp.traceCount(), 2 as usize);
    expect(disp.traceItems()[0].status == ToolExecStatus.SchemaInvalid).toBe(true);
    expect(disp.traceItems()[1].status == ToolExecStatus.SchemaInvalid).toBe(true);
});

test("3. @cap/tool-exec — @cap/sandbox-policy path-traversal denial & mutating command ApprovalRequired", () => {
    const alloc = std.heap.page_allocator;
    let disp = ToolExecDispatcher.init(
        alloc,
        "/data/ws/app",
        SandboxMode.WorkspaceWrite,
        ApprovalMode.OnRequest,
    )?;
    defer disp.deinit();

    disp.registerTool(ToolExecSpec {
        name: "write_file",
        description: "Writes a workspace file",
        input_schema_json: READ_FILE_SCHEMA,
        kind: ToolExecKind.WorkspaceWrite,
        handler: writeFileHandler,
        ctx: 0,
    })?;

    disp.registerTool(ToolExecSpec {
        name: "run_shell",
        description: "Executes a shell command",
        input_schema_json: SHELL_SCHEMA,
        kind: ToolExecKind.ShellCommand,
        handler: shellHandler,
        ctx: 0,
    })?;

    // 3a. Path-traversal escape outside workspace -> DeniedByPolicy
    let escape = disp.dispatch(
        alloc,
        "write_file",
        "{\"path\":\"../../etc/passwd\"}",
        "../../etc/passwd",
        null,
        1700000020000,
    )?;
    defer escape.deinit();
    expect(escape.status == ToolExecStatus.DeniedByPolicy).toBe(true);
    expect(escape.error_message.len > 0).toBe(true);

    // 3b. Protected path (.env) inside workspace -> DeniedByPolicy
    let env_write = disp.dispatch(
        alloc,
        "write_file",
        "{\"path\":\".env\"}",
        ".env",
        null,
        1700000021000,
    )?;
    defer env_write.deinit();
    expect(env_write.status == ToolExecStatus.DeniedByPolicy).toBe(true);

    // 3c. Mutating command under ApprovalMode.Untrusted -> ApprovalRequired
    disp.policyMut().setApprovalMode(ApprovalMode.Untrusted);
    let mut_cmd = disp.dispatch(
        alloc,
        "run_shell",
        "{\"cmd\":\"git commit -m test\"}",
        null,
        "git commit -m test",
        1700000022000,
    )?;
    defer mut_cmd.deinit();
    expect(mut_cmd.status == ToolExecStatus.ApprovalRequired).toBe(true);
    expect(mut_cmd.error_message.len > 0).toBe(true);

    // 3d. Read-only safe command -> Succeeded
    let safe_cmd = disp.dispatch(
        alloc,
        "run_shell",
        "{\"cmd\":\"git status\"}",
        null,
        "git status",
        1700000023000,
    )?;
    defer safe_cmd.deinit();
    expect(safe_cmd.status == ToolExecStatus.Succeeded).toBe(true);
    expect(std.mem.indexOf(u8, safe_cmd.output, "ran:") != null).toBe(true);

    // 3e. Destructive command -> DeniedByPolicy
    let bad_cmd = disp.dispatch(
        alloc,
        "run_shell",
        "{\"cmd\":\"rm -rf /\"}",
        null,
        "rm -rf /",
        1700000024000,
    )?;
    defer bad_cmd.deinit();
    expect(bad_cmd.status == ToolExecStatus.DeniedByPolicy).toBe(true);
});

test("4. @cap/tool-exec — Strict UTF-8-safe max_output_bytes middle-out truncation", () => {
    const alloc = std.heap.page_allocator;
    let disp = ToolExecDispatcher.init(
        alloc,
        "/data/ws/app",
        SandboxMode.WorkspaceWrite,
        ApprovalMode.OnRequest,
    )?;
    defer disp.deinit();

    // Register tool with tight 64-byte cap to force truncation across multi-byte UTF-8 chars
    disp.registerTool(ToolExecSpec {
        name: "big_utf8",
        description: "Emits large UTF-8 payload",
        input_schema_json: "{\"type\":\"object\"}",
        kind: ToolExecKind.ReadOnly,
        max_output_bytes: 64,
        handler: bigUtf8Handler,
        ctx: 0,
    })?;

    let res = disp.dispatch(alloc, "big_utf8", "{}", null, null, 1700000030000)?;
    defer res.deinit();

    expect(res.status == ToolExecStatus.Succeeded).toBe(true);
    expect(res.truncated).toBe(true);
    expect(res.raw_output_bytes > 64).toBe(true);
    expect(res.output.len <= 64).toBe(true);
    expect(std.unicode.utf8ValidateSlice(res.output)).toBe(true);
    expect(std.mem.indexOf(u8, res.output, "[truncated ") != null).toBe(true);
    expect(std.mem.indexOf(u8, res.output, " bytes]") != null).toBe(true);

    // Sweep multiple tight UTF-8 boundary budgets to guarantee zero split codepoints
    const sample = "αβγδε🎉中文测试🚀结束TAIL";
    let cap: usize = 0;
    while (cap <= sample.len + 4) {
        const t = truncateUtf8MiddleOut(alloc, sample, cap)?;
        defer if (t.bytes.len > 0) alloc.free(t.bytes);
        expect(t.bytes.len <= cap).toBe(true);
        expect(std.unicode.utf8ValidateSlice(t.bytes)).toBe(true);
        expect(t.truncated == (sample.len > cap)).toBe(true);
        cap += 1;
    }

    // Verify trace recorded raw vs capped sizes
    const tr = disp.traceItems()[0];
    expect(tr.truncated).toBe(true);
    expect_eq(tr.raw_output_bytes, res.raw_output_bytes);
    expect_eq(tr.output_bytes, res.output.len);
});

test("5. @cap/tool-exec — Zero-leak DebugAllocator RAII (~init() & idempotent deinit()) verification", () => {
    let dbg: std.heap.DebugAllocator(.{}) = .{};
    const alloc = dbg.allocator();

    // Inner scope exercises automatic ~init() + explicit idempotent deinit() across all code paths
    {
        let disp = ToolExecDispatcher.init(
            alloc,
            "/data/ws/tenant-a",
            SandboxMode.WorkspaceWrite,
            ApprovalMode.Untrusted,
        )?;

        disp.registerTool(ToolExecSpec {
            name: "read_file",
            description: "Read file",
            input_schema_json: READ_FILE_SCHEMA,
            kind: ToolExecKind.ReadOnly,
            max_output_bytes: 128,
            handler: readFileHandler,
            ctx: 9,
        })?;
        disp.registerTool(ToolExecSpec {
            name: "run_shell",
            description: "Shell",
            input_schema_json: SHELL_SCHEMA,
            kind: ToolExecKind.ShellCommand,
            max_output_bytes: 64,
            handler: bigUtf8Handler,
            ctx: 0,
        })?;

        // 1. Succeeded
        {
            let r1 = disp.dispatch(alloc, "read_file", "{\"path\":\"a.cp\"}", "a.cp", null, 1)?;
            expect(r1.isOk()).toBe(true);
            // Rely on automatic ~init() at end of block
        }

        // 2. SchemaInvalid
        {
            let r2 = disp.dispatch(alloc, "read_file", "{\"limit\":-5}", null, null, 2)?;
            expect(r2.status == ToolExecStatus.SchemaInvalid).toBe(true);
            r2.deinit();
            r2.deinit(); // idempotent double-deinit must be safe
        }

        // 3. DeniedByPolicy
        {
            let r3 = disp.dispatch(alloc, "read_file", "{\"path\":\"../../etc/hosts\"}", "../../etc/hosts", null, 3)?;
            expect(r3.status == ToolExecStatus.DeniedByPolicy).toBe(true);
        }

        // 4. ApprovalRequired
        {
            let r4 = disp.dispatch(alloc, "run_shell", "{\"cmd\":\"npm install\"}", null, "npm install", 4)?;
            expect(r4.status == ToolExecStatus.ApprovalRequired).toBe(true);
        }

        // 5. Truncated output
        {
            let r5 = disp.dispatch(alloc, "run_shell", "{\"cmd\":\"ls\"}", null, "ls", 5)?;
            expect(r5.status == ToolExecStatus.Succeeded).toBe(true);
            expect(r5.truncated).toBe(true);
        }

        // 6. ToolNotFound
        {
            let r6 = disp.dispatch(alloc, "unknown", "{}", null, null, 6)?;
            expect(r6.status == ToolExecStatus.ToolNotFound).toBe(true);
        }

        expect_eq(disp.traceCount(), 6 as usize);
        disp.clearTraces();
        expect_eq(disp.traceCount(), 0 as usize);

        // Explicit deinit followed by automatic ~init() at scope exit
        disp.deinit();
    }

    const leak_status = dbg.deinit();
    expect(leak_status == .ok).toBe(true);
});
