// Source: Absorbed from /data/dev/capsurf/vendor/taffy | Synced: 2026-12-03
// Core node storage, layout input/output contracts, and shared box-sizing/absolute-positioning helpers.

import {
    Point,
    Size,
    Rect,
    AvailableSpace,
    Layout,
    f32Max,
    f32Min,
    f32Clamp,
    rectHorizontalSum,
    rectVerticalSum,
} from "./geometry.cp";
import {
    Display,
    BoxSizing,
    Position,
    Dimension,
    TrackSizingFunction,
    Style,
    resolveRectLp,
    resolveRectLpa,
} from "./style.cp";

pub type NodeId = u32;

pub err TaffyError {
    InvalidNode,
    OutOfMemory,
}

pub enum RunMode {
    PerformLayout,
    ComputeSize,
}

pub struct LayoutInput {
    run_mode: RunMode = .PerformLayout;
    known_width: f32? = null;
    known_height: f32? = null;
    parent_width: f32? = null;
    parent_height: f32? = null;
    avail_width: AvailableSpace = AvailableSpace.maxContent();
    avail_height: AvailableSpace = AvailableSpace.maxContent();
}

pub struct LayoutOutput {
    size: Size<f32> = Size<f32>{ width: 0.0, height: 0.0 };
    content_size: Size<f32> = Size<f32>{ width: 0.0, height: 0.0 };

    static fn fromSize(w: f32, h: f32): LayoutOutput {
        return LayoutOutput{
            size: Size<f32>{ width: w, height: h },
            content_size: Size<f32>{ width: w, height: h },
        };
    }

    static fn zero(): LayoutOutput {
        return LayoutOutput{};
    }
}

pub struct NodeData {
    style: Style = Style.default();
    layout: Layout = Layout.zero();
    children: []NodeId = [];
    children_len: usize = 0;
    owned_cols: []TrackSizingFunction = [];
    owned_rows: []TrackSizingFunction = [];
    dirty: bool = true;
}

pub struct TaffyStore {
    allocator: std.mem.Allocator;
    nodes: []NodeData = [];
    nodes_len: usize = 0;

    static fn init(): TaffyStore {
        return TaffyStore{
            allocator: std.heap.page_allocator,
            nodes: [],
            nodes_len: 0,
        };
    }

    static fn initWithAllocator(allocator: std.mem.Allocator): TaffyStore {
        return TaffyStore{
            allocator: allocator,
            nodes: [],
            nodes_len: 0,
        };
    }

    fn deinit(*_) {
        let i: usize = 0;
        while (i < _.nodes_len) {
            if (_.nodes[i].children.len > 0) {
                _.allocator.free(_.nodes[i].children);
                _.nodes[i].children = [];
                _.nodes[i].children_len = 0;
            }
            if (_.nodes[i].owned_cols.len > 0) {
                _.allocator.free(_.nodes[i].owned_cols);
                _.nodes[i].owned_cols = [];
            }
            if (_.nodes[i].owned_rows.len > 0) {
                _.allocator.free(_.nodes[i].owned_rows);
                _.nodes[i].owned_rows = [];
            }
            i += 1;
        }
        if (_.nodes.len > 0) {
            _.allocator.free(_.nodes);
            _.nodes = [];
        }
        _.nodes_len = 0;
    }

    fn isValid(id: NodeId): bool {
        return (id as usize) < _.nodes_len;
    }

    fn ensureNodeCapacity(*_, needed: usize): bool {
        if (needed <= _.nodes.len) {
            return true;
        }
        let new_cap: usize = if (_.nodes.len == 0) 16 else _.nodes.len * 2;
        while (new_cap < needed) {
            new_cap *= 2;
        }
        let new_buf = _.allocator.alloc(NodeData, new_cap) catch return false;
        let i: usize = 0;
        while (i < _.nodes_len) {
            new_buf[i] = _.nodes[i];
            i += 1;
        }
        if (_.nodes.len > 0) {
            _.allocator.free(_.nodes);
        }
        _.nodes = new_buf;
        return true;
    }

    fn cloneStyleTracks(*_, node_idx: usize, style: Style) {
        // Free previous owned track slices if any
        if (_.nodes[node_idx].owned_cols.len > 0) {
            _.allocator.free(_.nodes[node_idx].owned_cols);
            _.nodes[node_idx].owned_cols = [];
        }
        if (_.nodes[node_idx].owned_rows.len > 0) {
            _.allocator.free(_.nodes[node_idx].owned_rows);
            _.nodes[node_idx].owned_rows = [];
        }

        _.nodes[node_idx].style = style;
        if (style.grid_template_columns.len > 0) {
            let cols_copy = _.allocator.alloc(TrackSizingFunction, style.grid_template_columns.len) catch {
                _.nodes[node_idx].style.grid_template_columns = [];
                _.nodes[node_idx].style.grid_template_rows = [];
                return;
            };
            let i: usize = 0;
            while (i < style.grid_template_columns.len) {
                cols_copy[i] = style.grid_template_columns[i];
                i += 1;
            }
            _.nodes[node_idx].owned_cols = cols_copy;
            _.nodes[node_idx].style.grid_template_columns = cols_copy;
        } else {
            _.nodes[node_idx].style.grid_template_columns = [];
        }

        if (style.grid_template_rows.len > 0) {
            let rows_copy = _.allocator.alloc(TrackSizingFunction, style.grid_template_rows.len) catch {
                _.nodes[node_idx].style.grid_template_rows = [];
                return;
            };
            let j: usize = 0;
            while (j < style.grid_template_rows.len) {
                rows_copy[j] = style.grid_template_rows[j];
                j += 1;
            }
            _.nodes[node_idx].owned_rows = rows_copy;
            _.nodes[node_idx].style.grid_template_rows = rows_copy;
        } else {
            _.nodes[node_idx].style.grid_template_rows = [];
        }
    }

    fn allocNode(*_, style: Style): NodeId!TaffyError {
        if (!_.ensureNodeCapacity(_.nodes_len + 1)) {
            return error.OutOfMemory;
        }
        const idx = _.nodes_len;
        _.nodes[idx] = NodeData{};
        _.nodes_len += 1;
        _.cloneStyleTracks(idx, style);
        _.nodes[idx].dirty = true;
        return idx as NodeId;
    }

    fn setNodeStyle(*_, id: NodeId, style: Style): void!TaffyError {
        if (!_.isValid(id)) {
            return error.InvalidNode;
        }
        const idx = id as usize;
        _.cloneStyleTracks(idx, style);
        _.nodes[idx].dirty = true;
    }

    fn setNodeChildren(*_, parent: NodeId, children: []const NodeId): void!TaffyError {
        if (!_.isValid(parent)) {
            return error.InvalidNode;
        }
        const idx = parent as usize;
        if (_.nodes[idx].children.len > 0) {
            _.allocator.free(_.nodes[idx].children);
            _.nodes[idx].children = [];
            _.nodes[idx].children_len = 0;
        }
        if (children.len > 0) {
            let buf = _.allocator.alloc(NodeId, children.len) catch return error.OutOfMemory;
            let i: usize = 0;
            while (i < children.len) {
                buf[i] = children[i];
                i += 1;
            }
            _.nodes[idx].children = buf;
            _.nodes[idx].children_len = children.len;
        }
        _.nodes[idx].dirty = true;
    }

    fn appendNodeChild(*_, parent: NodeId, child: NodeId): void!TaffyError {
        if (!_.isValid(parent) || !_.isValid(child)) {
            return error.InvalidNode;
        }
        const idx = parent as usize;
        const old_len = _.nodes[idx].children_len;
        if (old_len >= _.nodes[idx].children.len) {
            const new_cap: usize = if (_.nodes[idx].children.len == 0) 4 else _.nodes[idx].children.len * 2;
            let new_buf = _.allocator.alloc(NodeId, new_cap) catch return error.OutOfMemory;
            let i: usize = 0;
            while (i < old_len) {
                new_buf[i] = _.nodes[idx].children[i];
                i += 1;
            }
            if (_.nodes[idx].children.len > 0) {
                _.allocator.free(_.nodes[idx].children);
            }
            _.nodes[idx].children = new_buf;
        }
        _.nodes[idx].children[old_len] = child;
        _.nodes[idx].children_len = old_len + 1;
        _.nodes[idx].dirty = true;
    }

    fn getChildren(id: NodeId): []const NodeId {
        if (!_.isValid(id)) {
            return [];
        }
        const idx = id as usize;
        return _.nodes[idx].children[0.._.nodes[idx].children_len];
    }

    fn getStyle(id: NodeId): Style {
        return _.nodes[id as usize].style;
    }

    fn getLayout(id: NodeId): Layout {
        return _.nodes[id as usize].layout;
    }

    fn setLayout(*_, id: NodeId, layout: Layout) {
        _.nodes[id as usize].layout = layout;
        _.nodes[id as usize].dirty = false;
    }

    fn setLocation(*_, id: NodeId, x: f32, y: f32) {
        _.nodes[id as usize].layout.location.x = x;
        _.nodes[id as usize].layout.location.y = y;
    }
}

pub type ComputeChildFn = fn (store: *TaffyStore, node: NodeId, input: LayoutInput) LayoutOutput;

pub fn resolveDimBorderBox(dim: Dimension, parent_size: f32?, pb_sum: f32, box_sizing: BoxSizing): f32? {
    if (v := dim.resolve(parent_size)) {
        if (box_sizing == .ContentBox) {
            return v + pb_sum;
        }
        return v;
    }
    return null;
}

pub fn resolveNodeExplicitSize(
    style: Style,
    parent_w: f32?,
    parent_h: f32?,
    pb_w: f32,
    pb_h: f32
): Size<f32?> {
    return Size<f32?>{
        width: resolveDimBorderBox(style.size.width, parent_w, pb_w, style.box_sizing),
        height: resolveDimBorderBox(style.size.height, parent_h, pb_h, style.box_sizing),
    };
}

pub fn resolveNodeMinSize(
    style: Style,
    parent_w: f32?,
    parent_h: f32?,
    pb_w: f32,
    pb_h: f32
): Size<f32?> {
    return Size<f32?>{
        width: resolveDimBorderBox(style.min_size.width, parent_w, pb_w, style.box_sizing),
        height: resolveDimBorderBox(style.min_size.height, parent_h, pb_h, style.box_sizing),
    };
}

pub fn resolveNodeMaxSize(
    style: Style,
    parent_w: f32?,
    parent_h: f32?,
    pb_w: f32,
    pb_h: f32
): Size<f32?> {
    return Size<f32?>{
        width: resolveDimBorderBox(style.max_size.width, parent_w, pb_w, style.box_sizing),
        height: resolveDimBorderBox(style.max_size.height, parent_h, pb_h, style.box_sizing),
    };
}

pub fn markHiddenSubtree(store: *TaffyStore, node_id: NodeId) {
    store.setLayout(node_id, Layout.zero());
    const child_count = store.nodes[node_id as usize].children_len;
    let i: usize = 0;
    while (i < child_count) {
        const cid = store.nodes[node_id as usize].children[i];
        markHiddenSubtree(store, cid);
        i += 1;
    }
}

pub fn computeLeafLayout(store: *TaffyStore, node_id: NodeId, input: LayoutInput): LayoutOutput {
    const style = store.getStyle(node_id);
    const padding = resolveRectLp(style.padding, input.parent_width);
    const border = resolveRectLp(style.border, input.parent_width);
    const margin = resolveRectLpa(style.margin, input.parent_width);
    const pb_w = rectHorizontalSum(padding) + rectHorizontalSum(border);
    const pb_h = rectVerticalSum(padding) + rectVerticalSum(border);

    const min_s = resolveNodeMinSize(style, input.parent_width, input.parent_height, pb_w, pb_h);
    const max_s = resolveNodeMaxSize(style, input.parent_width, input.parent_height, pb_w, pb_h);
    const exp_s = resolveNodeExplicitSize(style, input.parent_width, input.parent_height, pb_w, pb_h);

    let w: f32 = pb_w;
    if (kw := input.known_width) {
        w = kw;
    } else if (ew := exp_s.width) {
        w = ew;
    }
    w = f32Max(pb_w, f32Clamp(w, min_s.width, max_s.width));

    let h: f32 = pb_h;
    if (kh := input.known_height) {
        h = kh;
    } else if (eh := exp_s.height) {
        h = eh;
    }
    h = f32Max(pb_h, f32Clamp(h, min_s.height, max_s.height));

    if (input.run_mode == .PerformLayout) {
        let lay = Layout.zero();
        lay.size = Size<f32>{ width: w, height: h };
        lay.content_size = Size<f32>{ width: w, height: h };
        lay.padding = padding;
        lay.border = border;
        lay.margin = margin;
        store.setLayout(node_id, lay);
    }
    return LayoutOutput.fromSize(w, h);
}

pub fn layoutAbsoluteChildren(
    store: *TaffyStore,
    parent_id: NodeId,
    container_size: Size<f32>,
    border: Rect<f32>,
    compute_child: fn (store: *TaffyStore, node: NodeId, input: LayoutInput) LayoutOutput
) {
    const pad_box_w = f32Max(0.0, container_size.width - border.left - border.right);
    const pad_box_h = f32Max(0.0, container_size.height - border.top - border.bottom);
    const child_count = store.nodes[parent_id as usize].children_len;
    let i: usize = 0;
    while (i < child_count) {
        const cid = store.nodes[parent_id as usize].children[i];
        const cstyle = store.getStyle(cid);
        if (cstyle.display == .None) {
            markHiddenSubtree(store, cid);
            i += 1;
            continue;
        }
        if (cstyle.position != .Absolute) {
            i += 1;
            continue;
        }

        const cpad = resolveRectLp(cstyle.padding, pad_box_w);
        const cborder = resolveRectLp(cstyle.border, pad_box_w);
        const cmargin = resolveRectLpa(cstyle.margin, pad_box_w);
        const cpb_w = rectHorizontalSum(cpad) + rectHorizontalSum(cborder);
        const cpb_h = rectVerticalSum(cpad) + rectVerticalSum(cborder);

        const ins_left = cstyle.inset.left.resolve(pad_box_w);
        const ins_right = cstyle.inset.right.resolve(pad_box_w);
        const ins_top = cstyle.inset.top.resolve(pad_box_h);
        const ins_bottom = cstyle.inset.bottom.resolve(pad_box_h);

        let known_w = resolveDimBorderBox(cstyle.size.width, pad_box_w, cpb_w, cstyle.box_sizing);
        if (known_w == null) {
            if (il := ins_left) {
                if (ir := ins_right) {
                    known_w = f32Max(0.0, pad_box_w - il - ir - cmargin.left - cmargin.right);
                }
            }
        }
        let known_h = resolveDimBorderBox(cstyle.size.height, pad_box_h, cpb_h, cstyle.box_sizing);
        if (known_h == null) {
            if (it := ins_top) {
                if (ib := ins_bottom) {
                    known_h = f32Max(0.0, pad_box_h - it - ib - cmargin.top - cmargin.bottom);
                }
            }
        }

        const cinput = LayoutInput{
            run_mode: .PerformLayout,
            known_width: known_w,
            known_height: known_h,
            parent_width: pad_box_w,
            parent_height: pad_box_h,
            avail_width: AvailableSpace.definite(pad_box_w),
            avail_height: AvailableSpace.definite(pad_box_h),
        };
        const out = compute_child(store, cid, cinput);

        let x: f32 = border.left + cmargin.left;
        if (il := ins_left) {
            x = border.left + il + cmargin.left;
        } else if (ir := ins_right) {
            x = container_size.width - border.right - ir - cmargin.right - out.size.width;
        }

        let y: f32 = border.top + cmargin.top;
        if (it := ins_top) {
            y = border.top + it + cmargin.top;
        } else if (ib := ins_bottom) {
            y = container_size.height - border.bottom - ib - cmargin.bottom - out.size.height;
        }

        store.setLocation(cid, x, y);
        i += 1;
    }
}
