// Source: npm/radix-ui@1.8.4 (https://github.com/radix-ui/primitives, MIT) | Upstream LOC: 103 -> CP LOC: 121 (117.5%)
const std = @import("std");
pub enum Direction { Ltr, Rtl }
pub enum CheckedState { Unchecked, Checked, Indeterminate }
pub enum Orientation { Horizontal, Vertical }
pub struct PrimitiveSpec {
    pub name: []const u8,
    pub package_name: []const u8,
    pub role: []const u8,
    pub modal: bool = false,
    pub unstable: bool = false,
    pub internal: bool = false,
}

pub struct PrimitiveState {
    pub spec: PrimitiveSpec,
    pub open: bool = false,
    pub disabled: bool = false,
    pub checked: CheckedState = .Unchecked,
    pub dir: Direction = .Ltr,
    pub orientation: Orientation = .Horizontal,
    pub value: f64 = 0.0,
    pub min_value: f64 = 0.0,
    pub max_value: f64 = 100.0,
    pub active_index: usize = 0,
    pub aria_hidden: bool = false,

    pub static fn init(spec: PrimitiveSpec): PrimitiveState {
        return PrimitiveState{ .spec = spec };
    }
    pub fn setOpen(*_, next: bool) {
        if (!_.disabled) _.open = next;
    }
    pub fn toggleOpen(*_) {
        if (!_.disabled) _.open = !_.open;
    }
    pub fn setChecked(*_, next: CheckedState) {
        if (!_.disabled) _.checked = next;
    }
    pub fn toggleChecked(*_) {
        if (_.disabled) return;
        _.checked = if (_.checked == .Checked) .Unchecked else .Checked;
    }
    pub fn setValue(*_, next: f64) {
        if (_.disabled) return;
        let v = next;
        if (v < _.min_value) v = _.min_value;
        if (v > _.max_value) v = _.max_value;
        _.value = v;
    }
    pub fn dataState(): []const u8 {
        if (_.checked == .Indeterminate) return "indeterminate";
        if (_.checked == .Checked) return "checked";
        return if (_.open) "open" else "closed";
    }
    pub fn dirAttr(): []const u8 {
        return if (_.dir == .Rtl) "rtl" else "ltr";
    }
    pub fn orientationAttr(): []const u8 {
        return if (_.orientation == .Vertical) "vertical" else "horizontal";
    }
}

pub const AccessibleIcon = PrimitiveSpec{ .name = "AccessibleIcon", .package_name = "@radix-ui/react-accessible-icon", .role = "img" };
pub const Accordion = PrimitiveSpec{ .name = "Accordion", .package_name = "@radix-ui/react-accordion", .role = "region" };
pub const AlertDialog = PrimitiveSpec{ .name = "AlertDialog", .package_name = "@radix-ui/react-alert-dialog", .role = "alertdialog", .modal = true };
pub const AspectRatio = PrimitiveSpec{ .name = "AspectRatio", .package_name = "@radix-ui/react-aspect-ratio", .role = "presentation" };
pub const Avatar = PrimitiveSpec{ .name = "Avatar", .package_name = "@radix-ui/react-avatar", .role = "img" };
pub const Checkbox = PrimitiveSpec{ .name = "Checkbox", .package_name = "@radix-ui/react-checkbox", .role = "checkbox" };
pub const Collapsible = PrimitiveSpec{ .name = "Collapsible", .package_name = "@radix-ui/react-collapsible", .role = "region" };
pub const ContextMenu = PrimitiveSpec{ .name = "ContextMenu", .package_name = "@radix-ui/react-context-menu", .role = "menu", .modal = true };
pub const Dialog = PrimitiveSpec{ .name = "Dialog", .package_name = "@radix-ui/react-dialog", .role = "dialog", .modal = true };
pub const DirectionProvider = PrimitiveSpec{ .name = "Direction", .package_name = "@radix-ui/react-direction", .role = "none" };
pub const DropdownMenu = PrimitiveSpec{ .name = "DropdownMenu", .package_name = "@radix-ui/react-dropdown-menu", .role = "menu", .modal = true };
pub const Form = PrimitiveSpec{ .name = "Form", .package_name = "@radix-ui/react-form", .role = "form" };
pub const HoverCard = PrimitiveSpec{ .name = "HoverCard", .package_name = "@radix-ui/react-hover-card", .role = "tooltip" };
pub const Label = PrimitiveSpec{ .name = "Label", .package_name = "@radix-ui/react-label", .role = "label" };
pub const Menubar = PrimitiveSpec{ .name = "Menubar", .package_name = "@radix-ui/react-menubar", .role = "menubar" };
pub const NavigationMenu = PrimitiveSpec{ .name = "NavigationMenu", .package_name = "@radix-ui/react-navigation-menu", .role = "navigation" };
pub const unstable_OneTimePasswordField = PrimitiveSpec{ .name = "unstable_OneTimePasswordField", .package_name = "@radix-ui/react-one-time-password-field", .role = "group", .unstable = true };
pub const unstable_PasswordToggleField = PrimitiveSpec{ .name = "unstable_PasswordToggleField", .package_name = "@radix-ui/react-password-toggle-field", .role = "group", .unstable = true };
pub const Popover = PrimitiveSpec{ .name = "Popover", .package_name = "@radix-ui/react-popover", .role = "dialog" };
pub const Portal = PrimitiveSpec{ .name = "Portal", .package_name = "@radix-ui/react-portal", .role = "none" };
pub const Progress = PrimitiveSpec{ .name = "Progress", .package_name = "@radix-ui/react-progress", .role = "progressbar" };
pub const RadioGroup = PrimitiveSpec{ .name = "RadioGroup", .package_name = "@radix-ui/react-radio-group", .role = "radiogroup" };
pub const ScrollArea = PrimitiveSpec{ .name = "ScrollArea", .package_name = "@radix-ui/react-scroll-area", .role = "region" };
pub const Select = PrimitiveSpec{ .name = "Select", .package_name = "@radix-ui/react-select", .role = "listbox" };
pub const Separator = PrimitiveSpec{ .name = "Separator", .package_name = "@radix-ui/react-separator", .role = "separator" };
pub const Slider = PrimitiveSpec{ .name = "Slider", .package_name = "@radix-ui/react-slider", .role = "slider" };
pub const Slot = PrimitiveSpec{ .name = "Slot", .package_name = "@radix-ui/react-slot", .role = "none" };
pub const Switch = PrimitiveSpec{ .name = "Switch", .package_name = "@radix-ui/react-switch", .role = "switch" };
pub const Tabs = PrimitiveSpec{ .name = "Tabs", .package_name = "@radix-ui/react-tabs", .role = "tablist" };
pub const Toast = PrimitiveSpec{ .name = "Toast", .package_name = "@radix-ui/react-toast", .role = "status" };
pub const Toggle = PrimitiveSpec{ .name = "Toggle", .package_name = "@radix-ui/react-toggle", .role = "button" };
pub const ToggleGroup = PrimitiveSpec{ .name = "ToggleGroup", .package_name = "@radix-ui/react-toggle-group", .role = "group" };
pub const Toolbar = PrimitiveSpec{ .name = "Toolbar", .package_name = "@radix-ui/react-toolbar", .role = "toolbar" };
pub const Tooltip = PrimitiveSpec{ .name = "Tooltip", .package_name = "@radix-ui/react-tooltip", .role = "tooltip" };
pub const VisuallyHidden = PrimitiveSpec{ .name = "VisuallyHidden", .package_name = "@radix-ui/react-visually-hidden", .role = "none" };
pub const internal_AriaHidden = PrimitiveSpec{ .name = "aria-hidden", .package_name = "aria-hidden", .role = "none", .internal = true };

pub const ALL_PRIMITIVES: [36]PrimitiveSpec = [
    AccessibleIcon, Accordion, AlertDialog, AspectRatio, Avatar, Checkbox, Collapsible,
    ContextMenu, Dialog, DirectionProvider, DropdownMenu, Form, HoverCard, Label, Menubar,
    NavigationMenu, unstable_OneTimePasswordField, unstable_PasswordToggleField, Popover,
    Portal, Progress, RadioGroup, ScrollArea, Select, Separator, Slider, Slot, Switch, Tabs,
    Toast, Toggle, ToggleGroup, Toolbar, Tooltip, VisuallyHidden, internal_AriaHidden,
];

pub fn findPrimitive(name: []const u8): PrimitiveSpec? {
    let i: usize = 0;
    while (i < ALL_PRIMITIVES.len) {
        const p = ALL_PRIMITIVES[i];
        if (std.mem.eql(u8, p.name, name) or std.mem.eql(u8, p.package_name, name)) return p;
        i += 1;
    }
    return null;
}

pub fn hideOthers(state: *PrimitiveState) {
    state.aria_hidden = true;
}
