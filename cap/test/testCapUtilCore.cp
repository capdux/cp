// Source: Absorbed from _ref/opencode/packages/util/src/** @ f31f18c8 | Synced: 2026-12-26
// Comprehensive Strict-RAII & 0-byte-leak test suite for src/opencode/util/utilCore.cp.

const std = @import("std");
import { test, expect_eq } from "cap:test";
import { OwnedBytes } from "cap:col";
import * as capfs from "cap:fs";
import {
    OwnedBytesVec,
    deinitBytesVec,
    getFilename,
    getDirectory,
    getFilenameTruncated,
    truncateMiddle,
    comparablePath,
    comparablePathKey,
    containsDirectory,
    sameDirectory,
    parseMachinePath,
    isMachinePath,
    machineFileURL,
    encodeFilePath,
    isLineRangeHash,
    parsePathLineSuffix,
    globMatch,
    wildcardMatch,
    WildcardMatcher,
    bytesToBase64,
    base64ToBytes,
    base64UrlEncode,
    base64UrlDecode,
    checksum,
    sampledChecksum,
    hashFast,
    hashSha256,
    uuidV4,
    slugify,
    generatePrefixedId,
    bomHas,
    bomSplit,
    bomJoin,
    bomSyncBytes,
    textBoundaryHead,
    textBoundaryTail,
    binarySearchStrings,
    binaryInsertString,
    formatDuration,
    isTransientErrorMessage,
    RetryPolicy,
    Deadline,
    FlockRegistry,
    BoundedQueue,
    resolveGlobalPaths,
    fsExistsSafe,
    fsIsDir,
    fsIsFile,
    fsEnsureDir,
    fsWriteWithDirs,
    fsReadFileSafe,
    fsIsIgnoredDir,
    fsContains,
    fsOverlaps,
    fsFindUp,
    ArtifactKind,
    artifactMime,
    artifactKind,
    AssetType,
    assetMime,
    assetType,
    findSessionMentions,
    parseSessionMention,
    parseSessionID,
    serializeSessionMention,
    isFallbackTitle,
    sessionDisplayLabel,
    formatFallbackTitle,
    splitExecuteOutput,
    isJsonRecord,
    parseGitUrl,
} from "../../packages/@cap/util-core/src/index.cp";

fn main() {
    test("1. path: filename, directory, truncation & comparable paths", () => {
        let gpa = std.heap.DebugAllocator(.{}){};
        {
            const alloc = gpa.allocator();

            expect_eq(getFilename("/a/b/file.ts"), "file.ts");
            expect_eq(getFilename("/a/b/dir///"), "dir");
            expect_eq(getFilename("C:\\Users\\dev\\app.cp"), "app.cp");
            expect_eq(getFilename(""), "");

            let d1 = getDirectory(alloc, "/a/b/file.ts") catch unreachable;
            defer d1.deinit();
            expect_eq(d1.asSlice(), "/a/b/");

            let d2 = getDirectory(alloc, "C:\\work\\proj\\main.cp") catch unreachable;
            defer d2.deinit();
            expect_eq(d2.asSlice(), "C:/work/proj/");

            let t1 = getFilenameTruncated(alloc, "/dir/very-long-component-name.tsx", 14) catch unreachable;
            defer t1.deinit();
            expect_eq(std.mem.endsWith(u8, t1.asSlice(), ".tsx"), true);
            expect_eq(std.mem.indexOf(u8, t1.asSlice(), "\xe2\x80\xa6") != null, true);

            let m1 = truncateMiddle(alloc, "abcdefghijklmnop", 9) catch unreachable;
            defer m1.deinit();
            expect_eq(m1.asSlice(), "abcd\xe2\x80\xa6mnop");

            let cp1 = comparablePath(alloc, "/a/b/c///") catch unreachable;
            defer cp1.deinit();
            expect_eq(cp1.asSlice(), "/a/b/c");

            let cp2 = comparablePath(alloc, "C:\\Users\\Alice\\") catch unreachable;
            defer cp2.deinit();
            expect_eq(cp2.asSlice(), "C:/Users/Alice");

            let cp3 = comparablePath(alloc, "C:\\") catch unreachable;
            defer cp3.deinit();
            expect_eq(cp3.asSlice(), "C:/");

            let ck = comparablePathKey(alloc, "C:\\Users\\Alice") catch unreachable;
            defer ck.deinit();
            expect_eq(ck.asSlice(), "c:/users/alice");

            expect_eq(containsDirectory(alloc, "/workspace/app", "/workspace/app/src") catch unreachable, true);
            expect_eq(containsDirectory(alloc, "/workspace/app", "/workspace/app2") catch unreachable, false);
            expect_eq(sameDirectory(alloc, "C:\\Proj\\", "c:/proj") catch unreachable, true);
        }
        expect_eq(gpa.deinit() == .ok, true);
    });

    test("2. path: machine paths, encodeFilePath & line range suffixes", () => {
        let gpa = std.heap.DebugAllocator(.{}){};
        {
            const alloc = gpa.allocator();

            const mp1 = parseMachinePath("gpu:/work/a.png") orelse unreachable;
            expect_eq(mp1.machine, "gpu");
            expect_eq(mp1.path, "/work/a.png");

            const mp2 = parseMachinePath("wrk_abc-123:~/notes.md") orelse unreachable;
            expect_eq(mp2.machine, "wrk_abc-123");
            expect_eq(mp2.path, "~/notes.md");

            expect_eq(isMachinePath("win:C:\\a\\b.txt"), true);
            expect_eq(isMachinePath("local:/tmp/x"), false);
            expect_eq(isMachinePath("C:\\a\\b.txt"), false);
            expect_eq(isMachinePath("https://example.com"), false);
            expect_eq(isMachinePath("gpu://unc/share"), false);

            let url_opt = machineFileURL(alloc, "https://code.capdux.app/", "win:C:\\a\\b c.txt", false) catch unreachable;
            let url = url_opt orelse unreachable;
            defer url.deinit();
            expect_eq(url.asSlice(), "https://code.capdux.app/api/experimental/machine/file/read?path=win%3AC%3A%2Fa%2Fb+c.txt");

            let enc = encodeFilePath(alloc, "D:\\my folder\\file #1.cp") catch unreachable;
            defer enc.deinit();
            expect_eq(enc.asSlice(), "/D:/my%20folder/file%20%231.cp");

            expect_eq(isLineRangeHash("#L10"), true);
            expect_eq(isLineRangeHash("#L10C2-L25C8"), true);
            expect_eq(isLineRangeHash("#L0"), false);
            expect_eq(isLineRangeHash("#foo"), false);

            const s1 = parsePathLineSuffix("src/app.cp#L25-L10");
            expect_eq(s1.path, "src/app.cp");
            const r1 = s1.selection orelse unreachable;
            expect_eq(r1.start, 10);
            expect_eq(r1.end, 25);

            const s2 = parsePathLineSuffix("src/app.cp:42:5-50:1");
            expect_eq(s2.path, "src/app.cp");
            const r2 = s2.selection orelse unreachable;
            expect_eq(r2.start, 42);
            expect_eq(r2.end, 50);

            const s3 = parsePathLineSuffix("C:/code/main.cp");
            expect_eq(s3.path, "C:/code/main.cp");
            expect_eq(s3.selection == null, true);
        }
        expect_eq(gpa.deinit() == .ok, true);
    });

    test("3. glob & wildcard matching", () => {
        let gpa = std.heap.DebugAllocator(.{}){};
        {
            const alloc = gpa.allocator();

            expect_eq(globMatch("src/**/*.cp", "src/opencode/util/utilCore.cp", true), true);
            expect_eq(globMatch("src/**/*.cp", "src/main.cp", true), true);
            expect_eq(globMatch("src/*.cp", "src/a/main.cp", true), false);
            expect_eq(globMatch("*.{ts,cp,json}", "utilCore.cp", true), true);
            expect_eq(globMatch("*.{ts,cp,json}", "utilCore.rs", true), false);
            expect_eq(globMatch("file_[a-c]?.txt", "file_b1.txt", true), true);
            expect_eq(globMatch("file_[!a-c]?.txt", "file_b1.txt", true), false);
            expect_eq(globMatch("*.env", ".env", false), false);
            expect_eq(globMatch("*.env", ".env", true), true);
            expect_eq(wildcardMatch("capcode-*", "capcode-server"), true);

            let matcher = WildcardMatcher.init(alloc, "packages/*/src/*.ts", true) catch unreachable;
            defer matcher.deinit();
            expect_eq(matcher.match("packages/util/src/path.ts"), true);
            expect_eq(matcher.match("packages/util/test/path.ts"), false);
        }
        expect_eq(gpa.deinit() == .ok, true);
    });

    test("4. encoding, base64, checksum, hash, uuid, slug & prefixed id", () => {
        let gpa = std.heap.DebugAllocator(.{}){};
        {
            const alloc = gpa.allocator();

            let b64 = bytesToBase64(alloc, "hello world!") catch unreachable;
            defer b64.deinit();
            expect_eq(b64.asSlice(), "aGVsbG8gd29ybGQh");

            let dec_buf = base64ToBytes(alloc, b64.asSlice()) catch unreachable;
            defer dec_buf.deinit();
            expect_eq(dec_buf.asSlice(), "hello world!");

            let uenc = base64UrlEncode(alloc, "\xfb\xff\xfe") catch unreachable;
            defer uenc.deinit();
            expect_eq(uenc.asSlice(), "-__-");

            let udec = base64UrlDecode(alloc, uenc.asSlice()) catch unreachable;
            defer udec.deinit();
            expect_eq(udec.asSlice(), "\xfb\xff\xfe");

            expect_eq((checksum(alloc, "") catch unreachable) == null, true);
            let cs_opt = checksum(alloc, "hello") catch unreachable;
            let cs = cs_opt orelse unreachable;
            defer cs.deinit();
            expect_eq(cs.asSlice().len > 0, true);

            let sc_opt = sampledChecksum(alloc, "0123456789abcdef", 8) catch unreachable;
            let sc = sc_opt orelse unreachable;
            defer sc.deinit();
            expect_eq(std.mem.startsWith(u8, sc.asSlice(), "16:"), true);

            let h1 = hashFast(alloc, "abc") catch unreachable;
            defer h1.deinit();
            expect_eq(h1.asSlice(), "a9993e364706816aba3e25717850c26c9cd0d89d");

            let h256 = hashSha256(alloc, "abc") catch unreachable;
            defer h256.deinit();
            expect_eq(h256.asSlice(), "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad");

            let u = uuidV4(alloc) catch unreachable;
            defer u.deinit();
            expect_eq(u.asSlice().len, 36);
            expect_eq(u.asSlice()[8], '-');
            expect_eq(u.asSlice()[14], '4');

            let sl = slugify(alloc, "  Hello, CapCode World! 2026  ") catch unreachable;
            defer sl.deinit();
            expect_eq(sl.asSlice(), "hello-capcode-world-2026");

            let pid = generatePrefixedId(alloc, "ses", 1735171200000) catch unreachable;
            defer pid.deinit();
            expect_eq(std.mem.startsWith(u8, pid.asSlice(), "ses_"), true);
            expect_eq(pid.asSlice().len, 30);
        }
        expect_eq(gpa.deinit() == .ok, true);
    });

    test("5. bom, text boundary & binary search/insert", () => {
        let gpa = std.heap.DebugAllocator(.{}){};
        {
            const alloc = gpa.allocator();

            const with_bom = "\xef\xbb\xbfhello";
            expect_eq(bomHas(with_bom), true);
            expect_eq(bomHas("hello"), false);

            const sp = bomSplit(with_bom);
            expect_eq(sp.bom, true);
            expect_eq(sp.text, "hello");

            let joined = bomJoin(alloc, "hello", true) catch unreachable;
            defer joined.deinit();
            expect_eq(joined.asSlice(), with_bom);

            expect_eq((bomSyncBytes(alloc, with_bom, true) catch unreachable) == null, true);
            let stripped_opt = bomSyncBytes(alloc, with_bom, false) catch unreachable;
            let stripped = stripped_opt orelse unreachable;
            defer stripped.deinit();
            expect_eq(stripped.asSlice(), "hello");

            // UTF-8 multi-byte boundary safety ("a" + 4-byte emoji + "b")
            const emoji_str = "a\xf0\x9f\x98\x80b";
            expect_eq(textBoundaryHead(emoji_str, 3), "a");
            expect_eq(textBoundaryHead(emoji_str, 5), "a\xf0\x9f\x98\x80");
            expect_eq(textBoundaryTail(emoji_str, 3), "b");
            expect_eq(textBoundaryTail(emoji_str, 5), "\xf0\x9f\x98\x80b");

            let vec = OwnedBytesVec.init(alloc);
            defer deinitBytesVec(&vec);
            * = binaryInsertString(alloc, &vec, "charlie") catch unreachable;
            * = binaryInsertString(alloc, &vec, "alpha") catch unreachable;
            * = binaryInsertString(alloc, &vec, "bravo") catch unreachable;
            expect_eq(vec.asSlice()[0].asSlice(), "alpha");
            expect_eq(vec.asSlice()[1].asSlice(), "bravo");
            expect_eq(vec.asSlice()[2].asSlice(), "charlie");

            const found = binarySearchStrings(vec.asSlice(), "bravo");
            expect_eq(found.found, true);
            expect_eq(found.index, 1);

            const missing = binarySearchStrings(vec.asSlice(), "delta");
            expect_eq(missing.found, false);
            expect_eq(missing.index, 3);
        }
        expect_eq(gpa.deinit() == .ok, true);
    });

    test("6. duration, retry, deadline, flock & bounded queue", () => {
        let gpa = std.heap.DebugAllocator(.{}){};
        {
            const alloc = gpa.allocator();

            let d1 = formatDuration(alloc, 850) catch unreachable;
            defer d1.deinit();
            expect_eq(d1.asSlice(), "850ms");

            let d2 = formatDuration(alloc, 12_400) catch unreachable;
            defer d2.deinit();
            expect_eq(d2.asSlice(), "12.4s");

            let d3 = formatDuration(alloc, 185_000) catch unreachable;
            defer d3.deinit();
            expect_eq(d3.asSlice(), "3m 5s");

            let d4 = formatDuration(alloc, 7_800_000) catch unreachable;
            defer d4.deinit();
            expect_eq(d4.asSlice(), "2h 10m");

            let d5 = formatDuration(alloc, 100_800_000) catch unreachable;
            defer d5.deinit();
            expect_eq(d5.asSlice(), "1d 4h");

            expect_eq(isTransientErrorMessage("Error: read ECONNRESET"), true);
            expect_eq(isTransientErrorMessage("socket hang up"), true);
            expect_eq(isTransientErrorMessage("400 Bad Request"), false);

            const rp = RetryPolicy.defaultPolicy();
            expect_eq(rp.computeDelayMs(0), 500);
            expect_eq(rp.computeDelayMs(1), 1000);
            expect_eq(rp.computeDelayMs(2), 2000);
            expect_eq(rp.computeDelayMs(10), 10_000);
            expect_eq(rp.shouldRetry(0, "ETIMEDOUT"), true);
            expect_eq(rp.shouldRetry(2, "ETIMEDOUT"), false);

            const dl = Deadline.init(1000, 500);
            expect_eq(dl.isExpired(1200), false);
            expect_eq(dl.remainingMs(1200), 300);
            expect_eq(dl.isExpired(1500), true);
            expect_eq(dl.remainingMs(2000), 0);

            let flock = FlockRegistry.init(alloc, 1000);
            defer flock.deinit();
            let tok1 = flock.tryAcquire("workspace:1", 100) catch unreachable;
            defer tok1.deinit();
            expect_eq(flock.activeCount(500), 1);

            let busy = false;
            let acq2 = flock.tryAcquire("workspace:1", 500) catch null;
            if (acq2 != null) {
                let t2 = acq2 orelse unreachable;
                t2.deinit();
            } else {
                busy = true;
            }
            expect_eq(busy, true);

            // Reclaim after stale_ms expires
            let tok2 = flock.tryAcquire("workspace:1", 1200) catch unreachable;
            defer tok2.deinit();
            flock.renew("workspace:1", tok2.asSlice(), 1500) catch unreachable;
            flock.release("workspace:1", tok2.asSlice()) catch unreachable;
            expect_eq(flock.activeCount(1600), 0);

            let q = BoundedQueue.init(alloc, 2);
            defer q.deinit();
            q.push("first") catch unreachable;
            q.push("second") catch unreachable;
            let full = false;
            q.push("third") catch |_| {
                full = true;
            };
            expect_eq(full, true);
            expect_eq(q.peek() orelse "", "first");
            let popped = q.pop() orelse unreachable;
            defer popped.deinit();
            expect_eq(popped.asSlice(), "first");
            expect_eq(q.len(), 1);
        }
        expect_eq(gpa.deinit() == .ok, true);
    });

    test("7. fs-util & global paths", () => {
        let gpa = std.heap.DebugAllocator(.{}){};
        {
            const alloc = gpa.allocator();

            let gp = resolveGlobalPaths(alloc, "capcode", "/home/alice", "/etc/capcode") catch unreachable;
            defer gp.deinit();
            expect_eq(gp.home.asSlice(), "/home/alice");
            expect_eq(gp.data.asSlice(), "/home/alice/.local/share/capcode");
            expect_eq(gp.config.asSlice(), "/etc/capcode");
            expect_eq(gp.bin.asSlice(), "/home/alice/.cache/capcode/bin");
            expect_eq(gp.log.asSlice(), "/home/alice/.local/share/capcode/log");

            expect_eq(fsIsIgnoredDir("node_modules"), true);
            expect_eq(fsIsIgnoredDir(".git"), true);
            expect_eq(fsIsIgnoredDir("src"), false);
            expect_eq(fsContains(alloc, "/a/b", "/a/b/c") catch unreachable, true);
            expect_eq(fsOverlaps(alloc, "/a/b/c", "/a/b") catch unreachable, true);

            const base = "/tmp/capcode_util_core_test_dir";
            const nested = "/tmp/capcode_util_core_test_dir/sub/deep";
            const root_marker = "/tmp/capcode_util_core_test_dir/cap.json";
            const leaf_file = "/tmp/capcode_util_core_test_dir/sub/deep/note.txt";

            fsEnsureDir(nested);
            fsWriteWithDirs(alloc, root_marker, "{\"name\":\"test\"}") catch unreachable;
            fsWriteWithDirs(alloc, leaf_file, "hello capcode") catch unreachable;

            expect_eq(fsExistsSafe(leaf_file), true);
            expect_eq(fsIsDir(nested), true);
            expect_eq(fsIsFile(leaf_file), true);

            let content_opt = fsReadFileSafe(alloc, leaf_file) catch unreachable;
            let content = content_opt orelse unreachable;
            defer content.deinit();
            expect_eq(content.asSlice(), "hello capcode");

            let found = fsFindUp(alloc, "cap.json", nested, base, true) catch unreachable;
            defer deinitBytesVec(&found);
            expect_eq(found.len, 1);
            expect_eq(found.asSlice()[0].asSlice(), root_marker);

            capfs.remove(leaf_file);
            capfs.remove(root_marker);
            capfs.rmdir(nested);
            capfs.rmdir("/tmp/capcode_util_core_test_dir/sub");
            capfs.rmdir(base);
        }
        expect_eq(gpa.deinit() == .ok, true);
    });

    test("8. artifact, media, session mentions, title fallback, execute output, record & git-url", () => {
        let gpa = std.heap.DebugAllocator(.{}){};
        {
            const alloc = gpa.allocator();

            expect_eq(artifactMime("photo.PNG") orelse "", "image/png");
            expect_eq(artifactKind("diagram.mmd") == ArtifactKind.Mermaid, true);
            expect_eq(artifactKind("sheet.xlsx") == ArtifactKind.Spreadsheet, true);
            expect_eq(artifactKind("logo.svg") == ArtifactKind.Svg, true);
            expect_eq(artifactKind("main.cp") == ArtifactKind.Text, true);

            expect_eq(assetMime("clip.mp4") orelse "", "video/mp4");
            expect_eq((assetType("audio/ogg; codecs=opus", null) orelse AssetType.Document) == AssetType.Audio, true);
            expect_eq((assetType("application/octet-stream", "deck.pdf") orelse AssetType.Image) == AssetType.Document, true);

            const sample_id = "ses_1234567890abcdefghijklmnop";
            let mentions = findSessionMentions(alloc, "See @session:ses_1234567890abcdefghijklmnop and ses_1234567890abcdefghijklmnop.") catch unreachable;
            defer mentions.deinit();
            expect_eq(mentions.len, 2);
            expect_eq(mentions.asSlice()[0].id, sample_id);
            expect_eq(mentions.asSlice()[1].id, sample_id);

            expect_eq((parseSessionMention(alloc, "@session:ses_1234567890abcdefghijklmnop") catch unreachable) orelse "", sample_id);
            expect_eq((parseSessionID(alloc, "  ses_1234567890abcdefghijklmnop  ") catch unreachable) orelse "", sample_id);

            let ser = serializeSessionMention(alloc, sample_id) catch unreachable;
            defer ser.deinit();
            expect_eq(ser.asSlice(), "@session:ses_1234567890abcdefghijklmnop");

            expect_eq(isFallbackTitle(null), true);
            expect_eq(isFallbackTitle("New session - 2026-12-26T00:00:00.000Z"), true);
            expect_eq(isFallbackTitle("Fix auth bug"), false);
            expect_eq(sessionDisplayLabel("Child session - 2026-12-26T00:00:00.000Z", true), "Child session");
            expect_eq(sessionDisplayLabel("Fix auth bug", false), "Fix auth bug");

            let ft = formatFallbackTitle(alloc, false, "2026-12-26T00:00:00.000Z") catch unreachable;
            defer ft.deinit();
            expect_eq(ft.asSlice(), "New session - 2026-12-26T00:00:00.000Z");

            const split = splitExecuteOutput("{\"ok\":true}\n\nWarnings:\nbe careful");
            expect_eq(split.result, "{\"ok\":true}");
            expect_eq(split.looks_like_json, true);
            expect_eq(split.rest orelse "", "Warnings:\nbe careful");

            expect_eq(isJsonRecord("{\"a\":1}"), true);
            expect_eq(isJsonRecord("[1,2,3]"), false);

            const g1 = parseGitUrl("https://github.com/capdux/capcode.git") orelse unreachable;
            expect_eq(g1.scheme, "https");
            expect_eq(g1.host, "github.com");
            expect_eq(g1.owner, "capdux");
            expect_eq(g1.repo, "capcode");

            const g2 = parseGitUrl("git@github.com:capdux/capcode.git") orelse unreachable;
            expect_eq(g2.scheme, "ssh");
            expect_eq(g2.host, "github.com");
            expect_eq(g2.owner, "capdux");
            expect_eq(g2.repo, "capcode");
        }
        expect_eq(gpa.deinit() == .ok, true);
    });
}
