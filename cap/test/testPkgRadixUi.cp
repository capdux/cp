// cap/test/testPkgRadixUi.cp — Comprehensive tests for `radix-ui`
const std = @import("std");
import { expect } from "cap:test";
import {
    Direction,
    CheckedState,
    Orientation,
    PrimitiveSpec,
    PrimitiveState,
    Dialog,
    AlertDialog,
    Checkbox,
    Slider,
    Tabs,
    Tooltip,
    unstable_OneTimePasswordField,
    internal_AriaHidden,
    ALL_PRIMITIVES,
    findPrimitive,
    hideOthers,
} from "radix-ui";

fn main(): !void {
    // 1. Registry completeness (35 public + 1 internal = 36)
    expect(ALL_PRIMITIVES.len == 36);
    expect(Dialog.modal == true);
    expect(AlertDialog.modal == true);
    expect(unstable_OneTimePasswordField.unstable == true);
    expect(internal_AriaHidden.internal == true);

    // 2. Lookup by display name and @radix-ui package name
    if (found := findPrimitive("Dialog")) {
        expect(std.mem.eql(u8, found.role, "dialog"));
        expect(std.mem.eql(u8, found.package_name, "@radix-ui/react-dialog"));
    } else {
        expect(false);
    }

    if (found2 := findPrimitive("@radix-ui/react-slider")) {
        expect(std.mem.eql(u8, found2.name, "Slider"));
        expect(std.mem.eql(u8, found2.role, "slider"));
    } else {
        expect(false);
    }

    expect(findPrimitive("NonExistentPrimitive") == null);

    // 3. Dialog open/close & disabled state machine
    let dlg = PrimitiveState.init(Dialog);
    expect(std.mem.eql(u8, dlg.dataState(), "closed"));
    dlg.setOpen(true);
    expect(dlg.open == true);
    expect(std.mem.eql(u8, dlg.dataState(), "open"));
    dlg.toggleOpen();
    expect(dlg.open == false);
    dlg.disabled = true;
    dlg.setOpen(true);
    expect(dlg.open == false);

    // 4. Checkbox checked/indeterminate transitions
    let cb = PrimitiveState.init(Checkbox);
    cb.toggleChecked();
    expect(cb.checked == .Checked);
    expect(std.mem.eql(u8, cb.dataState(), "checked"));
    cb.setChecked(.Indeterminate);
    expect(std.mem.eql(u8, cb.dataState(), "indeterminate"));
    cb.toggleChecked();
    expect(cb.checked == .Checked);

    // 5. Slider clamping, orientation, direction, aria-hidden
    let slider = PrimitiveState.init(Slider);
    slider.min_value = 10.0;
    slider.max_value = 50.0;
    slider.setValue(75.0);
    expect(slider.value == 50.0);
    slider.setValue(-5.0);
    expect(slider.value == 10.0);
    slider.setValue(32.5);
    expect(slider.value == 32.5);

    let tabs = PrimitiveState.init(Tabs);
    tabs.dir = .Rtl;
    tabs.orientation = .Vertical;
    expect(std.mem.eql(u8, tabs.dirAttr(), "rtl"));
    expect(std.mem.eql(u8, tabs.orientationAttr(), "vertical"));

    let tip = PrimitiveState.init(Tooltip);
    hideOthers(&tip);
    expect(tip.aria_hidden == true);

    std.debug.print("radix-ui all tests passed!\n", .{});
}
