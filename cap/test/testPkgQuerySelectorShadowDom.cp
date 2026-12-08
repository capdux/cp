import {
    ShadowElement,
    AttrPair,
    normalizeSelector,
    splitByCharacterUnlessQuoted,
    collectAllElementsDeep,
    querySelectorDeep,
    querySelectorAllDeep
} from "query-selector-shadow-dom";
const std = @import("std");

fn main(): !void {
    const allocator = std.heap.page_allocator;

    const norm = try normalizeSelector(allocator, "  div   /* comment */  >   a.btn[href^=\"https://\"]  ");
    defer allocator.free(norm);
    if (!std.mem.eql(u8, norm, "div > a.btn[href^=\"https://\"]")) return error.BadNormalize;

    const split = try splitByCharacterUnlessQuoted(allocator, "a[title=\"x,y\"], b", ',');
    defer {
        for (s of split) allocator.free(s);
        allocator.free(split);
    }
    if (split.len != 2) return error.BadSplit;

    let doc = ShadowElement { nodeType: .document, tagName: "#document" };
    defer doc.deinit(allocator);
    let card = ShadowElement { tagName: "downloads-item", id: "item-1", parent: &doc };
    defer card.deinit(allocator);
    let sr = ShadowElement { nodeType: .document_fragment, tagName: "#shadow-root", host: &card };
    defer sr.deinit(allocator);
    const btnClasses: []const []const u8 = ["is-active"];
    const btnAttrs: []const AttrPair = [AttrPair { name: "href", value: "https://example.com" }];
    let btn = ShadowElement { tagName: "a", id: "remove", classList: btnClasses, attrs: btnAttrs, parent: &sr };
    defer btn.deinit(allocator);

    try sr.children.append(allocator, &btn);
    card.shadowRoot = &sr;
    try doc.children.append(allocator, &card);

    const allDeep = try collectAllElementsDeep(allocator, null, &doc);
    defer allocator.free(allDeep);
    if (allDeep.len != 2) return error.ExpectedTwoDeep;

    const found = (try querySelectorDeep(allocator, "downloads-item #remove.is-active[href^=\"https://\"]", &doc)) orelse return error.NotFound;
    if (!std.mem.eql(u8, found.id, "remove")) return error.WrongElement;

    const foundAll = try querySelectorAllDeep(allocator, "downloads-item > a", &doc);
    defer allocator.free(foundAll);
    if (foundAll.len != 1) return error.ExpectedOneMatch;
}
