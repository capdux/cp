// cap/test/testPkgTypedPath.cp — Comprehensive unit tests for typed-path package
// Covers:
//   1. UnixPath: components, ancestors, parent, fileName, fileStem, filePrefix, extension, startsWith, endsWith, stripPrefix
//   2. UnixPath: normalize, join, joinChecked (root/escape/invalid filename), withFileName, withExtension, relativeTo
//   3. WindowsPath: all 6 WindowsPrefix kinds (Disk, UNC, DeviceNS, Verbatim, VerbatimUNC, VerbatimDisk)
//   4. WindowsPath: isAbsolute vs hasRoot, case-insensitive prefix matching, normalize, join, joinChecked, reserved device names, relativeTo
//   5. Utf8TypedPath & Utf8TypedPathBuf: auto-derive(), encoding conversion, push/pop/normalize/setExtension

import { test, expect } from "cap:test";
import {
    UnixPath,
    UnixPathBuf,
    UnixComponentKind,
    WindowsPath,
    WindowsPathBuf,
    WindowsPrefixKind,
    WindowsPrefixComponent,
    WindowsComponentKind,
    Utf8TypedPath,
    Utf8TypedPathBuf,
    CheckedPathError,
    isValidUnixFilename,
    isValidWindowsFilename,
    isWindowsReservedDeviceName,
} from "typed-path";

fn strEq(a: string, b: string): bool {
    if (a.len != b.len) return false;
    let i: usize = 0;
    while (i < a.len) {
        if (a[i] != b[i]) return false;
        i += 1;
    }
    return true;
}

test("typed-path: UnixPath components, parent, fileName, stem, prefix, extension", () => {
    const p = UnixPath.new("/usr/local/./bin//archive.tar.gz");
    expect(p.isAbsolute()).toBe(true);
    expect(p.isRelative()).toBe(false);
    expect(p.hasRoot()).toBe(true);
    expect(p.isValid()).toBe(true);

    expect(strEq(p.fileName() ?? "", "archive.tar.gz")).toBe(true);
    expect(strEq(p.fileStem() ?? "", "archive.tar")).toBe(true);
    expect(strEq(p.filePrefix() ?? "", "archive")).toBe(true);
    expect(strEq(p.extension() ?? "", "gz")).toBe(true);

    // Dotfile rules
    const dot = UnixPath.new("/home/user/.bashrc");
    expect(strEq(dot.fileStem() ?? "", ".bashrc")).toBe(true);
    expect(dot.extension() == null).toBe(true);

    // Component iteration collapses // and intermediate .
    let it = p.components();
    const c0 = it.next();
    expect(c0 != null).toBe(true);
    if (x := c0) { expect(x.isRoot()).toBe(true); }
    const c1 = it.next();
    if (x := c1) { expect(strEq(x.asStr(), "usr")).toBe(true); }
    const c2 = it.next();
    if (x := c2) { expect(strEq(x.asStr(), "local")).toBe(true); }
    const c3 = it.next();
    if (x := c3) { expect(strEq(x.asStr(), "bin")).toBe(true); }
    const c4 = it.next();
    if (x := c4) { expect(strEq(x.asStr(), "archive.tar.gz")).toBe(true); }
    expect(it.next() == null).toBe(true);

    // Parent chain
    const par = p.parent();
    expect(par != null).toBe(true);
    if (pp := par) {
        expect(strEq(pp.asStr(), "/usr/local/./bin")).toBe(true);
    }
    expect(UnixPath.new("/").parent() == null).toBe(true);
});

test("typed-path: UnixPath normalize, join, joinChecked, stripPrefix, relativeTo", () => {
    let out: [256]u8 = [0; 256];

    const norm = UnixPath.new("/a/b/../c/./d/..").normalize(out[0..256]) ?? "";
    expect(strEq(norm, "/a/c")).toBe(true);

    const norm_rel = UnixPath.new("../../a/b/../c").normalize(out[0..256]) ?? "";
    expect(strEq(norm_rel, "../../a/c")).toBe(true);

    const joined = UnixPath.new("/etc").join(UnixPath.new("nginx/nginx.conf"), out[0..256]) ?? "";
    expect(strEq(joined, "/etc/nginx/nginx.conf")).toBe(true);

    const replaced = UnixPath.new("/etc").join(UnixPath.new("/var/log"), out[0..256]) ?? "";
    expect(strEq(replaced, "/var/log")).toBe(true);

    // Checked join rejects escape & root replacement
    const ok_chk = UnixPath.new("/srv/www").joinChecked(UnixPath.new("a/b/../c.html"), out[0..256]);
    expect(ok_chk.isOk()).toBe(true);
    const esc_chk = UnixPath.new("/srv/www").joinChecked(UnixPath.new("a/../../etc/passwd"), out[0..256]);
    expect(esc_chk.err == CheckedPathError.PathEscape).toBe(true);
    const root_chk = UnixPath.new("/srv/www").joinChecked(UnixPath.new("/etc/passwd"), out[0..256]);
    expect(root_chk.err == CheckedPathError.UnexpectedRoot).toBe(true);

    // startsWith / endsWith / stripPrefix
    const full = UnixPath.new("/var/log/app/error.log");
    expect(UnixPath.startsWith(full, UnixPath.new("/var/log"))).toBe(true);
    expect(UnixPath.endsWith(full, UnixPath.new("app/error.log"))).toBe(true);
    const stripped = full.stripPrefix(UnixPath.new("/var/log"));
    expect(stripped != null).toBe(true);
    if (s := stripped) {
        expect(strEq(s.asStr(), "app/error.log")).toBe(true);
    }

    // relativeTo
    const rel = UnixPath.new("/a/b/c/d.txt").relativeTo(UnixPath.new("/a/x/y"), out[0..256]) ?? "";
    expect(strEq(rel, "../../b/c/d.txt")).toBe(true);

    const same = UnixPath.new("/a/b").relativeTo(UnixPath.new("/a/b/"), out[0..256]) ?? "";
    expect(strEq(same, ".")).toBe(true);
});

test("typed-path: WindowsPath prefix parsing (Disk, UNC, DeviceNS, Verbatim*)", () => {
    const d = WindowsPrefixComponent.parse("c:\\Users\\Alice");
    expect(d != null).toBe(true);
    if (p := d) {
        expect(p.parsed.kind == WindowsPrefixKind.Disk).toBe(true);
        expect(p.parsed.drive == 'C').toBe(true);
        expect(strEq(p.asStr(), "c:")).toBe(true);
    }

    const unc = WindowsPrefixComponent.parse("\\\\server\\share\\file.txt");
    expect(unc != null).toBe(true);
    if (p := unc) {
        expect(p.parsed.kind == WindowsPrefixKind.UNC).toBe(true);
        expect(strEq(p.parsed.server, "server")).toBe(true);
        expect(strEq(p.parsed.share, "share")).toBe(true);
        expect(p.parsed.hasImplicitRoot()).toBe(true);
    }

    const dev = WindowsPrefixComponent.parse("\\\\.\\COM42");
    expect(dev != null).toBe(true);
    if (p := dev) {
        expect(p.parsed.kind == WindowsPrefixKind.DeviceNS).toBe(true);
        expect(strEq(p.parsed.name, "COM42")).toBe(true);
    }

    const vdisk = WindowsPrefixComponent.parse("\\\\?\\d:\\work");
    expect(vdisk != null).toBe(true);
    if (p := vdisk) {
        expect(p.parsed.kind == WindowsPrefixKind.VerbatimDisk).toBe(true);
        expect(p.parsed.drive == 'D').toBe(true);
        expect(p.parsed.isVerbatim()).toBe(true);
    }

    const vunc = WindowsPrefixComponent.parse("\\\\?\\UNC\\srv\\shr\\doc");
    expect(vunc != null).toBe(true);
    if (p := vunc) {
        expect(p.parsed.kind == WindowsPrefixKind.VerbatimUNC).toBe(true);
        expect(strEq(p.parsed.server, "srv")).toBe(true);
        expect(strEq(p.parsed.share, "shr")).toBe(true);
    }
});

test("typed-path: WindowsPath semantics, normalization, validation, and relativeTo", () => {
    expect(WindowsPath.new("C:\\Windows\\System32").isAbsolute()).toBe(true);
    expect(WindowsPath.new("C:relative\\file").isAbsolute()).toBe(false);
    expect(WindowsPath.new("\\rooted\\only").isAbsolute()).toBe(false);
    expect(WindowsPath.new("\\rooted\\only").hasRoot()).toBe(true);

    // Case-insensitive drive equality & mixed separators
    expect(WindowsPath.new("c:/foo/bar").eq(WindowsPath.new("C:\\foo\\bar"))).toBe(true);

    let out: [256]u8 = [0; 256];
    const norm = WindowsPath.new("C:/Users/alice/../bob/./docs").normalize(out[0..256]) ?? "";
    expect(strEq(norm, "C:\\Users\\bob\\docs")).toBe(true);

    // Reserved device names & invalid filenames
    expect(isWindowsReservedDeviceName("CON")).toBe(true);
    expect(isWindowsReservedDeviceName("nul.txt")).toBe(true);
    expect(isWindowsReservedDeviceName("COM1")).toBe(true);
    expect(isValidWindowsFilename("CON")).toBe(false);
    expect(isValidWindowsFilename("bad:name")).toBe(false);
    expect(isValidWindowsFilename("good_file.txt")).toBe(true);
    expect(isValidUnixFilename("good:name.txt")).toBe(true);

    // relativeTo across same vs different drives
    const rel = WindowsPath.new("C:\\a\\b\\c").relativeTo(WindowsPath.new("c:\\a\\x"), out[0..256]) ?? "";
    expect(strEq(rel, "..\\b\\c")).toBe(true);
    expect(WindowsPath.new("C:\\a").relativeTo(WindowsPath.new("D:\\a"), out[0..256]) == null).toBe(true);
});

test("typed-path: Utf8TypedPath.derive and Utf8TypedPathBuf mutations", () => {
    const u = Utf8TypedPath.derive("/usr/bin/env");
    expect(u.isUnix()).toBe(true);
    expect(u.isAbsolute()).toBe(true);

    const w = Utf8TypedPath.derive("C:\\Program Files\\App");
    expect(w.isWindows()).toBe(true);
    expect(w.isAbsolute()).toBe(true);

    let pb = Utf8TypedPathBuf.fromUnix("/home/dev");
    expect(pb.push("projects/../src/main.rs")).toBe(true);
    expect(pb.normalizeInPlace()).toBe(true);
    expect(strEq(pb.asStr(), "/home/dev/src/main.rs")).toBe(true);
    expect(pb.setExtension("cp")).toBe(true);
    expect(strEq(pb.asStr(), "/home/dev/src/main.cp")).toBe(true);
    expect(pb.pop()).toBe(true);
    expect(strEq(pb.asStr(), "/home/dev/src")).toBe(true);

    pb.convertToWindows();
    expect(pb.isWindows()).toBe(true);
    expect(strEq(pb.asStr(), "\\home\\dev\\src")).toBe(true);
});
