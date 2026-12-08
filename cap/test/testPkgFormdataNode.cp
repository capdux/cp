import { writeFileSync, remove } from "cap:fs";
import {
    FormDataError,
    isValidMimeType,
    BlobOptions,
    FileOptions,
    Blob,
    File,
    isBlobTag,
    isFileTag,
    FileFromPathOptions,
    fileFromPathSync,
    fileFromPath,
    FormData,
    contentTypeHeader,
} from "../../packages/formdata-node/src/index.cp";
const std = @import("std");

fn main(): !void {
    const alloc = std.heap.page_allocator;

    // 1. Blob: creation, MIME normalization, negative slice, text, streamChunks
    {
        try std.testing.expect(isValidMimeType("text/plain; charset=utf-8"));
        try std.testing.expect(!isValidMimeType("text/\x01plain"));

        const parts: [2][]const u8 = ["Hello, ", "FormData!"];
        let b = try Blob.fromSlices(alloc, &parts, BlobOptions{ mime_type: "TEXT/PLAIN" });
        defer b.deinit(alloc);
        try std.testing.expectEqual(@as(usize, 16), b.size());
        try std.testing.expectEqualStrings("text/plain", b.contentType());
        try std.testing.expect(isBlobTag(b.toStringTag()));
        try std.testing.expect(!isFileTag(b.toStringTag()));

        const txt = try b.text(alloc);
        defer alloc.free(txt);
        try std.testing.expectEqualStrings("Hello, FormData!", txt);

        let sliced = try b.slice(alloc, -9, -1, "text/plain");
        defer sliced.deinit(alloc);
        const stxt = try sliced.text(alloc);
        defer alloc.free(stxt);
        try std.testing.expectEqualStrings("FormData", stxt);

        const chunks = try b.streamChunks(alloc, 5);
        defer {
            for (ci of 0..chunks.len) { alloc.free(chunks[ci]); }
            alloc.free(chunks);
        }
        try std.testing.expectEqual(@as(usize, 4), chunks.len);
        try std.testing.expectEqualStrings("Hello", chunks[0]);
    }

    // 2. File: name, lastModified, webkitRelativePath, clone
    {
        let f = try File.fromString(alloc, "abc123", "hello.txt", FileOptions{
            mime_type: "text/plain",
            last_modified: 1700000000000,
        });
        defer f.deinit(alloc);
        try std.testing.expectEqualStrings("hello.txt", f.name);
        try std.testing.expectEqual(@as(usize, 6), f.size());
        try std.testing.expectEqual(@as(i64, 1700000000000), f.last_modified);
        try std.testing.expectEqualStrings("", f.webkitRelativePath());
        try std.testing.expect(isFileTag(f.toStringTag()));
    }

    // 3. fileFromPathSync / fileFromPath (lazy file-backed File + slice)
    {
        const tmp_path = "/tmp/test_formdata_node_cp.txt";
        writeFileSync(tmp_path, "0123456789abcdef");
        defer remove(tmp_path);

        let f = try fileFromPathSync(alloc, tmp_path, FileFromPathOptions{ mime_type: "text/plain" });
        defer f.deinit(alloc);
        try std.testing.expectEqualStrings("test_formdata_node_cp.txt", f.name);
        try std.testing.expectEqual(@as(usize, 16), f.size());

        const full = try f.text(alloc);
        defer alloc.free(full);
        try std.testing.expectEqualStrings("0123456789abcdef", full);

        let sub = try f.slice(alloc, 4, 10, "text/plain");
        defer sub.deinit(alloc);
        const sub_txt = try sub.text(alloc);
        defer alloc.free(sub_txt);
        try std.testing.expectEqualStrings("456789", sub_txt);

        let f2 = try fileFromPath(alloc, tmp_path, FileFromPathOptions{ filename: "custom.bin" });
        defer f2.deinit(alloc);
        try std.testing.expectEqualStrings("custom.bin", f2.name);

        try std.testing.expectError(FormDataError.FileNotFound, fileFromPathSync(alloc, "/tmp/nonexistent_fd_xyz.bin", FileFromPathOptions{}));
    }

    // 4. FormData: append, set, get, getAll, has, delete, keys, entries, multipart encoding
    {
        let fd = FormData.init();
        defer fd.deinit(alloc);

        try fd.append(alloc, "field", "one");
        try fd.append(alloc, "field", "two");
        try std.testing.expect(fd.has("field"));
        try std.testing.expectEqualStrings("one", fd.get("field").?.text);
        try std.testing.expectEqual(@as(usize, 2), fd.getAll("field").len);

        try fd.set(alloc, "field", "replaced");
        try std.testing.expectEqual(@as(usize, 1), fd.getAll("field").len);
        try std.testing.expectEqualStrings("replaced", fd.get("field").?.text);

        let b = try Blob.fromString(alloc, "blob-body", BlobOptions{ mime_type: "text/plain" });
        defer b.deinit(alloc);
        try fd.appendBlob(alloc, "upload", b, null);
        const uploaded = fd.get("upload").?;
        try std.testing.expect(uploaded.isFile());
        try std.testing.expectEqualStrings("blob", uploaded.file.name);

        let f = try File.fromString(alloc, "file-body", "orig.txt", FileOptions{ mime_type: "text/plain" });
        defer f.deinit(alloc);
        try fd.appendFile(alloc, "doc", f, "renamed.txt");
        try std.testing.expectEqualStrings("renamed.txt", fd.get("doc").?.file.name);

        const ks = try fd.keys(alloc);
        defer alloc.free(ks);
        try std.testing.expectEqual(@as(usize, 3), ks.len);
        try std.testing.expectEqual(@as(usize, 3), fd.entryCount());

        const ents = try fd.entries(alloc);
        defer alloc.free(ents);
        try std.testing.expectEqual(@as(usize, 3), ents.len);

        const mp = try fd.encodeMultipart(alloc, "----CPBoundary123");
        defer alloc.free(mp);
        try std.testing.expect(std.mem.indexOf(u8, mp, "name=\"field\"\r\n\r\nreplaced\r\n") != null);
        try std.testing.expect(std.mem.indexOf(u8, mp, "filename=\"renamed.txt\"") != null);
        try std.testing.expect(std.mem.indexOf(u8, mp, "file-body") != null);
        try std.testing.expect(std.mem.endsWith(u8, mp, "------CPBoundary123--\r\n"));

        const cth = try contentTypeHeader(alloc, "----CPBoundary123");
        defer alloc.free(cth);
        try std.testing.expectEqualStrings("multipart/form-data; boundary=----CPBoundary123", cth);

        fd.delete(alloc, "field");
        try std.testing.expect(!fd.has("field"));
        try std.testing.expectEqual(@as(usize, 2), fd.entryCount());
    }
}
