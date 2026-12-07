// Tests for convert-hrtime (npm/convert-hrtime@5.0.0)
import { test, expect } from "cap:test";
import { convertHrtime } from "convert-hrtime";

test("convert-hrtime: converts nanoseconds to seconds and milliseconds", () => {
    const one_sec = convertHrtime(1_000_000_000);
    expect(one_sec.nanoseconds).toBe(1_000_000_000);
    expect(one_sec.milliseconds).toBe(1000.0);
    expect(one_sec.seconds).toBe(1.0);

    const half_ms = convertHrtime(500_000);
    expect(half_ms.nanoseconds).toBe(500_000);
    expect(half_ms.milliseconds).toBe(0.5);
    expect(half_ms.seconds).toBe(0.0005);

    const zero = convertHrtime(0);
    expect(zero.nanoseconds).toBe(0);
    expect(zero.milliseconds).toBe(0.0);
    expect(zero.seconds).toBe(0.0);
});
