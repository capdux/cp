import {
    Client,
    AccessOptions,
    SecureMode,
    UploadCommand,
    UploadOptions,
    TransferStrategy,
    MockFtpTransport,
    FileType,
    ListingFormat,
    ProgressInfo,
    ProgressTracker,
    ProgressType,
    StringWriter,
    TransferWatchdog,
    parseControlResponse,
    isSingleLine,
    isMultiline,
    positiveCompletion,
    positiveIntermediate,
    parseList,
    parseMLSxDate,
    parsePasvResponse,
    parseEpsvResponse,
    isSafePathName,
    ipIsPrivateV4Address,
    isLoopback,
    describeAddress,
    SocketAddressInfo,
} from "../../packages/basic-ftp/src/index.cp";
const std = @import("std");

let g_progress_events: usize = 0;
let g_progress_last_bytes: u64 = 0;

fn onProgress(info: ProgressInfo, ctx: usize) {
    * = ctx;
    g_progress_events += 1;
    g_progress_last_bytes = info.bytes_overall;
}

fn testControlParser(alloc: std.mem.Allocator): !void {
    try std.testing.expect(isSingleLine("220 Welcome"));
    try std.testing.expect(isSingleLine("200"));
    try std.testing.expect(!isSingleLine("220-Multiline"));
    try std.testing.expect(isMultiline("220-Welcome"));
    try std.testing.expect(positiveCompletion(226));
    try std.testing.expect(!positiveCompletion(331));
    try std.testing.expect(positiveIntermediate(331));

    let parsed = try parseControlResponse(
        alloc,
        "220-Welcome to FTP\r\n Second line\r\n220 Ready\r\n331 Password required\r\n211-Features:\r\n UTF8\r\n",
    );
    defer parsed.deinit();
    try std.testing.expectEqual(@as(usize, 2), parsed.count());
    try std.testing.expectEqualStrings("220-Welcome to FTP\n Second line\n220 Ready", parsed.get(0).?);
    try std.testing.expectEqualStrings("331 Password required", parsed.get(1).?);
    try std.testing.expectEqualStrings("211-Features:\n UTF8\n", parsed.rest);
}

fn testDirectoryListingParsers(alloc: std.mem.Allocator): !void {
    // Unix listing
    const unix_raw =
        "total 42\r\n" ++
        "-rw-r--r--   1 patrick  staff   1057 Dec 11 14:35 test.txt\r\n" ++
        "drwxr-xr-x   3 patrick  staff     96 Dec 11 14:36 subdir\r\n" ++
        "lrwxr-xr-x   1 patrick  staff     10 Dec 11 14:37 latest -> test.txt\r\n";
    let unix_list = try parseList(alloc, unix_raw);
    defer unix_list.deinit();
    try std.testing.expectEqual(ListingFormat.Unix, unix_list.format);
    try std.testing.expectEqual(@as(usize, 3), unix_list.len());
    const f0 = unix_list.get(0).?;
    try std.testing.expectEqualStrings("test.txt", f0.name);
    try std.testing.expectEqual(FileType.File, f0.file_type);
    try std.testing.expectEqual(@as(u64, 1057), f0.size);
    try std.testing.expectEqual(@as(u16, 0o644), f0.permissions.?.toOctal());

    const f2 = unix_list.get(2).?;
    try std.testing.expectEqualStrings("latest", f2.name);
    try std.testing.expectEqual(FileType.SymbolicLink, f2.file_type);
    try std.testing.expectEqualStrings("test.txt", f2.link.?);

    // DOS listing
    const dos_raw =
        "12-05-96  05:03PM       <DIR>          myDir\r\n" ++
        "12-05-96  05:04PM                 2048 readme.md\r\n";
    let dos_list = try parseList(alloc, dos_raw);
    defer dos_list.deinit();
    try std.testing.expectEqual(ListingFormat.Dos, dos_list.format);
    try std.testing.expectEqual(@as(usize, 2), dos_list.len());
    try std.testing.expectEqualStrings("myDir", dos_list.get(0).?.name);
    try std.testing.expect(dos_list.get(0).?.isDirectory());
    try std.testing.expectEqual(@as(u64, 2048), dos_list.get(1).?.size);

    // MLSD listing
    const mlsd_raw =
        "type=cdir;modify=20240101000000; .\r\n" ++
        "size=15227;type=file;unix.mode=0640;modify=20190419065730.125; report.pdf\r\n" ++
        "type=dir;perm=el;modify=20190419065730; docs\r\n";
    let mlsd_list = try parseList(alloc, mlsd_raw);
    defer mlsd_list.deinit();
    try std.testing.expectEqual(ListingFormat.Mlsd, mlsd_list.format);
    try std.testing.expectEqual(@as(usize, 2), mlsd_list.len());
    const m0 = mlsd_list.get(0).?;
    try std.testing.expectEqualStrings("report.pdf", m0.name);
    try std.testing.expectEqual(@as(u64, 15227), m0.size);
    try std.testing.expectEqual(@as(u16, 2019), m0.modified_at.?.year);
    try std.testing.expectEqual(@as(u16, 125), m0.modified_at.?.millisecond);

    const dt = parseMLSxDate("19991005213102").?;
    const iso = try dt.toIsoString(alloc);
    defer alloc.free(iso);
    try std.testing.expectEqualStrings("1999-10-05T21:31:02.000Z", iso);
}

fn testNetUtilsAndSafety(alloc: std.mem.Allocator): !void {
    const ep = try parsePasvResponse("227 Entering Passive Mode (192,168,1,10,195,44)");
    try std.testing.expectEqualStrings("192.168.1.10", ep.hostSlice());
    try std.testing.expectEqual(@as(u16, 195 * 256 + 44), ep.port);

    const port = try parseEpsvResponse("229 Entering Extended Passive Mode (|||6446|)");
    try std.testing.expectEqual(@as(u16, 6446), port);

    try std.testing.expect(isSafePathName("report.pdf", false));
    try std.testing.expect(!isSafePathName("../escape.txt", false));
    try std.testing.expect(!isSafePathName("a/b", false));
    try std.testing.expect(!isSafePathName("C:evil", true));
    try std.testing.expect(!isSafePathName(".. ", true));

    try std.testing.expect(ipIsPrivateV4Address("10.0.0.1"));
    try std.testing.expect(ipIsPrivateV4Address("172.16.5.4"));
    try std.testing.expect(ipIsPrivateV4Address("::ffff:192.168.1.2"));
    try std.testing.expect(!ipIsPrivateV4Address("8.8.8.8"));
    try std.testing.expect(isLoopback("::1"));
    try std.testing.expect(isLoopback("127.0.0.1"));

    const desc = try describeAddress(alloc, SocketAddressInfo{
        .remote_address = "::1",
        .remote_port = 2121,
        .is_ipv6 = true,
    });
    defer alloc.free(desc);
    try std.testing.expectEqualStrings("[::1]:2121", desc);
}

fn testClientSession(alloc: std.mem.Allocator): !void {
    let transport = MockFtpTransport.init(alloc);
    defer transport.deinit();

    // Enqueue welcome + AUTH TLS + PBSZ + PROT + USER + PASS + TYPE I + OPTS UTF8
    try transport.enqueueResponse("220 Mock FTP Server\r\n");
    try transport.enqueueResponse("234 AUTH TLS OK\r\n");
    try transport.enqueueResponse("200 PBSZ=0\r\n");
    try transport.enqueueResponse("200 PROT P\r\n");
    try transport.enqueueResponse("331 Password required\r\n");
    try transport.enqueueResponse("230 Logged in\r\n");
    try transport.enqueueResponse("200 Type set to I\r\n");
    try transport.enqueueResponse("200 UTF8 OK\r\n");
    // PWD + SIZE + EPSV + STOR + 226 + EPSV + RETR + 226
    try transport.enqueueResponse("257 \"/uploads\" is current directory.\r\n");
    try transport.enqueueResponse("213 4096\r\n");
    try transport.enqueueResponse("229 Entering Extended Passive Mode (|||5000|)\r\n");
    try transport.enqueueResponse("150 Ok to send data.\r\n");
    try transport.enqueueResponse("226 Transfer complete.\r\n");
    try transport.enqueueResponse("229 Entering Extended Passive Mode (|||5001|)\r\n");
    try transport.enqueueResponse("150 Opening BINARY mode data connection.\r\n");
    try transport.enqueueResponse("226 Transfer complete.\r\n");

    try transport.setDownloadPayload("hello from ftp");

    let client = Client.init(alloc, 10000);
    defer client.deinit();
    client.attachTransport(&transport);
    client.strategy = TransferStrategy.Epsv;
    client.trackProgress(&onProgress, 0);

    let login_res = try client.access(AccessOptions{
        .host = "127.0.0.1",
        .port = 21,
        .user = "alice",
        .password = "secret",
        .secure = SecureMode.Explicit,
    });
    defer login_res.deinit();
    try std.testing.expectEqual(@as(u16, 230), login_res.code);
    try std.testing.expect(transport.tls_upgraded);

    const cwd = try client.pwd();
    defer alloc.free(cwd);
    try std.testing.expectEqualStrings("/uploads", cwd);

    const sz = try client.size("data.bin");
    try std.testing.expectEqual(@as(u64, 4096), sz);

    let up_res = try client.uploadBytes("abcdef", "out.txt", UploadCommand.Stor, UploadOptions{
        .local_start = 1,
        .local_end_inclusive = 4,
    });
    defer up_res.deinit();
    try std.testing.expectEqualStrings("bcde", transport.uploadedData());

    const downloaded = try client.downloadBytes("in.txt", 0);
    defer alloc.free(downloaded);
    try std.testing.expectEqualStrings("hello from ftp", downloaded);
    try std.testing.expect(g_progress_events >= 4);
    try std.testing.expect(g_progress_last_bytes > 0);

    let wd = TransferWatchdog.init(500);
    wd.start(1000);
    try std.testing.expect(!wd.check(1200));
    try std.testing.expect(wd.check(1600));
    try std.testing.expect(wd.isTimedOut());

    let sw = StringWriter.init(alloc, 10);
    defer sw.deinit();
    try sw.write("12345");
    try std.testing.expectEqualStrings("12345", sw.text());
}

fn main(): !void {
    const alloc = std.heap.page_allocator;
    try testControlParser(alloc);
    try testDirectoryListingParsers(alloc);
    try testNetUtilsAndSafety(alloc);
    try testClientSession(alloc);
}
