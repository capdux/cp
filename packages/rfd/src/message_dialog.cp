// MessageDialog and AsyncMessageDialog builders (ported from crates.io/rfd@0.18.0/src/message_dialog.rs)
const std = @import("std");
import {
    RawWindowHandle,
    MessageLevel,
    MessageButtons,
    MessageButtonsKind,
    MessageDialogResult,
} from "./common.cp";

pub struct MessageDialogConfig {
    pub title: []u8,
    pub description: []u8,
    pub level: MessageLevel,
    pub buttons: MessageButtons,
    pub parent: RawWindowHandle,

    pub static fn init(allocator: std.mem.Allocator): !MessageDialogConfig {
        const t = try unsafe { allocator.dupe(u8, "") };
        errdefer { unsafe { allocator.free(t); } }
        const d = try unsafe { allocator.dupe(u8, "") };
        return MessageDialogConfig {
            title: t,
            description: d,
            level: MessageLevel.Info,
            buttons: MessageButtons.ok(),
            parent: RawWindowHandle.none(),
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        unsafe { allocator.free(_.title); }
        unsafe { allocator.free(_.description); }
        _.buttons.deinit(allocator);
    }

    pub fn clone(allocator: std.mem.Allocator): !MessageDialogConfig {
        const t = try unsafe { allocator.dupe(u8, _.title) };
        errdefer { unsafe { allocator.free(t); } }
        const d = try unsafe { allocator.dupe(u8, _.description) };
        errdefer { unsafe { allocator.free(d); } }
        const b = try _.buttons.clone(allocator);
        return MessageDialogConfig {
            title: t,
            description: d,
            level: _.level,
            buttons: b,
            parent: _.parent,
        };
    }

    pub fn setTitle(*_, allocator: std.mem.Allocator, text: []const u8): !void {
        const dup = try unsafe { allocator.dupe(u8, text) };
        unsafe { allocator.free(_.title); }
        _.title = dup;
    }

    pub fn setDescription(*_, allocator: std.mem.Allocator, text: []const u8): !void {
        const dup = try unsafe { allocator.dupe(u8, text) };
        unsafe { allocator.free(_.description); }
        _.description = dup;
    }

    pub fn setLevel(*_, level: MessageLevel) {
        _.level = level;
    }

    pub fn setButtons(*_, allocator: std.mem.Allocator, buttons: MessageButtons) {
        _.buttons.deinit(allocator);
        _.buttons = buttons;
    }

    pub fn setParent(*_, parent: RawWindowHandle) {
        _.parent = parent;
    }

    /// Map a 0-based button index clicked by the user to a MessageDialogResult.
    pub fn resolveButtonIndex(allocator: std.mem.Allocator, index: u32): !MessageDialogResult {
        return switch (_.buttons.kind) {
            .Ok => MessageDialogResult.ok(),
            .OkCancel => if (index == 0) MessageDialogResult.ok() else MessageDialogResult.cancel(),
            .YesNo => if (index == 0) MessageDialogResult.yes() else MessageDialogResult.no(),
            .YesNoCancel => if (index == 0) MessageDialogResult.yes() else if (index == 1) MessageDialogResult.no() else MessageDialogResult.cancel(),
            .OkCustom => MessageDialogResult.custom(allocator, _.buttons.primaryLabel()),
            .OkCancelCustom => if (index == 0)
                MessageDialogResult.custom(allocator, _.buttons.primaryLabel())
            else
                MessageDialogResult.custom(allocator, _.buttons.cancelLabel() orelse "Cancel"),
            .YesNoCancelCustom => if (index == 0)
                MessageDialogResult.custom(allocator, _.buttons.primaryLabel())
            else if (index == 1)
                MessageDialogResult.custom(allocator, _.buttons.secondaryLabel() orelse "No")
            else
                MessageDialogResult.custom(allocator, _.buttons.cancelLabel() orelse "Cancel"),
        };
    }
}

pub struct MessageDialog {
    pub config: MessageDialogConfig,

    pub static fn init(allocator: std.mem.Allocator): !MessageDialog {
        return MessageDialog { config: try MessageDialogConfig.init(allocator) };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.config.deinit(allocator);
    }

    pub fn setTitle(*_, allocator: std.mem.Allocator, text: []const u8): !void {
        try _.config.setTitle(allocator, text);
    }

    pub fn setDescription(*_, allocator: std.mem.Allocator, text: []const u8): !void {
        try _.config.setDescription(allocator, text);
    }

    pub fn setLevel(*_, level: MessageLevel) {
        _.config.setLevel(level);
    }

    pub fn setButtons(*_, allocator: std.mem.Allocator, buttons: MessageButtons) {
        _.config.setButtons(allocator, buttons);
    }

    pub fn setParent(*_, parent: RawWindowHandle) {
        _.config.setParent(parent);
    }
}

pub struct AsyncMessageDialog {
    pub config: MessageDialogConfig,

    pub static fn init(allocator: std.mem.Allocator): !AsyncMessageDialog {
        return AsyncMessageDialog { config: try MessageDialogConfig.init(allocator) };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.config.deinit(allocator);
    }

    pub fn setTitle(*_, allocator: std.mem.Allocator, text: []const u8): !void {
        try _.config.setTitle(allocator, text);
    }

    pub fn setDescription(*_, allocator: std.mem.Allocator, text: []const u8): !void {
        try _.config.setDescription(allocator, text);
    }

    pub fn setLevel(*_, level: MessageLevel) {
        _.config.setLevel(level);
    }

    pub fn setButtons(*_, allocator: std.mem.Allocator, buttons: MessageButtons) {
        _.config.setButtons(allocator, buttons);
    }

    pub fn setParent(*_, parent: RawWindowHandle) {
        _.config.setParent(parent);
    }
}
