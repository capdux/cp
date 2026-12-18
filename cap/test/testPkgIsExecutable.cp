// Tests for is-executable (crates.io/is_executable@1.0.6)
const std = @import("std");
import { test, expect } from "cap:test";
import { writeFileSync, exists, remove } from "cap:fs";
import {
    is_executable,
    isExecutable,
    PathRef,
    pathExtension,
    matchesPathext,
    isValidWindowsBinaryType,
    wasmIsExecutable,
} from "is-executable";

test("is-executable: nonexistent path and directory return false", () => {
    expect(!is_executable("/nonexistent/path/to/nothing_xyz_12345"));
    expect(!isExecutable("/tmp"));
    const dref = PathRef.new("/tmp");
    expect(!dref.is_executable());
    expect(!is_executable(""));
});

test("is-executable: regular file with and without exec bit", () => {
    const tmp_nonexec = "/tmp/cp_test_is_exec_nonexec.txt";
    const tmp_exec = "/tmp/cp_test_is_exec_exec.sh";

    writeFileSync(tmp_nonexec, "hello\n");
    * = std.c.chmod("/tmp/cp_test_is_exec_nonexec.txt", 0o644);
    defer { if (exists(tmp_nonexec)) remove(tmp_nonexec); }

    writeFileSync(tmp_exec, "#!/bin/sh\necho hi\n");
    * = std.c.chmod("/tmp/cp_test_is_exec_exec.sh", 0o755);
    defer { if (exists(tmp_exec)) remove(tmp_exec); }

    expect(!is_executable(tmp_nonexec));
    expect(is_executable(tmp_exec));
    expect(isExecutable(tmp_exec));

    const pref = PathRef.new(tmp_exec);
    expect(pref.is_executable());
});

test("is-executable: pathExtension, matchesPathext, binaryType, wasm", () => {
    const e1 = pathExtension("foo/bar.EXE");
    expect(e1 != null and std.mem.eql(u8, e1.?, "EXE"));
    expect(pathExtension(".bashrc") == null);
    expect(pathExtension("noext") == null);
    expect(pathExtension("") == null);

    const pathext = ".COM;.EXE;.BAT;.CMD;";
    expect(matchesPathext("C:\\Windows\\cmd.exe", pathext));
    expect(matchesPathext("script.BAT", pathext));
    expect(!matchesPathext("readme.txt", pathext));
    expect(!matchesPathext("noext", pathext));

    expect(isValidWindowsBinaryType(0));
    expect(isValidWindowsBinaryType(6));
    expect(!isValidWindowsBinaryType(7));
    expect(!isValidWindowsBinaryType(42));
    expect(!wasmIsExecutable("/bin/sh"));
});
