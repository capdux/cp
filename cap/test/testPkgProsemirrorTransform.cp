import {
    Attrs,
    AttrValue,
    Schema,
    createBasicSchema,
    Node,
    Fragment,
    Slice,
    DOMParser,
    ParseOptions,
    ResolvedPos,
} from "../../packages/prosemirror-model/src/index.cp";
import {
    StepMap,
    Mapping,
    ReplaceStep,
    AddMarkStep,
    AttrStep,
    DocAttrStep,
    Step,
    Transform,
    WrapperSpec,
    canSplit,
    canJoin,
    joinPoint,
    insertPoint,
    liftTarget,
    findWrapping,
    stepFromJson,
} from "../../packages/prosemirror-transform/src/index.cp";
const std = @import("std");

fn main(): !void {
    const allocator = std.heap.page_allocator;

    // 1. StepMap & Mapping position mapping, inversion, and mirrors
    const ranges1: [3]usize = [2, 3, 5]; // at pos 2, delete 3, insert 5 (+2 net)
    let sm1 = try StepMap.init(allocator, &ranges1, false);
    defer sm1.deinit(allocator);
    try std.testing.expectEqual(@as(usize, 0), sm1.map(0, 1));
    try std.testing.expectEqual(@as(usize, 2), sm1.map(2, -1));
    try std.testing.expectEqual(@as(usize, 7), sm1.map(5, 1));
    try std.testing.expectEqual(@as(usize, 12), sm1.map(10, 1));

    let inv1 = try sm1.invert(allocator);
    defer inv1.deinit(allocator);
    try std.testing.expectEqual(@as(usize, 5), inv1.map(7, 1));
    try std.testing.expectEqual(@as(usize, 10), inv1.map(12, 1));

    let mapping = Mapping.init();
    defer mapping.deinit(allocator);
    try mapping.appendMap(allocator, sm1, null);
    let sm2 = try StepMap.offset(allocator, 4);
    defer sm2.deinit(allocator);
    try mapping.appendMap(allocator, sm2, null);
    try std.testing.expectEqual(@as(usize, 16), mapping.map(10, 1));

    // 2. Transform: insertText, deleteRange, addMark, removeMark
    let schema = try createBasicSchema(allocator);
    defer schema.deinit(allocator);
    let parser = try DOMParser.fromSchema(allocator, &schema);
    defer parser.deinit(allocator);
    let doc = try parser.parseHtml(allocator, "<p>Hello world</p>", ParseOptions{});
    defer doc.deinit(allocator);

    let tr = try Transform.init(allocator, &schema, doc);
    defer tr.deinit(allocator);
    try std.testing.expect(!tr.docChanged());

    try tr.insertText(allocator, "CP ", 7, null);
    try std.testing.expect(tr.docChanged());
    const t1 = try tr.doc.textContent(allocator);
    defer allocator.free(t1);
    try std.testing.expectEqualStrings("Hello CP world", t1);

    // Add & remove strong mark
    let strong = try schema.mark(allocator, "strong", null);
    defer strong.deinit(allocator);
    try tr.addMark(allocator, 7, 9, strong);
    try std.testing.expect(tr.doc.rangeHasMark(7, 9, "strong"));
    try tr.removeMark(allocator, 7, 9, strong);
    try std.testing.expect(!tr.doc.rangeHasMark(7, 9, "strong"));

    // 3. Split & Join
    try std.testing.expect(try canSplit(allocator, &schema, &tr.doc, 7, 1, null));
    try tr.split(allocator, 7, 1, null);
    try std.testing.expectEqual(@as(usize, 2), tr.doc.childCount());
    const split_txt = try tr.doc.textBetween(allocator, 0, tr.doc.content.size, "|", null);
    defer allocator.free(split_txt);
    try std.testing.expectEqualStrings("Hello |CP world", split_txt);

    // Join the two paragraphs back together
    const jp = (try joinPoint(allocator, &schema, &tr.doc, 8, -1)).?;
    try std.testing.expect(try canJoin(allocator, &schema, &tr.doc, jp));
    try tr.join(allocator, jp, 1);
    try std.testing.expectEqual(@as(usize, 1), tr.doc.childCount());
    const joined_txt = try tr.doc.textContent(allocator);
    defer allocator.free(joined_txt);
    try std.testing.expectEqualStrings("Hello CP world", joined_txt);

    // 4. setBlockType & setNodeAttribute & setDocAttribute
    let h_attrs = Attrs.init();
    defer h_attrs.deinit(allocator);
    try h_attrs.setInt(allocator, "level", 2);
    try tr.setBlockType(allocator, 1, 5, "heading", h_attrs);
    try std.testing.expectEqualStrings("heading", tr.doc.firstChild().?.type_name);
    try std.testing.expectEqual(@as(i64, 2), tr.doc.firstChild().?.attrs.getInt("level", 1));

    try tr.setNodeAttribute(allocator, 0, "level", AttrValue.initInt(3));
    try std.testing.expectEqual(@as(i64, 3), tr.doc.firstChild().?.attrs.getInt("level", 1));

    try tr.setDocAttribute(allocator, "lang", AttrValue.initStaticString("en"));
    try std.testing.expectEqualStrings("en", tr.doc.attrs.getString("lang").?);

    // 5. Wrap in blockquote & Lift back out
    let r_from = try ResolvedPos.resolve(allocator, &tr.doc, 1);
    defer r_from.deinit(allocator);
    let r_to = try ResolvedPos.resolve(allocator, &tr.doc, 5);
    defer r_to.deinit(allocator);
    const range = r_from.blockRange(r_to).?;
    const wrappers = (try findWrapping(allocator, &schema, range, "blockquote", null)).?;
    defer allocator.free(wrappers);
    try tr.wrap(allocator, range, wrappers);
    try std.testing.expectEqualStrings("blockquote", tr.doc.firstChild().?.type_name);

    let r2_from = try ResolvedPos.resolve(allocator, &tr.doc, 2);
    defer r2_from.deinit(allocator);
    let r2_to = try ResolvedPos.resolve(allocator, &tr.doc, 6);
    defer r2_to.deinit(allocator);
    const range2 = r2_from.blockRange(r2_to).?;
    const target_d = liftTarget(&schema, range2).?;
    try tr.lift(allocator, range2, target_d);
    try std.testing.expectEqualStrings("heading", tr.doc.firstChild().?.type_name);

    // 6. Step JSON serialization & deserialization + invert
    const step0 = tr.steps.items[0];
    const step_json = try step0.toJson(allocator);
    defer allocator.free(step_json);
    let step_rt = try stepFromJson(allocator, &schema, step_json);
    defer step_rt.deinit(allocator);
    let res = try step_rt.apply(allocator, &doc);
    defer res.deinit(allocator);
    try std.testing.expect(res.isOk());
    const rt_txt = try res.doc.?.textContent(allocator);
    defer allocator.free(rt_txt);
    try std.testing.expectEqualStrings("Hello CP world", rt_txt);

    // Invert step0 and verify it restores original doc
    let inv_step = try step0.invert(allocator, &doc);
    defer inv_step.deinit(allocator);
    let restored = try inv_step.apply(allocator, &res.doc.?);
    defer restored.deinit(allocator);
    try std.testing.expect(restored.isOk());
    try std.testing.expect(restored.doc.?.eq(doc));
}
