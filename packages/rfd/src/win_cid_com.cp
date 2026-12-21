// Windows COM GUIDs, IShellItem/IShellItemArray, TaskDialogIndirect, and IFileDialogEvents
// Ported from crates.io/rfd@0.18.0/src/backend/win_cid/{file_dialog/com.rs,file_dialog/dialog_ffi.rs,message_dialog.rs}
const std = @import("std");
import { ManagedVec } from "cap:col";

import { RfdError, MessageLevel, MessageButtonsKind } from "./common.cp";
import { MessageDialogConfig } from "./message_dialog.cp";

pub struct ComGuid {
    pub data1: u32,
    pub data2: u16,
    pub data3: u16,
    pub data4: [8]u8,

    pub fn eql(other: ComGuid): bool {
        if (_.data1 != other.data1 or _.data2 != other.data2 or _.data3 != other.data3) return false;
        let i: usize = 0;
        while (i < 8) : (i += 1) {
            if (_.data4[i] != other.data4[i]) return false;
        }
        return true;
    }

    pub fn format(allocator: std.mem.Allocator): ![]u8 {
        return std.fmt.allocPrint(
            allocator,
            "{x:0>8}-{x:0>4}-{x:0>4}-{x:0>2}{x:0>2}-{x:0>2}{x:0>2}{x:0>2}{x:0>2}{x:0>2}{x:0>2}",
            .{
                _.data1,
                _.data2,
                _.data3,
                _.data4[0],
                _.data4[1],
                _.data4[2],
                _.data4[3],
                _.data4[4],
                _.data4[5],
                _.data4[6],
                _.data4[7],
            },
        );
    }
}

pub const CLSID_FILE_OPEN_DIALOG = ComGuid {
    data1: 0xDC1C5A9C,
    data2: 0xE88A,
    data3: 0x4DDE,
    data4: .{ 0xA5, 0xA1, 0x60, 0xF8, 0x2A, 0x20, 0xAE, 0xF7 },
};

pub const CLSID_FILE_SAVE_DIALOG = ComGuid {
    data1: 0xC0B4E2F3,
    data2: 0xBA21,
    data3: 0x4773,
    data4: .{ 0x8D, 0xBA, 0x33, 0x5E, 0xC9, 0x46, 0xEB, 0x8B },
};

pub const IID_IFILE_OPEN_DIALOG = ComGuid {
    data1: 0xD57C7288,
    data2: 0xD4AD,
    data3: 0x4768,
    data4: .{ 0xBE, 0x02, 0x9D, 0x96, 0x95, 0x32, 0xD9, 0x60 },
};

pub const IID_IFILE_SAVE_DIALOG = ComGuid {
    data1: 0x84BCCD23,
    data2: 0x5FDE,
    data3: 0x4CDB,
    data4: .{ 0xAE, 0xA4, 0xAF, 0x64, 0xB8, 0x3D, 0x78, 0xAB },
};

pub const IID_ISHELL_ITEM = ComGuid {
    data1: 0x43826D1E,
    data2: 0xE718,
    data3: 0x42EE,
    data4: .{ 0xBC, 0x55, 0xA1, 0xE2, 0x61, 0xC3, 0x7B, 0xFE },
};

pub enum SigdnFormat: u32 {
    NormalDisplay = 0x00000000,
    ParentRelativeParsing = 0x80018001,
    DesktopAbsoluteParsing = 0x80028000,
    ParentRelativeEditing = 0x80031001,
    DesktopAbsoluteEditing = 0x8004C000,
    FileSysPath = 0x80058000,
    Url = 0x80068000,
}

/// Safe wrapper around Windows `IShellItem`.
pub struct Win32ShellItem {
    pub fs_path: []u8,
    pub display_name: []u8,
    pub ref_count: u32,

    pub static fn fromParsingName(allocator: std.mem.Allocator, path: []const u8): !Win32ShellItem {
        if (path.len == 0) return RfdError.InvalidPath;
        const p = try unsafe { allocator.dupe(u8, path) };
        errdefer { unsafe { allocator.free(p); } }
        let start: usize = 0;
        let i: usize = path.len;
        while (i > 0) {
            i -= 1;
            if (path[i] == '\\' or path[i] == '/') {
                start = i + 1;
                break;
            }
        }
        const name = try unsafe { allocator.dupe(u8, path[start..]) };
        return Win32ShellItem {
            fs_path: p,
            display_name: name,
            ref_count: 1,
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        unsafe { allocator.free(_.fs_path); }
        unsafe { allocator.free(_.display_name); }
    }

    pub fn addRef(*_): u32 {
        _.ref_count += 1;
        return _.ref_count;
    }

    pub fn release(*_): u32 {
        if (_.ref_count > 0) _.ref_count -= 1;
        return _.ref_count;
    }

    pub fn getDisplayName(fmt: SigdnFormat): []const u8 {
        return switch (fmt) {
            .NormalDisplay, .ParentRelativeEditing => _.display_name,
            else => _.fs_path,
        };
    }
}

/// Safe wrapper around Windows `IShellItemArray`.
pub struct Win32ShellItemArray {
    pub items: std.ArrayList(Win32ShellItem),

    pub static fn init(): Win32ShellItemArray {
        return Win32ShellItemArray { items: .empty };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        for (*it of _.items.items) it.deinit(allocator);
        _.items.deinit(allocator);
    }

    pub fn pushPath(*_, allocator: std.mem.Allocator, path: []const u8): !void {
        try _.items.append(allocator, try Win32ShellItem.fromParsingName(allocator, path));
    }

    pub fn getCount(): usize {
        return _.items.items.len;
    }

    pub fn getItemAt(*_, index: usize): (*const Win32ShellItem)? {
        if (index >= _.items.items.len) return null;
        return &_.items.items[index];
    }
}

// Win32 TaskDialogIndirect flags & common button bitmasks
pub const TDF_ENABLE_HYPERLINKS: u32 = 0x0001;
pub const TDF_ALLOW_DIALOG_CANCELLATION: u32 = 0x0008;
pub const TDF_POSITION_RELATIVE_TO_WINDOW: u32 = 0x1000;
pub const TDF_SIZE_TO_CONTENT: u32 = 0x01000000;

pub const TDCBF_OK_BUTTON: u32 = 0x0001;
pub const TDCBF_YES_BUTTON: u32 = 0x0002;
pub const TDCBF_NO_BUTTON: u32 = 0x0004;
pub const TDCBF_CANCEL_BUTTON: u32 = 0x0008;

pub struct TaskDialogButton {
    pub button_id: i32,
    pub label: []u8,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        unsafe { allocator.free(_.label); }
    }
}

/// Configured Windows `TASKDIALOGCONFIG` for rich message dialogs with custom button labels.
pub struct Win32TaskDialogConfig {
    pub hwnd_parent: usize,
    pub flags: u32,
    pub common_buttons: u32,
    pub window_title: []u8,
    pub main_instruction: []u8,
    pub content: []u8,
    pub main_icon_id: i32,
    pub custom_buttons: std.ArrayList(TaskDialogButton),

    pub static fn fromMessageConfig(allocator: std.mem.Allocator, cfg: MessageDialogConfig): !Win32TaskDialogConfig {
        let flags: u32 = TDF_ALLOW_DIALOG_CANCELLATION | TDF_SIZE_TO_CONTENT;
        if (cfg.parent.isPresent()) {
            flags |= TDF_POSITION_RELATIVE_TO_WINDOW;
        }
        const icon_id: i32 = switch (cfg.level) {
            .Info => -3,
            .Warning => -1,
            .Error => -2,
        };
        let common: u32 = 0;
        let custom = ManagedVec<TaskDialogButton>.init(allocator);
        errdefer {
            for (*b of custom.items) b.deinit(allocator);
            custom.deinit();
        }
        switch (cfg.buttons.kind) {
            .Ok => common = TDCBF_OK_BUTTON,
            .OkCancel => common = TDCBF_OK_BUTTON | TDCBF_CANCEL_BUTTON,
            .YesNo => common = TDCBF_YES_BUTTON | TDCBF_NO_BUTTON,
            .YesNoCancel => common = TDCBF_YES_BUTTON | TDCBF_NO_BUTTON | TDCBF_CANCEL_BUTTON,
            .OkCustom => {
                try custom.push(TaskDialogButton { button_id: 100, label: try unsafe { allocator.dupe(u8, cfg.buttons.primaryLabel()) } });
            },
            .OkCancelCustom => {
                try custom.push(TaskDialogButton { button_id: 100, label: try unsafe { allocator.dupe(u8, cfg.buttons.primaryLabel()) } });
                try custom.push(TaskDialogButton { button_id: 101, label: try unsafe { allocator.dupe(u8, cfg.buttons.cancelLabel() orelse "Cancel") } });
            },
            .YesNoCancelCustom => {
                try custom.push(TaskDialogButton { button_id: 100, label: try unsafe { allocator.dupe(u8, cfg.buttons.primaryLabel()) } });
                try custom.push(TaskDialogButton { button_id: 101, label: try unsafe { allocator.dupe(u8, cfg.buttons.secondaryLabel() orelse "No") } });
                try custom.push(TaskDialogButton { button_id: 102, label: try unsafe { allocator.dupe(u8, cfg.buttons.cancelLabel() orelse "Cancel") } });
            },
        }
        const title = try unsafe { allocator.dupe(u8, cfg.title) };
        errdefer { unsafe { allocator.free(title); } }
        const content = try unsafe { allocator.dupe(u8, cfg.description) };
        errdefer { unsafe { allocator.free(content); } }
        const instr = try unsafe { allocator.dupe(u8, "") };
        return Win32TaskDialogConfig {
            hwnd_parent: cfg.parent.handle,
            flags: flags,
            common_buttons: common,
            window_title: title,
            main_instruction: instr,
            content: content,
            main_icon_id: icon_id,
            custom_buttons: custom,
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        unsafe { allocator.free(_.window_title); }
        unsafe { allocator.free(_.main_instruction); }
        unsafe { allocator.free(_.content); }
        for (*b of _.custom_buttons.items) b.deinit(allocator);
        _.custom_buttons.deinit(allocator);
    }

    pub fn totalButtonCount(): usize {
        if (_.custom_buttons.items.len > 0) return _.custom_buttons.items.len;
        let c: usize = 0;
        if ((_.common_buttons & TDCBF_OK_BUTTON) != 0) c += 1;
        if ((_.common_buttons & TDCBF_YES_BUTTON) != 0) c += 1;
        if ((_.common_buttons & TDCBF_NO_BUTTON) != 0) c += 1;
        if ((_.common_buttons & TDCBF_CANCEL_BUTTON) != 0) c += 1;
        return c;
    }
}

/// RAII COM apartment initialization guard (`CoInitializeEx` / `CoUninitialize`).
pub struct ComApartmentGuard {
    pub initialized: bool,
    pub changed_mode: bool,

    pub static fn enterSta(already_mta: bool): ComApartmentGuard {
        if (already_mta) {
            return ComApartmentGuard { initialized: false, changed_mode: true };
        }
        return ComApartmentGuard { initialized: true, changed_mode: false };
    }

    pub fn leave(*_) {
        _.initialized = false;
    }
}
