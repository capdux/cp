import {
    EntryType,
    FstreamProps,
    AbstractStream,
    typeName,
    getTypeFromName,
    getTypeFromMode,
    getType,
    collect,
    createReader,
    createWriter,
    FileReader,
    FileWriter,
    DirReader,
    DirWriter,
    LinkReader,
    LinkWriter,
    SocketReader,
    SortMode,
    pipeFile,
    pipeDirectory,
    computeDirMode,
    normalizeFstreamPath,
    relativeToRoot,
    ClobberDecision,
    decideClobber,
    CycleGuard,
    FilterRules,
    StreamPipeline,
    deleteTreeRecursive,
    summarizeTree
} from "fstream";
const std = @import("std");

fn main(): !void {
    const allocator = std.heap.page_allocator;

    // 1. EntryType helpers + AbstractStream error decoration
    if (!std.mem.eql(u8, typeName(EntryType.Directory), "Directory")) return error.BadTypeName;
    if (getTypeFromName("SymbolicLink").? != EntryType.SymbolicLink) return error.BadTypeLookup;
    if (getTypeFromMode(0o100644) != EntryType.File) return error.BadModeFile;
    if (getTypeFromMode(0o040755) != EntryType.Directory) return error.BadModeDir;
    if (computeDirMode(0o644, 0o022) != 0o755) return error.BadDirMode;

    let abs = AbstractStream.init("/tmp/demo", EntryType.File, "FileReader");
    const warn_err = abs.warn("test warning", "EWARN");
    if (abs.warn_count != 1 || !std.mem.eql(u8, warn_err.code, "EWARN")) return error.BadDecoratedWarn;

    const norm = try normalizeFstreamPath(allocator, "/tmp/a/b///");
    defer allocator.free(norm);
    if (!std.mem.eql(u8, norm, "/tmp/a/b")) return error.BadNormPath;
    if (!std.mem.eql(u8, relativeToRoot("/tmp/a", "/tmp/a/sub/f.txt"), "sub/f.txt")) {
        return error.BadRelPath;
    }

    // 2. Setup temporary source tree for real FS streaming tests
    const root = "/tmp/cp_test_fstream_root";
    const srcDir = "/tmp/cp_test_fstream_root/src";
    const dstDir = "/tmp/cp_test_fstream_root/dst";
    const pipeDir = "/tmp/cp_test_fstream_root/piped";
    deleteTreeRecursive(allocator, root) catch {};
    defer deleteTreeRecursive(allocator, root) catch {};

    // DirWriter + FileWriter + LinkWriter
    let dw = DirWriter.init(allocator, FstreamProps { path: srcDir, entry_type: EntryType.Directory });
    defer dw.deinit();
    try dw.open();
    try dw.addDir("sub");
    try dw.addFile("alpha.txt", "hello fstream world");
    try dw.addFile("sub/beta.txt", "nested content 12345");
    try dw.addFile(".hidden", "secret");
    try dw.addSymlink("link_alpha", "alpha.txt");
    dw.end();
    if (dw.files_written != 3 || dw.dirs_created != 1 || dw.links_created != 1) {
        return error.DirWriterCountsMismatch;
    }

    // 3. FileReader chunked + range read + FileWriter
    const alphaPath = "/tmp/cp_test_fstream_root/src/alpha.txt";
    if ((try getType(alphaPath, true)) != EntryType.File) return error.ExpectedFileType;
    if (decideClobber(alphaPath, EntryType.File, false) != ClobberDecision.ConflictDenied) {
        return error.ExpectedClobberDenied;
    }

    let fr = FileReader.init(allocator, FstreamProps {
        path: alphaPath,
        entry_type: EntryType.File,
        buffer_size: 5,
        start: 6,
        end: 12,
    });
    defer fr.deinit();
    const slice = try fr.readAll(allocator);
    defer allocator.free(slice);
    if (!std.mem.eql(u8, slice, "fstream")) return error.BadRangeRead;

    // 4. LinkReader + SocketReader
    const linkPath = "/tmp/cp_test_fstream_root/src/link_alpha";
    let lr = LinkReader.init(allocator, FstreamProps { path: linkPath, entry_type: EntryType.SymbolicLink });
    defer lr.deinit();
    const target = try lr.readLink();
    if (!std.mem.eql(u8, target, "alpha.txt")) return error.BadLinkRead;

    let sr = SocketReader.init(FstreamProps { path: "/tmp/sock", entry_type: EntryType.Socket });
    sr.read();
    if (!sr.base.ended || !sr.base.closed) return error.BadSocketReader;

    // 5. ProxyReader + ProxyWriter
    let pr = createReader(allocator, FstreamProps { path: alphaPath });
    if ((try pr.resolve()) != EntryType.File) return error.ProxyReaderTypeFailed;

    const proxyOut = "/tmp/cp_test_fstream_root/proxy_out.txt";
    let pw = createWriter(allocator, FstreamProps { path: proxyOut, entry_type: EntryType.File });
    defer pw.deinit();
    try pw.write("part1-");
    try pw.write("part2");
    if (pw.bufferedBytes() != 11) return error.ProxyWriterBufferCount;
    try pw.end();

    let fr2 = FileReader.init(allocator, FstreamProps { path: proxyOut, entry_type: EntryType.File });
    defer fr2.deinit();
    const proxyRead = try fr2.readAll(allocator);
    defer allocator.free(proxyRead);
    if (!std.mem.eql(u8, proxyRead, "part1-part2")) return error.ProxyWriterContentMismatch;

    // 6. StreamCollector
    let col = collect(allocator, alphaPath, EntryType.File);
    defer col.deinit();
    try col.pushData("abc");
    try col.pushData("def");
    col.markEnd();
    const drained = try col.drainAllData(allocator);
    defer allocator.free(drained);
    if (!std.mem.eql(u8, drained, "abcdef") || !col.base.ended) return error.CollectorMismatch;

    // 7. pipeDirectory
    const stats = try pipeDirectory(allocator, srcDir, dstDir, SortMode.AlphaAsc, null);
    if (stats.files_copied != 3 || stats.dirs_created != 1 || stats.links_created != 1) {
        return error.PipeDirStatsMismatch;
    }

    // 8. StreamPipeline with FilterRules (skip dotfiles) + CycleGuard
    let pipeline = StreamPipeline.init(allocator, srcDir);
    pipeline.rules = FilterRules { skip_dotfiles: true };
    const transferred = try pipeline.runDirCopy(srcDir, pipeDir);
    if (transferred != 4 || pipeline.files_transferred != 2) return error.PipelineFilterMismatch;

    let guard = CycleGuard.init(allocator);
    defer guard.deinit();
    if (!(try guard.visit(101)) || (try guard.visit(101))) return error.CycleGuardFailed;
}
