// Source: cp/cap/test/test_uuid_v7_production_deep.cp
const std = @import("std");
import { test, expect_eq } from "cap:test";
import cap from "cap";
import { UuidError, Uuid, NAMESPACE_DNS } from "cap:time";

test("uuid_v7: RFC 9562 UUID v7 timestamp ordering & format roundtrip", () => {
    const id1 = Uuid.v7At(1700000000000);
    const id2 = Uuid.v7At(1700000001000);
    expect_eq(id1.version(), 7);
    expect_eq(id1.variantRfc9562(), true);
    expect_eq(id1.timestampMsV7(), 1700000000000);
    expect_eq(id1.compare(id2), -1);

    const formatted = id1.format();
    const parsed = Uuid.parse(&formatted) catch unreachable;
    expect_eq(id1.equals(parsed), true);
});

test("uuid_v7: RFC 9562 UUID v5 official DNS vector (python.org)", () => {
    // Well-known RFC 4122 / 9562 vector: v5(DNS, "python.org") = 886313e1-3b8a-5372-9b90-0c9aee199e5d
    const u = Uuid.v5(NAMESPACE_DNS, "python.org");
    const s = u.format();
    expect_eq(u.version(), 5);
    expect_eq(u.variantRfc9562(), true);
    expect_eq(std.mem.eql(u8, &s, "886313e1-3b8a-5372-9b90-0c9aee199e5d"), true);
});

test("uuid_v7: UUID v4 randomness & version/variant bits", () => {
    const a = Uuid.v4();
    const b = Uuid.v4();
    expect_eq(a.version(), 4);
    expect_eq(a.variantRfc9562(), true);
    expect_eq(a.equals(b), false);
});

test("uuid_v7: parse error guards", () => {
    expect_eq(Uuid.parse("short") == UuidError.InvalidLength, true);
    expect_eq(Uuid.parse("886313e1_3b8a-5372-9b90-0c9aee199e5d") == UuidError.InvalidFormat, true);
    expect_eq(Uuid.parse("886313e1-3b8a-5372-9b90-0c9aee199e5z") == UuidError.InvalidHex, true);
});

test("uuid_v7: cap.uuid_v7 dynamic mount", () => {
    const id = cap.time.Uuid.v7();
    expect_eq(id.version(), 7);
    expect_eq(id.variantRfc9562(), true);
});
