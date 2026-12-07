// Tests for fs-set-times (crates.io/fs-set-times@0.20.4)
import { test, expect } from "cap:test";
import { open, close, stat, lstat, unlink, symlink, O_RDWR, O_CREAT, O_TRUNC } from "cap:sys";
import {
    SystemTime,
    SystemTimeSpec,
    UTIME_NOW,
    UTIME_OMIT,
    toTimespec,
    toFiletime,
    fromFiletime,
    set_atime,
    set_mtime,
    set_times,
    set_symlink_times,
    set_file_times,
    SetTimesHandle,
} from "fs-set-times";

test("fs-set-times: SystemTimeSpec & timespec/filetime conversions", () => {
    const omit = try toTimespec(null);
    expect(@as(i64, omit.nsec)).toBe(UTIME_OMIT);

    const sym = try toTimespec(SystemTimeSpec.symbolicNow());
    expect(@as(i64, sym.nsec)).toBe(UTIME_NOW);
    expect(SystemTimeSpec.symbolicNow().isSymbolicNow()).toBe(true);

    const t = SystemTime.fromSecsNanos(1_700_000_000, 123_456_700);
    const abs_spec = SystemTimeSpec.fromSystemTime(t);
    expect(abs_spec.isSymbolicNow()).toBe(false);
    const ts = try toTimespec(abs_spec);
    expect(@as(i64, ts.sec)).toBe(1_700_000_000);
    expect(@as(i64, ts.nsec)).toBe(123_456_700);

    // Windows FILETIME round-trip (100ns precision)
    const ft = try toFiletime(t);
    const back = fromFiletime(ft);
    expect(back.asSecs()).toBe(1_700_000_000);
    expect(back.subsecNanos()).toBe(123_456_700);
});

test("fs-set-times: set_times, set_atime, set_mtime, set_file_times, and set_symlink_times on real files", () => {
    const file_path = "/tmp/cp_test_fs_set_times_file.tmp";
    const link_path = "/tmp/cp_test_fs_set_times_link.tmp";
    unlink(file_path) catch {};
    unlink(link_path) catch {};

    const fd = try open(file_path, O_RDWR | O_CREAT | O_TRUNC, 0o644);
    defer {
        close(fd);
        unlink(link_path) catch {};
        unlink(file_path) catch {};
    }

    // 1. set_times on path
    const atime1 = SystemTimeSpec.fromUnix(1_650_000_000, 500_000_000);
    const mtime1 = SystemTimeSpec.fromUnix(1_660_000_000, 250_000_000);
    try set_times(file_path, atime1, mtime1);

    const st1 = try stat(file_path);
    expect(st1.atime).toBe(1_650_000_000);
    expect(st1.mtime).toBe(1_660_000_000);

    // 2. set_atime leaves mtime unchanged
    try set_atime(file_path, SystemTimeSpec.fromUnix(1_655_000_000, 0));
    const st2 = try stat(file_path);
    expect(st2.atime).toBe(1_655_000_000);
    expect(st2.mtime).toBe(1_660_000_000);

    // 3. set_mtime leaves atime unchanged
    try set_mtime(file_path, SystemTimeSpec.fromUnix(1_665_000_000, 0));
    const st3 = try stat(file_path);
    expect(st3.atime).toBe(1_655_000_000);
    expect(st3.mtime).toBe(1_665_000_000);

    // 4. set_file_times via SetTimesHandle on open FD
    const handle = SetTimesHandle.fromFd(fd);
    try handle.set_times(
        SystemTimeSpec.fromUnix(1_670_000_000, 0),
        SystemTimeSpec.fromUnix(1_680_000_000, 0),
    );
    const st4 = try stat(file_path);
    expect(st4.atime).toBe(1_670_000_000);
    expect(st4.mtime).toBe(1_680_000_000);

    // 5. set_symlink_times modifies the symlink itself without changing target
    try symlink(file_path, link_path);
    try set_symlink_times(
        link_path,
        SystemTimeSpec.fromUnix(1_600_000_000, 0),
        SystemTimeSpec.fromUnix(1_610_000_000, 0),
    );
    const lst = try lstat(link_path);
    expect(lst.mtime).toBe(1_610_000_000);
    const st5 = try stat(file_path);
    expect(st5.mtime).toBe(1_680_000_000);

    // 6. SymbolicNow succeeds on open FD
    try set_file_times(fd, SystemTimeSpec.symbolicNow(), SystemTimeSpec.symbolicNow());
});
