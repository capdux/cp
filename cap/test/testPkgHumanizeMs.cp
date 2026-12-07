// Tests for humanize-ms (npm humanize-ms@2.0.0 1:1 port)

import { test, expect } from "cap:test";
import { HumanizeInput, ms, msValue } from "../../packages/humanize-ms/src/index.cp";

test("1. humanize-ms — duration strings (ms, s, m, h, d, w, y & decimals)", () => {
    expect(ms("500ms").?).toBe(500);
    expect(ms("1s").?).toBe(1000);
    expect(ms("2m").?).toBe(120000);
    expect(ms("1.5h").?).toBe(5400000);
    expect(ms("2d").?).toBe(172800000);
    expect(ms("1w").?).toBe(604800000);
    expect(ms("100").?).toBe(100);
    expect(ms("-5s").?).toBe(-5000);
});

test("2. humanize-ms — numeric passthrough, union input & invalid strings", () => {
    expect(msValue(HumanizeInput { number: 2500 }).?).toBe(2500);
    expect(msValue(HumanizeInput { text: "3s" }).?).toBe(3000);
    expect(msValue(HumanizeInput { text: "invalid" }) == null).toBe(true);

    expect(ms("") == null).toBe(true);
    expect(ms("   ") == null).toBe(true);
    expect(ms("not-a-duration") == null).toBe(true);
    expect(ms("10lightyears") == null).toBe(true);
});
