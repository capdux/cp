// Tests for external-editor (npm/external-editor@3.1.0)
const std = @import("std");
import {
    ExternalEditor,
    ExternalEditorError,
    ErrorKind,
    ErrorDetail,
    FileOptions,
    splitStringBySpace,
    unescapeSpaces,
    parseEditorCommand,
    decodeFileBuffer,
    edit,
} from "external-editor";

pub fn main(): !void {
    const alloc = std.heap.page_allocator;

    // 1. splitStringBySpace & parseEditorCommand (including escaped spaces)
    const pieces = try splitStringBySpace(alloc, "/usr/bin/my\\ editor --wait -n");
    defer {
        for (i of 0..pieces.len) alloc.free(pieces[i]);
        alloc.free(pieces);
    }
    try std.testing.expectEqual(3 as usize, pieces.len);
    try std.testing.expectEqualStrings("/usr/bin/my\\ editor", pieces[0]);
    try std.testing.expectEqualStrings("--wait", pieces[1]);
    try std.testing.expectEqualStrings("-n", pieces[2]);

    let cmd = try parseEditorCommand(alloc, "/usr/bin/my\\ editor --wait");
    defer cmd.deinit(alloc);
    try std.testing.expectEqualStrings("/usr/bin/my editor", cmd.bin);
    try std.testing.expectEqual(1 as usize, cmd.args.len);
    try std.testing.expectEqualStrings("--wait", cmd.args[0]);

    const unesc = try unescapeSpaces(alloc, "a\\ b\\ c");
    defer alloc.free(unesc);
    try std.testing.expectEqualStrings("a b c", unesc);

    // 2. Encoding / BOM decoding
    const utf8_bom = try decodeFileBuffer(alloc, "\xEF\xBB\xBFhello");
    defer alloc.free(utf8_bom);
    try std.testing.expectEqualStrings("hello", utf8_bom);

    const utf16_le = try decodeFileBuffer(alloc, "\xFF\xFEH\x00i\x00");
    defer alloc.free(utf16_le);
    try std.testing.expectEqualStrings("Hi", utf16_le);

    const latin1 = try decodeFileBuffer(alloc, "caf\xE9");
    defer alloc.free(latin1);
    try std.testing.expectEqualStrings("caf\xC3\xA9", latin1);

    // 3. Error details
    const d1 = ErrorDetail.createFile("EACCES");
    try std.testing.expectEqual(ErrorKind.CreateFile, d1.kind);
    try std.testing.expectEqualStrings("EACCES", d1.original_message);

    // 4. Real temp file creation, launch via /bin/sh, read back & cleanup
    const edited = try edit(alloc, "initial text", FileOptions{
        dir: "/tmp",
        prefix: "cp-ext-ed-",
        postfix: ".txt",
        editor_override: "/bin/sh -c printf\\ edited>>\"$1\" _",
    });
    defer alloc.free(edited);
    try std.testing.expectEqualStrings("initial textedited", edited);

    // 5. ExternalEditor lifecycle check (last_exit_status == 0 and file removed)
    let ed = try ExternalEditor.init(alloc, "hello", FileOptions{
        dir: "/tmp",
        prefix: "cp-ext-ed2-",
        postfix: ".txt",
        editor_override: "/bin/true",
    });
    defer ed.deinit();
    const text_after = try ed.run();
    try std.testing.expectEqualStrings("hello", text_after);
    try std.testing.expectEqual(0 as i32, ed.last_exit_status.?);
    try ed.cleanup();
    try std.testing.expectError(ExternalEditorError.RemoveFileError, ed.cleanup());
}
