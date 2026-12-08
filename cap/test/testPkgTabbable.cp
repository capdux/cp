const std = @import("std");
import {
    DomTree,
    Visibility,
    DisplayCheck,
    TabbableOptions,
    tabbable,
    focusable,
    isTabbable,
    isFocusable,
    getTabIndex,
} from "../../packages/tabbable/src/index.cp";

fn testTabOrderAndFilters(alloc: std.mem.Allocator): !void {
    let tree = DomTree{};
    defer tree.deinit(alloc);

    const root = try tree.createElement(alloc, "DIV");
    const btn_reg = try tree.createElement(alloc, "BUTTON");
    const btn_t2 = try tree.createElement(alloc, "BUTTON");
    try tree.setTabIndex(alloc, btn_t2, "2");
    const btn_t1 = try tree.createElement(alloc, "BUTTON");
    try tree.setTabIndex(alloc, btn_t1, "1");
    const btn_neg = try tree.createElement(alloc, "BUTTON");
    try tree.setTabIndex(alloc, btn_neg, "-1");
    const btn_dis = try tree.createElement(alloc, "BUTTON");
    tree.getMut(btn_dis).disabled = true;
    const link_href = try tree.createElement(alloc, "A");
    try tree.getMut(link_href).setAttr(alloc, "href", "https://example.com");
    tree.getMut(link_href).tab_index = 0;
    const link_no_href = try tree.createElement(alloc, "A");
    const hidden_input = try tree.createElement(alloc, "INPUT");
    tree.getMut(hidden_input).input_type = "hidden";
    const vis_hidden = try tree.createElement(alloc, "BUTTON");
    tree.getMut(vis_hidden).visibility = Visibility.Hidden;

    try tree.appendChild(alloc, root, btn_reg);
    try tree.appendChild(alloc, root, btn_t2);
    try tree.appendChild(alloc, root, btn_t1);
    try tree.appendChild(alloc, root, btn_neg);
    try tree.appendChild(alloc, root, btn_dis);
    try tree.appendChild(alloc, root, link_href);
    try tree.appendChild(alloc, root, link_no_href);
    try tree.appendChild(alloc, root, hidden_input);
    try tree.appendChild(alloc, root, vis_hidden);

    const tabs = try tabbable(alloc, &tree, root, TabbableOptions{});
    defer alloc.free(tabs);
    try std.testing.expectEqual(@as(usize, 4), tabs.len);
    try std.testing.expectEqual(btn_t1, tabs[0]);
    try std.testing.expectEqual(btn_t2, tabs[1]);
    try std.testing.expectEqual(btn_reg, tabs[2]);
    try std.testing.expectEqual(link_href, tabs[3]);

    const foc = try focusable(alloc, &tree, root, TabbableOptions{});
    defer alloc.free(foc);
    try std.testing.expectEqual(@as(usize, 5), foc.len); // includes btn_neg
    try std.testing.expect(!isTabbable(&tree, btn_neg, TabbableOptions{}));
    try std.testing.expect(isFocusable(&tree, btn_neg, TabbableOptions{}));
    try std.testing.expect(!isTabbable(&tree, btn_dis, TabbableOptions{}));
    try std.testing.expect(!isTabbable(&tree, link_no_href, TabbableOptions{}));
    try std.testing.expect(!isTabbable(&tree, hidden_input, TabbableOptions{}));
    try std.testing.expect(!isTabbable(&tree, vis_hidden, TabbableOptions{}));
}

fn testRadioFieldsetInertDetailsShadow(alloc: std.mem.Allocator): !void {
    let tree = DomTree{};
    defer tree.deinit(alloc);

    const root = try tree.createElement(alloc, "DIV");
    const r1 = try tree.createElement(alloc, "INPUT");
    tree.getMut(r1).input_type = "radio";
    tree.getMut(r1).name_attr = "grp";
    const r2 = try tree.createElement(alloc, "INPUT");
    tree.getMut(r2).input_type = "radio";
    tree.getMut(r2).name_attr = "grp";
    tree.getMut(r2).checked = true;
    try tree.appendChild(alloc, root, r1);
    try tree.appendChild(alloc, root, r2);
    try std.testing.expect(!isTabbable(&tree, r1, TabbableOptions{}));
    try std.testing.expect(isTabbable(&tree, r2, TabbableOptions{}));

    // Disabled fieldset with legend exception
    const fs = try tree.createElement(alloc, "FIELDSET");
    tree.getMut(fs).disabled = true;
    const leg = try tree.createElement(alloc, "LEGEND");
    const in_leg = try tree.createElement(alloc, "INPUT");
    const out_leg = try tree.createElement(alloc, "INPUT");
    try tree.appendChild(alloc, root, fs);
    try tree.appendChild(alloc, fs, leg);
    try tree.appendChild(alloc, leg, in_leg);
    try tree.appendChild(alloc, fs, out_leg);
    try std.testing.expect(isTabbable(&tree, in_leg, TabbableOptions{}));
    try std.testing.expect(!isTabbable(&tree, out_leg, TabbableOptions{}));

    // Inert container + modal dialog escape
    const inert_div = try tree.createElement(alloc, "DIV");
    try tree.getMut(inert_div).setAttr(alloc, "inert", "");
    const inert_btn = try tree.createElement(alloc, "BUTTON");
    try tree.appendChild(alloc, root, inert_div);
    try tree.appendChild(alloc, inert_div, inert_btn);
    try std.testing.expect(!isTabbable(&tree, inert_btn, TabbableOptions{}));

    // Details with summary (closed vs open)
    const det = try tree.createElement(alloc, "DETAILS");
    const sum = try tree.createElement(alloc, "SUMMARY");
    tree.getMut(sum).tab_index = 0;
    const inside_det = try tree.createElement(alloc, "BUTTON");
    try tree.appendChild(alloc, root, det);
    try tree.appendChild(alloc, det, sum);
    try tree.appendChild(alloc, det, inside_det);
    try std.testing.expect(!isTabbable(&tree, det, TabbableOptions{}));
    try std.testing.expect(isTabbable(&tree, sum, TabbableOptions{}));
    try std.testing.expect(!isTabbable(&tree, inside_det, TabbableOptions{}));
    tree.getMut(det).open = true;
    try std.testing.expect(isTabbable(&tree, inside_det, TabbableOptions{}));

    // Contenteditable default tabIndex = 0
    const ce = try tree.createElement(alloc, "DIV");
    try tree.getMut(ce).setAttr(alloc, "contenteditable", "true");
    try tree.appendChild(alloc, root, ce);
    try std.testing.expectEqual(@as(i32, 0), getTabIndex(&tree, ce));
    try std.testing.expect(isTabbable(&tree, ce, TabbableOptions{}));

    // Shadow DOM traversal
    const host = try tree.createElement(alloc, "MY-WIDGET");
    const sr = try tree.createShadowRoot(alloc, host);
    const shadow_btn = try tree.createElement(alloc, "BUTTON");
    try tree.appendChild(alloc, sr, shadow_btn);
    try tree.appendChild(alloc, root, host);
    const sh_tabs = try tabbable(alloc, &tree, host, TabbableOptions{ get_shadow_root: true });
    defer alloc.free(sh_tabs);
    try std.testing.expectEqual(@as(usize, 1), sh_tabs.len);
    try std.testing.expectEqual(shadow_btn, sh_tabs[0]);
}

fn main(): !void {
    const alloc: std.mem.Allocator = std.heap.page_allocator;
    try testTabOrderAndFilters(alloc);
    try testRadioFieldsetInertDetailsShadow(alloc);
}
