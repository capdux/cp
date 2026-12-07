import {
    isChangeErrorOk,
    isRetriableError,
    onChangeError,
    attempt,
    retryWithCtx,
    attemptExists,
    attemptUnlink,
    retryWriteFile,
    retryReadFile,
    RetryPolicy,
} from "../../packages/stubborn-fs/src/index.cp";
const std = @import("std");

fn alwaysFail(): !i32 {
    return error.Transient;
}

fn succeedOnThird(counter: *usize): !i32 {
    counter.* += 1;
    if (counter.* < 3) return error.Busy;
    return 42;
}

fn main(): !void {
    try std.testing.expect(isChangeErrorOk("ENOSYS", true));
    try std.testing.expect(isChangeErrorOk("EPERM", false));
    try std.testing.expect(!isChangeErrorOk("EPERM", true));
    try std.testing.expect(!isChangeErrorOk("ENOENT", false));

    try std.testing.expect(isRetriableError("EMFILE"));
    try std.testing.expect(isRetriableError("EBUSY"));
    try std.testing.expect(isRetriableError("EACCES"));
    try std.testing.expect(!isRetriableError("ENOENT"));

    try onChangeError("ENOSYS", true);
    try std.testing.expectError(error.ChangeErrorNotIgnored, onChangeError("ENOENT", false));

    try std.testing.expect(attempt(i32, alwaysFail) == null);

    let tries: usize = 0;
    const res = try retryWithCtx(i32, *usize, &tries, RetryPolicy{ max_retries: 4 }, succeedOnThird);
    try std.testing.expectEqual(@as(i32, 42), res);
    try std.testing.expectEqual(@as(usize, 3), tries);

    const tmp = "/tmp/test_stubborn_fs_cp.txt";
    retryWriteFile(tmp, "hello-stubborn");
    try std.testing.expect(attemptExists(tmp));
    try std.testing.expectEqualStrings("hello-stubborn", retryReadFile(tmp));
    attemptUnlink(tmp);
    try std.testing.expect(!attemptExists(tmp));
}
