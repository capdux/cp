const std = @import("std");
import {
    SortArena,
    SortOrder,
    SortIteratee,
    JsProp,
    JsValue,
    sortBy,
    orderBy,
    sortByIdentity,
    sortByFn,
    sortByProp,
    sortByProps,
    sortByMatches,
    sortByMatchesProperty,
    compareAscending,
    baseFlatten,
    isFlattenable,
    isIterateeCall,
} from "../../packages/lodash.sortby/src/index.cp";

fn negateNum(_: std.mem.Allocator, val: *const JsValue): !JsValue {
    if (f := val.asFloat()) {
        return JsValue.fromNum(-f);
    }
    return JsValue.undef();
}

fn ageDecade(_: std.mem.Allocator, val: *const JsValue): !JsValue {
    switch (val.*) {
        .object_val => |obj| {
            if (p := obj.findProp("age")) {
                if (f := p.val.asFloat()) {
                    return JsValue.fromNum(@floor(f / 10.0));
                }
            }
        },
        else => {},
    }
    return JsValue.undef();
}

fn main(): !void {
    const alloc = std.heap.page_allocator;
    let arena = SortArena.init(alloc);
    defer arena.deinit();

    // 1. Natural ascending sort (numbers, strings, null, undefined, NaN)
    const v_nan = try arena.number(std.math.nan(f64));
    const v_undef = try arena.undef();
    const v_null = try arena.nullVal();
    const v_sym = try arena.symbol(7);
    const v_3 = try arena.intVal(3);
    const v_1 = try arena.intVal(1);
    const v_2 = try arena.intVal(2);
    const mixed_slice: []const *const JsValue = [v_nan, v_undef, v_3, v_null, v_1, v_sym, v_2];
    const mixed = try arena.array(mixed_slice);

    let r1 = try sortByIdentity(alloc, mixed);
    defer r1.deinit();
    try std.testing.expectEqual(@as(usize, 7), r1.len());
    try std.testing.expectEqual(@as(i64, 1), r1.items[0].int_val);
    try std.testing.expectEqual(@as(i64, 2), r1.items[1].int_val);
    try std.testing.expectEqual(@as(i64, 3), r1.items[2].int_val);
    try std.testing.expect(r1.items[3].* == .sym_val);
    try std.testing.expect(r1.items[4].isNull());
    try std.testing.expect(r1.items[5].isUndefined());
    try std.testing.expect(std.math.isNan(r1.items[6].num_val));

    // 2. Classic lodash docs example: users sorted by ['user', 'age'] and stable sort by ['user']
    const usr1_props: []const JsProp = [JsProp.named("user", try arena.str("fred")), JsProp.named("age", try arena.intVal(48))];
    const usr2_props: []const JsProp = [JsProp.named("user", try arena.str("barney")), JsProp.named("age", try arena.intVal(36))];
    const usr3_props: []const JsProp = [JsProp.named("user", try arena.str("fred")), JsProp.named("age", try arena.intVal(40))];
    const usr4_props: []const JsProp = [JsProp.named("user", try arena.str("barney")), JsProp.named("age", try arena.intVal(34))];
    const usr1 = try arena.object(usr1_props);
    const usr2 = try arena.object(usr2_props);
    const usr3 = try arena.object(usr3_props);
    const usr4 = try arena.object(usr4_props);
    const users_slice: []const *const JsValue = [usr1, usr2, usr3, usr4];
    const users = try arena.array(users_slice);

    // Stable sort by 'user' alone: barney(36), barney(34), fred(48), fred(40)
    let r2 = try sortByProp(alloc, users, "user");
    defer r2.deinit();
    try std.testing.expectEqual(@as(usize, 4), r2.len());
    try std.testing.expectEqualStrings("barney", r2.items[0].object_val.findProp("user").?.val.str_val);
    try std.testing.expectEqual(@as(i64, 36), r2.items[0].object_val.findProp("age").?.val.int_val);
    try std.testing.expectEqual(@as(i64, 34), r2.items[1].object_val.findProp("age").?.val.int_val);
    try std.testing.expectEqual(@as(i64, 48), r2.items[2].object_val.findProp("age").?.val.int_val);
    try std.testing.expectEqual(@as(i64, 40), r2.items[3].object_val.findProp("age").?.val.int_val);

    // Multi-property sort: ['user', 'age'] => barney(34), barney(36), fred(40), fred(48)
    const props_list: []const []const u8 = ["user", "age"];
    let r3 = try sortByProps(alloc, users, props_list);
    defer r3.deinit();
    try std.testing.expectEqual(@as(i64, 34), r3.items[0].object_val.findProp("age").?.val.int_val);
    try std.testing.expectEqual(@as(i64, 36), r3.items[1].object_val.findProp("age").?.val.int_val);
    try std.testing.expectEqual(@as(i64, 40), r3.items[2].object_val.findProp("age").?.val.int_val);
    try std.testing.expectEqual(@as(i64, 48), r3.items[3].object_val.findProp("age").?.val.int_val);

    // 3. Mixed iteratees: 'user' + custom fn (ageDecade) and orderBy with desc
    const iters: []const SortIteratee = [SortIteratee.fromProp("user"), SortIteratee.fromFn(ageDecade)];
    let r4 = try sortBy(alloc, users, iters);
    defer r4.deinit();
    try std.testing.expectEqual(@as(i64, 36), r4.items[0].object_val.findProp("age").?.val.int_val);
    try std.testing.expectEqual(@as(i64, 48), r4.items[2].object_val.findProp("age").?.val.int_val);

    const ob_iters: []const SortIteratee = [SortIteratee.fromProp("user"), SortIteratee.fromProp("age")];
    const ob_orders: []const SortOrder = [SortOrder.asc, SortOrder.desc];
    let r5 = try orderBy(alloc, users, ob_iters, ob_orders);
    defer r5.deinit();
    try std.testing.expectEqual(@as(i64, 36), r5.items[0].object_val.findProp("age").?.val.int_val);
    try std.testing.expectEqual(@as(i64, 34), r5.items[1].object_val.findProp("age").?.val.int_val);
    try std.testing.expectEqual(@as(i64, 48), r5.items[2].object_val.findProp("age").?.val.int_val);
    try std.testing.expectEqual(@as(i64, 40), r5.items[3].object_val.findProp("age").?.val.int_val);

    // 4. sortByFn (descending via negation)
    const nums_slice: []const *const JsValue = [v_1, v_3, v_2];
    const nums = try arena.array(nums_slice);
    let r6 = try sortByFn(alloc, nums, negateNum);
    defer r6.deinit();
    try std.testing.expectEqual(@as(i64, 3), r6.items[0].int_val);
    try std.testing.expectEqual(@as(i64, 2), r6.items[1].int_val);
    try std.testing.expectEqual(@as(i64, 1), r6.items[2].int_val);

    // 5. sortByMatchesProperty & sortByMatches (false < true)
    const target_user = try arena.str("barney");
    let r7 = try sortByMatchesProperty(alloc, users, "user", target_user);
    defer r7.deinit();
    try std.testing.expectEqualStrings("fred", r7.items[0].object_val.findProp("user").?.val.str_val);
    try std.testing.expectEqualStrings("barney", r7.items[3].object_val.findProp("user").?.val.str_val);

    const pat_props: []const JsProp = [JsProp.named("user", try arena.str("fred"))];
    const pat = try arena.object(pat_props);
    let r8 = try sortByMatches(alloc, users, pat);
    defer r8.deinit();
    try std.testing.expectEqualStrings("barney", r8.items[0].object_val.findProp("user").?.val.str_val);
    try std.testing.expectEqualStrings("fred", r8.items[3].object_val.findProp("user").?.val.str_val);

    // 6. baseFlatten, isFlattenable, compareAscending, isIterateeCall
    try std.testing.expect(isFlattenable(nums));
    try std.testing.expect(!isFlattenable(v_1));
    const nested_slice: []const *const JsValue = [nums, v_1];
    let flat = std.ArrayListUnmanaged(*const JsValue).empty;
    defer flat.deinit(alloc);
    try baseFlatten(alloc, nested_slice, 1, false, &flat);
    try std.testing.expectEqual(@as(usize, 4), flat.items.len);

    try std.testing.expectEqual(@as(i32, -1), compareAscending(v_1, v_2));
    try std.testing.expectEqual(@as(i32, 1), compareAscending(v_null, v_3));
    try std.testing.expect(try isIterateeCall(alloc, v_1, try arena.intVal(0), nums));
    try std.testing.expect(!(try isIterateeCall(alloc, v_3, try arena.intVal(0), nums)));

    // 7. Null/undefined collection returns empty
    let r_empty = try sortByIdentity(alloc, v_null);
    defer r_empty.deinit();
    try std.testing.expectEqual(@as(usize, 0), r_empty.len());
}
