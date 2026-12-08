import {
    File,
    FileWithPath,
    DataTransfer,
    DataTransferItem,
    FileSystemEntry,
    FileSystemHandle,
    SelectorEvent,
    FromEventOptions,
    fromEvent,
    toFileWithPath,
    withMimeType,
    isIgnoredFile,
    DEFAULT_MIME_TYPES,
    COMMON_MIME_TYPES,
    lookupDefaultMimeType,
    lookupCommonMimeType,
} from "../../packages/file-selector/src/index.cp";
const std = @import("std");

fn testMimeAndFileHelpers(alloc: std.mem.Allocator): !void {
    try std.testing.expectEqualStrings("image/png", lookupDefaultMimeType("PNG").?);
    try std.testing.expectEqualStrings("application/pdf", lookupDefaultMimeType("pdf").?);
    try std.testing.expect(lookupCommonMimeType("mkv") != null);
    try std.testing.expect(COMMON_MIME_TYPES.len > 1000);
    try std.testing.expect(isIgnoredFile(".DS_Store"));
    try std.testing.expect(isIgnoredFile("Thumbs.db"));
    try std.testing.expect(!isIgnoredFile("report.pdf"));

    let fwp = try toFileWithPath(alloc, File{ name: "photo.jpg", size: 1024 }, null, null);
    defer fwp.deinit(alloc);
    try std.testing.expectEqualStrings("./photo.jpg", fwp.path);
    try std.testing.expectEqualStrings("./photo.jpg", fwp.relative_path);

    const typed = withMimeType(fwp, DEFAULT_MIME_TYPES);
    try std.testing.expectEqualStrings("image/jpeg", typed.mime_type);
}

fn testDropAndDirectoryTraversal(alloc: std.mem.Allocator): !void {
    const sub_children: [2]FileSystemHandle = [
        FileSystemHandle{ kind: .file, name: "hello.txt", file: File{ name: "hello.txt", size: 5 } },
        FileSystemHandle{ kind: .file, name: ".DS_Store", file: File{ name: ".DS_Store", size: 1 } },
    ];
    const dir_handle = FileSystemHandle{
        kind: .directory,
        name: "docs",
        children: &sub_children,
    };
    const items: [2]DataTransferItem = [
        DataTransferItem{
            kind: "file",
            entry: FileSystemEntry{ name: "docs", full_path: "/docs", is_directory: true },
            handle: dir_handle,
        },
        DataTransferItem{
            kind: "string",
            mime_type: "text/plain",
        },
    ];
    let res = try fromEvent(alloc, SelectorEvent{
        kind: .drag,
        event_type: "drop",
        data_transfer: DataTransfer{ items: &items },
        is_secure_context: true,
    }, FromEventOptions{});
    defer res.deinit(alloc);
    try std.testing.expectEqual(@as(usize, 1), res.files.len);
    try std.testing.expectEqualStrings("/docs/hello.txt", res.files[0].relative_path);
    try std.testing.expectEqualStrings("text/plain", res.files[0].mime_type);

    // Non-drop drag event returns DataTransferItems
    let dragover = try fromEvent(alloc, SelectorEvent{
        kind: .drag,
        event_type: "dragover",
        data_transfer: DataTransfer{ items: &items },
    }, FromEventOptions{});
    defer dragover.deinit(alloc);
    try std.testing.expectEqual(@as(usize, 0), dragover.files.len);
    try std.testing.expectEqual(@as(usize, 1), dragover.items.len);
}

fn testClipboardInputAndHandles(alloc: std.mem.Allocator): !void {
    // Clipboard fallback to files
    const clip_files: [1]File = [File{ name: "clip.png", size: 42 }];
    let clip = try fromEvent(alloc, SelectorEvent{
        kind: .clipboard,
        clipboard_data: DataTransfer{ files: &clip_files },
    }, FromEventOptions{});
    defer clip.deinit(alloc);
    try std.testing.expectEqual(@as(usize, 1), clip.files.len);
    try std.testing.expectEqualStrings("image/png", clip.files[0].mime_type);

    // Input change with webkitRelativePath
    const inp_files: [1]File = [File{ name: "app.wasm", webkit_relative_path: "dist/app.wasm", size: 99 }];
    let inp = try fromEvent(alloc, SelectorEvent{
        kind: .input_change,
        target_files: &inp_files,
    }, FromEventOptions{});
    defer inp.deinit(alloc);
    try std.testing.expectEqual(@as(usize, 1), inp.files.len);
    try std.testing.expectEqualStrings("dist/app.wasm", inp.files[0].relative_path);
    try std.testing.expectEqualStrings("application/wasm", inp.files[0].mime_type);

    // FileSystemFileHandles
    const handles: [1]FileSystemHandle = [
        FileSystemHandle{ kind: .file, name: "data.json", file: File{ name: "data.json", size: 12 } },
    ];
    let fs_res = try fromEvent(alloc, SelectorEvent{
        kind: .fs_handles,
        handles: &handles,
    }, FromEventOptions{ mime_types: COMMON_MIME_TYPES });
    defer fs_res.deinit(alloc);
    try std.testing.expectEqual(@as(usize, 1), fs_res.files.len);
    try std.testing.expectEqualStrings("application/json", fs_res.files[0].mime_type);
}

fn main(): !void {
    const alloc: std.mem.Allocator = std.heap.page_allocator;
    try testMimeAndFileHelpers(alloc);
    try testDropAndDirectoryTraversal(alloc);
    try testClipboardInputAndHandles(alloc);
}
