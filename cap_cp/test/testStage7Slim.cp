// cap_cp/test/testStage7Slim.cp
// E2E test for `cap slim` (ELF executable strip + zstd-19 pack + SHA-256 + binary_release snippet, 0 bytes leaked).

import std from "std";
import { test, expect_eq } from "cap:test";
import { exists } from "cap:fs";
import { OwnedBytes } from "cap:col";
import { initProjectScaffold } from "../src/projectOps.cp";
import { buildProjectNative } from "../src/nativeBuilder.cp";
import {
    BinaryKind,
    defaultSlimOptions,
    detectBinaryKind,
    slimTarget,
    formatBinaryReleaseSnippet,
} from "../src/slim.cp";
import { ensureDir } from "../src/fastfs.cp";

fn main() {
    test("1. cap slim: detect ELF, strip debug binary, zstd-19 pack, SHA-256 & manifest snippet", () => {
        let gpa = std.heap.DebugAllocator(.{}){};
        {
            const alloc = gpa.allocator();
            const proj_dir = "/tmp/cap_cp_s7_slim_proj";
            const out_dir = "/tmp/cap_cp_s7_slim_out";
            ensureDir(alloc, out_dir) catch {};

            initProjectScaffold(alloc, proj_dir, "slim-demo", "app") catch {
                expect_eq(true, false);
                return;
            };

            // Build Debug binary (contains full debug info so `cap slim` achieves dramatic reduction)
            let bin_path = buildProjectNative(alloc, proj_dir, false, false, false) catch {
                expect_eq(true, false);
                return;
            };
            defer bin_path.~init();
            expect_eq(exists(bin_path.asSlice()), true);
            expect_eq(detectBinaryKind(alloc, bin_path.asSlice()) == BinaryKind.Executable, true);
            expect_eq(detectBinaryKind(alloc, "/tmp/libfoo.so.1.2") == BinaryKind.SharedLib, true);

            let opts = defaultSlimOptions();
            opts.pack_zst = true;
            opts.emit_manifest = true;
            opts.out_dir = out_dir;

            const res = slimTarget(alloc, bin_path.asSlice(), opts) catch {
                expect_eq(true, false);
                return;
            };
            expect_eq(res.files_slimmed, 1);
            expect_eq(res.bytes_before > res.bytes_after, true);
            expect_eq(res.archive_bytes > 0, true);
            expect_eq(res.archive_bytes < res.bytes_after, true);
            expect_eq(res.archive_sha256.asSlice().len, 64);
            expect_eq(exists(res.archive_path.asSlice()), true);

            let snip = formatBinaryReleaseSnippet(alloc, "slim-demo-linux-x86_64.tar.zst", res.archive_sha256.asSlice()) catch {
                expect_eq(true, false);
                return;
            };
            defer snip.~init();
            expect_eq(std.mem.indexOf(u8, snip.asSlice(), "\"binary_release\"") != null, true);
            expect_eq(std.mem.indexOf(u8, snip.asSlice(), res.archive_sha256.asSlice()) != null, true);
        }
        expect_eq(gpa.deinit() == .ok, true);
    });
}
