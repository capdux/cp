// End-to-end test suite for @cap/patch (Codex V4A + Unified Diff apply_patch engine)

const std = @import("std");
import { test, expect, expect_eq } from "cap:test";
import {
    PatchError,
    PatchLineKind,
    PatchOpKind,
    PatchActionKind,
    PatchLine,
    PatchHunk,
    PatchOp,
    ParsedPatch,
    VfsFile,
    PatchStats,
    PatchPlan,
    validateRelativePath,
    parseV4aPatch,
    parseUnifiedDiff,
    parsePatch,
    applyUpdateHunks,
    applyPatchInMemory,
    applyPatchToDir,
} from "@cap/patch";

test("1. @cap/patch — Parse & apply Add / Update / Move / Delete in-memory", () => {
    const alloc = std.heap.page_allocator;

    const patch_src =
        "*** Begin Patch\n" ++
        "*** Add File: src/hello.cp\n" ++
        "+pub fn greet(): string {\n" ++
        "+    return \"hello\";\n" ++
        "+}\n" ++
        "*** Update File: src/math.cp\n" ++
        "@@ pub fn add\n" ++
        " pub fn add(a: i32, b: i32): i32 {\n" ++
        "-    return a - b;\n" ++
        "+    return a + b;\n" ++
        " }\n" ++
        "*** Update File: src/old_name.cp\n" ++
        "*** Move to: src/new_name.cp\n" ++
        "@@\n" ++
        "-const VERSION = 1;\n" ++
        "+const VERSION = 2;\n" ++
        "*** Delete File: src/obsolete.cp\n" ++
        "*** End Patch\n";

    let parsed = parseV4aPatch(alloc, patch_src)?;
    defer parsed.deinit();

    expect_eq(parsed.opCount(), 4 as usize);

    const vfs: [VfsFile; 3] = [
        VfsFile {
            path: "src/math.cp",
            content: "pub fn add(a: i32, b: i32): i32 {\n    return a - b;\n}\n",
        },
        VfsFile {
            path: "src/old_name.cp",
            content: "const VERSION = 1;\n",
        },
        VfsFile {
            path: "src/obsolete.cp",
            content: "// old line 1\n// old line 2\n",
        },
    ];

    let plan = applyPatchInMemory(alloc, vfs[0..], &parsed)?;
    defer plan.deinit();

    // Verify stats
    expect_eq(plan.stats.files_added, 1 as usize);
    expect_eq(plan.stats.files_updated, 2 as usize);
    expect_eq(plan.stats.files_moved, 1 as usize);
    expect_eq(plan.stats.files_deleted, 1 as usize);
    expect_eq(plan.stats.lines_added, 5 as usize);   // 3 added file + 1 math + 1 move
    expect_eq(plan.stats.lines_removed, 4 as usize); // 1 math + 1 move + 2 deleted file

    // Verify resulting VFS files
    expect_eq(plan.fileCount(), 3 as usize);
    expect(plan.hasFile("src/hello.cp")).toBe(true);
    expect(plan.hasFile("src/math.cp")).toBe(true);
    expect(plan.hasFile("src/new_name.cp")).toBe(true);
    expect(plan.hasFile("src/old_name.cp")).toBe(false);
    expect(plan.hasFile("src/obsolete.cp")).toBe(false);

    expect(std.mem.eql(u8, plan.getFile("src/hello.cp").?, "pub fn greet(): string {\n    return \"hello\";\n}\n")).toBe(true);
    expect(std.mem.eql(u8, plan.getFile("src/math.cp").?, "pub fn add(a: i32, b: i32): i32 {\n    return a + b;\n}\n")).toBe(true);
    expect(std.mem.eql(u8, plan.getFile("src/new_name.cp").?, "const VERSION = 2;\n")).toBe(true);
});

test("2. @cap/patch — Multi-hunk update + *** End of File anchor + context hint disambiguation", () => {
    const alloc = std.heap.page_allocator;

    const original =
        "fn alpha(): i32 {\n" ++
        "    return 0;\n" ++
        "}\n" ++
        "\n" ++
        "fn beta(): i32 {\n" ++
        "    return 0;\n" ++
        "}\n" ++
        "\n" ++
        "// marker\n" ++
        "const TAIL = 1;\n" ++
        "// filler\n" ++
        "// marker\n" ++
        "const TAIL = 1;\n";

    const patch_src =
        "*** Begin Patch\n" ++
        "*** Update File: lib.cp\n" ++
        "@@ fn beta(): i32 {\n" ++
        "     return 0;\n" ++
        "-}\n" ++
        "+    // beta updated\n" ++
        "+}\n" ++
        "@@\n" ++
        " // marker\n" ++
        "-const TAIL = 1;\n" ++
        "+const TAIL = 99;\n" ++
        "*** End of File\n" ++
        "*** End Patch\n";

    let parsed = parseV4aPatch(alloc, patch_src)?;
    defer parsed.deinit();

    const op = parsed.getOp(0).?;
    expect_eq(op.hunks.items.len, 2 as usize);
    expect(op.hunks.items[1].end_of_file).toBe(true);

    const updated = applyUpdateHunks(alloc, original, op.hunks.items)?;
    defer alloc.free(updated);

    const expected =
        "fn alpha(): i32 {\n" ++
        "    return 0;\n" ++
        "}\n" ++
        "\n" ++
        "fn beta(): i32 {\n" ++
        "    return 0;\n" ++
        "    // beta updated\n" ++
        "}\n" ++
        "\n" ++
        "// marker\n" ++
        "const TAIL = 1;\n" ++
        "// filler\n" ++
        "// marker\n" ++
        "const TAIL = 99;\n";

    expect(std.mem.eql(u8, updated, expected)).toBe(true);
});

test("3. @cap/patch — Fuzzy whitespace fallback (Tier 2 trimRight & Tier 3 trim) preserving context", () => {
    const alloc = std.heap.page_allocator;

    // Tier 2: original has trailing spaces/tabs; patch has trimmed lines.
    const orig_t2 =
        "fn compute(): i32 {   \n" ++
        "    let x = 1;  \t\n" ++
        "    return x;  \n" ++
        "}\n";

    const patch_t2 =
        "*** Begin Patch\n" ++
        "*** Update File: t2.cp\n" ++
        "@@\n" ++
        " fn compute(): i32 {\n" ++
        "-    let x = 1;\n" ++
        "+    let x = 42;\n" ++
        "     return x;\n" ++
        "*** End Patch\n";

    let parsed_t2 = parseV4aPatch(alloc, patch_t2)?;
    defer parsed_t2.deinit();
    const out_t2 = applyUpdateHunks(alloc, orig_t2, parsed_t2.getOp(0).?.hunks.items)?;
    defer alloc.free(out_t2);

    // Context lines keep their original trailing whitespace intact!
    const expected_t2 =
        "fn compute(): i32 {   \n" ++
        "    let x = 42;\n" ++
        "    return x;  \n" ++
        "}\n";
    expect(std.mem.eql(u8, out_t2, expected_t2)).toBe(true);

    // Tier 3: original has extra leading indentation; patch has shallower indentation.
    const orig_t3 =
        "class Box {\n" ++
        "        fn value(): i32 {\n" ++
        "            return 7;\n" ++
        "        }\n" ++
        "}\n";

    const patch_t3 =
        "*** Begin Patch\n" ++
        "*** Update File: t3.cp\n" ++
        "@@\n" ++
        " fn value(): i32 {\n" ++
        "-    return 7;\n" ++
        "+            return 77;\n" ++
        " }\n" ++
        "*** End Patch\n";

    let parsed_t3 = parseV4aPatch(alloc, patch_t3)?;
    defer parsed_t3.deinit();
    const out_t3 = applyUpdateHunks(alloc, orig_t3, parsed_t3.getOp(0).?.hunks.items)?;
    defer alloc.free(out_t3);

    // Surrounding indented context lines are preserved verbatim!
    const expected_t3 =
        "class Box {\n" ++
        "        fn value(): i32 {\n" ++
        "            return 77;\n" ++
        "        }\n" ++
        "}\n";
    expect(std.mem.eql(u8, out_t3, expected_t3)).toBe(true);

    // Non-matching hunk must return HunkContextNotFound (never silently corrupt)
    const bad_patch =
        "*** Begin Patch\n" ++
        "*** Update File: t3.cp\n" ++
        "@@\n" ++
        " fn nonexistent(): i32 {\n" ++
        "-    return 999;\n" ++
        "+    return 0;\n" ++
        "*** End Patch\n";
    let parsed_bad = parseV4aPatch(alloc, bad_patch)?;
    defer parsed_bad.deinit();

    let got_not_found = false;
    let _res = applyUpdateHunks(alloc, orig_t3, parsed_bad.getOp(0).?.hunks.items) catch |e| {
        if (std.mem.eql(u8, @errorName(e), "HunkContextNotFound")) {
            got_not_found = true;
        }
        alloc.alloc(u8, 0) catch unreachable
    };
    alloc.free(_res);
    expect(got_not_found).toBe(true);
});

test("4. @cap/patch — Path-traversal rejection, malformed envelopes, & atomic rollback on invalid second hunk", () => {
    const alloc = std.heap.page_allocator;

    // 4a. Direct path traversal checks
    const bad_paths: [[]const u8; 7] = [
        "../secret.txt",
        "a/../../escape.txt",
        "/etc/passwd",
        "\\windows\\system32",
        "C:\\evil.txt",
        "dir/",
        ".",
    ];
    let i: usize = 0;
    while (i < bad_paths.len) {
        let rejected = false;
        validateRelativePath(bad_paths[i]) catch |e| {
            if (std.mem.eql(u8, @errorName(e), "PathTraversal")) {
                rejected = true;
            }
        };
        expect(rejected).toBe(true);
        i += 1;
    }

    // Empty path -> EmptyPath
    let empty_rejected = false;
    validateRelativePath("   ") catch |e| {
        if (std.mem.eql(u8, @errorName(e), "EmptyPath")) {
            empty_rejected = true;
        }
    };
    expect(empty_rejected).toBe(true);

    // 4b. Parser rejects traversal in Add File / Move to
    const trav_patch =
        "*** Begin Patch\n" ++
        "*** Add File: ../../pwn.txt\n" ++
        "+bad\n" ++
        "*** End Patch\n";
    let trav_err = false;
    if (p := parseV4aPatch(alloc, trav_patch) catch |e| {
        if (std.mem.eql(u8, @errorName(e), "PathTraversal")) {
            trav_err = true;
        }
        null
    }) {
        expect(p.opCount() == 0).toBe(false);
    }
    expect(trav_err).toBe(true);

    // 4c. Missing envelope -> InvalidEnvelope
    let env_err = false;
    if (p := parseV4aPatch(alloc, "*** Add File: a.txt\n+hi\n") catch |e| {
        if (std.mem.eql(u8, @errorName(e), "InvalidEnvelope")) {
            env_err = true;
        }
        null
    }) {
        expect(p.opCount() == 0).toBe(false);
    }
    expect(env_err).toBe(true);

    // 4d. Atomic rollback: File 1 succeeds, File 2 hunk fails -> entire transaction fails cleanly
    const partial_fail_patch =
        "*** Begin Patch\n" ++
        "*** Update File: a.txt\n" ++
        "@@\n" ++
        "-hello\n" ++
        "+world\n" ++
        "*** Update File: b.txt\n" ++
        "@@\n" ++
        "-this line does not exist\n" ++
        "+replacement\n" ++
        "*** End Patch\n";

    let parsed = parseV4aPatch(alloc, partial_fail_patch)?;
    defer parsed.deinit();

    const vfs: [VfsFile; 2] = [
        VfsFile { path: "a.txt", content: "hello\n" },
        VfsFile { path: "b.txt", content: "actual content\n" },
    ];

    let atomic_failed = false;
    if (plan_opt := applyPatchInMemory(alloc, vfs[0..], &parsed) catch |e| {
        if (std.mem.eql(u8, @errorName(e), "HunkContextNotFound")) {
            atomic_failed = true;
        }
        null
    }) {
        expect(plan_opt.fileCount() == 0).toBe(false);
    }
    expect(atomic_failed).toBe(true);
});

test("5. @cap/patch — Unified Diff parser & auto-detect parsePatch", () => {
    const alloc = std.heap.page_allocator;

    const udiff =
        "diff --git a/app.cp b/app.cp\n" ++
        "--- a/app.cp\n" ++
        "+++ b/app.cp\n" ++
        "@@ -1,3 +1,3 @@ fn main\n" ++
        " fn main() {\n" ++
        "-    print(\"old\");\n" ++
        "+    print(\"new\");\n" ++
        " }\n" ++
        "--- /dev/null\n" ++
        "+++ b/added.cp\n" ++
        "@@ -0,0 +1,2 @@\n" ++
        "+const X = 1;\n" ++
        "+const Y = 2;\n";

    let parsed = parsePatch(alloc, udiff)?;
    defer parsed.deinit();
    expect_eq(parsed.opCount(), 2 as usize);

    const vfs: [VfsFile; 1] = [
        VfsFile { path: "app.cp", content: "fn main() {\n    print(\"old\");\n}\n" },
    ];

    let plan = applyPatchInMemory(alloc, vfs[0..], &parsed)?;
    defer plan.deinit();

    expect_eq(plan.stats.files_updated, 1 as usize);
    expect_eq(plan.stats.files_added, 1 as usize);
    expect(std.mem.eql(u8, plan.getFile("app.cp").?, "fn main() {\n    print(\"new\");\n}\n")).toBe(true);
    expect(std.mem.eql(u8, plan.getFile("added.cp").?, "const X = 1;\nconst Y = 2;\n")).toBe(true);
});

test("6. @cap/patch — applyPatchToDir atomic disk commit & rollback on failed hunk", () => {
    const alloc = std.heap.page_allocator;
    const io = std.Io.Threaded.global_single_threaded.io();
    const cwd = std.Io.Dir.cwd();
    const tmp_root = "temp/cap_patch_atomic_test_dir";

    cwd.deleteTree(io, tmp_root) catch {};
    cwd.createDirPath(io, tmp_root) catch unreachable;
    defer cwd.deleteTree(io, tmp_root) catch {};

    {
        let dir = cwd.openDir(io, tmp_root, .{}) catch unreachable;
        defer dir.close(io);
        dir.writeFile(io, .{ .sub_path = "keep.txt", .data = "line1\nline2\n" }) catch unreachable;
        dir.writeFile(io, .{ .sub_path = "drop.txt", .data = "bye\n" }) catch unreachable;
    }

    // 6a. Failing patch must NOT touch keep.txt on disk (atomic pre-validation)
    const bad_disk_patch =
        "*** Begin Patch\n" ++
        "*** Update File: keep.txt\n" ++
        "@@\n" ++
        "-line1\n" ++
        "+MUTATED\n" ++
        "*** Update File: drop.txt\n" ++
        "@@\n" ++
        "-nonexistent\n" ++
        "+nope\n" ++
        "*** End Patch\n";

    let parsed_bad = parseV4aPatch(alloc, bad_disk_patch)?;
    defer parsed_bad.deinit();

    let rollback_ok = false;
    let _st = applyPatchToDir(alloc, tmp_root, &parsed_bad) catch |e| {
        if (std.mem.eql(u8, @errorName(e), "HunkContextNotFound")) {
            rollback_ok = true;
        }
        PatchStats {}
    };
    expect(rollback_ok).toBe(true);

    // Verify keep.txt was untouched!
    {
        let dir = cwd.openDir(io, tmp_root, .{}) catch unreachable;
        defer dir.close(io);
        const after_fail = dir.readFileAlloc(io, "keep.txt", alloc, .limited(4096)) catch unreachable;
        defer alloc.free(after_fail);
        expect(std.mem.eql(u8, after_fail, "line1\nline2\n")).toBe(true);
    }

    // 6b. Valid patch commits nested Add + Update + Delete cleanly
    const good_disk_patch =
        "*** Begin Patch\n" ++
        "*** Add File: nested/sub/new.txt\n" ++
        "+created\n" ++
        "*** Update File: keep.txt\n" ++
        "@@\n" ++
        " line1\n" ++
        "-line2\n" ++
        "+line2_updated\n" ++
        "*** Delete File: drop.txt\n" ++
        "*** End Patch\n";

    let parsed_good = parseV4aPatch(alloc, good_disk_patch)?;
    defer parsed_good.deinit();

    const stats = applyPatchToDir(alloc, tmp_root, &parsed_good)?;
    expect_eq(stats.files_added, 1 as usize);
    expect_eq(stats.files_updated, 1 as usize);
    expect_eq(stats.files_deleted, 1 as usize);

    {
        let dir = cwd.openDir(io, tmp_root, .{}) catch unreachable;
        defer dir.close(io);
        const new_bytes = dir.readFileAlloc(io, "nested/sub/new.txt", alloc, .limited(4096)) catch unreachable;
        defer alloc.free(new_bytes);
        expect(std.mem.eql(u8, new_bytes, "created\n")).toBe(true);

        const keep_bytes = dir.readFileAlloc(io, "keep.txt", alloc, .limited(4096)) catch unreachable;
        defer alloc.free(keep_bytes);
        expect(std.mem.eql(u8, keep_bytes, "line1\nline2_updated\n")).toBe(true);

        let drop_deleted = false;
        let _d = dir.readFileAlloc(io, "drop.txt", alloc, .limited(4096)) catch |e| {
            if (e == error.FileNotFound) {
                drop_deleted = true;
            }
            alloc.alloc(u8, 0) catch unreachable
        };
        alloc.free(_d);
        expect(drop_deleted).toBe(true);
    }
});

test("7. @cap/patch — Zero-leak std.heap.DebugAllocator RAII (~init() / deinit()) verification", () => {
    let gpa: std.heap.DebugAllocator(.{}) = .{};
    const alloc = gpa.allocator();

    {
        const patch_src =
            "*** Begin Patch\n" ++
            "*** Add File: a.cp\n" ++
            "+const A = 1;\n" ++
            "*** Update File: b.cp\n" ++
            "*** Move to: b_moved.cp\n" ++
            "@@\n" ++
            "-let v = 0;\n" ++
            "+let v = 10;\n" ++
            "*** Delete File: c.cp\n" ++
            "*** End Patch\n";

        // Test automatic scope-exit `~init()` without explicit `deinit()`
        let parsed = parseV4aPatch(alloc, patch_src)?;
        const vfs: [VfsFile; 2] = [
            VfsFile { path: "b.cp", content: "let v = 0;\n" },
            VfsFile { path: "c.cp", content: "gone\n" },
        ];
        let plan = applyPatchInMemory(alloc, vfs[0..], &parsed)?;
        expect_eq(plan.stats.files_added, 1 as usize);
        expect_eq(plan.stats.files_moved, 1 as usize);
        expect_eq(plan.stats.files_deleted, 1 as usize);
        expect(std.mem.eql(u8, plan.getFile("b_moved.cp").?, "let v = 10;\n")).toBe(true);
    }

    // Also exercise error paths (malformed patch + failed atomic apply) under DebugAllocator
    {
        const bad_patch =
            "*** Begin Patch\n" ++
            "*** Update File: x.cp\n" ++
            "@@\n" ++
            "-missing\n" ++
            "+fixed\n" ++
            "*** End Patch\n";
        let parsed = parseV4aPatch(alloc, bad_patch)?;
        const vfs: [VfsFile; 1] = [
            VfsFile { path: "x.cp", content: "present\n" },
        ];
        let failed = false;
        if (plan_opt := applyPatchInMemory(alloc, vfs[0..], &parsed) catch {
            failed = true;
            null
        }) {
            expect(plan_opt.fileCount() == 0).toBe(false);
        }
        expect(failed).toBe(true);
    }

    const leak_status = gpa.deinit();
    expect(leak_status == .ok).toBe(true);
});

test("8. @cap/patch — FailingAllocator OOM sweep (0 double-free, 0 leaks across Add/Update/Move/Delete)", () => {
    let gpa = std.heap.DebugAllocator(.{}){};
    const base = gpa.allocator();

    const orig: [VfsFile; 2] = [
        VfsFile { path: "src/a.cp", content: "pub fn a() {}\n" },
        VfsFile { path: "src/old.cp", content: "pub fn old() {}\n" },
    ];
    const diff =
        "*** Begin Patch\n" ++
        "*** Update File: src/a.cp\n" ++
        "*** Move to: src/a_renamed.cp\n" ++
        "@@\n" ++
        "-pub fn a() {}\n" ++
        "+pub fn b() {}\n" ++
        "*** Add File: src/new.cp\n" ++
        "+pub fn n() {}\n" ++
        "*** Delete File: src/old.cp\n" ++
        "*** End Patch\n";

    let succeeded = false;
    let fi: usize = 0;
    while (fi < 96) : (fi += 1) {
        let fa = std.testing.FailingAllocator.init(base, .{ .fail_index = fi });
        let parsed = parsePatch(fa.allocator(), diff) catch continue;
        defer parsed.deinit();
        let plan = applyPatchInMemory(fa.allocator(), orig[0..], &parsed) catch continue;
        defer plan.deinit();
        expect_eq(plan.stats.files_updated, 1 as usize);
        expect_eq(plan.stats.files_moved, 1 as usize);
        expect_eq(plan.stats.files_added, 1 as usize);
        expect_eq(plan.stats.files_deleted, 1 as usize);
        succeeded = true;
        break;
    }
    expect(succeeded).toBe(true);

    const leak_status = gpa.deinit();
    expect(leak_status == .ok).toBe(true);
});
