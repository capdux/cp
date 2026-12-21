const std = @import("std");

pub const GROUP_SELECTOR: []const u8 = "[cmdk-group=\"\"]";
pub const GROUP_ITEMS_SELECTOR: []const u8 = "[cmdk-group-items=\"\"]";
pub const GROUP_HEADING_SELECTOR: []const u8 = "[cmdk-group-heading=\"\"]";
pub const ITEM_SELECTOR: []const u8 = "[cmdk-item=\"\"]";
pub const VALID_ITEM_SELECTOR: []const u8 = "[cmdk-item=\"\"]:not([aria-disabled=\"true\"])";
pub const SELECT_EVENT: []const u8 = "cmdk-item-select";
pub const VALUE_ATTR: []const u8 = "data-value";

pub const CommandFilterFn = *const fn (std.mem.Allocator, []const u8, []const u8, []const []const u8) f64;
pub const OnValueChangeFn = *const fn ([]const u8) void;
pub const OnSelectFn = *const fn ([]const u8) void;
pub const StoreListenerFn = *const fn (usize) void;

pub const SrOnlyStyle = struct {
    pub position: []const u8 = "absolute",
    pub width: []const u8 = "1px",
    pub height: []const u8 = "1px",
    pub padding: []const u8 = "0",
    pub margin: []const u8 = "-1px",
    pub overflow: []const u8 = "hidden",
    pub clip: []const u8 = "rect(0, 0, 0, 0)",
    pub whiteSpace: []const u8 = "nowrap",
    pub borderWidth: []const u8 = "0",
};

pub const SR_ONLY_STYLE: SrOnlyStyle = SrOnlyStyle{};

pub const KeyEvent = struct {
    pub key: []const u8,
    pub ctrlKey: bool = false,
    pub metaKey: bool = false,
    pub altKey: bool = false,
    pub shiftKey: bool = false,
    pub isComposing: bool = false,
    pub keyCode: u32 = 0,
    pub defaultPrevented: bool = false,

    pub static fn simple(key: []const u8): KeyEvent {
        return KeyEvent{ key: key };
    }

    pub fn preventDefault(*_) {
        _.defaultPrevented = true;
    }
};

pub const CommandOptions = struct {
    pub label: []const u8 = "Command Menu",
    pub shouldFilter: bool = true,
    pub filter: CommandFilterFn? = null,
    pub defaultValue: []const u8 = "",
    pub controlledValue: ([]const u8)? = null,
    pub onValueChange: OnValueChangeFn? = null,
    pub loop: bool = false,
    pub disablePointerSelection: bool = false,
    pub vimBindings: bool = true,
};

pub const ItemOptions = struct {
    pub id: []const u8,
    pub value: []const u8,
    pub groupId: ([]const u8)? = null,
    pub keywords: []const []const u8 = &.{},
    pub disabled: bool = false,
    pub forceMount: bool = false,
    pub onSelect: OnSelectFn? = null,
};

pub const GroupOptions = struct {
    pub id: []const u8,
    pub heading: []const u8 = "",
    pub value: []const u8 = "",
    pub forceMount: bool = false,
};

pub const LoadingProps = struct {
    pub progress: u8 = 0,
    pub label: []const u8 = "Loading...",
    pub role: []const u8 = "progressbar",
    pub ariaValueMin: u8 = 0,
    pub ariaValueMax: u8 = 100,
};

pub const InputSnapshot = struct {
    pub id: []const u8,
    pub role: []const u8,
    pub autoComplete: []const u8,
    pub autoCorrect: []const u8,
    pub spellCheck: bool,
    pub ariaExpanded: bool,
    pub ariaAutocomplete: []const u8,
    pub ariaControls: []const u8,
    pub ariaLabelledBy: []const u8,
    pub ariaActiveDescendant: ([]const u8)?,
    pub value: []const u8,
};

pub const ListSnapshot = struct {
    pub id: []const u8,
    pub role: []const u8,
    pub ariaLabel: []const u8,
    pub visibleCount: usize,
};

pub const DialogState = struct {
    pub open: bool = false,
    pub label: []const u8 = "Command Menu",
    pub overlayClassName: []const u8 = "",
    pub contentClassName: []const u8 = "",

    pub fn setOpen(*_, nextOpen: bool) {
        _.open = nextOpen;
    }

    pub fn toggle(*_) {
        _.open = !_.open;
    }
};

pub fn normalizeValueAlloc(alloc: std.mem.Allocator, raw: []const u8): ![]u8 {
    const trimmed = std.mem.trim(u8, raw, " \t\n\r");
    let out = try unsafe { alloc.alloc(u8, trimmed.len) };
    let i: usize = 0;
    while (i < trimmed.len) : (i += 1) {
        const c = trimmed[i];
        out[i] = if (c >= 'A' && c <= 'Z') c + 32 else c;
    }
    return out;
}

pub fn normalizeValueInto(raw: []const u8, buf: []u8): []const u8 {
    const trimmed = std.mem.trim(u8, raw, " \t\n\r");
    const n = @min(trimmed.len, buf.len);
    let i: usize = 0;
    while (i < n) : (i += 1) {
        const c = trimmed[i];
        buf[i] = if (c >= 'A' && c <= 'Z') c + 32 else c;
    }
    return buf[0..n];
}
