// Tests for hastscript (npm/hastscript@9.0.3)
const std = @import("std");
import { test, expect } from "cap:test";
import {
    h,
    s,
    createH,
    createAutomaticRuntime,
    HTML_SCHEMA,
    SVG_SCHEMA,
    PropInput,
    PropValue,
    ChildInput,
    StyleEntry,
    HastNodeType,
    serializeStyle,
} from "hastscript";

test("hastscript: h() basic HTML elements, selector, class merge, and children", () => {
    const alloc = std.testing.allocator;

    const props: [3]PropInput = [
        PropInput { key: "class", value: PropValue.fromStr("gamma delta") },
        PropInput { key: "disabled", value: PropValue.fromStr("") },
        PropInput { key: "tabindex", value: PropValue.fromStr("2") },
    ];
    const children: [2]ChildInput = [
        ChildInput.fromText("Hello "),
        ChildInput.fromNumber(42),
    ];

    let el = try h(alloc, "button#submit.alpha.beta", props[0..], children[0..]);
    defer el.deinit();

    expect(el.node_type == .element).toBe(true);
    expect(std.mem.eql(u8, el.tag_name, "button")).toBe(true);
    expect(std.mem.eql(u8, el.getProperty("id").?.str_val, "submit")).toBe(true);
    expect(el.hasClass("alpha")).toBe(true);
    expect(el.hasClass("beta")).toBe(true);
    expect(el.hasClass("gamma")).toBe(true);
    expect(el.hasClass("delta")).toBe(true);
    expect(el.getProperty("disabled").?.bool_val).toBe(true);
    expect(el.getProperty("tabIndex").?.num_val == 2.0).toBe(true);
    expect(el.children.items.len == 2).toBe(true);
    expect(std.mem.eql(u8, el.children.items[0].text_value, "Hello ")).toBe(true);
    expect(std.mem.eql(u8, el.children.items[1].text_value, "42")).toBe(true);
});

test("hastscript: s() SVG case-sensitive tag names, default <g>, style, template, and JSX runtime", () => {
    const alloc = std.testing.allocator;
    const empty_props: [0]PropInput = [];
    const empty_children: [0]ChildInput = [];

    // SVG case-sensitive tag adjustment
    let grad = try s(alloc, "lineargradient#g1", empty_props[0..], empty_children[0..]);
    defer grad.deinit();
    expect(std.mem.eql(u8, grad.tag_name, "linearGradient")).toBe(true);

    // SVG default tag is "g"
    let group = try s(alloc, ".layer", empty_props[0..], empty_children[0..]);
    defer group.deinit();
    expect(std.mem.eql(u8, group.tag_name, "g")).toBe(true);
    expect(group.hasClass("layer")).toBe(true);

    // Style object serialization
    const styles: [2]StyleEntry = [
        StyleEntry { key: "color", value: "red" },
        StyleEntry { key: "font-size", value: "14px" },
    ];
    const style_props: [1]PropInput = [
        PropInput { key: "style", value: PropValue.fromStyle(styles[0..]) },
    ];
    let styled = try h(alloc, "span", style_props[0..], empty_children[0..]);
    defer styled.deinit();
    expect(std.mem.eql(u8, styled.getProperty("style").?.str_val, "color: red; font-size: 14px")).toBe(true);

    // HTML <template> moves children into .content root
    const tpl_children: [1]ChildInput = [ChildInput.fromText("inside")];
    let tpl = try h(alloc, "template", empty_props[0..], tpl_children[0..]);
    defer tpl.deinit();
    expect(tpl.children.items.len == 0).toBe(true);
    expect(tpl.content != null).toBe(true);
    expect(tpl.content.?.children.items.len == 1).toBe(true);
    expect(std.mem.eql(u8, tpl.content.?.children.items[0].text_value, "inside")).toBe(true);

    // Automatic JSX runtime fragment (null -> root)
    const rt = createAutomaticRuntime(createH(HTML_SCHEMA));
    let frag = try rt.jsx(alloc, null, empty_props[0..], tpl_children[0..]);
    defer frag.deinit();
    expect(frag.node_type == .root).toBe(true);
    expect(frag.children.items.len == 1).toBe(true);
});
