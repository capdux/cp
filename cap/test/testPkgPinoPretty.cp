import {
    PrettyOptions,
    prettyFactory,
    prettyFactoryDeinit,
    prettyLine,
    prettyStream,
    parseCliArgs,
    stripAnsi,
    stripUnsafeControlChars,
    formatTime
} from "pino-pretty";
const std = @import("std");

fn main(): !void {
    const allocator = std.heap.page_allocator;

    // 1. Basic prettification with translateTime and extra object fields
    let f1 = try prettyFactory(allocator, PrettyOptions {
        colorize: false,
        translateTime: true,
        translateTimeFormat: "UTC:yyyy-mm-dd HH:MM:ss.l",
    });
    defer prettyFactoryDeinit(&f1, allocator);

    const line1 = (try prettyLine(allocator, &f1, "{\"level\":30,\"time\":1700000000000,\"pid\":123,\"hostname\":\"box\",\"msg\":\"hello world\",\"reqId\":42}")) orelse return error.ExpectedOutput;
    defer allocator.free(line1);
    if (std.mem.indexOf(u8, line1, "[2023-11-14 22:13:20.000]") == null) return error.BadTime;
    if (std.mem.indexOf(u8, line1, "INFO: hello world") == null) return error.BadHeader;
    if (std.mem.indexOf(u8, line1, "reqId: 42") == null) return error.BadExtraProp;

    // 2. Colorized output + levelFirst + singleLine
    let f2 = try prettyFactory(allocator, PrettyOptions {
        colorize: true,
        levelFirst: true,
        singleLine: true,
    });
    defer prettyFactoryDeinit(&f2, allocator);

    const line2 = (try prettyLine(allocator, &f2, "{\"level\":50,\"msg\":\"boom\",\"code\":500}")) orelse return error.ExpectedColorOutput;
    defer allocator.free(line2);
    if (std.mem.indexOf(u8, line2, "\x1b[31mERROR\x1b[39m") == null) return error.MissingRedError;
    const stripped = try stripAnsi(allocator, line2);
    defer allocator.free(stripped);
    if (std.mem.indexOf(u8, stripped, "ERROR: boom {\"code\":500}") == null) return error.BadSingleLine;

    // 3. minimumLevel filtering & customLevels & messageFormat with conditionals
    let f3 = try prettyFactory(allocator, PrettyOptions {
        customLevels: "audit:35",
        minimumLevel: "audit",
        messageFormat: "{levelLabel} {if user.name}by {user.name} {end}- {msg}",
    });
    defer prettyFactoryDeinit(&f3, allocator);

    if ((try prettyLine(allocator, &f3, "{\"level\":30,\"msg\":\"ignored\"}")) != null) return error.ExpectedFilteredOut;
    const line3 = (try prettyLine(allocator, &f3, "{\"level\":35,\"msg\":\"login\",\"user\":{\"name\":\"alice\"}}")) orelse return error.ExpectedAudit;
    defer allocator.free(line3);
    if (std.mem.indexOf(u8, line3, "AUDIT by alice - login") == null) return error.BadMessageFormat;

    // 4. Non-JSON passthrough & NDJSON stream
    const ndjson = "not json\n{\"level\":40,\"msg\":\"warned\"}\n";
    const streamed = try prettyStream(allocator, &f1, ndjson);
    defer allocator.free(streamed);
    if (std.mem.indexOf(u8, streamed, "not json\n") == null) return error.MissingPassthrough;
    if (std.mem.indexOf(u8, streamed, "WARN: warned") == null) return error.MissingWarn;

    // 5. CLI arg parser & control char sanitizer & formatTime
    const cliArgs: [4]string = ["-c", "-S", "-L", "warn"];
    const cliOpts = parseCliArgs(cliArgs[0..]);
    if (!cliOpts.colorize || !cliOpts.singleLine || !std.mem.eql(u8, cliOpts.minimumLevel.?, "warn")) return error.BadCli;

    const clean = try stripUnsafeControlChars(allocator, "ok\x07\x1b[32mhi\x1b[39m");
    defer allocator.free(clean);
    if (!std.mem.eql(u8, clean, "ok\x1b[32mhi\x1b[39m")) return error.BadSanitize;

    const ts = try formatTime(allocator, 0, "HH:MM:ss.l");
    defer allocator.free(ts);
    if (!std.mem.eql(u8, ts, "00:00:00.000")) return error.BadEpochZero;
}
