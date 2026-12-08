import {
    DomDocument,
    NamespaceBinding,
    XPathResultType,
    EvaluateOptions,
    VariableBinding,
    XPathValue,
    ValueKind,
    parse,
    evaluate,
    select,
    select1,
    useNamespaces,
    createNSResolver,
    getPathToNode,
    serializeNode,
    analyzeExpression,
    foldConstants,
    XPathCache,
    XPathEvaluator,
} from "../../packages/xpath/src/index.cp";
const std = @import("std");

fn main(): !void {
    const alloc: std.mem.Allocator = std.heap.page_allocator;

    const xml =
        "<library xmlns:bk=\"http://example.com/books\">" ++
        "  <book id=\"b1\" category=\"tech\"><title>CP Guide</title><price>30</price></book>" ++
        "  <book id=\"b2\" category=\"fiction\"><title>Stars</title><price>15</price></book>" ++
        "  <bk:special><bk:name>Rare Edition</bk:name></bk:special>" ++
        "</library>";

    let doc = try DomDocument.parseXml(alloc, xml);
    defer doc.deinit();

    // 1. select() node-set query with predicate
    let res1 = try select(alloc, "/library/book[@category='tech']/title", &doc, doc.root_id);
    defer res1.deinit(alloc);
    try std.testing.expectEqual(ValueKind.NodeSet, res1.kind);
    try std.testing.expectEqual(@as(usize, 1), res1.nodeset.?.size());
    const title_str = try res1.toString(alloc, &doc);
    defer alloc.free(title_str);
    try std.testing.expectEqualStrings("CP Guide", title_str);

    // 2. select1() + getPathToNode() + serializeNode()
    const b2_opt = try select1(alloc, "//book[2]", &doc, doc.root_id);
    try std.testing.expect(b2_opt != null);
    const path = try getPathToNode(alloc, &doc, b2_opt.?);
    defer alloc.free(path);
    try std.testing.expectEqualStrings("/library/book[2]", path);
    const ser = try serializeNode(alloc, &doc, b2_opt.?);
    defer alloc.free(ser);
    try std.testing.expect(std.mem.indexOf(u8, ser, "<title>Stars</title>") != null);

    // 3. Core functions: sum(), count(), concat(), normalize-space(), translate(), id()
    let sum_res = try evaluate(alloc, "sum(//book/price)", &doc, doc.root_id, &.{}, XPathResultType.NUMBER_TYPE);
    defer sum_res.deinit();
    try std.testing.expectEqual(@as(f64, 45.0), sum_res.number_value);

    let cnt_res = try evaluate(alloc, "count(//book[price > 20])", &doc, doc.root_id, &.{}, XPathResultType.NUMBER_TYPE);
    defer cnt_res.deinit();
    try std.testing.expectEqual(@as(f64, 1.0), cnt_res.number_value);

    let str_res = try evaluate(alloc, "concat(translate('abc', 'b', 'B'), '-', string-length('hello'))", &doc, doc.root_id, &.{}, XPathResultType.STRING_TYPE);
    defer str_res.deinit();
    try std.testing.expectEqualStrings("aBc-5", str_res.string_value);

    let id_res = try evaluate(alloc, "string(id('b2')/title)", &doc, doc.root_id, &.{}, XPathResultType.STRING_TYPE);
    defer id_res.deinit();
    try std.testing.expectEqualStrings("Stars", id_res.string_value);

    // 4. Namespace-aware queries via useNamespaces() and createNSResolver()
    const ns_bindings: [1]NamespaceBinding = [NamespaceBinding{ .prefix = "b", .uri = "http://example.com/books" }];
    const ns_sel = useNamespaces(&ns_bindings);
    let ns_val = try ns_sel.select(alloc, "//b:special/b:name", &doc, doc.root_id);
    defer ns_val.deinit(alloc);
    const ns_text = try ns_val.toString(alloc, &doc);
    defer alloc.free(ns_text);
    try std.testing.expectEqualStrings("Rare Edition", ns_text);

    const resolver = createNSResolver(&doc, doc.documentElement().?);
    try std.testing.expectEqualStrings("http://example.com/books", resolver.lookupNamespaceURI("bk").?);

    // 5. Variables, compiled XPath, AST analyzer, constant folding, and XPathCache
    let compiled = try parse(alloc, "//book[price >= $min_price]");
    defer compiled.deinit();
    const vars: [1]VariableBinding = [VariableBinding{ .name = "min_price", .value = XPathValue.fromNumber(25.0) }];
    const matched_nodes = try compiled.selectNodes(&doc, doc.root_id, EvaluateOptions{ .variables = &vars });
    defer alloc.free(matched_nodes);
    try std.testing.expectEqual(@as(usize, 1), matched_nodes.len);

    const stats = analyzeExpression(&compiled.arena);
    try std.testing.expect(stats.uses_descendant_axis);
    try std.testing.expectEqual(@as(usize, 1), stats.variable_refs);

    let arith = try parse(alloc, "2 + 3 * 4");
    defer arith.deinit();
    const folded = foldConstants(&arith.arena);
    try std.testing.expect(folded >= 2);
    const arith_val = try arith.evaluateNumber(&doc, doc.root_id, EvaluateOptions{});
    try std.testing.expectEqual(@as(f64, 14.0), arith_val);

    let cache = XPathCache.init(alloc, 4);
    defer cache.deinit();
    * = try cache.getOrParse("//book/title");
    * = try cache.getOrParse("//book/title");
    try std.testing.expectEqual(@as(usize, 1), cache.hits);
    try std.testing.expectEqual(@as(usize, 1), cache.misses);

    const ev = XPathEvaluator.init(alloc);
    let ev_res = try ev.evaluate("boolean(//book)", &doc, doc.root_id, &.{}, XPathResultType.BOOLEAN_TYPE);
    defer ev_res.deinit();
    try std.testing.expect(ev_res.boolean_value);
}
