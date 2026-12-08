// Comprehensive tests for packages/gix-filter (crates.io/gix-filter@0.37.0)
const std = @import("std");
import {
    HashKind,
    identApply,
    identUndo,
    EolMode,
    AutoCrlf,
    AttributesDigest,
    EolConfiguration,
    CrlfRoundTripCheck,
    EolStats,
    eolConvertToGit,
    eolConvertToWorktree,
    WorktreeEncoding,
    encodeToGit,
    encodeToWorktree,
    Capabilities,
    ProcessStatus,
    PacketReader,
    encodeClientHandshake,
    decodeHandshake,
    Driver,
    Operation,
    ApplyDelay,
    substituteFileArg,
    PipelineOptions,
    TriState,
    FilterAttributes,
    Pipeline,
} from "../../packages/gix-filter/src/index.cp";

fn assertTrue(cond: bool): !void {
    if (!cond) return error.TestAssertionFailed;
}

fn assertEqStr(actual: []const u8, expected: []const u8): !void {
    if (!std.mem.eql(u8, actual, expected)) {
        std.debug.print("ASSERT FAILED:\n  actual:   '{s}'\n  expected: '{s}'\n", .{ actual, expected });
        return error.TestAssertionFailed;
    }
}

fn mockDriverHandler(
    alloc: std.mem.Allocator,
    driver_name: []const u8,
    command: []const u8,
    op: Operation,
    rel_path: []const u8,
    input: []const u8,
    can_delay: bool,
): !([]u8)? {
    * = command;
    if (std.mem.eql(u8, driver_name, "upper")) {
        let out = try alloc.alloc(u8, input.len);
        let i: usize = 0;
        while (i < input.len) {
            out[i] = if (op == Operation.smudge) std.ascii.toUpper(input[i]) else std.ascii.toLower(input[i]);
            i += 1;
        }
        return out;
    }
    if (std.mem.eql(u8, driver_name, "delaydrv") && can_delay && std.mem.eql(u8, rel_path, "big.dat")) {
        return null; // signal delayed
    }
    return error.DriverExecutionFailed;
}

fn testIdentApplyAndUndo(alloc: std.mem.Allocator): !void {
    let buf = std.ArrayListUnmanaged(u8).empty;
    defer buf.deinit(alloc);

    const src = "header $Id$ footer\n";
    try assertTrue(try identApply(alloc, src, HashKind.sha1, &buf));
    try assertTrue(std.mem.startsWith(u8, buf.items, "header $Id: "));
    try assertTrue(std.mem.endsWith(u8, buf.items, " $ footer\n"));
    try assertTrue(buf.items.len == src.len + 43); // ": " + 40 hex + " "

    let undone = std.ArrayListUnmanaged(u8).empty;
    defer undone.deinit(alloc);
    try assertTrue(try identUndo(alloc, buf.items, &undone));
    try assertEqStr(undone.items, src);

    // Multiline `$Id: ...\n...$` is NOT undone
    const non_ident = "$Id: broken\nstill$";
    try assertTrue(!(try identUndo(alloc, non_ident, &undone)));
}

fn testEolConversionsAndSafeCrlf(alloc: std.mem.Allocator): !void {
    let buf = std.ArrayListUnmanaged(u8).empty;
    defer buf.deinit(alloc);

    const cfg = EolConfiguration.defaultConfig();
    try assertTrue(try eolConvertToGit(alloc, "a\r\nb\r\n", AttributesDigest.text_input, cfg, CrlfRoundTripCheck.warn, &buf));
    try assertEqStr(buf.items, "a\nb\n");

    try assertTrue(try eolConvertToWorktree(alloc, "a\nb\n", AttributesDigest.text_crlf, cfg, &buf));
    try assertEqStr(buf.items, "a\r\nb\r\n");

    // Binary file untouched in text=auto
    const bin_data = "hello\x00world\r\n";
    try assertTrue(EolStats.fromBytes(bin_data).isBinary());
    try assertTrue(!(try eolConvertToGit(alloc, bin_data, AttributesDigest.text_auto, cfg, CrlfRoundTripCheck.warn, &buf)));

    // safecrlf=fail rejects CRLF on text_input
    let failed = false;
    * = eolConvertToGit(alloc, "line\r\n", AttributesDigest.text_input, cfg, CrlfRoundTripCheck.fail, &buf) catch |e| {
        if (std.mem.eql(u8, @errorName(e), "UnsafeCrlfRoundTrip")) failed = true;
    };
    try assertTrue(failed);
}

fn testWorktreeEncodingRoundTrip(alloc: std.mem.Allocator): !void {
    let wt_buf = std.ArrayListUnmanaged(u8).empty;
    defer wt_buf.deinit(alloc);
    let git_buf = std.ArrayListUnmanaged(u8).empty;
    defer git_buf.deinit(alloc);

    const utf8_text = "Hello CP!\n";
    const enc = WorktreeEncoding.parse("UTF-16LE-BOM").?;
    try assertTrue(enc.hasBom());

    try encodeToWorktree(alloc, utf8_text, enc, &wt_buf);
    try assertTrue(wt_buf.items.len == 2 + utf8_text.len * 2);
    try assertTrue(wt_buf.items[0] == 0xFF && wt_buf.items[1] == 0xFE);

    try encodeToGit(alloc, wt_buf.items, enc, true, &git_buf);
    try assertEqStr(git_buf.items, utf8_text);

    // UTF-8-BOM round trip
    const enc_bom = WorktreeEncoding.parse("utf-8-bom").?;
    try encodeToWorktree(alloc, "abc", enc_bom, &wt_buf);
    try assertEqStr(wt_buf.items, "\xEF\xBB\xBFabc");
    try encodeToGit(alloc, wt_buf.items, enc_bom, true, &git_buf);
    try assertEqStr(git_buf.items, "abc");
}

fn testPipelineAndDelayedProcessDriver(alloc: std.mem.Allocator): !void {
    // Test %f quoting
    const quoted = try substituteFileArg(alloc, "my-filter --file=%f", "dir/a'b.txt");
    defer alloc.free(quoted);
    try assertEqStr(quoted, "my-filter --file='dir/a'\\''b.txt'");

    // Test pkt-line handshake round-trip
    let hs = std.ArrayListUnmanaged(u8).empty;
    defer hs.deinit(alloc);
    try encodeClientHandshake(alloc, Capabilities.all(), &hs);
    let r = PacketReader.init(hs.items);
    const caps = try decodeHandshake(&r, "git-filter-client");
    try assertTrue(caps.clean && caps.smudge && caps.delay);

    let pipe = Pipeline.init(alloc, HashKind.sha1, PipelineOptions.defaultOptions());
    defer pipe.deinit();
    try pipe.addDriver(Driver.init("upper", "upper-clean %f", "upper-smudge %f", null, true));
    try pipe.addDriver(Driver.init("delaydrv", null, null, "delay-proc", true));
    pipe.setDriverHandler(mockDriverHandler);

    // Pipeline convertToWorktree: smudge ("upper") -> ident -> eol(crlf)
    let attrs = FilterAttributes.empty();
    attrs.filter = "upper";
    attrs.eol = EolMode.crlf;
    attrs.text = TriState.set;

    let wt_out = try pipe.convertToWorktree("hello\nworld\n", "a.txt", attrs, ApplyDelay.forbid);
    defer wt_out.deinit(alloc);
    switch (wt_out) {
        .buffer => |b| try assertEqStr(b, "HELLO\r\nWORLD\r\n"),
        else => return error.TestAssertionFailed,
    }

    // Pipeline convertToGit: eol(lf) -> clean ("upper" -> lower)
    let git_out = try pipe.convertToGit("HELLO\r\nWORLD\r\n", "a.txt", attrs);
    defer git_out.deinit(alloc);
    switch (git_out) {
        .buffer => |b| try assertEqStr(b, "hello\nworld\n"),
        else => return error.TestAssertionFailed,
    }

    // Delayed process driver
    let dattrs = FilterAttributes.empty();
    dattrs.filter = "delaydrv";
    let delayed_out = try pipe.convertToWorktree("raw", "big.dat", dattrs, ApplyDelay.allow);
    defer delayed_out.deinit(alloc);
    switch (delayed_out) {
        .delayed => |key| {
            try pipe.driverStateMut().completeDelayedBlob(key.driver_index, "big.dat", "hydrated-content");
            let avail = try pipe.driverStateMut().listAvailableBlobs(key.driver_index);
            defer {
                for (p of avail.items) alloc.free(p);
                avail.deinit(alloc);
            }
            try assertTrue(avail.items.len == 1);
            try assertEqStr(avail.items[0], "big.dat");
            const fetched = (try pipe.driverStateMut().fetchDelayed(key)).?;
            defer alloc.free(fetched);
            try assertEqStr(fetched, "hydrated-content");
        },
        else => return error.TestAssertionFailed,
    }

    const report = pipe.driverStateMut().shutdown();
    try assertTrue(report.processes_closed == 1);
}

fn main(): !void {
    const alloc = std.heap.page_allocator;
    try testIdentApplyAndUndo(alloc);
    try testEolConversionsAndSafeCrlf(alloc);
    try testWorktreeEncodingRoundTrip(alloc);
    try testPipelineAndDelayedProcessDriver(alloc);
    std.debug.print("PASS: testPkgGixFilter\n", .{});
}
