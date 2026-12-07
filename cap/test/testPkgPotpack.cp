// Tests for potpack (npm/potpack@2.1.0)
const std = @import("std");
import { test, expect } from "cap:test";
import { potpack, PotpackBox } from "potpack";

test("potpack: empty and single box", () => {
    const alloc = std.testing.allocator;
    let empty: [0]PotpackBox = [];
    const emptyStats = try potpack(alloc, &empty);
    expect(emptyStats.w == 0).toBe(true);
    expect(emptyStats.h == 0).toBe(true);
    expect(emptyStats.fill == 0).toBe(true);

    let single: [1]PotpackBox = [PotpackBox{ w: 20, h: 10 }];
    const s = try potpack(alloc, &single);
    expect(s.w == 20).toBe(true);
    expect(s.h == 10).toBe(true);
    expect(s.fill == 1.0).toBe(true);
    expect(single[0].x == 0).toBe(true);
    expect(single[0].y == 0).toBe(true);
});

test("potpack: packs multiple rectangles without overlap and high fill", () => {
    const alloc = std.testing.allocator;
    let boxes: [8]PotpackBox = [
        PotpackBox{ w: 10, h: 10 },
        PotpackBox{ w: 20, h: 30 },
        PotpackBox{ w: 15, h: 25 },
        PotpackBox{ w: 30, h: 10 },
        PotpackBox{ w: 12, h: 12 },
        PotpackBox{ w: 8, h: 16 },
        PotpackBox{ w: 25, h: 20 },
        PotpackBox{ w: 14, h: 18 },
    ];
    const stats = try potpack(alloc, &boxes);
    expect(stats.w > 0).toBe(true);
    expect(stats.h > 0).toBe(true);
    expect(stats.fill > 0.75).toBe(true);

    // Verify descending height order and bounds
    for (i of 0..boxes.len) {
        expect(boxes[i].x >= 0 and boxes[i].x + boxes[i].w <= stats.w).toBe(true);
        expect(boxes[i].y >= 0 and boxes[i].y + boxes[i].h <= stats.h).toBe(true);
        if (i + 1 < boxes.len) {
            expect(boxes[i].h >= boxes[i + 1].h).toBe(true);
        }
        // Verify no pair of boxes overlaps
        for (j of (i + 1)..boxes.len) {
            const a = boxes[i];
            const b = boxes[j];
            const disjoint = (a.x + a.w <= b.x) or (b.x + b.w <= a.x) or (a.y + a.h <= b.y) or (b.y + b.h <= a.y);
            expect(disjoint).toBe(true);
        }
    }
});
