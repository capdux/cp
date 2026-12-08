import {
    RpasswordError,
    PasswordFeedback,
    ConfigBuilder,
    FeedbackState,
    SafeBuffer,
    PlatformBackend,
    readPasswordWithConfig,
    promptPasswordWithConfig,
    readPasswordFromBufRead,
    promptPasswordFromBufRead,
    fixLineIssues,
    zeroizeBytes,
    countUtf8Chars,
} from "../../packages/rpassword/src/index.cp";
const std = @import("std");

fn main(): !void {
    const alloc = std.heap.page_allocator;

    // 1. FeedbackState: Mask('*') with multi-byte UTF-8 and backspace
    {
        let st = FeedbackState.init(alloc, PasswordFeedback.mask('*'), true);
        defer st.deinit();

        const o1 = try st.pushChar('a');
        defer alloc.free(o1);
        try std.testing.expectEqualStrings("*", o1);

        const o2 = try st.pushChar('b');
        defer alloc.free(o2);
        try std.testing.expectEqualStrings("*", o2);

        const o3 = try st.pushChar(0x1F6B2); // bicycle emoji
        defer alloc.free(o3);
        try std.testing.expectEqualStrings("*", o3);

        const o4 = try st.pushChar(0x1F6B2);
        defer alloc.free(o4);
        try std.testing.expectEqualStrings("*", o4);

        const op = try st.popChar();
        defer alloc.free(op);
        try std.testing.expectEqualStrings("\x08 \x08", op);

        const pw = try st.intoPassword();
        defer alloc.free(pw);
        try std.testing.expectEqualStrings("ab\xF0\x9F\x9A\xB2", pw);
    }

    // 2. FeedbackState: PartialMask('*', 2) + Ctrl-W + Ctrl-U
    {
        let st = FeedbackState.init(alloc, PasswordFeedback.partialMask('*', 2), true);
        defer st.deinit();

        const p1 = try st.pushChar('p'); defer alloc.free(p1);
        const p2 = try st.pushChar('a'); defer alloc.free(p2);
        const p3 = try st.pushChar('s'); defer alloc.free(p3);
        const p4 = try st.pushChar(' '); defer alloc.free(p4);
        const p5 = try st.pushChar('w'); defer alloc.free(p5);
        const p6 = try st.pushChar('2'); defer alloc.free(p6);
        try std.testing.expectEqualStrings("p", p1);
        try std.testing.expectEqualStrings("a", p2);
        try std.testing.expectEqualStrings("*", p3);

        const cw = try st.clearTilLastSpace();
        defer alloc.free(cw);
        try std.testing.expectEqualStrings("\x08 \x08\x08 \x08", cw);

        const pw = try st.intoPassword();
        defer alloc.free(pw);
        try std.testing.expectEqualStrings("pas ", pw);
    }

    // 3. ConfigBuilder + promptPasswordWithConfig with inputData, outputBuffer, escape sequences, backspace, Ctrl-U
    {
        let out_buf = SafeBuffer.init(alloc);
        defer out_buf.deinit();

        // Types "wrong", Ctrl-U clears it, then "sec" + arrow key (ESC [ A) + "retX" + DEL + Enter
        const simulated = "wrong\x15sec\x1B[AretX\x7F\n";
        const cfg = ConfigBuilder.new()
            .inputData(simulated)
            .outputBuffer(&out_buf)
            .passwordFeedbackMask('*')
            .withForceTerminalFeedback(true)
            .build();

        const pw = try promptPasswordWithConfig(alloc, "Password: ", cfg);
        defer alloc.free(pw);
        try std.testing.expectEqualStrings("secret", pw);
        try std.testing.expect(std.mem.startsWith(u8, out_buf.asSlice(), "Password: "));
        try std.testing.expect(std.mem.endsWith(u8, out_buf.asSlice(), "\n"));
    }

    // 4. Ctrl-C returns Interrupted (with SIGINT disabled for test), Ctrl-D on empty returns UnexpectedEof
    {
        const cfg_c = ConfigBuilder.new()
            .inputData("abc\x03")
            .outputDiscard()
            .withEmitSigint(false)
            .build();
        try std.testing.expectError(RpasswordError.Interrupted, readPasswordWithConfig(alloc, cfg_c));

        const cfg_d = ConfigBuilder.new()
            .inputData("\x04")
            .outputDiscard()
            .build();
        try std.testing.expectError(RpasswordError.UnexpectedEof, readPasswordWithConfig(alloc, cfg_d));
    }

    // 5. Missing file returns NotFound
    {
        const cfg_missing = ConfigBuilder.new()
            .inputFilePath("/tmp/rpassword_definitely_does_not_exist_99999")
            .outputDiscard()
            .build();
        try std.testing.expectError(RpasswordError.NotFound, readPasswordWithConfig(alloc, cfg_missing));
    }

    // 6. BufRead compatibility + fixLineIssues + zeroizeBytes
    {
        const lines = "first\r\nsecond\n";
        let cur: usize = 0;
        let prompt_out = SafeBuffer.init(alloc);
        defer prompt_out.deinit();

        const r1 = try promptPasswordFromBufRead(alloc, lines, &cur, &prompt_out, "P1: ");
        defer alloc.free(r1);
        const r2 = try readPasswordFromBufRead(alloc, lines, &cur);
        defer alloc.free(r2);
        try std.testing.expectEqualStrings("first", r1);
        try std.testing.expectEqualStrings("second", r2);
        try std.testing.expectEqualStrings("P1: ", prompt_out.asSlice());
        try std.testing.expectEqualStrings("abc", fixLineIssues("abc\r\n"));
        try std.testing.expectEqual(@as(usize, 3), countUtf8Chars("a\xC3\xA9z"));

        let secret: [4]u8 = ['s', 'e', 'c', 'r'];
        zeroizeBytes(secret[0..4]);
        try std.testing.expectEqual(@as(u8, 0), secret[0]);
        try std.testing.expectEqual(@as(u8, 0), secret[3]);
        * = PlatformBackend.current();
    }
}
