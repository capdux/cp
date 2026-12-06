// cap/test/testPkgErrorCode.cp — Comprehensive unit tests for error-code package
// Covers:
//   1. POSIX and System ErrorCode construction, rawCode, category identity, eq, hash
//   2. Display & Debug formatting, MessageBuf / FmtCursor truncation safety
//   3. isWouldBlock detection (POSIX EAGAIN/EWOULDBLOCK and platform variants)
//   4. lastPosix / lastSystem and fromRawOsError
//   5. CustomCategoryDef (define_category! equivalent) with distinct category identity
//   6. ErrorResult<T> ok/err helpers

import { test, expect } from "cap:test";
import {
    UNKNOWN_ERROR,
    FAIL_ERROR_FORMAT,
    MESSAGE_BUF_SIZE,
    EAGAIN,
    EWOULDBLOCK,
    ENOENT,
    EACCES,
    EINVAL,
    WSAEWOULDBLOCK,
    POSIX_CATEGORY,
    SYSTEM_CATEGORY,
    ErrorCode,
    FmtCursor,
    CustomCategoryDef,
    ErrorResult,
    newMessageBuf,
    sliceEq,
    genericMapErrorCode,
    writeMessageBuf,
    writeFallbackCode,
    setLastPosixError,
    setLastSystemError,
    isWouldBlockForPlatform,
} from "error-code";

test("error-code: POSIX and System category identity and equality", () => {
    const p1 = ErrorCode.newPosix(ENOENT);
    const p2 = ErrorCode.newPosix(ENOENT);
    const p3 = ErrorCode.newPosix(EACCES);
    const s1 = ErrorCode.newSystem(ENOENT);

    expect(p1.rawCode()).toBe(ENOENT);
    expect(p1.eq(p2)).toBe(true);
    expect(p1.eq(p3)).toBe(false);
    // Different categories with same numeric code are NOT equal
    expect(p1.eq(s1)).toBe(false);
    expect(s1.eq(p1)).toBe(false);
    expect(p1.hash() == p2.hash()).toBe(true);
    expect(sliceEq(p1.category().name, "PosixError")).toBe(true);
    expect(sliceEq(s1.category().name, "OSError")).toBe(true);
    expect(POSIX_CATEGORY.sameCategory(SYSTEM_CATEGORY)).toBe(false);
});

test("error-code: Display, Debug, and MessageBuf formatting", () => {
    const err = ErrorCode.newPosix(ENOENT);
    let buf1 = newMessageBuf();
    const disp = err.formatDisplay(&buf1);
    expect(sliceEq(disp, "PosixError(2): No such file or directory")).toBe(true);

    let buf2 = newMessageBuf();
    const dbg = err.formatDebug(&buf2);
    expect(sliceEq(dbg, "PosixError { code: 2, message: \"No such file or directory\" }")).toBe(true);

    // Fallback for unmapped error code
    const unknown = ErrorCode.newPosix(9999);
    let buf3 = newMessageBuf();
    expect(sliceEq(unknown.message(&buf3), "Operation failed")).toBe(true);
    expect(sliceEq(genericMapErrorCode(0), "Success")).toBe(true);
    expect(sliceEq(UNKNOWN_ERROR, "Unknown error")).toBe(true);
    expect(sliceEq(FAIL_ERROR_FORMAT, "Failed to format error into utf-8")).toBe(true);
    expect(MESSAGE_BUF_SIZE).toBe(256);

    let buf4 = newMessageBuf();
    expect(sliceEq(writeMessageBuf(&buf4, "Custom"), "Custom")).toBe(true);
    let buf5 = newMessageBuf();
    expect(sliceEq(writeFallbackCode(&buf5, 0), "Success")).toBe(true);
});

test("error-code: FmtCursor integer and string formatting", () => {
    let buf = newMessageBuf();
    let cur = FmtCursor.new(&buf);
    cur.writeStr("code=");
    cur.writeInt(-42);
    cur.writeByte(',');
    cur.writeInt(0);
    expect(sliceEq(cur.asStr(), "code=-42,0")).toBe(true);
    expect(cur.len()).toBe(10);
    expect(cur.remaining()).toBe(MESSAGE_BUF_SIZE - 10);
});

test("error-code: isWouldBlock, lastPosix, lastSystem, fromRawOsError", () => {
    const wb = ErrorCode.newPosix(EAGAIN);
    expect(wb.isWouldBlock()).toBe(true);
    expect(ErrorCode.newPosix(EWOULDBLOCK).isWouldBlock()).toBe(true);
    expect(ErrorCode.newPosix(EINVAL).isWouldBlock()).toBe(false);

    expect(isWouldBlockForPlatform(WSAEWOULDBLOCK, true, false)).toBe(true);
    expect(isWouldBlockForPlatform(35, false, true)).toBe(true);
    expect(isWouldBlockForPlatform(11, false, false)).toBe(true);

    setLastPosixError(EACCES);
    expect(ErrorCode.lastPosix().rawCode()).toBe(EACCES);
    setLastSystemError(EINVAL);
    expect(ErrorCode.lastSystem().rawCode()).toBe(EINVAL);

    expect(ErrorCode.fromRawOsError(ENOENT).rawCode()).toBe(ENOENT);
    expect(ErrorCode.fromRawOsError(null).rawCode()).toBe(-1);
});

test("error-code: CustomCategoryDef mirrors define_category! uniqueness", () => {
    let myCat = CustomCategoryDef.new("MyError");
    expect(myCat.addVariant(0, "Success")).toBe(true);
    expect(myCat.addVariant(1, "This is bad")).toBe(true);
    myCat.setWouldBlockCode(2);

    let dupCat = CustomCategoryDef.new("DuplicateError");
    expect(dupCat.addVariant(0, "Success")).toBe(true);
    expect(dupCat.addVariant(1, "This is bad")).toBe(true);

    const e1 = myCat.makeError(1);
    const e2 = myCat.makeError(1);
    const eDup = dupCat.makeError(1);

    expect(e1.eq(e2)).toBe(true);
    expect(e1.eq(eDup)).toBe(false);
    expect(myCat.isWouldBlockCode(2)).toBe(true);
    expect(myCat.isWouldBlockCode(1)).toBe(false);

    let dispBuf = newMessageBuf();
    expect(sliceEq(myCat.formatDisplay(1, &dispBuf), "MyError(1): This is bad")).toBe(true);

    const okRes = ErrorResult<i32>.ok(42);
    expect(okRes.isOk()).toBe(true);
    const errRes = ErrorResult<i32>.err(ErrorCode.newPosix(ENOENT));
    expect(errRes.isErr()).toBe(true);
});
