const std = @import("std");
import {
    commandScore,
    Command,
    CommandOptions,
    GroupOptions,
    ItemOptions,
    KeyEvent,
} from "cmdk";

pub fn main(): !void {
    const alloc = std.heap.page_allocator;

    // 1. Fuzzy commandScore ranking properties
    const emptyAliases: [0][]const u8 = [];
    const exact = try commandScore(alloc, "html", "html", &emptyAliases);
    const prefix = try commandScore(alloc, "html5", "html", &emptyAliases);
    if (!(exact > prefix)) return error.ExactShouldBeatPrefix;

    const upperMatch = try commandScore(alloc, "HTML", "HM", &emptyAliases);
    const lowerMatch = try commandScore(alloc, "haml", "HM", &emptyAliases);
    if (!(upperMatch > lowerMatch)) return error.CaseMatchShouldWin;

    const wordJump = try commandScore(alloc, "Open File", "of", &emptyAliases);
    const charJump = try commandScore(alloc, "Overflow", "of", &emptyAliases);
    if (!(wordJump > charJump)) return error.WordJumpShouldBeatCharJump;

    const transposed = try commandScore(alloc, "ouch", "uc", &emptyAliases);
    if (!(transposed > 0.0)) return error.TranspositionShouldMatch;

    const kw: [1][]const u8 = ["preferences"];
    const aliasScore = try commandScore(alloc, "Settings", "pref", &kw);
    if (!(aliasScore > 0.0)) return error.AliasShouldMatch;

    const noMatch = try commandScore(alloc, "Settings", "zzz", &emptyAliases);
    if (noMatch != 0.0) return error.ExpectedZeroScore;

    // 2. Command menu registration, filtering, sorting & group ranking
    let cmd = try Command.init(alloc, CommandOptions{
        label: "Global Command Menu",
        loop: true,
        vimBindings: true,
    });
    defer cmd.deinit();

    try cmd.registerGroup(GroupOptions{ id: "g-nav", heading: "Navigation" });
    try cmd.registerGroup(GroupOptions{ id: "g-act", heading: "Actions" });

    const kwBilling: [2][]const u8 = ["invoice", "payment"];
    try cmd.registerItem(ItemOptions{ id: "i-cal", value: "Calendar", groupId: "g-nav" });
    try cmd.registerItem(ItemOptions{ id: "i-set", value: "Settings", groupId: "g-nav" });
    try cmd.registerItem(ItemOptions{ id: "i-bil", value: "Billing", groupId: "g-act", keywords: &kwBilling });
    try cmd.registerItem(ItemOptions{ id: "i-dis", value: "Disabled Item", groupId: "g-act", disabled: true });

    // Initial selection is first valid item ("calendar")
    if (!std.mem.eql(u8, cmd.store.value, "calendar")) return error.BadInitialSelection;
    if (cmd.isEmptyRendered()) return error.ShouldNotBeEmpty;
    if (!cmd.isSeparatorRendered(false)) return error.SeparatorVisibleWhenEmptySearch;

    // Keyboard navigation: ArrowDown, Ctrl+j (vim), wrap-around loop, Alt+ArrowDown (group jump)
    let evDown = KeyEvent.simple("ArrowDown");
    try cmd.handleKeyDown(&evDown);
    if (!evDown.defaultPrevented) return error.ExpectedPreventDefault;
    if (!std.mem.eql(u8, cmd.store.value, "settings")) return error.ExpectedSettings;

    let evVimDown = KeyEvent{ key: "j", ctrlKey: true };
    try cmd.handleKeyDown(&evVimDown);
    if (!std.mem.eql(u8, cmd.store.value, "billing")) return error.ExpectedBilling;

    // Loop wraps past disabled item back to calendar
    let evLoop = KeyEvent.simple("ArrowDown");
    try cmd.handleKeyDown(&evLoop);
    if (!std.mem.eql(u8, cmd.store.value, "calendar")) return error.ExpectedLoopToCalendar;

    // IME composing event is ignored
    let evIme = KeyEvent{ key: "ArrowDown", isComposing: true };
    try cmd.handleKeyDown(&evIme);
    if (evIme.defaultPrevented) return error.ImeShouldBeIgnored;
    if (!std.mem.eql(u8, cmd.store.value, "calendar")) return error.ImeShouldNotMove;

    // Alt+ArrowDown jumps to next group (Actions -> billing)
    let evAltDown = KeyEvent{ key: "ArrowDown", altKey: true };
    try cmd.handleKeyDown(&evAltDown);
    if (!std.mem.eql(u8, cmd.store.value, "billing")) return error.ExpectedGroupJump;

    // Enter triggers select
    let evEnter = KeyEvent.simple("Enter");
    try cmd.handleKeyDown(&evEnter);
    if (cmd.selectEventCount != 1) return error.ExpectedSelectEvent;
    if (!std.mem.eql(u8, cmd.lastSelectedEventValue.?, "billing")) return error.BadSelectedEventVal;

    // 3. Search filtering by keyword ("invoice" matches Billing)
    try cmd.setSearch("invoice");
    if (cmd.store.filtered.count != 1) return error.ExpectedOneMatch;
    if (!cmd.isItemRendered("i-bil")) return error.ExpectedBillingRendered;
    if (cmd.isItemRendered("i-cal")) return error.ExpectedCalendarHidden;
    if (!cmd.isGroupRendered("g-act") || cmd.isGroupRendered("g-nav")) return error.BadGroupVisibility;
    if (cmd.isSeparatorRendered(false)) return error.SeparatorHiddenDuringSearch;
    if (!cmd.isSeparatorRendered(true)) return error.AlwaysRenderSeparator;

    // No match -> Empty rendered
    try cmd.setSearch("xyznomatch");
    if (!cmd.isEmptyRendered()) return error.ExpectedEmpty;

    // Clear search -> restores all items
    try cmd.setSearch("");
    if (cmd.store.filtered.count != 4) return error.ExpectedAllRestored;

    // Snapshots & Dialog
    const inpSnap = cmd.renderInputSnapshot();
    if (!std.mem.eql(u8, inpSnap.role, "combobox")) return error.BadInputRole;
    cmd.dialog.toggle();
    if (!cmd.dialog.open) return error.ExpectedDialogOpen;
}
