// Tests for launch-editor (npm/launch-editor@2.14.2)
const std = @import("std");
import {
    LaunchEditorError,
    parseFile,
    escapeCmdArgs,
    doubleQuoteIfNeeded,
    constructWindowsLaunchCommand,
    getArgumentsForFile,
    freeStringSlice,
    getEditorFromMacProcesses,
    getEditorFromWindowsProcesses,
    getEditorFromLinuxProcesses,
    shellQuoteParse,
    guessEditor,
    isTerminalEditor,
    launchEditor,
} from "launch-editor";

pub fn main(): !void {
    const alloc = std.heap.page_allocator;

    // 1. parseFile (file:// URL, line, column)
    let p1 = try parseFile(alloc, "/tmp/demo.cp:42:7");
    defer p1.deinit(alloc);
    try std.testing.expectEqualStrings("/tmp/demo.cp", p1.file_name);
    try std.testing.expectEqualStrings("42", p1.line_number.?);
    try std.testing.expectEqualStrings("7", p1.column_number.?);

    let p2 = try parseFile(alloc, "file:///tmp/demo.cp:10");
    defer p2.deinit(alloc);
    try std.testing.expectEqualStrings("/tmp/demo.cp", p2.file_name);
    try std.testing.expectEqualStrings("10", p2.line_number.?);
    try std.testing.expect(p2.column_number == null);

    // 2. constructWindowsLaunchCommand sanitization
    const esc = try escapeCmdArgs(alloc, "a&b|c^d");
    defer alloc.free(esc);
    try std.testing.expectEqualStrings("a^&b^|c^^d", esc);

    const q1 = try doubleQuoteIfNeeded(alloc, "C:\\Program Files\\Code.exe");
    defer alloc.free(q1);
    try std.testing.expectEqualStrings("\"C:\\Program Files\\Code.exe\"", q1);

    const win_cmd = try constructWindowsLaunchCommand(alloc, "C:\\Program Files\\Code.exe", &.{ "-g", "a&b.ts:1:1" });
    defer alloc.free(win_cmd);
    try std.testing.expectEqualStrings("\"C:\\Program Files\\Code.exe\" -g ^\"a^&b.ts:1:1^\"", win_cmd);

    try std.testing.expectError(
        LaunchEditorError.LineBreakInArg,
        constructWindowsLaunchCommand(alloc, "code", &.{"bad\narg"}),
    );
    try std.testing.expectError(
        LaunchEditorError.PercentSignInArg,
        constructWindowsLaunchCommand(alloc, "code", &.{"%PATH%"}),
    );

    // 3. getArgumentsForFile across editors (VS Code, Antigravity, Vim, JetBrains, Notepad++)
    const code_args = try getArgumentsForFile(alloc, "antigravity", "/tmp/a.cp", "12", "3");
    defer freeStringSlice(alloc, code_args);
    try std.testing.expectEqual(3 as usize, code_args.len);
    try std.testing.expectEqualStrings("-r", code_args[0]);
    try std.testing.expectEqualStrings("-g", code_args[1]);
    try std.testing.expectEqualStrings("/tmp/a.cp:12:3", code_args[2]);

    const vim_args = try getArgumentsForFile(alloc, "/usr/bin/vim", "/tmp/a.cp", "5", "2");
    defer freeStringSlice(alloc, vim_args);
    try std.testing.expectEqual(2 as usize, vim_args.len);
    try std.testing.expectEqualStrings("+call cursor(5, 2)", vim_args[0]);
    try std.testing.expectEqualStrings("/tmp/a.cp", vim_args[1]);

    const jb_args = try getArgumentsForFile(alloc, "webstorm64.exe", "/tmp/a.cp", "9", "4");
    defer freeStringSlice(alloc, jb_args);
    try std.testing.expectEqual(5 as usize, jb_args.len);
    try std.testing.expectEqualStrings("--line", jb_args[0]);
    try std.testing.expectEqualStrings("9", jb_args[1]);
    try std.testing.expectEqualStrings("--column", jb_args[2]);
    try std.testing.expectEqualStrings("4", jb_args[3]);

    // 4. Process-table editor detection (Linux, macOS, Windows)
    try std.testing.expectEqualStrings("antigravity", getEditorFromLinuxProcesses("bash\nantigravity\nzsh\n").?);
    try std.testing.expectEqualStrings("code", getEditorFromMacProcesses("/Applications/Visual Studio Code.app/Contents/MacOS/Code\n").?);
    try std.testing.expectEqualStrings("C:\\Users\\dev\\Cursor.exe", getEditorFromWindowsProcesses("C:\\Windows\\explorer.exe\r\nC:\\Users\\dev\\Cursor.exe\r\n").?);

    // 5. shellQuoteParse, guessEditor, isTerminalEditor
    const parsed_spec = try shellQuoteParse(alloc, "\"/usr/bin/my editor\" --reuse");
    defer freeStringSlice(alloc, parsed_spec);
    try std.testing.expectEqual(2 as usize, parsed_spec.len);
    try std.testing.expectEqualStrings("/usr/bin/my editor", parsed_spec[0]);
    try std.testing.expectEqualStrings("--reuse", parsed_spec[1]);

    const guessed = try guessEditor(alloc, "/bin/true");
    defer freeStringSlice(alloc, guessed);
    try std.testing.expectEqual(1 as usize, guessed.len);
    try std.testing.expectEqualStrings("/bin/true", guessed[0]);

    try std.testing.expect(isTerminalEditor("vim"));
    try std.testing.expect(!isTerminalEditor("code"));

    // 6. Real launchEditor invocation on a temp file with /bin/true
    const tmp_file = "/tmp/cp_test_launch_editor.txt";
    const io = std.Io.Threaded.global_single_threaded.io();
    {
        const f = try std.Io.Dir.createFile(.cwd(), io, tmp_file, .{ .truncate = true });
        defer f.close(io);
        try f.writeStreamingAll(io, "hello\n");
    }
    defer std.Io.Dir.cwd().deleteFile(io, tmp_file) catch {};

    const exit_code = try launchEditor(alloc, "/tmp/cp_test_launch_editor.txt:1:1", "/bin/true");
    try std.testing.expectEqual(0 as i32, exit_code);
}
