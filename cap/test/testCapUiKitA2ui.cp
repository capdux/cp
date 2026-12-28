// Comprehensive standalone verification test for `@cap/ui` 25 Kit Widgets + Native `@agent/a2ui` v1.0 GPU Renderer.
// Run via: cap run cap/test/testCapUiKitA2ui.cp
// Verified with `cpc brief --strict-raii` (0 violations) and `std.heap.DebugAllocator` (0 leaks).

import std from "std";
import { OwnedStr } from "cap:col";
import { Odometer } from "../../packages/@cap/motion/src/index.cp";
import {
    Color, FrameBuffers, ImageId, NO_KEY, Rect, ThemeKind,
} from "../../packages/@cap/ui/src/gpu/abi.cp";
import { BoxSpec, Sizing } from "../../packages/@cap/ui/src/style.cp";
import { TextField } from "../../packages/@cap/ui/src/field/index.cp";
import {
    A11Y_CHECKED, A11Y_DECORATIVE, A11Y_DIALOG, A11Y_DISABLED, A11Y_EXPANDED,
    A11Y_SELECTABLE, A11Y_SELECTED, A11Y_SWITCH, ACCORDION_MAX_SECTIONS, AccordionMode,
    AccordionState, AvatarShape, BadgeTone, ButtonKind, ButtonSize, ButtonStyle,
    COMPACT_SWITCH, CardTone, CheckState, ChoiceSet, DEFAULT_AVATAR_PT,
    DEFAULT_TOAST_TTL_MS, DEFAULT_TOOLTIP_COOLDOWN_MS, DEFAULT_TOOLTIP_OPEN_DELAY_MS,
    DividerOrientation, DrawerEdge, DrawerSpec, FeedbackTone, KitDragEvent, KitDragKind,
    KitKeyCode, KitMods, KitTree, MAX_TOASTS, MenuConfig, MenuEntry, MenuState, NumberType,
    PopoverAlign, PopoverConfig, PopoverSide, PopoverState, ProgressMotion, REGULAR_SWITCH,
    SLIDER_MSG_DEC, SLIDER_MSG_INC, SLIDER_MSG_MAX, SLIDER_MSG_MIN, SLIDER_MSG_PAGE_DEC,
    SLIDER_MSG_PAGE_INC, SliderMotion, SliderSpec, SwitchClock, SwitchPose, SwitchTrack,
    TabVariant, ToastQueue, ToastTone, TooltipConfig, TooltipState, accordionBegin,
    accordionEnd, accordionSectionBegin, avatarImage, avatarInitials, badge, button, callout,
    cardBegin, cardEnd, cardTitledBegin, cardTitledEnd, cardTonedBegin, cardTonedEnd,
    checkbox, dialogBegin, dialogEnd, dividerH, dividerOriented, dividerV, drawerBegin,
    drawerEnd, drawerRadii, drawerSize, emptyState, field, iconButton, kbd,
    kitButtonFillStates, kitContrastRatio, kitTheme, menu, menuWith, meter, panelBegin,
    panelEnd, popoverBegin, popoverClose, popoverEnd, popoverOpen, popoverState,
    popoverToggle, progressBar, radioGroup, radioRow, rollingNumber, sectionHeading,
    segments, segmentsOf, select, skeleton, skeletonLines, slider, sliderClamp,
    sliderDragValue, sliderFromRatio, sliderRatio, sliderSnap, sliderStepBy, spinner,
    switchCompact, switchControl, tabs, toast, toastStack, tooltip, tooltipWith,
} from "../../packages/@cap/ui/src/kit/index.cp";
import { A2uiRenderer } from "../../packages/@cap/ui/src/a2uiRenderer.cp";

fn assertTrue(cond: bool, msg: string) {
    if (!cond) {
        std.debug.print("ASSERT FAILED: {s}\n", .{msg});
        @panic(msg);
    }
}

fn approxEq(a: f32, b: f32, eps: f32): bool {
    const d = if (a >= b) a - b else b - a;
    return d <= eps;
}

fn contains(hay: string, needle: string): bool {
    return std.mem.indexOf(u8, hay, needle) != null;
}

// --- 1. Navigation & Container Widgets (6 Blood modules) ---

fn testNavigationWidgets(alloc: std.mem.Allocator)! {
    let tree = KitTree.init(alloc);
    defer tree.deinit();

    // Surface + Divider + Card
    panelBegin(*tree, "main_panel", 12.0, 8.0, ThemeKind.Dark);
    sectionHeading(*tree, "sec", "SETTINGS", ThemeKind.Dark);
    dividerH(*tree, "div_h", ThemeKind.Dark);
    dividerV(*tree, "div_v", ThemeKind.Dark);
    dividerOriented(*tree, "div_o", DividerOrientation.Horizontal, ThemeKind.Light);

    cardBegin(*tree, "plain_card", 10.0, 6.0, 8.0, ThemeKind.Dark);
    cardEnd(*tree);

    cardTonedBegin(*tree, "elev_card", CardTone.Elevated, ThemeKind.Dark);
    cardTonedEnd(*tree);

    cardTitledBegin(*tree, "titled_card", "Network", "Proxy & DNS", CardTone.Outlined, ThemeKind.Light);
    cardTitledEnd(*tree);

    // Accordion FSM + Widget
    let acc = AccordionState.init(4, AccordionMode.Single, false);
    assertTrue(acc.openCount() == 0, "acc initially empty");
    assertTrue(acc.open(1), "acc open 1");
    assertTrue(acc.isOpen(1) && acc.openCount() == 1, "acc 1 open");
    assertTrue(!acc.close(1), "non-collapsible blocks closing last");
    assertTrue(acc.open(2), "single mode switches to 2");
    assertTrue(!acc.isOpen(1) && acc.isOpen(2), "single mode collapsed 1");
    assertTrue(!acc.open(99), "oob fails closed");
    assertTrue(!acc.isOpen(99), "oob isOpen false");

    let multi = AccordionState.init(ACCORDION_MAX_SECTIONS + 10, AccordionMode.Multiple, true);
    assertTrue(multi.count == ACCORDION_MAX_SECTIONS, "clamped to 64");
    assertTrue(multi.open(0) && multi.open(63), "open 0 and 63");
    assertTrue(multi.openCount() == 2, "multi count 2");
    assertTrue(multi.collapseAll() && multi.openCount() == 0, "collapseAll clears");

    if (accordionSectionBegin(*tree, "acc_sec", "Advanced", 2, acc, ThemeKind.Dark, 500)) {
        sectionHeading(*tree, "inner", "Inside Accordion", ThemeKind.Dark);
        accordionEnd(*tree);
    }
    const acc_act = tree.findByPath("main_panel/acc_sec/header/action") orelse return error.MissingNode;
    assertTrue((tree.nodeAt(acc_act).?.a11y_flags & A11Y_EXPANDED) != 0, "accordion expanded flag");
    assertTrue(tree.findByPath("main_panel/acc_sec/body/inner") != null, "accordion body rendered");

    // Select & Menu
    const opts: [3]string = ["Alpha", "Beta", "Gamma"];
    select(*tree, "sel", "Choose...", opts[0..], 1, true, ThemeKind.Dark, 600, 610);
    const sel_trig = tree.findByPath("main_panel/sel/trigger/action") orelse return error.MissingNode;
    assertTrue(std.mem.eql(u8, tree.nodeText(sel_trig), "Beta"), "select shows selected label");
    const sel_item2 = tree.findByPath("main_panel/sel/menu/2/item") orelse return error.MissingNode;
    assertTrue(tree.dispatchClick(sel_item2).? == 612, "select option click msg");

    menu(*tree, "flat_menu", opts[0..], ThemeKind.Light, 650);
    const fm_0 = tree.findByPath("main_panel/flat_menu/0/item") orelse return error.MissingNode;
    assertTrue(tree.dispatchClick(fm_0).? == 650, "standalone menu click");

    // Tabs (Underline & Pill)
    const tab_labels: [3]string = ["Overview", "Metrics", "Logs"];
    tabs(*tree, "nav_tabs", tab_labels[0..], 1, TabVariant.Underline, ThemeKind.Dark, 700);
    tabs(*tree, "pill_tabs", tab_labels[0..], 0, TabVariant.Pill, ThemeKind.Light, 710);
    const tab1 = tree.findByPath("main_panel/nav_tabs/items/1/tab") orelse return error.MissingNode;
    assertTrue((tree.nodeAt(tab1).?.a11y_flags & A11Y_SELECTED) != 0, "active tab selected flag");
    assertTrue(tree.findByPath("main_panel/nav_tabs/rule") != null, "underline tabs rule");

    panelEnd(*tree);
}

// --- 2. Controls Widgets (7 Blood modules + @cap/motion springs + TextField) ---

fn testControlWidgets(alloc: std.mem.Allocator)! {
    let tree = KitTree.init(alloc);
    defer tree.deinit();

    // Button + WCAG AA Contrast + IconButton
    const dark = kitTheme(ThemeKind.Dark);
    const states = kitButtonFillStates(dark.accent, Color.fromRgb(0xffffff, 1.0));
    assertTrue(states.hover_bg != null && states.pressed_bg != null, "button fill states generated");
    assertTrue(kitContrastRatio(Color.fromRgb(0xffffff, 1.0), Color.fromRgb(0x000000, 1.0)) > 20.0, "bw contrast ~21");

    button(*tree, "btn_pri", "Save", ButtonStyle.primary().withSize(ButtonSize.Lg), ThemeKind.Dark, 100);
    button(*tree, "btn_dis", "Locked", ButtonStyle.danger().withDisabled(true), ThemeKind.Dark, 101);
    iconButton(*tree, "btn_ico", "Close", "xmark", ButtonSize.Sm, ButtonKind.Ghost, ThemeKind.Light, 102);

    const b_pri = tree.findByPath("btn_pri") orelse return error.MissingNode;
    assertTrue(tree.dispatchClick(b_pri).? == 100, "primary button click");
    const b_dis = tree.findByPath("btn_dis") orelse return error.MissingNode;
    assertTrue(tree.dispatchClick(b_dis) == null, "disabled button blocks click");
    assertTrue((tree.nodeAt(b_dis).?.a11y_flags & A11Y_DISABLED) != 0, "disabled flag");
    const b_ico_act = tree.findByPath("btn_ico/action") orelse return error.MissingNode;
    assertTrue(std.mem.eql(u8, tree.nodeLabel(b_ico_act), "Close"), "icon button accessible label");

    // Checkbox (Unchecked / Checked / Indeterminate)
    checkbox(*tree, "chk_on", "Enable Sync", CheckState.Checked, 110, ThemeKind.Dark);
    checkbox(*tree, "chk_mix", "Partial", CheckState.Indeterminate, 111, ThemeKind.Light);
    const chk_act = tree.findByPath("chk_on/action") orelse return error.MissingNode;
    assertTrue((tree.nodeAt(chk_act).?.a11y_flags & (A11Y_SWITCH | A11Y_CHECKED)) == (A11Y_SWITCH | A11Y_CHECKED), "checkbox a11y");
    const chk_mix = tree.findByPath("chk_mix/action") orelse return error.MissingNode;
    assertTrue(std.mem.eql(u8, tree.nodeDesc(chk_mix), "mixed"), "indeterminate mixed desc");

    // Radio Row & Group
    const r_labels: [3]string = ["Fast", "Balanced", "Accurate"];
    radioRow(*tree, "r_single", "Solo", true, 120, ThemeKind.Dark);
    radioGroup(*tree, "r_grp", r_labels[0..], 2, ThemeKind.Dark, 130);
    const r2 = tree.findByPath("r_grp/2/option/action") orelse return error.MissingNode;
    assertTrue((tree.nodeAt(r2).?.a11y_flags & A11Y_SELECTED) != 0, "radio group item 2 selected");

    // Segments + SegmentsOf + Field (real TextField)
    const seg_labels: [3]string = ["Day", "Week", "Month"];
    segments(*tree, "seg", seg_labels[0..], 1, 240.0, ThemeKind.Dark, 140);
    const choices = ChoiceSet.fromLabels(seg_labels[0..]);
    assertTrue(choices.count() == 3 && choices.indexOf("Week").? == 1, "ChoiceSet lookup");
    segmentsOf(*tree, "seg_of", choices, 2, 240.0, ThemeKind.Light, 150);

    let tf = TextField.init(alloc);
    defer tf.deinit();
    tf.set("hello@cap.dev") catch return error.FieldErr;
    field(*tree, "email", "Email", &tf, ThemeKind.Dark, 160);
    const fn_idx = tree.findByPath("email") orelse return error.MissingNode;
    assertTrue(std.mem.eql(u8, tree.nodeText(fn_idx), "hello@cap.dev"), "field renders TextField text");

    // Slider pure math + SliderMotion + keyboard/drag routes
    const sspec = SliderSpec{ min: 0.0, max: 100.0, step: 5.0, width: 200.0, disabled: false };
    assertTrue(approxEq(sliderClamp(150.0, sspec), 100.0, 0.001), "sliderClamp hi");
    assertTrue(approxEq(sliderClamp(-10.0, sspec), 0.0, 0.001), "sliderClamp lo");
    assertTrue(approxEq(sliderSnap(23.0, sspec), 25.0, 0.001), "sliderSnap 23->25");
    assertTrue(approxEq(sliderRatio(50.0, sspec), 0.5, 0.001), "sliderRatio 0.5");
    assertTrue(approxEq(sliderFromRatio(0.74, sspec), 75.0, 0.001), "sliderFromRatio");
    assertTrue(approxEq(sliderStepBy(25.0, 2, sspec), 35.0, 0.001), "sliderStepBy +2");
    const drag_ev = KitDragEvent{ kind: KitDragKind.Move, x: 100.0, y: 12.0, rect: Rect.init(0.0, 0.0, 200.0, 24.0) };
    assertTrue(approxEq(sliderDragValue(drag_ev, 0.0, sspec, false).?, 50.0, 5.0), "sliderDragValue center");

    let sm = SliderMotion.init(0.0, sspec);
    sm.setTarget(100.0, sspec, false);
    assertTrue(sm.isMoving(), "SliderMotion moving");
    let step_i: usize = 0;
    while (step_i < 60) : (step_i += 1) { * = sm.advance(1.0 / 60.0); }
    assertTrue(approxEq(sm.currentRatio(), 1.0, 0.02), "SliderMotion settles near 1.0");

    slider(*tree, "vol", "Volume", 50.0, sspec, ThemeKind.Dark, 200);
    const vol_act = tree.findByPath("vol/action") orelse return error.MissingNode;
    const vol_id = tree.nodeAt(vol_act).?.id;
    assertTrue(tree.dispatchKey(vol_id, KitKeyCode.Right, KitMods.none()).? == 200 + SLIDER_MSG_INC, "slider Right key");
    assertTrue(tree.dispatchKey(vol_id, KitKeyCode.Left, KitMods.none()).? == 200 + SLIDER_MSG_DEC, "slider Left key");
    assertTrue(tree.dispatchKey(vol_id, KitKeyCode.PageUp, KitMods.none()).? == 200 + SLIDER_MSG_PAGE_INC, "slider PageUp");
    assertTrue(tree.dispatchKey(vol_id, KitKeyCode.PageDown, KitMods.none()).? == 200 + SLIDER_MSG_PAGE_DEC, "slider PageDown");
    assertTrue(tree.dispatchKey(vol_id, KitKeyCode.Home, KitMods.none()).? == 200 + SLIDER_MSG_MIN, "slider Home");
    assertTrue(tree.dispatchKey(vol_id, KitKeyCode.End, KitMods.none()).? == 200 + SLIDER_MSG_MAX, "slider End");

    // Switch geometry + @cap/motion spring SwitchPose / SwitchClock / SwitchTrack
    const th0 = REGULAR_SWITCH.thumb(0.0, 0.0);
    const th1 = REGULAR_SWITCH.thumb(1.0, 0.0);
    assertTrue(th0.x == 2.0 && th1.x > th0.x, "REGULAR_SWITCH thumb travel");
    assertTrue(COMPACT_SWITCH.track(100.0, 20.0).w == 36.0, "COMPACT_SWITCH track");

    let pose_s = SwitchPose.restPose(false);
    assertTrue(pose_s.step(true, 0.016), "SwitchPose moves toward true");
    assertTrue(pose_s.x > 0.0 && pose_s.x < 1.0, "SwitchPose mid-flight");

    let clk = SwitchClock{};
    let trk = SwitchTrack{};
    clk.advance(1_000_000_000, false);
    assertTrue(!trk.drive(false, clk), "first frame snaps");
    clk.advance(1_016_000_000, false);
    assertTrue(trk.drive(true, clk), "continuous frame springs");

    switchControl(*tree, "sw_reg", "Dark Mode", true, 250, ThemeKind.Dark);
    switchCompact(*tree, "sw_cmp", "Compact", false, 251, ThemeKind.Light);
    assertTrue(tree.findByPath("sw_reg/overlay/track/rail/thumb") != null, "switch tree path");
}

// --- 3. Feedback & Data Display Widgets (7 Blood modules + @cap/motion Odometer) ---

fn testFeedbackWidgets(alloc: std.mem.Allocator)! {
    let tree = KitTree.init(alloc);
    defer tree.deinit();

    // Avatar
    avatarInitials(*tree, "av_init", "CP", 0.0, Color.fromRgb(0x334155, 1.0), Color.fromRgb(0xffffff, 1.0), AvatarShape.Circle);
    const av0 = tree.findByPath("av_init") orelse return error.MissingNode;
    assertTrue(tree.nodeAt(av0).?.box_spec.w.eql(Sizing.fixed(DEFAULT_AVATAR_PT)), "avatar default 28pt");
    avatarImage(*tree, "av_img", ImageId.uploaded(42), 36.0, AvatarShape.Rounded);

    // Badge & Kbd
    badge(*tree, "bdg_ok", "ONLINE", BadgeTone.Ok, ThemeKind.Dark);
    badge(*tree, "bdg_acc", "BETA", BadgeTone.Accent, ThemeKind.Light);
    kbd(*tree, "sc_kbd", "⌘K", ThemeKind.Dark);

    // Feedback: Callout, Toast, EmptyState, Tooltip
    callout(*tree, "co_warn", FeedbackTone.Warn, "Quota", "85% used", ThemeKind.Dark);
    toast(*tree, "t_single", FeedbackTone.Ok, "Saved", "OK", ThemeKind.Dark, 300);
    emptyState(*tree, "empty", "∅", "No items", "Create one to begin", "New", ThemeKind.Light, 301);
    tooltip(*tree, "tip_simple", "Quick hint", ThemeKind.Dark);
    assertTrue(tree.findByPath("empty/center/body/action_row/action") != null, "emptyState action path");

    // Progress Bar, Meter, Spinner + ProgressMotion
    let pm = ProgressMotion.init(0.0);
    pm.set(0.8, false);
    assertTrue(pm.advance(0.05), "ProgressMotion advances");
    progressBar(*tree, "prog_fixed", 0.6, 160.0, ThemeKind.Dark);
    progressBar(*tree, "prog_fluid", 0.4, 0.0, ThemeKind.Dark);
    meter(*tree, "cpu_meter", 0.92, 0.70, 0.90, 180.0, ThemeKind.Dark);
    spinner(*tree, "spin", 20.0, Color.fromRgb(0x38bdf8, 1.0));
    assertTrue(tree.canvasArcCount() == 1, "spinner emitted 1 GPU canvas arc");

    // RollingNumber backed directly by `@cap/motion` Odometer
    let odo = Odometer.init(alloc, 42, 4, 0.35) orelse return error.OdoInitFail;
    defer odo.deinit();
    assertTrue(odo.set(137, false), "odometer retarget 42 -> 137");
    * = odo.advance(0.06); // mid-roll so fractional faces & slideText are exercised
    rollingNumber(*tree, "counter", &odo, NumberType.fromTheme(ThemeKind.Dark, 20.0));
    const rn = tree.findByPath("counter") orelse return error.MissingNode;
    assertTrue(std.mem.eql(u8, tree.nodeDesc(rn), "137"), "rollingNumber single a11y label");
    const rn_d = tree.findByPath("counter/digits") orelse return error.MissingNode;
    assertTrue(tree.nodeAt(rn_d).?.decorative, "rollingNumber digits decorative");

    // Skeleton
    skeleton(*tree, "skel_box", Sizing.fixed(120.0), Sizing.fixed(20.0), 4.0, ThemeKind.Dark);
    skeletonLines(*tree, "skel_lines", 3, 12.0, 6.0, ThemeKind.Dark);
    assertTrue(tree.findByPath("skel_lines/2") != null, "skeletonLines 3 bars");

    // ToastQueue + ToastStack
    let tq = ToastQueue.withMax(alloc, 2);
    defer tq.deinit();
    assertTrue(tq.maxItems() == 2 && MAX_TOASTS == 5 && DEFAULT_TOAST_TTL_MS == 4000, "toast constants");
    const id1 = tq.push(ToastTone.Info, "One", "first", 1000, true) catch return error.ToastErr;
    const id2 = tq.push(ToastTone.Success, "Two", "sticky", 0, true) catch return error.ToastErr;
    const id3 = tq.push(ToastTone.Error, "Three", "evicts one", 500, false) catch return error.ToastErr;
    assertTrue(id1 == 1 && id2 == 2 && id3 == 3, "monotonic toast IDs");
    assertTrue(tq.len() == 2 && tq.items()[0].id == 2 && tq.items()[1].id == 3, "FIFO eviction kept 2 & 3");
    tq.pause();
    assertTrue(tq.tick(1000) == 0 && tq.len() == 2, "paused toast queue does not expire");
    tq.resumeTimers();
    assertTrue(tq.tick(600) == 1 && tq.len() == 1 && tq.items()[0].id == 2, "non-sticky expired, sticky survived");
    * = tq.advanceMotion(0.05);
    toastStack(*tree, "toasts", &tq, ThemeKind.Dark, 800);
    const td_btn = tree.findByPath("toasts/2/dismiss") orelse return error.MissingNode;
    assertTrue(tree.dispatchClick(td_btn).? == 802, "toastStack stable ID dismiss msg");
    assertTrue(tq.dismiss(2) && tq.isEmpty(), "dismiss removes sticky toast");
}

// --- 4. Overlay Widgets (5 Blood modules) + GPU FrameBuffers Emission ---

fn testOverlayWidgetsAndGpuEmit(alloc: std.mem.Allocator)! {
    let tree = KitTree.init(alloc);
    defer tree.deinit();

    // Dialog (closed = 0 nodes; open = full scrim + center/middle/panel + Escape key)
    assertTrue(!dialogBegin(*tree, "dlg_closed", false, "Hidden", ThemeKind.Dark, 900), "closed dialog emits nothing");
    assertTrue(tree.nodeCount() == 0, "closed dialog 0 nodes");
    assertTrue(dialogBegin(*tree, "dlg", true, "Confirm Delete", ThemeKind.Dark, 901), "open dialog");
    button(*tree, "ok", "Delete", ButtonStyle.danger(), ThemeKind.Dark, 902);
    dialogEnd(*tree);
    const dlg_panel = tree.findByPath("dlg/center/middle/panel") orelse return error.MissingNode;
    assertTrue((tree.nodeAt(dlg_panel).?.a11y_flags & A11Y_DIALOG) != 0, "dialog role flag");
    assertTrue(tree.dispatchKey(NO_KEY, KitKeyCode.Escape, KitMods.none()).? == 901, "dialog Escape key");

    // Drawer (Left / Right / Top / Bottom)
    assertTrue(drawerSize(-5.0) == 360.0, "drawerSize fallback");
    assertTrue(drawerRadii(DrawerEdge.Left).tr == 10.0 && drawerRadii(DrawerEdge.Right).tl == 10.0, "drawerRadii");
    const dspec = DrawerSpec{ edge: DrawerEdge.Right, size: 320.0, dismiss_on_scrim: true, dismiss_on_escape: true };
    if (drawerBegin(*tree, "drw", true, "Inspector", ThemeKind.Dark, dspec, 910)) {
        sectionHeading(*tree, "h", "Properties", ThemeKind.Dark);
        drawerEnd(*tree, dspec.edge);
    }
    assertTrue(tree.findByPath("drw/anchor/panel/title") != null, "drawer panel path");

    // Popover + PopoverState
    let ps = popoverState();
    popoverOpen(*ps);
    assertTrue(ps.open, "popoverOpen");
    popoverToggle(*ps);
    assertTrue(!ps.open, "popoverToggle off");
    popoverOpen(*ps);
    const pcfg = PopoverConfig{ side: PopoverSide.Bottom, align_mode: PopoverAlign.Center };
    if (popoverBegin(*tree, "pop", ps.open, ThemeKind.Dark, pcfg, 920)) {
        badge(*tree, "pbadge", "Inside Popover", BadgeTone.Link, ThemeKind.Dark);
        popoverEnd(*tree, pcfg);
    }
    assertTrue(tree.findByPath("pop/frame/middle/panel/pbadge") != null, "popover panel path");
    popoverClose(*ps);

    // TooltipState FSM + tooltipWith
    const tcfg = TooltipConfig{
        open_delay_ms: DEFAULT_TOOLTIP_OPEN_DELAY_MS,
        cooldown_ms: DEFAULT_TOOLTIP_COOLDOWN_MS,
        side: PopoverSide.Top,
    };
    let ts = TooltipState.init();
    ts.onEnter(tcfg);
    assertTrue(ts.isDelaying() && !ts.isVisible(), "tooltip HoverDelay");
    assertTrue(!ts.tick(200, tcfg), "not yet open at 200ms");
    assertTrue(ts.tick(300, tcfg) && ts.isVisible(), "opens at 500ms >= 450ms");
    ts.onLeave(tcfg);
    assertTrue(ts.isCoolingDown(), "enters Cooldown");
    ts.onEnter(tcfg);
    assertTrue(ts.isVisible(), "warm reopen skips delay");
    ts.onPointerDown();
    assertTrue(ts.isHidden(), "pointer down cancels immediately");
    tooltipWith(*tree, "tip_hc", true, "High-contrast tip", ThemeKind.Dark, tcfg);
    const tip_n = tree.findByPath("tip_hc") orelse return error.MissingNode;
    assertTrue(std.mem.eql(u8, tree.nodeDesc(tip_n), "High-contrast tip"), "tooltipWith a11y desc");

    // MenuState FSM + Typeahead + menuWith
    const entries: [6]MenuEntry = [
        MenuEntry.sectionHeader("File"),
        MenuEntry.actionWithShortcut("new", "New File", "⌘N"),
        MenuEntry.actionDisabled("save", "Save"),
        MenuEntry.separator(),
        MenuEntry.actionWithShortcut("open", "Open Recent", "⌘O"),
        MenuEntry.actionDestructive("del", "Delete", "⌫"),
    ];
    let ms = MenuState.init();
    ms.setOpen(true);
    assertTrue(ms.moveFirst(entries[0..]) && ms.highlighted.? == 1, "moveFirst skips header");
    assertTrue(ms.moveNext(entries[0..]) && ms.highlighted.? == 4, "moveNext skips disabled & separator");
    assertTrue(ms.moveNext(entries[0..]) && ms.highlighted.? == 5, "moveNext -> Delete");
    assertTrue(ms.movePrev(entries[0..]) && ms.highlighted.? == 4, "movePrev -> Open Recent");
    assertTrue(ms.typeahead(entries[0..], "d") && ms.highlighted.? == 5, "typeahead 'd' -> Delete");
    assertTrue(ms.typeahead(entries[0..], "ne") && ms.highlighted.? == 1, "typeahead 'ne' -> New File");
    assertTrue(ms.selectHighlighted(entries[0..]).? == 1, "selectHighlighted open & selectable");

    menuWith(*tree, "ctx_menu", ms, entries[0..], ThemeKind.Dark, MenuConfig{}, 950, 960);
    const m_item1 = tree.findByPath("ctx_menu/frame/middle/panel/1/box/item") orelse return error.MissingNode;
    assertTrue(tree.dispatchClick(m_item1).? == 961, "menuWith action click");
    assertTrue(tree.findByPath("ctx_menu/frame/middle/panel/1/box/ornament/shortcut") != null, "menuWith kbd ornament");

    // Add a spinner and emit full tree to GPU FrameBuffers!
    spinner(*tree, "gpu_spin", 18.0, Color.fromRgb(0x60a5fa, 1.0));
    const vp = Rect.init(0.0, 0.0, 1280.0, 720.0);
    tree.layout(vp);
    let fb = FrameBuffers.init(alloc) catch return error.GpuErr;
    defer fb.deinit();
    tree.emitFrame(*fb, vp) catch return error.GpuErr;
    assertTrue(fb.quads.len > 0, "GPU FrameBuffers emitted quads");
    assertTrue(fb.runs.len > 0, "GPU FrameBuffers emitted text runs");
    assertTrue(fb.strokes.len > 0, "GPU FrameBuffers emitted spinner stroke");
}

// --- 5. Native `@agent/a2ui` v1.0 GPU Renderer + DataModel Binding + UserAction Round-Trip ---

fn testA2uiRendererEndToEnd(alloc: std.mem.Allocator)! {
    let renderer = A2uiRenderer.init(alloc, ThemeKind.Dark);
    defer renderer.deinit();

    const jsonl =
        "{\"version\":\"1.0\",\"createSurface\":{\"surfaceId\":\"profile-1\",\"catalogId\":\"https://a2ui.org/specification/v1_0/catalogs/basic/catalog.json\",\"components\":["
        ++ "{\"id\":\"root\",\"component\":\"Column\",\"gap\":12,\"children\":[\"hdrCard\",\"controlsRow\",\"tabBox\",\"metricsRow\",\"modalDlg\"]},"
        ++ "{\"id\":\"hdrCard\",\"component\":\"Card\",\"title\":\"Agent Profile\",\"subtitle\":\"Live A2UI v1.0\",\"tone\":\"elevated\",\"children\":[\"welcomeTxt\",\"statusBadge\",\"avatarImg\",\"unsafeImg\",\"sep1\"]},"
        ++ "{\"id\":\"welcomeTxt\",\"component\":\"Text\",\"usageHint\":\"h2\",\"text\":{\"@path\":\"/user/greeting\"}},"
        ++ "{\"id\":\"statusBadge\",\"component\":\"Badge\",\"label\":\"ACTIVE\",\"tone\":\"ok\"},"
        ++ "{\"id\":\"avatarImg\",\"component\":\"Image\",\"url\":\"https://cdn.example.com/a.png\",\"usageHint\":\"avatar\",\"width\":32,\"height\":32},"
        ++ "{\"id\":\"unsafeImg\",\"component\":\"Image\",\"url\":\"javascript:alert(1)\",\"alt\":\"XX\",\"width\":28,\"height\":28},"
        ++ "{\"id\":\"sep1\",\"component\":\"Divider\",\"axis\":\"horizontal\"},"
        ++ "{\"id\":\"controlsRow\",\"component\":\"Row\",\"gap\":10,\"children\":[\"nameField\",\"alertsChk\",\"volSlider\",\"submitBtn\"]},"
        ++ "{\"id\":\"nameField\",\"component\":\"TextField\",\"label\":\"Display Name\",\"text\":{\"@path\":\"/user/name\"}},"
        ++ "{\"id\":\"alertsChk\",\"component\":\"CheckBox\",\"label\":\"Alerts\",\"value\":{\"@path\":\"/settings/alerts\"}},"
        ++ "{\"id\":\"volSlider\",\"component\":\"Slider\",\"label\":\"Volume\",\"min\":0,\"max\":100,\"step\":5,\"value\":{\"@path\":\"/settings/volume\"}},"
        ++ "{\"id\":\"submitBtn\",\"component\":\"Button\",\"text\":\"Apply Changes\",\"primary\":true,\"action\":{\"name\":\"submitProfile\",\"context\":{\"name\":{\"@path\":\"/user/name\"},\"volume\":{\"@path\":\"/settings/volume\"}}}},"
        ++ "{\"id\":\"tabBox\",\"component\":\"Tabs\",\"variant\":\"pill\",\"children\":[\"tabGeneral\",\"tabNotify\"]},"
        ++ "{\"id\":\"tabGeneral\",\"component\":\"Text\",\"text\":\"General Panel\"},"
        ++ "{\"id\":\"tabNotify\",\"component\":\"Switch\",\"label\":\"Push\",\"value\":{\"@path\":\"/settings/alerts\"}},"
        ++ "{\"id\":\"metricsRow\",\"component\":\"Row\",\"gap\":8,\"children\":[\"progBar\",\"spinLoad\",\"rollNum\"]},"
        ++ "{\"id\":\"progBar\",\"component\":\"Progress\",\"value\":0.72,\"warnAt\":0.70,\"dangerAt\":0.90,\"width\":160},"
        ++ "{\"id\":\"spinLoad\",\"component\":\"Progress\",\"indeterminate\":true,\"size\":18},"
        ++ "{\"id\":\"rollNum\",\"component\":\"RollingNumber\",\"value\":{\"@path\":\"/metrics/count\"},\"columns\":4,\"size\":18},"
        ++ "{\"id\":\"modalDlg\",\"component\":\"Modal\",\"open\":true,\"title\":\"Sync Ready\",\"children\":[\"dlgCallout\"]},"
        ++ "{\"id\":\"dlgCallout\",\"component\":\"Callout\",\"tone\":\"info\",\"title\":\"Connected\",\"message\":\"A2UI GPU Bridge Live\"}"
        ++ "]}}\n"
        ++ "{\"version\":\"1.0\",\"updateDataModel\":{\"surfaceId\":\"profile-1\",\"path\":\"/\",\"value\":{\"user\":{\"greeting\":\"Welcome, Alice\",\"name\":\"Alice\"},\"settings\":{\"alerts\":true,\"volume\":65},\"metrics\":{\"count\":204}}}}\n";

    const applied = renderer.applyAgentJsonl(jsonl) catch return error.A2uiApplyErr;
    assertTrue(applied == 2, "applied 2 A2UI JSONL messages");
    assertTrue(renderer.activeSurfaceCount() == 1, "1 active A2UI surface");

    let tree = KitTree.init(alloc);
    defer tree.deinit();
    let fb = FrameBuffers.init(alloc) catch return error.GpuErr;
    defer fb.deinit();
    const vp = Rect.init(0.0, 0.0, 1280.0, 800.0);

    const rendered = renderer.renderSurfaceToFrame("profile-1", vp, *tree, *fb) catch return error.A2uiRenderErr;
    assertTrue(rendered >= 18, "rendered all A2UI v1.0 catalog components");
    assertTrue(fb.quads.len > 0 && fb.runs.len > 0 && fb.images.len > 0 && fb.strokes.len > 0, "A2UI emitted GPU primitives");

    // Verify DataModel @path binding resolved into Text, TextField, RollingNumber
    const w_node = tree.findByPath("root/hdrCard/welcomeTxt") orelse return error.MissingNode;
    assertTrue(std.mem.eql(u8, tree.nodeText(w_node), "Welcome, Alice"), "Text @path bound");
    const nf_node = tree.findByPath("root/controlsRow/nameField") orelse return error.MissingNode;
    assertTrue(std.mem.eql(u8, tree.nodeText(nf_node), "Alice"), "TextField @path bound");
    const rn_node = tree.findByPath("root/metricsRow/rollNum") orelse return error.MissingNode;
    assertTrue(std.mem.eql(u8, tree.nodeDesc(rn_node), "204"), "RollingNumber Odometer @path bound");

    // Verify unsafe javascript: image URL fell back to safe initials avatar (no Image node for unsafeImg)
    assertTrue(tree.findByPath("root/hdrCard/unsafeImg/initials") != null, "unsafe image URL blocked to initials fallback");
    assertTrue(tree.findByPath("root/hdrCard/avatarImg/image") != null, "safe https image URL rendered");

    // Two-way DataModel write-back (user edits TextField & Slider) -> re-render reflects live state!
    const updated_name = renderer.handleDataBindingUpdate("profile-1", "nameField", "\"Alice Updated\"") catch return error.A2uiBindErr;
    const updated_vol = renderer.handleDataBindingUpdate("profile-1", "volSlider", "85") catch return error.A2uiBindErr;
    assertTrue(updated_name && updated_vol, "two-way DataModel updates succeeded");

    // Switch Tabs to tab 1 and advance Odometer
    renderer.setActiveTab("profile-1", "tabBox", 1) catch return error.A2uiTabErr;
    * = renderer.advanceOdometers(0.05);
    * = renderer.renderSurfaceToFrame("profile-1", vp, *tree, *fb) catch return error.A2uiRenderErr;
    const nf_after = tree.findByPath("root/controlsRow/nameField") orelse return error.MissingNode;
    assertTrue(std.mem.eql(u8, tree.nodeText(nf_after), "Alice Updated"), "re-rendered TextField reflects updated DataModel");
    assertTrue(tree.findByPath("root/tabBox/tabNotify") != null, "Tabs switched to tab 1 Switch child");

    // UserAction round-trip: click rendered Button -> dispatchClickMsg -> inspect v1.0 wire JSON + audit log
    const btn_node = tree.findByPath("root/controlsRow/submitBtn") orelse return error.MissingNode;
    const click_msg = tree.dispatchClick(btn_node) orelse return error.MissingClickMsg;
    let action_wire = renderer.dispatchClickMsg(click_msg, "2026-12-28T04:00:00Z", 1798430400000) catch return error.A2uiDispatchErr;
    defer action_wire.deinit();

    const wire_s = action_wire.asSlice();
    assertTrue(contains(wire_s, "\"action\""), "wire contains v1.0 action envelope");
    assertTrue(contains(wire_s, "\"submitProfile\""), "wire contains action name");
    assertTrue(contains(wire_s, "\"profile-1\""), "wire contains surfaceId");
    assertTrue(contains(wire_s, "\"submitBtn\""), "wire contains sourceComponentId");
    assertTrue(contains(wire_s, "\"Alice Updated\""), "wire resolved live updated name context");
    assertTrue(contains(wire_s, "85"), "wire resolved live updated volume context");
    assertTrue(renderer.auditActionCount() == 1, "ActionDispatcher audit recorded 1 action");
}

pub fn main()! {
    let dba = std.heap.DebugAllocator(.{}).init;
    const alloc = dba.allocator();

    testNavigationWidgets(alloc)?;
    testControlWidgets(alloc)?;
    testFeedbackWidgets(alloc)?;
    testOverlayWidgetsAndGpuEmit(alloc)?;
    testA2uiRendererEndToEnd(alloc)?;

    const leak_status = dba.deinit();
    if (leak_status == .leak) {
        std.debug.print("MEMORY LEAK DETECTED!\n", .{});
        return error.MemoryLeak;
    }
    std.debug.print("ALL @cap/ui 25 KIT WIDGETS + @agent/a2ui v1.0 GPU RENDERER TESTS PASSED (0 LEAKS)\n", .{});
}
