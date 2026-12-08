// Comprehensive tests for packages/color-eyre (crates.io/color-eyre@0.6.5)
const std = @import("std");
import {
    ThemeColor,
    Style,
    IndentedWriter,
    HeaderWriter,
    EnvSection,
    stripAnsiCodes,
    HelpInfoKind,
    HelpSection,
    IndentedSection,
    SectionList,
    GithubIssueConfig,
    percentEncodeAlloc,
    Theme,
    Verbosity,
    Frame,
    defaultFrameFilter,
    dependencyFrameFilter,
    Backtrace,
    ErrorKindTag,
    PanicInfo,
    HookBuilder,
    SpanTrace,
    Report,
    install,
    isInstalled,
    resetInstalled,
    eyre,
    defaultHooks,
} from "../../packages/color-eyre/src/index.cp";

fn assertTrue(cond: bool): !void {
    if (!cond) {
        return error.TestAssertionFailed;
    }
}

fn assertEqStr(actual: []const u8, expected: []const u8): !void {
    if (!std.mem.eql(u8, actual, expected)) {
        std.debug.print("ASSERT FAILED: actual='{s}' expected='{s}'\n", .{ actual, expected });
        return error.TestAssertionFailed;
    }
}

fn onlyPanicsIssueFilter(kind: ErrorKindTag, msg: []const u8): bool {
    * = msg;
    return kind == ErrorKindTag.non_recoverable_panic;
}

fn testWritersAndSections(alloc: std.mem.Allocator): !void {
    const st = Style.fgColor(ThemeColor.red).withBold().withUnderline();
    let buf = std.ArrayListUnmanaged(u8).empty;
    defer buf.deinit(alloc);
    try st.writeStyled(alloc, &buf, "boom", true);
    try assertTrue(std.mem.indexOf(u8, buf.items, "\x1b[1;4;31mboom\x1b[0m") != null);
    const plain = try stripAnsiCodes(alloc, buf.items);
    defer alloc.free(plain);
    try assertEqStr(plain, "boom");

    // IndentedWriter
    let ind_buf = std.ArrayListUnmanaged(u8).empty;
    defer ind_buf.deinit(alloc);
    let iw = IndentedWriter.init(&ind_buf, "  ");
    try iw.writeStr(alloc, "line1\nline2");
    try assertEqStr(ind_buf.items, "  line1\n  line2");

    // HeaderWriter emits header only on first non-empty write
    let hdr_buf = std.ArrayListUnmanaged(u8).empty;
    defer hdr_buf.deinit(alloc);
    let hw = HeaderWriter.init(&hdr_buf, "HDR:\n");
    try hw.writeStr(alloc, "");
    try assertTrue(!hw.wasWritten());
    try hw.writeStr(alloc, "body");
    try assertTrue(hw.wasWritten());
    try assertEqStr(hdr_buf.items, "HDR:\nbody");

    // IndentedSection
    const isec = IndentedSection.init("Details:", "a\nb").withIndent("  ");
    const isec_str = try isec.formatAlloc(alloc);
    defer alloc.free(isec_str);
    try assertEqStr(isec_str, "Details:\n  a\n  b\n");

    // SectionList
    let sl = SectionList.empty();
    defer sl.deinit(alloc);
    try sl.addNote(alloc, "check config");
    try sl.addWarning(alloc, "deprecated flag");
    try sl.addSuggestion(alloc, "use --new");
    try assertTrue(sl.len() == 3);
    try assertTrue(sl.get(0).?.sectionKind() == HelpInfoKind.note_sec);
}

fn testGithubIssueUrl(alloc: std.mem.Allocator): !void {
    const enc = try percentEncodeAlloc(alloc, "hello world/a?b=c");
    defer alloc.free(enc);
    try assertEqStr(enc, "hello%20world%2Fa%3Fb%3Dc");

    let gh = try GithubIssueConfig.init(alloc, "https://github.com/org/repo/issues/new");
    defer gh.deinit(alloc);
    try gh.addMetadata(alloc, "version", "1.2.3");
    try gh.addMetadata(alloc, "os", "linux");
    try assertTrue(gh.metadataCount() == 2);

    const url = try gh.buildIssueUrl(alloc, "unexpected EOF", "0: main");
    defer alloc.free(url);
    try assertTrue(std.mem.startsWith(u8, url, "https://github.com/org/repo/issues/new?body="));
    try assertTrue(std.mem.indexOf(u8, url, "unexpected%20EOF") != null);
    try assertTrue(std.mem.indexOf(u8, url, "version") != null);
}

fn testBacktraceFilteringAndPanicReport(alloc: std.mem.Allocator): !void {
    let bt = Backtrace.empty();
    defer bt.deinit(alloc);
    try bt.pushFrame(alloc, "core::panicking::panic_fmt", "/rustc/abc/library/core/src/panicking.rs", 72, 14);
    try bt.pushFrame(alloc, "my_app::worker::run::h0123456789abcdef", "src/worker.cp", 42, 9);
    try bt.pushFrame(alloc, "std::rt::lang_start", "/rustc/abc/library/std/src/rt.rs", 160, 5);
    try assertTrue(bt.frameCount() == 3);

    bt.applyFilter(defaultFrameFilter);
    try assertTrue(bt.visibleCount() == 1);
    try assertTrue(bt.hiddenCount() == 2);

    let hb = HookBuilder.init();
    defer hb.deinit(alloc);
    * = hb.theme(Theme.dark()).useColor(true).verbosity(Verbosity.short).displayEnvSection(true);
    * = try hb.panicSection(alloc, "Custom Panic Banner");
    * = try hb.issueUrl(alloc, "https://github.com/example/app/issues/new");
    * = try hb.addIssueMetadata(alloc, "app", "demo");
    * = hb.issueFilter(onlyPanicsIssueFilter);

    let hooks = try hb.intoHooks(alloc);
    defer hooks.deinit(alloc);

    const pinfo = PanicInfo.init("index out of bounds").withLocation("src/main.cp", 99, 5).withThread("worker-1");
    let preport = try hooks.panic_hook.panicReport(alloc, pinfo, bt);
    defer preport.deinit(alloc);

    const ptxt = try preport.formatAlloc(alloc);
    defer alloc.free(ptxt);
    const pplain = try stripAnsiCodes(alloc, ptxt);
    defer alloc.free(pplain);
    try assertTrue(std.mem.indexOf(u8, pplain, "Custom Panic Banner") != null);
    try assertTrue(std.mem.indexOf(u8, pplain, "The application panicked (crashed).") != null);
    try assertTrue(std.mem.indexOf(u8, pplain, "index out of bounds") != null);
    try assertTrue(std.mem.indexOf(u8, pplain, "src/main.cp:99:5") != null);
    try assertTrue(std.mem.indexOf(u8, pplain, "my_app::worker::run") != null);
    try assertTrue(std.mem.indexOf(u8, pplain, "frame(s) hidden") != null);
    try assertTrue(std.mem.indexOf(u8, pplain, "https://github.com/example/app/issues/new") != null);
}

fn testReportChainAndInstall(alloc: std.mem.Allocator): !void {
    resetInstalled();
    try assertTrue(!isInstalled());
    try install();
    try assertTrue(isInstalled());

    let rep = try eyre(alloc, "connection refused");
    defer rep.deinit(alloc);
    * = try rep.wrapErr(alloc, "failed to fetch user profile");
    * = try rep.wrapErr(alloc, "request handler failed");
    * = try rep.note(alloc, "backend port is 8080");
    * = try rep.suggestion(alloc, "start the backend server first");
    * = try rep.section(alloc, "Request ID:", "req-42");
    * = rep.trackLocation("src/http.cp", 128, 12);

    let st = SpanTrace.empty();
    try st.push(alloc, "my_app::http", "handle_request", "id=42", "src/http.cp", 110);
    * = rep.withSpanTrace(alloc, st);

    try assertTrue(rep.chainLen() == 3);
    try assertEqStr(rep.topMessage(), "request handler failed");
    try assertEqStr(rep.rootCause(), "connection refused");
    try assertTrue(rep.sectionCount() == 3);

    const alt = try rep.formatAlternate(alloc);
    defer alloc.free(alt);
    try assertEqStr(alt, "request handler failed: failed to fetch user profile: connection refused");

    let hooks = try defaultHooks(alloc);
    defer hooks.deinit(alloc);
    const dbg = try rep.formatDebug(alloc, &hooks.eyre_hook);
    defer alloc.free(dbg);
    const dbg_plain = try stripAnsiCodes(alloc, dbg);
    defer alloc.free(dbg_plain);
    try assertTrue(std.mem.indexOf(u8, dbg_plain, "0: request handler failed") != null);
    try assertTrue(std.mem.indexOf(u8, dbg_plain, "2: connection refused") != null);
    try assertTrue(std.mem.indexOf(u8, dbg_plain, "Location:") != null);
    try assertTrue(std.mem.indexOf(u8, dbg_plain, "src/http.cp:128:12") != null);
    try assertTrue(std.mem.indexOf(u8, dbg_plain, "Note: backend port is 8080") != null);
    try assertTrue(std.mem.indexOf(u8, dbg_plain, "Suggestion: start the backend server first") != null);
    try assertTrue(std.mem.indexOf(u8, dbg_plain, "SPANTRACE") != null);
    try assertTrue(std.mem.indexOf(u8, dbg_plain, "my_app::http::handle_request") != null);

    // Light theme + dependency filter smoke
    const lt = Theme.light().withHelpInfoNote(Style.fgColor(ThemeColor.cyan));
    * = lt;
    let bt2 = Backtrace.empty();
    defer bt2.deinit(alloc);
    try bt2.pushFrame(alloc, "std::io::read", "/lib/std/io.cp", 10, 1);
    bt2.applyFilter(dependencyFrameFilter);
    try assertTrue(bt2.visibleCount() == 0);
}

fn main(): !void {
    const alloc = std.heap.page_allocator;
    try testWritersAndSections(alloc);
    try testGithubIssueUrl(alloc);
    try testBacktraceFilteringAndPanicReport(alloc);
    try testReportChainAndInstall(alloc);
    std.debug.print("testPkgColorEyre: ALL PASSED\n", .{});
}
