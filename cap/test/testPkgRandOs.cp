// cap/test/testPkgRandOs.cp — Tests for rand-os package
import { test, expect } from "cap:test";
import {
    OsRng,
    OsRngError,
    OsRngErrorKind,
    getrandom,
    nextU32ViaFill,
    nextU64ViaFill,
} from "rand-os";

test("OsRng nextU64 and nextU32 produce non-zero distinct values", () => {
    let rng = OsRng.new();
    const x = rng.nextU64();
    const y = rng.nextU64();
    expect(x != 0).toBe(true);
    expect(x != y).toBe(true);

    const a = rng.nextU32();
    const b = rng.nextU32();
    expect(a != 0 or b != 0).toBe(true);
    expect(OsRng.isCryptoRng()).toBe(true);
});

test("OsRng default and fillBytes / tryFillBytes", () => {
    let rng = OsRng.default();
    let key: [16]u8 = [0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0];
    const err = rng.tryFillBytes(&key);
    expect(err == null).toBe(true);

    let any_nonzero = false;
    for (i of 0..16) {
        if (key[i] != 0) {
            any_nonzero = true;
        }
    }
    expect(any_nonzero).toBe(true);

    let key2: [16]u8 = [0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0];
    rng.fillBytes(&key2);
    let diff = false;
    for (i of 0..16) {
        if (key[i] != key2[i]) {
            diff = true;
        }
    }
    expect(diff).toBe(true);
});

test("OsRng empty slice and helpers", () => {
    let empty: [0]u8 = [];
    expect(getrandom(&empty) == null).toBe(true);

    let rng = OsRng.new();
    const u1 = nextU32ViaFill(&rng);
    const u2 = nextU64ViaFill(&rng);
    expect(u1 != 0 or u2 != 0).toBe(true);

    const e = OsRngError.unavailable(5);
    expect(e.isUnavailable()).toBe(true);
    expect(e.rawOsError() == 5).toBe(true);
    expect(e.kind == OsRngErrorKind.Unavailable).toBe(true);
});
