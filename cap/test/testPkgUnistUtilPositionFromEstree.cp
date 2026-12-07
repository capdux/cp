// Tests for unist-util-position-from-estree (npm/unist-util-position-from-estree@2.0.0)
import { test, expect } from "cap:test";
import {
    NodeLike,
    LocLike,
    PointLike,
    RangeLike,
    positionFromEstree,
} from "unist-util-position-from-estree";

test("unist-util-position-from-estree: null and empty nodes", () => {
    expect(positionFromEstree(null) == null).toBe(true);
    expect(positionFromEstree(NodeLike{}) == null).toBe(true);
    expect(positionFromEstree(NodeLike{ loc: LocLike{} }) == null).toBe(true);
});

test("unist-util-position-from-estree: loc without offsets", () => {
    const pos = positionFromEstree(NodeLike{
        loc: LocLike{
            start: PointLike{ line: 1, column: 0 },
            end: PointLike{ line: 2, column: 5 },
        },
    }).?;

    expect(pos.start.line).toBe(1);
    expect(pos.start.column).toBe(1);
    expect(pos.start.offset == null).toBe(true);
    expect(pos.end.line).toBe(2);
    expect(pos.end.column).toBe(6);
    expect(pos.end.offset == null).toBe(true);
});

test("unist-util-position-from-estree: start/end and range offsets", () => {
    const pos1 = positionFromEstree(NodeLike{
        loc: LocLike{
            start: PointLike{ line: 1, column: 0 },
            end: PointLike{ line: 1, column: 3 },
        },
        start: 0,
        end: 3,
    }).?;
    expect(pos1.start.offset.?).toBe(0);
    expect(pos1.end.offset.?).toBe(3);

    const pos2 = positionFromEstree(NodeLike{
        loc: LocLike{
            start: PointLike{ line: 1, column: 2 },
            end: PointLike{ line: 1, column: 7 },
        },
        range: RangeLike{ start: 2, end: 7 },
        start: 99,
        end: 100,
    }).?;
    expect(pos2.start.offset.?).toBe(2);
    expect(pos2.end.offset.?).toBe(7);

    // Invalid line (0 or negative) returns null
    expect(positionFromEstree(NodeLike{
        loc: LocLike{
            start: PointLike{ line: 0, column: 0 },
            end: PointLike{ line: 1, column: 1 },
        },
    }) == null).toBe(true);
});
