import { writeFileSync, remove } from "cap:fs";
import {
    SourceFile,
    ErrorParser,
    ErrorInput,
    YouchParserOptions,
    ParsedError,
    StackFrame,
    SourceContent,
    FrameType,
    FileType,
    toUnixSlash,
    fileUrlToPath,
    getFrameType,
    getFrameSourceType,
    DEFAULT_HELP_HINT,
} from "../../packages/youch-core/src/index.cp";
const std = @import("std");

fn customParser(input: ErrorInput): ErrorInput {
    return ErrorInput{
        name: input.name,
        message: input.message,
        stack: input.stack,
        hint: input.hint,
        help: input.help,
        code: input.code orelse "E_CUSTOM",
        cause: input.cause,
        is_syntax_error: input.is_syntax_error,
        is_non_error: input.is_non_error,
    };
}

fn customTransformer(parsed: *ParsedError, _: ErrorInput) {
    if (parsed.hint == null) {
        parsed.hint = "transformed hint";
    }
}

fn mockSourceLoader(_: std.mem.Allocator, frame: StackFrame): SourceContent? {
    const fname = frame.file_name orelse return null;
    if (std.mem.eql(u8, fname, "/virtual/app.js")) {
        return SourceContent{
            contents: "line1\nline2\nline3\nline4\nline5\nline6\nline7\n",
            owned: false,
        };
    }
    return null;
}

fn main(): !void {
    const alloc = std.heap.page_allocator;

    // 1. SourceFile slicing around line numbers
    {
        let sf = SourceFile.init("a\nb\nc\nd\ne\nf\ng\nh\ni\nj\nk\nl\nm\nn\no", false);
        const chunks_opt = try sf.slice(alloc, 11, 7);
        try std.testing.expect(chunks_opt != null);
        const chunks = chunks_opt.?;
        defer alloc.free(chunks);
        try std.testing.expectEqual(@as(usize, 7), chunks.len);
        try std.testing.expectEqual(@as(usize, 8), chunks[0].line_number);
        try std.testing.expectEqualStrings("h", chunks[0].chunk);
        try std.testing.expectEqual(@as(usize, 14), chunks[6].line_number);
        try std.testing.expectEqualStrings("n", chunks[6].chunk);
    }

    // 2. Path normalization & frame classification
    {
        const unix = try toUnixSlash(alloc, "C:\\app\\src\\index.ts");
        defer alloc.free(unix);
        try std.testing.expectEqualStrings("C:/app/src/index.ts", unix);

        const url_path = try fileUrlToPath(alloc, "file:///home/user/my%20app/index.js");
        defer alloc.free(url_path);
        try std.testing.expectEqualStrings("/home/user/my app/index.js", url_path);

        try std.testing.expectEqual(FrameType.native, getFrameType("node:internal/modules/cjs/loader"));
        try std.testing.expectEqual(FrameType.native, getFrameType("native"));
        try std.testing.expectEqual(FrameType.module, getFrameType("/app/node_modules/foo/index.js"));
        try std.testing.expectEqual(FrameType.app, getFrameType("/app/src/main.js"));
        try std.testing.expectEqual(FileType.http, getFrameSourceType("http://localhost:3000/app.js"));
        try std.testing.expectEqual(FileType.https, getFrameSourceType("https://cdn.example.com/a.js"));
        try std.testing.expectEqual(FileType.fs, getFrameSourceType("/app/src/main.js"));
    }

    // 3. Full ErrorParser with FS source loader, SyntaxError, offset, parser & transformer
    {
        const tmp_file = "/tmp/test_youch_core_sample.js";
        writeFileSync(tmp_file, "const a = 1;\nconst b = 2;\nthrow new Error('boom');\nconst c = 3;\nconst d = 4;\n");
        defer remove(tmp_file);

        let parser = ErrorParser.init(alloc, YouchParserOptions{ frame_source_buffer: 5 });
        defer parser.deinit(alloc);
        try parser.useParser(alloc, customParser);
        try parser.useTransformer(alloc, customTransformer);

        const stack = "Error: boom\n    at run (/tmp/test_youch_core_sample.js:3:7)\n    at Module._compile (node:internal/modules/cjs/loader:1200:14)\n";
        let parsed = try parser.parse(alloc, ErrorInput{
            name: "Error",
            message: "boom",
            stack: stack,
        });
        defer parsed.deinit(alloc);

        try std.testing.expectEqualStrings("boom", parsed.message);
        try std.testing.expectEqualStrings("E_CUSTOM", parsed.code.?);
        try std.testing.expectEqualStrings("transformed hint", parsed.hint.?);
        try std.testing.expectEqual(@as(usize, 2), parsed.frames.len);
        try std.testing.expectEqual(FrameType.app, parsed.frames[0].frame_type.?);
        try std.testing.expectEqual(FrameType.native, parsed.frames[1].frame_type.?);
        try std.testing.expect(parsed.frames[0].source != null);
        try std.testing.expectEqualStrings("throw new Error('boom');", parsed.frames[0].source.?[2].chunk);
    }

    // 4. Custom source loader + non-error default help hint + SyntaxError first-line frame
    {
        let parser = ErrorParser.init(alloc, YouchParserOptions{ frame_source_buffer: 3 });
        defer parser.deinit(alloc);
        parser.defineSourceLoader(mockSourceLoader);

        let parsed = try parser.parse(alloc, ErrorInput{
            name: "SyntaxError",
            message: "Unexpected token",
            stack: "/virtual/app.js:4\nconst x = ;\n",
            is_syntax_error: true,
            is_non_error: true,
        });
        defer parsed.deinit(alloc);

        try std.testing.expectEqualStrings(DEFAULT_HELP_HINT, parsed.hint.?);
        try std.testing.expect(parsed.frames.len >= 1);
        try std.testing.expectEqual(@as(usize, 4), parsed.frames[0].line_number.?);
        try std.testing.expect(parsed.frames[0].source != null);
        try std.testing.expectEqual(@as(usize, 3), parsed.frames[0].source.?.len);
    }

    std.debug.print("testPkgYouchCore: ALL PASSED\n", .{});
}
