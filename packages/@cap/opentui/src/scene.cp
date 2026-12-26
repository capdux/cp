// Origin: /data/dev/capcode/_ref/opentui (56d3791, anomalyco/opentui, MIT)
// @cap/opentui — Safe Strict-RAII Scene Graph, Flex/Yoga Style, Scroll, Focus & Frame Stepping
// Pure Safe Strict-RAII wrapper module.

import * as sys from "./_sys.cp";
import * as bridge from "./_bridge.cp";
import { OtError, OtHandle, OtContext, OtSession, OtBytes, checkStatus } from "./context.cp";
import { OwnedBytes } from "cap:col";

// Scene Node Kinds
pub const SCENE_ROOT: u32 = sys.OT_SCENE_ROOT;
pub const SCENE_BOX: u32 = sys.OT_SCENE_BOX;
pub const SCENE_TEXT: u32 = sys.OT_SCENE_TEXT;
pub const SCENE_SLIDER: u32 = sys.OT_SCENE_SLIDER;
pub const SCENE_ARROW: u32 = sys.OT_SCENE_ARROW;
pub const SCENE_EDITOR: u32 = sys.OT_SCENE_EDITOR;
pub const SCENE_CUSTOM: u32 = sys.OT_SCENE_CUSTOM;
pub const SCENE_TEXT_VIEW: u32 = sys.OT_SCENE_TEXT_VIEW;

// Style Groups, Kinds, Units, Edges & Flex Enums
pub const STYLE_ENUM: u32 = sys.OT_STYLE_ENUM;
pub const STYLE_FLOAT: u32 = sys.OT_STYLE_FLOAT;
pub const STYLE_VALUE: u32 = sys.OT_STYLE_VALUE;
pub const STYLE_BORDER: u32 = sys.OT_STYLE_BORDER;
pub const STYLE_DIMENSION: u32 = sys.OT_STYLE_DIMENSION;
pub const STYLE_FLAGS_NONE: u32 = sys.OT_STYLE_FLAGS_NONE;
pub const STYLE_DISABLE_FLEX_SHRINK: u32 = sys.OT_STYLE_DISABLE_FLEX_SHRINK;
pub const STYLE_CONTENT: u32 = sys.OT_STYLE_CONTENT;

pub const STYLE_ENUM_DIRECTION: u32 = sys.OT_STYLE_ENUM_DIRECTION;
pub const STYLE_ENUM_FLEX_DIRECTION: u32 = sys.OT_STYLE_ENUM_FLEX_DIRECTION;
pub const STYLE_ENUM_JUSTIFY_CONTENT: u32 = sys.OT_STYLE_ENUM_JUSTIFY_CONTENT;
pub const STYLE_ENUM_ALIGN_CONTENT: u32 = sys.OT_STYLE_ENUM_ALIGN_CONTENT;
pub const STYLE_ENUM_ALIGN_ITEMS: u32 = sys.OT_STYLE_ENUM_ALIGN_ITEMS;
pub const STYLE_ENUM_ALIGN_SELF: u32 = sys.OT_STYLE_ENUM_ALIGN_SELF;
pub const STYLE_ENUM_POSITION_TYPE: u32 = sys.OT_STYLE_ENUM_POSITION_TYPE;
pub const STYLE_ENUM_FLEX_WRAP: u32 = sys.OT_STYLE_ENUM_FLEX_WRAP;
pub const STYLE_ENUM_OVERFLOW: u32 = sys.OT_STYLE_ENUM_OVERFLOW;
pub const STYLE_ENUM_DISPLAY: u32 = sys.OT_STYLE_ENUM_DISPLAY;
pub const STYLE_ENUM_BOX_SIZING: u32 = sys.OT_STYLE_ENUM_BOX_SIZING;
pub const STYLE_ENUM_LAYOUT_MODE: u32 = sys.OT_STYLE_ENUM_LAYOUT_MODE;

pub const STYLE_FLOAT_FLEX: u32 = sys.OT_STYLE_FLOAT_FLEX;
pub const STYLE_FLOAT_FLEX_GROW: u32 = sys.OT_STYLE_FLOAT_FLEX_GROW;
pub const STYLE_FLOAT_FLEX_SHRINK: u32 = sys.OT_STYLE_FLOAT_FLEX_SHRINK;
pub const STYLE_FLOAT_ASPECT_RATIO: u32 = sys.OT_STYLE_FLOAT_ASPECT_RATIO;

pub const STYLE_VALUE_WIDTH: u32 = sys.OT_STYLE_VALUE_WIDTH;
pub const STYLE_VALUE_HEIGHT: u32 = sys.OT_STYLE_VALUE_HEIGHT;
pub const STYLE_VALUE_MIN_WIDTH: u32 = sys.OT_STYLE_VALUE_MIN_WIDTH;
pub const STYLE_VALUE_MIN_HEIGHT: u32 = sys.OT_STYLE_VALUE_MIN_HEIGHT;
pub const STYLE_VALUE_MAX_WIDTH: u32 = sys.OT_STYLE_VALUE_MAX_WIDTH;
pub const STYLE_VALUE_MAX_HEIGHT: u32 = sys.OT_STYLE_VALUE_MAX_HEIGHT;
pub const STYLE_VALUE_FLEX_BASIS: u32 = sys.OT_STYLE_VALUE_FLEX_BASIS;
pub const STYLE_VALUE_MARGIN: u32 = sys.OT_STYLE_VALUE_MARGIN;
pub const STYLE_VALUE_PADDING: u32 = sys.OT_STYLE_VALUE_PADDING;
pub const STYLE_VALUE_POSITION: u32 = sys.OT_STYLE_VALUE_POSITION;
pub const STYLE_VALUE_GAP: u32 = sys.OT_STYLE_VALUE_GAP;

pub const DIMENSION_WIDTH: u32 = sys.OT_DIMENSION_WIDTH;
pub const DIMENSION_HEIGHT: u32 = sys.OT_DIMENSION_HEIGHT;

pub const UNIT_UNDEFINED: u32 = sys.OT_UNIT_UNDEFINED;
pub const UNIT_POINT: u32 = sys.OT_UNIT_POINT;
pub const UNIT_PERCENT: u32 = sys.OT_UNIT_PERCENT;
pub const UNIT_AUTO: u32 = sys.OT_UNIT_AUTO;

pub const EDGE_NONE: u32 = sys.OT_EDGE_NONE;
pub const EDGE_LEFT: u32 = sys.OT_EDGE_LEFT;
pub const EDGE_TOP: u32 = sys.OT_EDGE_TOP;
pub const EDGE_RIGHT: u32 = sys.OT_EDGE_RIGHT;
pub const EDGE_BOTTOM: u32 = sys.OT_EDGE_BOTTOM;
pub const EDGE_HORIZONTAL: u32 = sys.OT_EDGE_HORIZONTAL;
pub const EDGE_VERTICAL: u32 = sys.OT_EDGE_VERTICAL;
pub const EDGE_ALL: u32 = sys.OT_EDGE_ALL;

pub const GUTTER_COLUMN: u32 = sys.OT_GUTTER_COLUMN;
pub const GUTTER_ROW: u32 = sys.OT_GUTTER_ROW;
pub const GUTTER_ALL: u32 = sys.OT_GUTTER_ALL;

pub const FLEX_DIRECTION_COLUMN: u32 = sys.OT_FLEX_DIRECTION_COLUMN;
pub const FLEX_DIRECTION_COLUMN_REVERSE: u32 = sys.OT_FLEX_DIRECTION_COLUMN_REVERSE;
pub const FLEX_DIRECTION_ROW: u32 = sys.OT_FLEX_DIRECTION_ROW;
pub const FLEX_DIRECTION_ROW_REVERSE: u32 = sys.OT_FLEX_DIRECTION_ROW_REVERSE;

pub const JUSTIFY_FLEX_START: u32 = sys.OT_JUSTIFY_FLEX_START;
pub const JUSTIFY_CENTER: u32 = sys.OT_JUSTIFY_CENTER;
pub const JUSTIFY_FLEX_END: u32 = sys.OT_JUSTIFY_FLEX_END;
pub const JUSTIFY_SPACE_BETWEEN: u32 = sys.OT_JUSTIFY_SPACE_BETWEEN;
pub const JUSTIFY_SPACE_AROUND: u32 = sys.OT_JUSTIFY_SPACE_AROUND;
pub const JUSTIFY_SPACE_EVENLY: u32 = sys.OT_JUSTIFY_SPACE_EVENLY;

pub const ALIGN_AUTO: u32 = sys.OT_ALIGN_AUTO;
pub const ALIGN_FLEX_START: u32 = sys.OT_ALIGN_FLEX_START;
pub const ALIGN_CENTER: u32 = sys.OT_ALIGN_CENTER;
pub const ALIGN_FLEX_END: u32 = sys.OT_ALIGN_FLEX_END;
pub const ALIGN_STRETCH: u32 = sys.OT_ALIGN_STRETCH;

pub const OVERFLOW_VISIBLE: u32 = sys.OT_OVERFLOW_VISIBLE;
pub const OVERFLOW_HIDDEN: u32 = sys.OT_OVERFLOW_HIDDEN;
pub const OVERFLOW_SCROLL: u32 = sys.OT_OVERFLOW_SCROLL;

pub const DISPLAY_FLEX: u32 = sys.OT_DISPLAY_FLEX;
pub const DISPLAY_NONE: u32 = sys.OT_DISPLAY_NONE;

pub const LAYOUT_PUBLIC: u32 = sys.OT_LAYOUT_PUBLIC;
pub const LAYOUT_YOGA: u32 = sys.OT_LAYOUT_YOGA;
pub const LAYOUT_PAINT: u32 = sys.OT_LAYOUT_PAINT;
pub const LAYOUT_CONTENT: u32 = sys.OT_LAYOUT_CONTENT;

pub const BORDER_NONE: u32 = sys.OT_BORDER_NONE;
pub const BORDER_LEFT: u32 = sys.OT_BORDER_LEFT;
pub const BORDER_BOTTOM: u32 = sys.OT_BORDER_BOTTOM;
pub const BORDER_RIGHT: u32 = sys.OT_BORDER_RIGHT;
pub const BORDER_TOP: u32 = sys.OT_BORDER_TOP;
pub const BORDER_ALL: u32 = sys.OT_BORDER_ALL;
pub const BORDER_SINGLE: u32 = sys.OT_BORDER_SINGLE;
pub const BORDER_DOUBLE: u32 = sys.OT_BORDER_DOUBLE;
pub const BORDER_ROUNDED: u32 = sys.OT_BORDER_ROUNDED;
pub const BORDER_HEAVY: u32 = sys.OT_BORDER_HEAVY;

pub const SCENE_FRAME_DONE: u32 = sys.OT_SCENE_FRAME_DONE;
pub const SCENE_SCROLL_X: u32 = sys.OT_SCENE_SCROLL_X;
pub const SCENE_SCROLL_Y: u32 = sys.OT_SCENE_SCROLL_Y;

pub type OtSceneStyleValue = sys.ot_scene_style_value;
pub type OtSceneLayout = sys.ot_scene_layout;
pub type OtScenePaintOptions = sys.ot_scene_paint_options;
pub type OtSceneBoxDetails = sys.ot_scene_box_details;
pub type OtSceneScrollOptions = sys.ot_scene_scroll_options;
pub type OtSceneScrollState = sys.ot_scene_scroll_state;
pub type OtSceneTextOptions = sys.ot_scene_text_options;
pub type OtSceneTextInfo = sys.ot_scene_text_info;
pub type OtSceneHooks = sys.ot_scene_hooks;
pub type OtSceneFrameOptions = sys.ot_scene_frame_options;
pub type OtSceneFrameRequest = sys.ot_scene_frame_request;
pub type OtSceneFrameGeometry = sys.ot_scene_frame_geometry;
pub type OtSceneStats = sys.ot_scene_stats;
pub type OtSceneCursorState = sys.ot_scene_cursor_state;

pub struct OtSceneStepResult {
    pub request: OtSceneFrameRequest = .{};
    pub geometry: OtSceneFrameGeometry = .{};
}

/// Safe RAII wrapper over a retained Scene Graph node (`ot_scene_*`).
pub struct OtSceneNode {
    pub context_raw: usize = 0;
    pub handle: OtHandle = .{};
    pub kind: u32 = 0;
    pub num: u32 = 0;
    pub alive: bool = false;

    pub static fn create(context: OtContext, session: OtSession, kind: u32, num: u32): OtSceneNode ! OtError {
        if (!context.isAlive() || !session.alive) return OtError.NotAlive;
        let h: OtHandle = .{};
        checkStatus(bridge.sceneCreateNode(context.raw, session.handle, kind, num, &h))?;
        return OtSceneNode{
            context_raw: context.raw,
            handle: h,
            kind: kind,
            num: num,
            alive: true,
        };
    }

    pub static fn createRoot(context: OtContext, session: OtSession, num: u32): OtSceneNode ! OtError {
        return OtSceneNode.create(context, session, SCENE_ROOT, num);
    }

    pub static fn createBox(context: OtContext, session: OtSession, num: u32): OtSceneNode ! OtError {
        return OtSceneNode.create(context, session, SCENE_BOX, num);
    }

    pub static fn createText(context: OtContext, session: OtSession, num: u32): OtSceneNode ! OtError {
        return OtSceneNode.create(context, session, SCENE_TEXT, num);
    }

    pub static fn createSlider(context: OtContext, session: OtSession, num: u32): OtSceneNode ! OtError {
        return OtSceneNode.create(context, session, SCENE_SLIDER, num);
    }

    pub static fn createArrow(context: OtContext, session: OtSession, num: u32): OtSceneNode ! OtError {
        return OtSceneNode.create(context, session, SCENE_ARROW, num);
    }

    pub static fn createEditor(context: OtContext, session: OtSession, num: u32): OtSceneNode ! OtError {
        return OtSceneNode.create(context, session, SCENE_EDITOR, num);
    }

    pub static fn createTextView(context: OtContext, session: OtSession, num: u32): OtSceneNode ! OtError {
        return OtSceneNode.create(context, session, SCENE_TEXT_VIEW, num);
    }

    pub fn moveTo(*_, parent: OtSceneNode, index: u32): void ! OtError {
        if (!_.alive || !parent.alive) return OtError.NotAlive;
        checkStatus(bridge.sceneMoveNode(_.context_raw, _.handle, parent.handle, index))?;
    }

    pub fn detach(*_): void ! OtError {
        if (!_.alive) return OtError.NotAlive;
        checkStatus(bridge.sceneMoveNode(_.context_raw, _.handle, null, 0))?;
    }

    pub fn clearChildren(*_): void ! OtError {
        if (!_.alive) return OtError.NotAlive;
        checkStatus(bridge.sceneClearChildren(_.context_raw, _.handle))?;
    }

    pub fn markDirty(*_): void ! OtError {
        if (!_.alive) return OtError.NotAlive;
        checkStatus(bridge.sceneMarkDirty(_.context_raw, _.handle))?;
    }

    pub fn setStyle(
        *_,
        group: u32,
        kind: u32,
        edge: u32,
        unit: u32,
        value: f32,
        flags: u32
    ): void ! OtError {
        if (!_.alive) return OtError.NotAlive;
        checkStatus(bridge.sceneSetStyle(_.context_raw, _.handle, group, kind, edge, unit, value, flags))?;
    }

    pub fn getStyle(group: u32, kind: u32, edge: u32): OtSceneStyleValue ! OtError {
        if (!_.alive) return OtError.NotAlive;
        let out: OtSceneStyleValue = .{
            struct_size: @sizeOf(OtSceneStyleValue) as u32,
            abi_version: sys.OT_CONTEXT_ABI_VERSION,
        };
        checkStatus(bridge.sceneGetStyle(_.context_raw, _.handle, group, kind, edge, &out))?;
        return out;
    }

    // --- Ergonomic Flex / Yoga Layout Setters ---

    pub fn setWidthPt(*_, width: f32): void ! OtError {
        return _.setStyle(STYLE_DIMENSION, DIMENSION_WIDTH, EDGE_NONE, UNIT_POINT, width, STYLE_DISABLE_FLEX_SHRINK);
    }

    pub fn setHeightPt(*_, height: f32): void ! OtError {
        return _.setStyle(STYLE_DIMENSION, DIMENSION_HEIGHT, EDGE_NONE, UNIT_POINT, height, STYLE_DISABLE_FLEX_SHRINK);
    }

    pub fn setWidthPct(*_, pct: f32): void ! OtError {
        return _.setStyle(STYLE_DIMENSION, DIMENSION_WIDTH, EDGE_NONE, UNIT_PERCENT, pct, STYLE_FLAGS_NONE);
    }

    pub fn setHeightPct(*_, pct: f32): void ! OtError {
        return _.setStyle(STYLE_DIMENSION, DIMENSION_HEIGHT, EDGE_NONE, UNIT_PERCENT, pct, STYLE_FLAGS_NONE);
    }

    pub fn setWidthAuto(*_): void ! OtError {
        return _.setStyle(STYLE_DIMENSION, DIMENSION_WIDTH, EDGE_NONE, UNIT_AUTO, 0.0, STYLE_FLAGS_NONE);
    }

    pub fn setHeightAuto(*_): void ! OtError {
        return _.setStyle(STYLE_DIMENSION, DIMENSION_HEIGHT, EDGE_NONE, UNIT_AUTO, 0.0, STYLE_FLAGS_NONE);
    }

    pub fn setFlexDirection(*_, dir: u32): void ! OtError {
        return _.setStyle(STYLE_ENUM, STYLE_ENUM_FLEX_DIRECTION, EDGE_NONE, UNIT_UNDEFINED, dir as f32, STYLE_FLAGS_NONE);
    }

    pub fn setJustifyContent(*_, justify: u32): void ! OtError {
        return _.setStyle(STYLE_ENUM, STYLE_ENUM_JUSTIFY_CONTENT, EDGE_NONE, UNIT_UNDEFINED, justify as f32, STYLE_FLAGS_NONE);
    }

    pub fn setAlignItems(*_, align_val: u32): void ! OtError {
        return _.setStyle(STYLE_ENUM, STYLE_ENUM_ALIGN_ITEMS, EDGE_NONE, UNIT_UNDEFINED, align_val as f32, STYLE_FLAGS_NONE);
    }

    pub fn setFlexGrow(*_, grow: f32): void ! OtError {
        return _.setStyle(STYLE_FLOAT, STYLE_FLOAT_FLEX_GROW, EDGE_NONE, UNIT_UNDEFINED, grow, STYLE_FLAGS_NONE);
    }

    pub fn setFlexShrink(*_, shrink: f32): void ! OtError {
        return _.setStyle(STYLE_FLOAT, STYLE_FLOAT_FLEX_SHRINK, EDGE_NONE, UNIT_UNDEFINED, shrink, STYLE_FLAGS_NONE);
    }

    pub fn setPadding(*_, edge: u32, value: f32): void ! OtError {
        return _.setStyle(STYLE_VALUE, STYLE_VALUE_PADDING, edge, UNIT_POINT, value, STYLE_FLAGS_NONE);
    }

    pub fn setMargin(*_, edge: u32, value: f32): void ! OtError {
        return _.setStyle(STYLE_VALUE, STYLE_VALUE_MARGIN, edge, UNIT_POINT, value, STYLE_FLAGS_NONE);
    }

    pub fn setGap(*_, gutter: u32, value: f32): void ! OtError {
        return _.setStyle(STYLE_VALUE, STYLE_VALUE_GAP, gutter, UNIT_POINT, value, STYLE_FLAGS_NONE);
    }

    pub fn setDisplay(*_, display: u32): void ! OtError {
        return _.setStyle(STYLE_ENUM, STYLE_ENUM_DISPLAY, EDGE_NONE, UNIT_UNDEFINED, display as f32, STYLE_FLAGS_NONE);
    }

    pub fn setOverflow(*_, overflow: u32): void ! OtError {
        return _.setStyle(STYLE_ENUM, STYLE_ENUM_OVERFLOW, EDGE_NONE, UNIT_UNDEFINED, overflow as f32, STYLE_FLAGS_NONE);
    }

    // --- Paint, Scroll, Focus & Content ---

    pub fn setPaint(*_, opts: OtScenePaintOptions): void ! OtError {
        if (!_.alive) return OtError.NotAlive;
        checkStatus(bridge.sceneSetPaint(_.context_raw, _.handle, opts))?;
    }

    pub fn setBoxDetails(*_, details: OtSceneBoxDetails, title: []const u8, bottom_title: []const u8): void ! OtError {
        if (!_.alive) return OtError.NotAlive;
        checkStatus(bridge.sceneSetBoxDetails(_.context_raw, _.handle, details, title, bottom_title))?;
    }

    pub fn setViewport(*_, viewport_handle: OtHandle?): void ! OtError {
        if (!_.alive) return OtError.NotAlive;
        checkStatus(bridge.sceneSetViewport(_.context_raw, _.handle, viewport_handle))?;
    }

    pub fn setScroll(*_, opts: OtSceneScrollOptions): void ! OtError {
        if (!_.alive) return OtError.NotAlive;
        checkStatus(bridge.sceneSetScroll(_.context_raw, _.handle, opts))?;
    }

    pub fn scrollTo(*_, x: f64, y: f64, flags: u32): OtSceneScrollState ! OtError {
        if (!_.alive) return OtError.NotAlive;
        let state: OtSceneScrollState = .{
            struct_size: @sizeOf(OtSceneScrollState) as u32,
            abi_version: sys.OT_CONTEXT_ABI_VERSION,
        };
        checkStatus(bridge.sceneScrollTo(_.context_raw, _.handle, x, y, flags, &state))?;
        return state;
    }

    pub fn getScroll(): OtSceneScrollState ! OtError {
        if (!_.alive) return OtError.NotAlive;
        let state: OtSceneScrollState = .{
            struct_size: @sizeOf(OtSceneScrollState) as u32,
            abi_version: sys.OT_CONTEXT_ABI_VERSION,
        };
        checkStatus(bridge.sceneGetScroll(_.context_raw, _.handle, &state))?;
        return state;
    }

    pub fn setFocus(*_, focused: bool): void ! OtError {
        if (!_.alive) return OtError.NotAlive;
        checkStatus(bridge.sceneSetFocus(_.context_raw, _.handle, if (focused) 1 else 0))?;
    }

    pub fn setText(*_, text: []const u8): void ! OtError {
        if (!_.alive) return OtError.NotAlive;
        checkStatus(bridge.sceneSetText(_.context_raw, _.handle, text))?;
    }

    pub fn getText(alloc: std.mem.Allocator): OtBytes ! OtError {
        if (!_.alive) return OtError.NotAlive;
        let count: u32 = 0;
        let empty: [0]u8 = undefined;
        checkStatus(bridge.sceneGetText(_.context_raw, _.handle, empty[0..], &count))?;
        let out = OwnedBytes.init(alloc);
        if (count > 0) {
            out.reserve(count as usize) catch return OtError.OutOfMemory;
            let got: u32 = 0;
            checkStatus(bridge.sceneGetText(_.context_raw, _.handle, out.buf[0..count as usize], &got))?;
            out.len = got as usize;
            out.items = out.buf[0..out.len];
        }
        return OtBytes{ inner: move out };
    }

    pub fn getTextInfo(): OtSceneTextInfo ! OtError {
        if (!_.alive) return OtError.NotAlive;
        let info: OtSceneTextInfo = .{
            struct_size: @sizeOf(OtSceneTextInfo) as u32,
            abi_version: sys.OT_CONTEXT_ABI_VERSION,
        };
        checkStatus(bridge.sceneGetTextInfo(_.context_raw, _.handle, &info))?;
        return info;
    }

    pub fn setTextOptions(*_, opts: OtSceneTextOptions): void ! OtError {
        if (!_.alive) return OtError.NotAlive;
        checkStatus(bridge.sceneSetTextOptions(_.context_raw, _.handle, opts))?;
    }

    pub fn setEditorView(*_, view_handle: OtHandle?): void ! OtError {
        if (!_.alive) return OtError.NotAlive;
        checkStatus(bridge.sceneSetEditorView(_.context_raw, _.handle, view_handle))?;
    }

    pub fn setTextView(*_, view_handle: OtHandle?): void ! OtError {
        if (!_.alive) return OtError.NotAlive;
        checkStatus(bridge.sceneSetTextView(_.context_raw, _.handle, view_handle))?;
    }

    pub fn setHooks(*_, hooks: OtSceneHooks): void ! OtError {
        if (!_.alive) return OtError.NotAlive;
        checkStatus(bridge.sceneSetHooks(_.context_raw, _.handle, hooks))?;
    }

    pub fn getLayout(observation: u32): OtSceneLayout ! OtError {
        if (!_.alive) return OtError.NotAlive;
        let layout: OtSceneLayout = .{
            struct_size: @sizeOf(OtSceneLayout) as u32,
            abi_version: sys.OT_CONTEXT_ABI_VERSION,
        };
        checkStatus(bridge.sceneGetLayout(_.context_raw, _.handle, observation, &layout))?;
        return layout;
    }

    pub fn isPainted(): bool ! OtError {
        if (!_.alive) return OtError.NotAlive;
        let flag: u32 = 0;
        checkStatus(bridge.scenePainted(_.context_raw, _.handle, &flag))?;
        return flag != 0;
    }

    pub fn rawHandle(): OtHandle {
        return _.handle;
    }

    pub fn deinit(*_) {
        _.~init();
    }

    ~init() {
        if (_.alive && _.context_raw != 0) {
            * = bridge.sceneDestroyNode(_.context_raw, _.handle);
            _.alive = false;
        }
    }
}

/// Session-level scene painting, frame stepping, hit testing & batch flush helpers.
pub static struct OtScene {
    fn paint(
        context: OtContext,
        session: OtSession,
        background: [4]u16,
        use_mouse: bool,
        excluded_hit_num: u32
    ): OtSceneFrameRequest ! OtError {
        if (!context.isAlive() || !session.alive) return OtError.NotAlive;
        let frame: OtSceneFrameRequest = .{
            struct_size: @sizeOf(OtSceneFrameRequest) as u32,
            abi_version: sys.OT_CONTEXT_ABI_VERSION,
        };
        checkStatus(bridge.scenePaint(context.raw, session.handle, background, if (use_mouse) 1 else 0, excluded_hit_num, &frame))?;
        return frame;
    }

    fn defaultPaintOptions(): OtScenePaintOptions {
        return OtScenePaintOptions{
            struct_size: @sizeOf(OtScenePaintOptions) as u32,
            abi_version: sys.OT_CONTEXT_ABI_VERSION,
            opacity: 1.0,
        };
    }

    fn defaultBoxDetails(): OtSceneBoxDetails {
        return OtSceneBoxDetails{
            struct_size: @sizeOf(OtSceneBoxDetails) as u32,
            abi_version: sys.OT_CONTEXT_ABI_VERSION,
        };
    }

    fn defaultScrollOptions(): OtSceneScrollOptions {
        return OtSceneScrollOptions{
            struct_size: @sizeOf(OtSceneScrollOptions) as u32,
            abi_version: sys.OT_CONTEXT_ABI_VERSION,
        };
    }

    fn defaultTextOptions(): OtSceneTextOptions {
        return OtSceneTextOptions{
            struct_size: @sizeOf(OtSceneTextOptions) as u32,
            abi_version: sys.OT_CONTEXT_ABI_VERSION,
        };
    }

    fn defaultHooks(): OtSceneHooks {
        return OtSceneHooks{
            struct_size: @sizeOf(OtSceneHooks) as u32,
            abi_version: sys.OT_CONTEXT_ABI_VERSION,
        };
    }

    fn defaultFrameOptions(): OtSceneFrameOptions {
        return OtSceneFrameOptions{
            struct_size: @sizeOf(OtSceneFrameOptions) as u32,
            abi_version: sys.OT_CONTEXT_ABI_VERSION,
            max_layout_rounds: 8,
            max_host_requests: 64,
        };
    }

    fn frameStep(
        context: OtContext,
        session: OtSession,
        previous: OtSceneFrameRequest?,
        opts: OtSceneFrameOptions,
        recording: []const u8
    ): OtSceneStepResult ! OtError {
        if (!context.isAlive() || !session.alive) return OtError.NotAlive;
        let out_req: OtSceneFrameRequest = .{
            struct_size: @sizeOf(OtSceneFrameRequest) as u32,
            abi_version: sys.OT_CONTEXT_ABI_VERSION,
        };
        let out_geom: OtSceneFrameGeometry = .{
            struct_size: @sizeOf(OtSceneFrameGeometry) as u32,
            abi_version: sys.OT_CONTEXT_ABI_VERSION,
        };
        checkStatus(bridge.sceneFrameStepWithGeometry(context.raw, session.handle, previous, opts, recording, &out_req, &out_geom))?;
        return OtSceneStepResult{ request: out_req, geometry: out_geom };
    }

    fn frameCommit(
        context: OtContext,
        session: OtSession,
        frame: OtSceneFrameRequest,
        force: bool
    ): u32 ! OtError {
        if (!context.isAlive() || !session.alive) return OtError.NotAlive;
        let result: u32 = 0;
        checkStatus(bridge.sceneFrameCommit(context.raw, session.handle, frame, if (force) 1 else 0, &result))?;
        return result;
    }

    fn frameCancel(context: OtContext, session: OtSession, frame_id: u64): void ! OtError {
        if (!context.isAlive() || !session.alive) return OtError.NotAlive;
        checkStatus(bridge.sceneFrameCancel(context.raw, session.handle, frame_id))?;
    }

    fn measureLayout(context: OtContext, session: OtSession, root: OtSceneNode): void ! OtError {
        if (!context.isAlive() || !session.alive || !root.alive) return OtError.NotAlive;
        checkStatus(bridge.sceneMeasureLayout(context.raw, session.handle, root.handle))?;
    }

    fn hitTest(context: OtContext, session: OtSession, x: i32, y: i32): u32 ! OtError {
        if (!context.isAlive() || !session.alive) return OtError.NotAlive;
        let hit_num: u32 = 0;
        checkStatus(bridge.sceneHitTest(context.raw, session.handle, x, y, &hit_num))?;
        return hit_num;
    }

    fn stats(context: OtContext, session: OtSession): OtSceneStats ! OtError {
        if (!context.isAlive() || !session.alive) return OtError.NotAlive;
        let out: OtSceneStats = .{
            struct_size: @sizeOf(OtSceneStats) as u32,
            abi_version: sys.OT_CONTEXT_ABI_VERSION,
        };
        checkStatus(bridge.sceneGetStats(context.raw, session.handle, &out))?;
        return out;
    }

    fn cursorState(context: OtContext, session: OtSession): OtSceneCursorState ! OtError {
        if (!context.isAlive() || !session.alive) return OtError.NotAlive;
        let out: OtSceneCursorState = .{
            struct_size: @sizeOf(OtSceneCursorState) as u32,
            abi_version: sys.OT_CONTEXT_ABI_VERSION,
        };
        checkStatus(bridge.sceneGetCursorState(context.raw, session.handle, &out))?;
        return out;
    }

    fn flush(context: OtContext, updates: []const u8): u32 ! OtError {
        if (!context.isAlive()) return OtError.NotAlive;
        let applied: u32 = 0;
        checkStatus(bridge.sceneFlush(context.raw, updates, &applied))?;
        return applied;
    }
}
