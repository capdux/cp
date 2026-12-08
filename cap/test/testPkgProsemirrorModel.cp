import {
    AttrValue,
    Attrs,
    compareDeep,
    Mark,
    freeMarkSet,
    Schema,
    createBasicSchema,
    Fragment,
    Node,
    ResolvedPos,
    Slice,
    sliceNode,
    replaceNode,
    DOMParser,
    DOMSerializer,
    ParseOptions,
    nodeFromJson,
    sliceFromJson,
} from "../../packages/prosemirror-model/src/index.cp";
const std = @import("std");

fn main(): !void {
    const allocator = std.heap.page_allocator;

    // 1. Attrs & compareDeep
    let a1 = Attrs.init();
    defer a1.deinit(allocator);
    try a1.setInt(allocator, "level", 2);
    try a1.setString(allocator, "id", "sec-1");
    let a2 = try a1.clone(allocator);
    defer a2.deinit(allocator);
    try std.testing.expect(compareDeep(a1, a2));
    try a2.setInt(allocator, "level", 3);
    try std.testing.expect(!compareDeep(a1, a2));

    // 2. Basic Schema & ContentMatch
    let schema = try createBasicSchema(allocator);
    defer schema.deinit(allocator);
    const doc_type = schema.topNodeType().?;
    try std.testing.expectEqualStrings("doc", doc_type.name);
    const p_type = schema.nodeType("paragraph").?;
    try std.testing.expect(p_type.isTextblock());
    try std.testing.expect(p_type.inlineContent());
    try std.testing.expect(p_type.allowsMarkType("strong"));
    const code_type = schema.nodeType("code_block").?;
    try std.testing.expect(!code_type.allowsMarkType("strong"));

    // ContentMatch sequence validation
    const m0 = doc_type.contentMatch();
    try std.testing.expect(!m0.validEnd());
    const m1 = m0.matchType("paragraph").?;
    try std.testing.expect(m1.validEnd());
    const m2 = m1.matchType("heading").?;
    try std.testing.expect(m2.validEnd());
    try std.testing.expect(m0.matchType("text") == null);

    // 3. Marks: ordering, exclusion, add/remove
    let m_strong = try schema.mark(allocator, "strong", null);
    defer m_strong.deinit(allocator);
    let m_em = try schema.mark(allocator, "em", null);
    defer m_em.deinit(allocator);

    const empty_marks: [0]Mark = [];
    const set1 = try m_strong.addToSet(allocator, &empty_marks);
    defer freeMarkSet(allocator, set1);
    const set2 = try m_em.addToSet(allocator, set1);
    defer freeMarkSet(allocator, set2);
    try std.testing.expectEqual(@as(usize, 2), set2.len);
    // em has rank 1, strong has rank 2 -> em comes before strong
    try std.testing.expectEqualStrings("em", set2[0].type_name);
    try std.testing.expectEqualStrings("strong", set2[1].type_name);
    try std.testing.expect(m_strong.isInSet(set2));

    const set3 = try m_em.removeFromSet(allocator, set2);
    defer freeMarkSet(allocator, set3);
    try std.testing.expectEqual(@as(usize, 1), set3.len);
    try std.testing.expectEqualStrings("strong", set3[0].type_name);

    // 4. Nodes, Fragment coalescing, ResolvedPos, Diff
    let t1 = try Node.createText(allocator, "Hello ", null);
    defer t1.deinit(allocator);
    let t2 = try Node.createText(allocator, "world", set1);
    defer t2.deinit(allocator);
    let t3 = try Node.createText(allocator, "!", null);
    defer t3.deinit(allocator);
    const p1_children: [3]Node = [t1, t2, t3];
    let p1_frag = try Fragment.fromSlice(allocator, &p1_children);
    defer p1_frag.deinit(allocator);
    let p1 = try Node.create(allocator, &schema, "paragraph", null, p1_frag, null);
    defer p1.deinit(allocator);

    let t4 = try Node.createText(allocator, "Second", null);
    defer t4.deinit(allocator);
    const p2_children: [1]Node = [t4];
    let p2_frag = try Fragment.fromSlice(allocator, &p2_children);
    defer p2_frag.deinit(allocator);
    let p2 = try Node.create(allocator, &schema, "paragraph", null, p2_frag, null);
    defer p2.deinit(allocator);

    const doc_children: [2]Node = [p1, p2];
    let doc_frag = try Fragment.fromSlice(allocator, &doc_children);
    defer doc_frag.deinit(allocator);
    let doc = try Node.create(allocator, &schema, "doc", null, doc_frag, null);
    defer doc.deinit(allocator);
    try doc.check(&schema);

    const full_text = try doc.textBetween(allocator, 0, doc.content.size, "\n", null);
    defer allocator.free(full_text);
    try std.testing.expectEqualStrings("Hello world!\nSecond", full_text);
    try std.testing.expect(doc.rangeHasMark(1, 13, "strong"));
    try std.testing.expect(!doc.rangeHasMark(1, 5, "strong"));

    // ResolvedPos
    let rp = try ResolvedPos.resolve(allocator, &doc, 7);
    defer rp.deinit(allocator);
    try std.testing.expectEqual(@as(usize, 1), rp.depth);
    try std.testing.expectEqualStrings("paragraph", rp.parent().type_name);
    try std.testing.expectEqual(@as(usize, 6), rp.parent_offset);
    try std.testing.expectEqual(@as(usize, 1), rp.start(1));

    // 5. Slice & Replace
    let sl = try sliceNode(allocator, &doc, 7, 12, false);
    defer sl.deinit(allocator);
    try std.testing.expectEqual(@as(usize, 5), sl.size());

    let rep_text = try Node.createText(allocator, "CP", null);
    defer rep_text.deinit(allocator);
    const rep_arr: [1]Node = [rep_text];
    let rep_frag = try Fragment.fromSlice(allocator, &rep_arr);
    defer rep_frag.deinit(allocator);
    let rep_slice = try Slice.init(allocator, rep_frag, 0, 0);
    defer rep_slice.deinit(allocator);

    let doc2 = try replaceNode(allocator, &doc, 7, 12, rep_slice);
    defer doc2.deinit(allocator);
    const txt2 = try doc2.textBetween(allocator, 0, doc2.content.size, "\n", null);
    defer allocator.free(txt2);
    try std.testing.expectEqualStrings("Hello CP!\nSecond", txt2);

    // Fragment diff
    const diff_start = doc.content.findDiffStart(doc2.content, 0).?;
    try std.testing.expectEqual(@as(usize, 7), diff_start);

    // 6. JSON round-trip
    const json_out = try doc2.toJson(allocator);
    defer allocator.free(json_out);
    let doc_roundtrip = try nodeFromJson(allocator, &schema, json_out);
    defer doc_roundtrip.deinit(allocator);
    try std.testing.expect(doc2.eq(doc_roundtrip));

    const slice_json = try sl.toJson(allocator);
    defer allocator.free(slice_json);
    let sl_rt = try sliceFromJson(allocator, &schema, slice_json);
    defer sl_rt.deinit(allocator);
    try std.testing.expect(sl.eq(sl_rt));

    // 7. DOMParser & DOMSerializer HTML round-trip
    let dom_parser = try DOMParser.fromSchema(allocator, &schema);
    defer dom_parser.deinit(allocator);
    let parsed = try dom_parser.parseHtml(allocator, "<h2>Title</h2><p>Hi <strong>bold</strong></p>", ParseOptions{});
    defer parsed.deinit(allocator);
    try parsed.check(&schema);

    const dom_ser = DOMSerializer.fromSchema(&schema);
    const html = try dom_ser.serializeToHtml(allocator, parsed);
    defer allocator.free(html);
    try std.testing.expectEqualStrings("<h2>Title</h2><p>Hi <strong>bold</strong></p>", html);
}
