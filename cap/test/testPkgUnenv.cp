// cap/test/testPkgUnenv.cp — Comprehensive tests for unenv package
import {
    isNodeBuiltin,
    isUnenvImplemented,
    presetNode,
    presetNodeless,
    presetCloudflare,
    presetDeno,
    composeEnv,
    Buffer,
    BufferEncoding,
    FileShim,
    UnenvEventEmitter,
    httpStatusText,
    IncomingMessage,
    ServerResponse,
    responseToFetchResult,
    OsErrno,
    OsSignals,
    platform,
    arch,
    endianness,
    Readable,
    Writable,
    Transform,
    consumeText,
    StringDecoder,
    ProcessShim,
    AsyncHook,
    AsyncLocalStorage,
    AsyncResource,
    FsConstants,
    isIP,
    isIPv4,
    isIPv6,
    NetSocket,
    pathNormalize,
    pathJoin,
    pathDirname,
    pathBasename,
    pathExtname,
    pathParse,
    timingSafeEqual,
    randomUUID,
    hashDigestHex,
    hmacSha256Hex,
    MIMEType,
    utilFormat,
    fileURLToPath,
    pathToFileURL,
    lookupMimeExtension,
    readUIntBE,
    writeUIntBE,
    readIntLE,
    writeIntLE,
    readIeee754Double,
    writeIeee754Double,
    WebReadableStream,
    WebWritableStream,
    WebTransformStream,
    VirtualFs,
} from "unenv";

const std = @import("std");

fn assertTrue(cond: bool) {
    if (!cond) {
        std.debug.print("ASSERTION FAILED in testPkgUnenv\n", .{});
        std.process.exit(1);
    }
}

pub fn main(): !void {
    try runTests();
}

fn runTests(): !void {
    let mem_arena = std.heap.ArenaAllocator.init(std.heap.page_allocator);
    defer mem_arena.deinit();
    const alloc = mem_arena.allocator();

    // 1. Presets & env composer
    {
        assertTrue(isNodeBuiltin("fs"));
        assertTrue(isNodeBuiltin("node:crypto"));
        assertTrue(!isNodeBuiltin("not-a-builtin"));
        assertTrue(isUnenvImplemented("buffer"));

        let nl = try presetNodeless(alloc);
        defer nl.deinit();
        assertTrue(std.mem.eql(u8, nl.resolveModule("node:buffer"), "unenv/runtime/node/buffer/index"));
        assertTrue(std.mem.eql(u8, nl.resolveModule("mime"), "unenv/runtime/npm/mime"));

        let cf = try presetCloudflare(alloc);
        defer cf.deinit();
        assertTrue(cf.isExternal("node:crypto"));
        assertTrue(std.mem.eql(u8, cf.resolveModule("node:crypto"), "node:crypto"));

        let dn = try presetDeno(alloc);
        defer dn.deinit();
        assertTrue(dn.isExternal("node:fs"));
    }

    // 2. Buffer + extended integer/IEEE-754 codecs + FileShim
    {
        let b1 = try Buffer.fromString(alloc, "Hello World", .utf8);
        defer b1.deinit();
        const b64 = try b1.toString(alloc, .base64, 0, null);
        assertTrue(std.mem.eql(u8, b64, "SGVsbG8gV29ybGQ="));
        let b2 = try Buffer.fromString(alloc, b64, .base64);
        defer b2.deinit();
        assertTrue(b1.equals(&b2));

        const hex = try b1.toString(alloc, .hex, 0, 5);
        assertTrue(std.mem.eql(u8, hex, "48656c6c6f"));

        let num_buf = try Buffer.allocZeroed(alloc, 16);
        defer num_buf.deinit();
        * = try num_buf.writeUInt32BE(0xDEADBEEF, 0);
        assertTrue((try num_buf.readUInt32BE(0)) == 0xDEADBEEF);
        * = try num_buf.writeDoubleLE(3.14159265358979, 8);
        const dv = try num_buf.readDoubleLE(8);
        assertTrue(dv > 3.14159 and dv < 3.14160);

        let var_buf: [8]u8 = [0, 0, 0, 0, 0, 0, 0, 0];
        * = try writeUIntBE(var_buf[0..], 0x123456, 0, 3);
        assertTrue((try readUIntBE(var_buf[0..], 0, 3)) == 0x123456);
        * = try writeIntLE(var_buf[0..], -42, 3, 3);
        assertTrue((try readIntLE(var_buf[0..], 3, 3)) == -42);

        let f = try FileShim.init(alloc, "test.txt", "text/plain", "abc", 1000);
        defer f.deinit();
        assertTrue(f.size() == 3);
    }

    // 3. EventEmitter, HTTP, OS, Stream, StringDecoder, WebStreams
    {
        let ee = UnenvEventEmitter.init(alloc);
        defer ee.deinit();
        const id1 = try ee.on("data", 1);
        * = try ee.once("data", 2);
        assertTrue(ee.listenerCount("data") == 2);
        assertTrue(try ee.emit("data", "hello"));
        assertTrue(ee.listenerCount("data") == 1);
        assertTrue(ee.off(id1));
        assertTrue(ee.listenerCount("data") == 0);

        assertTrue(std.mem.eql(u8, httpStatusText(418), "I'm a Teapot"));
        let res = ServerResponse.init(alloc);
        defer res.deinit();
        try res.setHeader("Content-Type", "application/json");
        res.writeHead(201, null);
        try res.end("{\"ok\":true}");
        let fres = try responseToFetchResult(alloc, &res);
        defer fres.deinit(alloc);
        assertTrue(fres.status == 201);

        assertTrue(OsErrno.ENOENT == 2 and OsSignals.SIGTERM == 15);
        assertTrue(std.mem.eql(u8, platform(), "linux"));
        assertTrue(std.mem.eql(u8, endianness(), "LE"));

        let tr = Transform.init(alloc, true);
        defer tr.deinit();
        * = try tr.write("hello");
        try tr.end();
        assertTrue(std.mem.eql(u8, tr.read().?, "HELLO"));

        let sd = StringDecoder.init(alloc, "utf8");
        // Split 3-byte UTF-8 euro sign 0xE2 0x82 0xAC across chunks
        const c1: [2]u8 = [0xE2, 0x82];
        const c2: [1]u8 = [0xAC];
        const out1 = try sd.write(c1[0..]);
        const out2 = try sd.write(c2[0..]);
        assertTrue(out1.len == 0);
        assertTrue(std.mem.eql(u8, out2, "\xE2\x82\xAC"));

        let wrs = WebReadableStream.init(alloc, 1024);
        defer wrs.deinit();
        try wrs.enqueue("chunk1");
        try wrs.enqueue("chunk2");
        wrs.close();
        let wws = WebWritableStream.init(alloc, 1024);
        defer wws.deinit();
        const piped = try wrs.pipeTo(&wws);
        assertTrue(piped == 12);
        assertTrue(std.mem.eql(u8, wws.data(), "chunk1chunk2"));
    }

    // 4. Process, AsyncLocalStorage, Net, Path, Crypto, Util, URL, VirtualFs
    {
        let proc = try ProcessShim.init(alloc);
        defer proc.deinit();
        try proc.setEnv("NODE_ENV", "production");
        assertTrue(std.mem.eql(u8, proc.getEnv("NODE_ENV").?, "production"));
        try proc.chdir("/app");
        assertTrue(std.mem.eql(u8, proc.cwd(), "/app"));

        let als = AsyncLocalStorage.init(alloc);
        defer als.deinit();
        try als.runEnter("req-1");
        assertTrue(std.mem.eql(u8, als.getStore().?, "req-1"));
        als.runExit();
        assertTrue(als.getStore() == null);

        assertTrue(isIP("192.168.1.1") == 4);
        assertTrue(isIP("2001:db8::1") == 6);
        assertTrue(isIP("invalid") == 0);

        const joined = try pathJoin(alloc, &.{ "/a/b", "../c", "file.cp" });
        assertTrue(std.mem.eql(u8, joined, "/a/c/file.cp"));
        assertTrue(std.mem.eql(u8, pathExtname(joined), ".cp"));
        assertTrue(std.mem.eql(u8, pathDirname(joined), "/a/c"));

        const uuid = try randomUUID(alloc, 999);
        assertTrue(uuid.len == 36 and uuid[14] == '4');
        const sha = try hashDigestHex(alloc, .sha256, "abc");
        assertTrue(std.mem.eql(u8, sha, "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad"));
        assertTrue(try timingSafeEqual("secret", "secret"));

        let mime = try MIMEType.parse(alloc, "Text/HTML; charset=utf-8");
        defer mime.deinit();
        assertTrue(std.mem.eql(u8, try mime.essence(alloc), "text/html"));
        assertTrue(std.mem.eql(u8, mime.getParam("charset").?, "utf-8"));

        const fmt_str = try utilFormat(alloc, "hello %s #%d", &.{ "unenv", "42" });
        assertTrue(std.mem.eql(u8, fmt_str, "hello unenv #42"));

        const furl = try pathToFileURL(alloc, "/tmp/my file.txt");
        const back = try fileURLToPath(alloc, furl);
        assertTrue(std.mem.eql(u8, back, "/tmp/my file.txt"));
        assertTrue(std.mem.eql(u8, lookupMimeExtension(".wasm").?, "application/wasm"));

        let vfs = try VirtualFs.init(alloc);
        defer vfs.deinit();
        try vfs.mkdir("/app/data", true);
        try vfs.writeFile("/app/data/hi.txt", "hello");
        try vfs.appendFile("/app/data/hi.txt", " world");
        const content = try vfs.readFile(alloc, "/app/data/hi.txt");
        assertTrue(std.mem.eql(u8, content, "hello world"));
        const st = try vfs.stat("/app/data/hi.txt");
        assertTrue(st.isFile() and st.size == 11);
    }

    std.debug.print("PASS testPkgUnenv\n", .{});
}
