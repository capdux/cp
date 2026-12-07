const std = @import("std");
import {
    GroupArena,
    JsProp,
    JsValue,
    Iteratee,
    groupBy,
    groupByFn,
    groupByProp,
    groupByMatches,
    groupByMatchesProperty,
    stringToPath,
    baseToString,
    hasIn,
} from "../../packages/lodash.groupby/src/index.cp";

fn floorKey(alloc: std.mem.Allocator, val: *const JsValue): ![]u8 {
    if (f := val.asFloat()) {
        const fl: i64 = @intFromFloat(@floor(f));
        return try std.fmt.allocPrint(alloc, "{d}", .{fl});
    }
    return try alloc.dupe(u8, "NaN");
}

fn main(): !void {
    const alloc = std.heap.page_allocator;
    let arena = GroupArena.init(alloc);
    defer arena.deinit();

    // 1. groupBy([6.1, 4.2, 6.3], Math.floor) => { '4': [4.2], '6': [6.1, 6.3] }
    const n1 = try arena.number(6.1);
    const n2 = try arena.number(4.2);
    const n3 = try arena.number(6.3);
    const nums_slice: []const *const JsValue = [n1, n2, n3];
    const nums = try arena.array(nums_slice);

    let g1 = try groupByFn(alloc, nums, floorKey);
    defer g1.deinit();
    try std.testing.expectEqual(@as(usize, 2), g1.groupCount());
    try std.testing.expectEqual(@as(usize, 2), g1.get("6").?.len);
    try std.testing.expectEqual(@as(usize, 1), g1.get("4").?.len);

    // 2. groupBy(['one', 'two', 'three'], 'length') => { '3': ['one', 'two'], '5': ['three'] }
    const s1 = try arena.str("one");
    const s2 = try arena.str("two");
    const s3 = try arena.str("three");
    const words_slice: []const *const JsValue = [s1, s2, s3];
    const words = try arena.array(words_slice);

    let g2 = try groupByProp(alloc, words, "length");
    defer g2.deinit();
    try std.testing.expectEqual(@as(usize, 2), g2.groupCount());
    try std.testing.expectEqual(@as(usize, 2), g2.get("3").?.len);
    try std.testing.expectEqual(@as(usize, 1), g2.get("5").?.len);

    // 3. Deep path groupBy: 'meta.role'
    const r_admin = try arena.str("admin");
    const r_user = try arena.str("user");
    const m_admin_props: []const JsProp = [JsProp.named("role", r_admin)];
    const m_user_props: []const JsProp = [JsProp.named("role", r_user)];
    const m_admin = try arena.object(m_admin_props);
    const m_user = try arena.object(m_user_props);

    const user1_props: []const JsProp = [JsProp.named("name", try arena.str("alice")), JsProp.named("meta", m_admin)];
    const user2_props: []const JsProp = [JsProp.named("name", try arena.str("bob")), JsProp.named("meta", m_user)];
    const user3_props: []const JsProp = [JsProp.named("name", try arena.str("carol")), JsProp.named("meta", m_admin)];
    const user1 = try arena.object(user1_props);
    const user2 = try arena.object(user2_props);
    const user3 = try arena.object(user3_props);
    const users_slice: []const *const JsValue = [user1, user2, user3];
    const users = try arena.array(users_slice);

    let g3 = try groupByProp(alloc, users, "meta.role");
    defer g3.deinit();
    try std.testing.expectEqual(@as(usize, 2), g3.get("admin").?.len);
    try std.testing.expectEqual(@as(usize, 1), g3.get("user").?.len);

    // 4. groupByMatches & groupByMatchesProperty
    let g4 = try groupByMatchesProperty(alloc, users, "meta.role", r_admin);
    defer g4.deinit();
    try std.testing.expectEqual(@as(usize, 2), g4.get("true").?.len);
    try std.testing.expectEqual(@as(usize, 1), g4.get("false").?.len);

    const match_src_props: []const JsProp = [JsProp.named("meta", m_user)];
    const match_src = try arena.object(match_src_props);
    let g5 = try groupByMatches(alloc, users, match_src);
    defer g5.deinit();
    try std.testing.expectEqual(@as(usize, 1), g5.get("true").?.len);
    try std.testing.expectEqual(@as(usize, 2), g5.get("false").?.len);

    // 5. groupBy on plain object collection + identity iteratee
    const obj_col_props: []const JsProp = [
        JsProp.named("a", try arena.intVal(1)),
        JsProp.named("b", try arena.intVal(2)),
        JsProp.named("c", try arena.intVal(1)),
    ];
    const obj_col = try arena.object(obj_col_props);
    let g6 = try groupBy(alloc, obj_col, Iteratee.id());
    defer g6.deinit();
    try std.testing.expectEqual(@as(usize, 2), g6.get("1").?.len);
    try std.testing.expectEqual(@as(usize, 1), g6.get("2").?.len);

    // 6. stringToPath, baseToString, hasIn
    const segs = try stringToPath(alloc, "a.b[0]['c.d']");
    defer {
        for (seg of segs) alloc.free(seg);
        alloc.free(segs);
    }
    try std.testing.expectEqual(@as(usize, 4), segs.len);
    try std.testing.expectEqualStrings("c.d", segs[3]);
    try std.testing.expect(try hasIn(alloc, user1, "meta.role"));
    try std.testing.expect(!try hasIn(alloc, user1, "meta.missing"));

    const neg0_str = try baseToString(alloc, try arena.number(-0.0));
    defer alloc.free(neg0_str);
    try std.testing.expectEqualStrings("-0", neg0_str);
}
