// End-to-end native C engine smoke test for @cap/dav1d (VideoLAN dav1d v1.5.4)

const std = @import("std");
import { test, expect, expect_eq } from "cap:test";
import {
    Dav1dDecoder,
    version,
    versionApi,
    cp_dav1d_open,
    cp_dav1d_flush,
    cp_dav1d_close,
} from "@cap/dav1d";

test("1. @cap/dav1d — version() and versionApi() report valid dav1d 1.x build", () => {
    const ver = version();
    expect(ver.len > 0).toBe(true);
    expect(std.mem.startsWith(u8, ver, "1.")).toBe(true);

    const api = versionApi();
    expect(api > 0).toBe(true);
});

test("2. @cap/dav1d — Dav1dDecoder open, isOpen, flush & RAII close lifecycle", () => {
    // Auto-detect threads (0), low-latency frame delay (1)
    {
        let decoder = Dav1dDecoder.open(0, 1)?;
        expect(decoder.isOpen()).toBe(true);
        decoder.flush();
        expect(decoder.isOpen()).toBe(true);
    }

    // Explicit multi-thread open (2 threads, max_frame_delay = 2) + multiple flushes
    {
        let decoder = Dav1dDecoder.open(2, 2)?;
        expect(decoder.isOpen()).toBe(true);
        decoder.flush();
        decoder.flush();
        expect(decoder.isOpen()).toBe(true);
    }
});

test("3. @cap/dav1d — raw C FFI open/flush/close and null-handle safety", () => {
    unsafe {
        // Null handles must be safely ignored by the C shim
        cp_dav1d_flush(null);
        cp_dav1d_close(null);

        // Out-of-range parameters clamp safely to dav1d defaults and still open/close cleanly
        let raw = cp_dav1d_open(-1, -1);
        expect(raw != null).toBe(true);
        cp_dav1d_flush(raw);
        cp_dav1d_close(raw);
    }
});
