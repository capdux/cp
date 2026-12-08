// CSS Stacking Context tree builder (port of render/stacking-context.ts)
const std = @import("std");
import { contains } from "../core/bitwise.cp";
import { Overflow, Position, DISPLAY_LIST_ITEM } from "../css/property_descriptors.cp";
import { getAbsoluteValue } from "../css/types/length.cp";
import { createCounterText } from "../css/types/counter.cp";
import { ContainerTree, ElementContainer, ElementKind, FLAG_CREATES_REAL_STACKING_CONTEXT, FLAG_CREATES_STACKING_CONTEXT, FLAG_IS_LIST_OWNER } from "../dom/containers.cp";
import { BoundCurves, calculateBorderBoxPath, calculatePaddingBoxPath, equalQuadPath } from "./geometry.cp";
import { RenderEffect, EFFECT_TARGET_BACKGROUND_BORDERS, EFFECT_TARGET_CONTENT, EFFECT_TARGET_ALL, isClipEffect } from "./effects.cp";

pub const NO_PAINT: u32 = 0xFFFFFFFF;
pub const NO_STACK: u32 = 0xFFFFFFFF;

pub struct ElementPaint {
    pub id: u32,
    pub container_id: u32,
    pub parent_paint: u32,
    pub curves: BoundCurves,
    pub effects: std.ArrayListUnmanaged(RenderEffect),
    pub list_marker: ([]const u8)? = null,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.effects.deinit(alloc);
        if (m := _.list_marker) {
            alloc.free(m);
            _.list_marker = null;
        }
    }
}

pub struct StackingContext {
    pub id: u32,
    pub element_paint_id: u32,
    pub inline_level: std.ArrayListUnmanaged(u32),
    pub non_inline_level: std.ArrayListUnmanaged(u32),
    pub negative_z_index: std.ArrayListUnmanaged(u32),
    pub zero_or_auto_z_index: std.ArrayListUnmanaged(u32),
    pub positive_z_index: std.ArrayListUnmanaged(u32),
    pub non_positioned_floats: std.ArrayListUnmanaged(u32),
    pub non_positioned_inline_level: std.ArrayListUnmanaged(u32),

    pub static fn init(id: u32, element_paint_id: u32): StackingContext {
        return StackingContext {
            id: id,
            element_paint_id: element_paint_id,
            inline_level: std.ArrayListUnmanaged(u32).empty,
            non_inline_level: std.ArrayListUnmanaged(u32).empty,
            negative_z_index: std.ArrayListUnmanaged(u32).empty,
            zero_or_auto_z_index: std.ArrayListUnmanaged(u32).empty,
            positive_z_index: std.ArrayListUnmanaged(u32).empty,
            non_positioned_floats: std.ArrayListUnmanaged(u32).empty,
            non_positioned_inline_level: std.ArrayListUnmanaged(u32).empty,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.inline_level.deinit(alloc);
        _.non_inline_level.deinit(alloc);
        _.negative_z_index.deinit(alloc);
        _.zero_or_auto_z_index.deinit(alloc);
        _.positive_z_index.deinit(alloc);
        _.non_positioned_floats.deinit(alloc);
        _.non_positioned_inline_level.deinit(alloc);
    }
}

pub struct StackingTree {
    pub paints: std.ArrayListUnmanaged(ElementPaint),
    pub contexts: std.ArrayListUnmanaged(StackingContext),
    pub root_stack_id: u32 = NO_STACK,
    pub alloc: std.mem.Allocator,

    pub static fn init(alloc: std.mem.Allocator): StackingTree {
        return StackingTree {
            paints: std.ArrayListUnmanaged(ElementPaint).empty,
            contexts: std.ArrayListUnmanaged(StackingContext).empty,
            alloc: alloc,
        };
    }

    pub fn deinit(*_) {
        let i: usize = 0;
        while (i < _.paints.items.len) {
            _.paints.items[i].deinit(_.alloc);
            i += 1;
        }
        _.paints.deinit(_.alloc);

        let j: usize = 0;
        while (j < _.contexts.items.len) {
            _.contexts.items[j].deinit(_.alloc);
            j += 1;
        }
        _.contexts.deinit(_.alloc);
    }

    pub fn getEffectsForTarget(alloc: std.mem.Allocator, tree: *const ContainerTree, paint_id: u32, target: u32): !std.ArrayListUnmanaged(RenderEffect) {
        let out = std.ArrayListUnmanaged(RenderEffect).empty;
        errdefer out.deinit(alloc);

        // Walk ancestor chain from root down to paint_id
        let chain = std.ArrayListUnmanaged(u32).empty;
        defer chain.deinit(alloc);
        let cur = paint_id;
        while (cur != NO_PAINT && cur < _.paints.items.len) {
            try chain.append(alloc, cur);
            cur = _.paints.items[cur].parent_paint;
        }

        let idx = chain.items.len;
        while (idx > 0) {
            idx -= 1;
            const pid = chain.items[idx];
            const paint = &_.paints.items[pid];
            const is_self = (pid == paint_id);
            for (eff of paint.effects.items) {
                if (!is_self && isClipEffect(eff)) {
                    const c = &tree.containers.items[paint.container_id];
                    if (c.styles.overflow_x != Overflow.Visible) {
                        const pad_box = calculatePaddingBoxPath(paint.curves);
                        try out.append(alloc, RenderEffect.clip(pad_box, EFFECT_TARGET_ALL));
                    }
                    continue;
                }
                if (contains(eff.target, target)) {
                    try out.append(alloc, eff);
                }
            }
        }
        return out;
    }
}

fn createElementPaint(st: *StackingTree, tree: *const ContainerTree, container_id: u32, parent_paint: u32): !u32 {
    const c = &tree.containers.items[container_id];
    const curves = BoundCurves.init(c.bounds, &c.styles);
    let effects = std.ArrayListUnmanaged(RenderEffect).empty;
    errdefer effects.deinit(st.alloc);

    if (c.styles.opacity < 1.0) {
        try effects.append(st.alloc, RenderEffect.makeOpacity(c.styles.opacity));
    }
    if (mat := c.styles.transform) {
        const ox = c.bounds.left + getAbsoluteValue(c.styles.transform_origin.first, c.bounds.width);
        const oy = c.bounds.top + getAbsoluteValue(c.styles.transform_origin.second, c.bounds.height);
        try effects.append(st.alloc, RenderEffect.transform(ox, oy, mat));
    }
    if (c.styles.overflow_x != Overflow.Visible || c.styles.overflow_y != Overflow.Visible) {
        const border_box = calculateBorderBoxPath(curves);
        const padding_box = calculatePaddingBoxPath(curves);
        if (equalQuadPath(border_box, padding_box)) {
            try effects.append(st.alloc, RenderEffect.clip(border_box, EFFECT_TARGET_ALL));
        } else {
            try effects.append(st.alloc, RenderEffect.clip(border_box, EFFECT_TARGET_BACKGROUND_BORDERS));
            try effects.append(st.alloc, RenderEffect.clip(padding_box, EFFECT_TARGET_CONTENT));
        }
    }

    const id: u32 = st.paints.items.len as u32;
    try st.paints.append(st.alloc, ElementPaint {
        id: id,
        container_id: container_id,
        parent_paint: parent_paint,
        curves: curves,
        effects: effects,
    });
    return id;
}

fn createStackContext(st: *StackingTree, paint_id: u32): !u32 {
    const id: u32 = st.contexts.items.len as u32;
    try st.contexts.append(st.alloc, StackingContext.init(id, paint_id));
    return id;
}

fn insertSortedZIndex(st: *StackingTree, tree: *const ContainerTree, list: *std.ArrayListUnmanaged(u32), stack_id: u32, order: i32): !void {
    let insert_pos: usize = list.items.len;
    let i: usize = 0;
    while (i < list.items.len) {
        const existing_sid = list.items[i];
        const existing_pid = st.contexts.items[existing_sid].element_paint_id;
        const existing_cid = st.paints.items[existing_pid].container_id;
        const existing_order = tree.containers.items[existing_cid].styles.z_index.order;
        if (order < existing_order) {
            insert_pos = i;
            break;
        }
        i += 1;
    }
    try list.insert(st.alloc, insert_pos, stack_id);
}

fn processListItems(st: *StackingTree, tree: *const ContainerTree, owner: *const ElementContainer, list_items: []const u32): !void {
    let numbering: i32 = if (owner.kind == ElementKind.OL) owner.ol_start else 1;
    const reversed = owner.kind == ElementKind.OL && owner.ol_reversed;
    if (reversed && list_items.len > 0) {
        numbering = list_items.len as i32;
    }
    for (paint_id of list_items) {
        const cid = st.paints.items[paint_id].container_id;
        const item = &tree.containers.items[cid];
        if (item.has_li_value) {
            numbering = item.li_value;
        }
        const marker = try createCounterText(st.alloc, numbering, item.styles.list_style_type, true);
        if (old := st.paints.items[paint_id].list_marker) {
            st.alloc.free(old);
        }
        st.paints.items[paint_id].list_marker = marker;
        numbering += if (reversed) -1 else 1;
    }
}

fn parseStackTree(
    st: *StackingTree,
    tree: *const ContainerTree,
    parent_paint_id: u32,
    stack_id: u32,
    real_stack_id: u32,
    list_items: *std.ArrayListUnmanaged(u32),
): !void {
    const parent_cid = st.paints.items[parent_paint_id].container_id;
    const child_ids = tree.containers.items[parent_cid].children.items;

    for (child_cid of child_ids) {
        const child = &tree.containers.items[child_cid];
        const treat_as_real = contains(child.flags, FLAG_CREATES_REAL_STACKING_CONTEXT);
        const creates_stack = contains(child.flags, FLAG_CREATES_STACKING_CONTEXT);
        const paint_id = try createElementPaint(st, tree, child_cid, parent_paint_id);

        if (contains(child.styles.display, DISPLAY_LIST_ITEM)) {
            try list_items.append(st.alloc, paint_id);
        }

        const is_owner = contains(child.flags, FLAG_IS_LIST_OWNER);
        let own_list_items = std.ArrayListUnmanaged(u32).empty;
        defer own_list_items.deinit(st.alloc);
        const active_list = if (is_owner) &own_list_items else list_items;

        if (treat_as_real || creates_stack) {
            const parent_stack_id = if (treat_as_real || child.styles.isPositioned()) real_stack_id else stack_id;
            const new_stack_id = try createStackContext(st, paint_id);

            if (child.styles.isPositioned() || child.styles.opacity < 1.0 || child.styles.isTransformed()) {
                const order = child.styles.z_index.order;
                if (order < 0) {
                    try insertSortedZIndex(st, tree, &st.contexts.items[parent_stack_id].negative_z_index, new_stack_id, order);
                } else if (order > 0) {
                    try insertSortedZIndex(st, tree, &st.contexts.items[parent_stack_id].positive_z_index, new_stack_id, order);
                } else {
                    try st.contexts.items[parent_stack_id].zero_or_auto_z_index.append(st.alloc, new_stack_id);
                }
            } else if (child.styles.isFloating()) {
                try st.contexts.items[parent_stack_id].non_positioned_floats.append(st.alloc, new_stack_id);
            } else {
                try st.contexts.items[parent_stack_id].non_positioned_inline_level.append(st.alloc, new_stack_id);
            }

            const next_real = if (treat_as_real) new_stack_id else real_stack_id;
            try parseStackTree(st, tree, paint_id, new_stack_id, next_real, active_list);
        } else {
            if (child.styles.isInlineLevel()) {
                try st.contexts.items[stack_id].inline_level.append(st.alloc, paint_id);
            } else {
                try st.contexts.items[stack_id].non_inline_level.append(st.alloc, paint_id);
            }
            try parseStackTree(st, tree, paint_id, stack_id, real_stack_id, active_list);
        }

        if (is_owner) {
            try processListItems(st, tree, child, own_list_items.items);
        }
    }
}

pub fn parseStackingContexts(alloc: std.mem.Allocator, tree: *const ContainerTree): !StackingTree {
    let st = StackingTree.init(alloc);
    errdefer st.deinit();
    if (tree.root_id == 0xFFFFFFFF || tree.containers.items.len == 0) {
        return st;
    }
    const root_paint_id = try createElementPaint(&st, tree, tree.root_id, NO_PAINT);
    const root_stack_id = try createStackContext(&st, root_paint_id);
    st.root_stack_id = root_stack_id;

    let root_list_items = std.ArrayListUnmanaged(u32).empty;
    defer root_list_items.deinit(alloc);
    try parseStackTree(&st, tree, root_paint_id, root_stack_id, root_stack_id, &root_list_items);
    return st;
}
