import {
    DomNode,
    DomRect,
    isDocument,
    isInput,
    isVisible,
    ownerDocument,
    camelize,
    camelizeStyleName,
    hyphenate,
    hyphenateStyleName,
    isTransform,
    getStyle,
    setStyle,
    hasClass,
    addClass,
    removeClass,
    toggleClass,
    getAttribute,
    setAttribute,
    getText,
    setText,
    prepend,
    insertAfter,
    remove,
    matches,
    contains,
    closest,
    querySelectorAll,
    childElements,
    parents,
    siblings,
    nextUntil,
    offset,
    width,
    height,
    position,
    scrollParent,
    scrollTo,
    scrollbarSize,
    addEventListener,
    removeEventListener,
    triggerEvent,
    AnimationFrameQueue,
    AnimateProp,
    animate,
    resetTransition,
    parseDurationMs,
} from "../../packages/dom-helpers/src/index.cp";
const std = @import("std");

fn onClickCount(ctx: (*anyopaque)?, target: *DomNode, ev_type: []const u8) {
    * = target;
    * = ev_type;
    let p: *usize = unsafe { @ptrCast(@alignCast(ctx.?)) };
    p.* += 1;
}

fn main(): !void {
    const alloc = std.heap.page_allocator;

    // 1. Style name transforms & isTransform
    const c1 = try camelize(alloc, "background-color");
    defer alloc.free(c1);
    try std.testing.expectEqualStrings("backgroundColor", c1);
    const c2 = try camelizeStyleName(alloc, "-ms-transform");
    defer alloc.free(c2);
    try std.testing.expectEqualStrings("msTransform", c2);
    const h1 = try hyphenate(alloc, "borderTopWidth");
    defer alloc.free(h1);
    try std.testing.expectEqualStrings("border-top-width", h1);
    const h2 = try hyphenateStyleName(alloc, "msTransform");
    defer alloc.free(h2);
    try std.testing.expectEqualStrings("-ms-transform", h2);
    try std.testing.expect(isTransform("translateX"));
    try std.testing.expect(!isTransform("opacity"));

    // 2. DOM tree, classes, attributes, text, insertion/removal
    let doc = try DomNode.createDocument(alloc);
    defer doc.destroy();
    let root = try DomNode.createElement(alloc, "div", doc);
    defer root.destroy();
    let child1 = try DomNode.createElement(alloc, "input", doc);
    defer child1.destroy();
    let child2 = try DomNode.createElement(alloc, "span", doc);
    defer child2.destroy();
    let child3 = try DomNode.createElement(alloc, "button", doc);
    defer child3.destroy();

    try doc.appendChild(root);
    try root.appendChild(child1);
    try root.appendChild(child2);
    try std.testing.expect(try insertAfter(child3, child1));
    try std.testing.expectEqual(child3, root.children.items[1]);

    try std.testing.expect(isDocument(doc));
    try std.testing.expect(isInput(child1));
    try std.testing.expect(!isInput(child2));
    try std.testing.expectEqual(@as((*DomNode)?, doc), ownerDocument(child1));

    try addClass(child2, "active");
    try addClass(child2, "primary");
    try std.testing.expect(hasClass(child2, "active"));
    try toggleClass(child2, "active");
    try std.testing.expect(!hasClass(child2, "active"));
    try removeClass(child2, "primary");
    try std.testing.expect(!hasClass(child2, "primary"));

    try setAttribute(child1, "data-role", "search");
    try std.testing.expectEqualStrings("search", getAttribute(child1, "data-role").?);
    try setText(child2, "hello dom");
    const txt = try getText(child2, alloc);
    defer alloc.free(txt);
    try std.testing.expectEqualStrings("hello dom", txt);

    // 3. Traversal: matches, contains, closest, querySelectorAll, siblings, nextUntil
    try root.setId("app");
    try addClass(child3, "stop");
    try std.testing.expect(matches(root, "#app"));
    try std.testing.expect(matches(child1, "[data-role=search]"));
    try std.testing.expect(contains(root, child2));
    try std.testing.expectEqual(@as((*DomNode)?, root), closest(child2, "#app", null));

    const found = try querySelectorAll(doc, alloc, "button.stop, input");
    defer alloc.free(found);
    try std.testing.expectEqual(@as(usize, 2), found.len);

    const sibs = try siblings(child1, alloc);
    defer alloc.free(sibs);
    try std.testing.expectEqual(@as(usize, 2), sibs.len);

    const until = try nextUntil(child1, alloc, "span");
    defer alloc.free(until);
    try std.testing.expectEqual(@as(usize, 1), until.len);
    try std.testing.expectEqual(child3, until[0]);

    const els = try childElements(root, alloc);
    defer alloc.free(els);
    try std.testing.expectEqual(@as(usize, 3), els.len);

    const pars = try parents(child2, alloc);
    defer alloc.free(pars);
    try std.testing.expectEqual(@as(usize, 1), pars.len);

    // 4. Geometry, offset, position, scrollParent, scrollTo, scrollbarSize
    root.rect = DomRect{ .top = 10.0, .left = 20.0, .width = 400.0, .height = 200.0 };
    root.scroll_height = 800.0;
    try setStyle(root, "position", "relative");
    try setStyle(root, "overflow-y", "auto");
    try setStyle(root, "borderTopWidth", "2px");
    child2.rect = DomRect{ .top = 350.0, .left = 30.0, .width = 100.0, .height = 40.0 };
    try setStyle(child2, "marginTop", "5px");

    try std.testing.expect(isVisible(child2));
    try std.testing.expectEqual(@as(f64, 100.0), width(child2, false));
    try std.testing.expectEqual(@as(f64, 40.0), height(child2, false));
    const pos = position(child2, null);
    try std.testing.expectEqual(@as(f64, 333.0), pos.top);
    try std.testing.expectEqual(@as((*DomNode)?, root), scrollParent(child2, false));
    const scrolled = scrollTo(child2, null);
    try std.testing.expectEqual(@as(f64, 190.0), scrolled);
    try std.testing.expectEqual(@as(f64, 15.0), scrollbarSize(100.0, 85.0));

    // 5. Events, AnimationFrameQueue, animate & resetTransition
    let clicks: usize = 0;
    try addEventListener(child3, "click", &onClickCount, &clicks, false);
    try std.testing.expectEqual(@as(usize, 1), triggerEvent(child3, "click"));
    try std.testing.expectEqual(@as(usize, 1), clicks);
    removeEventListener(child3, "click", &onClickCount, false);
    try std.testing.expectEqual(@as(usize, 0), triggerEvent(child3, "click"));

    let raf = AnimationFrameQueue.init(alloc);
    defer raf.deinit();
    const fid = try raf.request();
    try std.testing.expectEqual(@as(usize, 1), raf.activeCount());
    raf.cancel(fid);
    try std.testing.expectEqual(@as(usize, 0), raf.activeCount());

    const anim_props: [2]AnimateProp = [
        AnimateProp{ .name = "opacity", .value = "0.5" },
        AnimateProp{ .name = "translateX", .value = "10px" },
    ];
    try animate(child2, &anim_props, 250, "ease-in");
    try std.testing.expectEqualStrings("0.5", getStyle(child2, "opacity"));
    try std.testing.expectEqualStrings("translateX(10px) ", getStyle(child2, "transform"));
    try std.testing.expectEqual(@as(u64, 250), parseDurationMs(child2));
    try resetTransition(child2);
    try std.testing.expectEqualStrings("", getStyle(child2, "transition"));

    * = remove(child3);
    try prepend(child3, root);
    try std.testing.expectEqual(child3, root.children.items[0]);
}
