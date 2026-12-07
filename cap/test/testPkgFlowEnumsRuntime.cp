// Tests for flow-enums-runtime (npm/flow-enums-runtime@0.0.6)
const std = @import("std");
import { test, expect } from "cap:test";
import { FlowEnum, EnumEntry, createEnum, Mirrored } from "flow-enums-runtime";

test("flow-enums-runtime: explicit value enum cast/isValid/members/getName", () => {
    const alloc = std.testing.allocator;
    const entries: [3]EnumEntry = [
        EnumEntry{ name: "Active", value: "active" },
        EnumEntry{ name: "Paused", value: "paused" },
        EnumEntry{ name: "Off", value: "off" },
    ];
    let status = try createEnum(alloc, &entries);
    defer status.deinit();

    expect(status.get("Active").?).toBe("active");
    expect(status.get("Unknown") == null).toBe(true);
    expect(status.isValid("active")).toBe(true);
    expect(status.isValid("Active")).toBe(false);
    expect(status.cast("paused").?).toBe("paused");
    expect(status.cast("nope") == null).toBe(true);
    expect(status.getName("off").?).toBe("Off");
    expect(status.getName("missing") == null).toBe(true);

    const m = status.members();
    expect(m.len).toBe(3);
    expect(m[0]).toBe("active");
    expect(m[1]).toBe("paused");
    expect(m[2]).toBe("off");
});

test("flow-enums-runtime: Mirrored enum", () => {
    const alloc = std.testing.allocator;
    const names: [4][]const u8 = ["North", "South", "East", "West"];
    let dir = try Mirrored(alloc, &names);
    defer dir.deinit();

    expect(dir.isValid("North")).toBe(true);
    expect(dir.isValid("north")).toBe(false);
    expect(dir.cast("East").?).toBe("East");
    expect(dir.cast("Up") == null).toBe(true);
    expect(dir.getName("West").?).toBe("West");
    expect(dir.getName("Up") == null).toBe(true);

    const m = dir.members();
    expect(m.len).toBe(4);
    expect(m[0]).toBe("North");
    expect(m[3]).toBe("West");
});
