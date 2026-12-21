// Windows Common Item Dialog (IFileOpenDialog, IFileSaveDialog, COMDLG_FILTERSPEC, TaskDialog/MessageBoxW)
// Ported from crates.io/rfd@0.18.0/src/backend/win_cid/
const std = @import("std");
import { ManagedVec } from "cap:col";

import {
    RfdError,
    FileFilter,
    DialogOperation,
    MessageLevel,
    MessageButtonsKind,
    MessageDialogResult,
} from "./common.cp";
import { FileDialogConfig } from "./file_dialog.cp";
import { MessageDialogConfig } from "./message_dialog.cp";

// Win32 FILEOPENDIALOGOPTIONS (FOS_*) flags
pub const FOS_OVERWRITEPROMPT: u32 = 0x00000002;
pub const FOS_STRICTFILETYPES: u32 = 0x00000004;
pub const FOS_NOCHANGEDIR: u32 = 0x00000008;
pub const FOS_PICKFOLDERS: u32 = 0x00000020;
pub const FOS_FORCEFILESYSTEM: u32 = 0x00000040;
pub const FOS_ALLNONSTORAGEITEMS: u32 = 0x00000080;
pub const FOS_NOVALIDATE: u32 = 0x00000100;
pub const FOS_ALLOWMULTISELECT: u32 = 0x00000200;
pub const FOS_PATHMUSTEXIST: u32 = 0x00000800;
pub const FOS_FILEMUSTEXIST: u32 = 0x00001000;
pub const FOS_CREATEPROMPT: u32 = 0x00002000;
pub const FOS_SHAREAWARE: u32 = 0x00004000;
pub const FOS_NOREADONLYRETURN: u32 = 0x00008000;
pub const FOS_NOTESTFILECREATE: u32 = 0x00010000;
pub const FOS_HIDEMRUPLACES: u32 = 0x00020000;
pub const FOS_HIDEPINNEDPLACES: u32 = 0x00040000;
pub const FOS_NODEREFERENCELINKS: u32 = 0x00100000;
pub const FOS_OKBUTTONNEEDSINTERACTION: u32 = 0x00200000;
pub const FOS_DONTADDTORECENT: u32 = 0x02000000;
pub const FOS_FORCESHOWHIDDEN: u32 = 0x10000000;
pub const FOS_DEFAULTNOMINIMODE: u32 = 0x20000000;
pub const FOS_FORCEPREVIEWPANEON: u32 = 0x40000000;
pub const FOS_SUPPORTSTREAMABLEITEMS: u32 = 0x80000000;

// Win32 MessageBoxW flags & return IDs
pub const MB_OK: u32 = 0x00000000;
pub const MB_OKCANCEL: u32 = 0x00000001;
pub const MB_YESNOCANCEL: u32 = 0x00000003;
pub const MB_YESNO: u32 = 0x00000004;
pub const MB_ICONERROR: u32 = 0x00000010;
pub const MB_ICONWARNING: u32 = 0x00000030;
pub const MB_ICONINFORMATION: u32 = 0x00000040;

pub const IDOK: i32 = 1;
pub const IDCANCEL: i32 = 2;
pub const IDYES: i32 = 6;
pub const IDNO: i32 = 7;

// COM Apartment initialization modes
pub const COINIT_APARTMENTTHREADED: u32 = 0x2;
pub const COINIT_DISABLE_OLE1DDE: u32 = 0x4;

/// Windows COMDLG_FILTERSPEC pair (`pszName`, `pszSpec` e.g. `*.png;*.jpg`).
pub struct ComDlgFilterSpec {
    pub name: []u8,
    pub spec: []u8,

    pub static fn fromFileFilter(allocator: std.mem.Allocator, f: FileFilter): !ComDlgFilterSpec {
        const nm = try unsafe { allocator.dupe(u8, f.name) };
        errdefer { unsafe { allocator.free(nm); } }
        const sp = try f.formatGlobList(allocator, ";");
        return ComDlgFilterSpec { name: nm, spec: sp };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        unsafe { allocator.free(_.name); }
        unsafe { allocator.free(_.spec); }
    }
}

/// Configured Windows Common Item Dialog (`IFileOpenDialog` / `IFileSaveDialog`).
pub struct Win32FileDialogSpec {
    pub is_save: bool,
    pub options_flags: u32,
    pub parent_hwnd: usize,
    pub title: ([]u8)?,
    pub file_name: ([]u8)?,
    pub default_folder: ([]u8)?,
    pub default_extension: ([]u8)?,
    pub filter_specs: std.ArrayList(ComDlgFilterSpec),

    pub static fn build(allocator: std.mem.Allocator, op: DialogOperation, cfg: FileDialogConfig): !Win32FileDialogSpec {
        let flags: u32 = FOS_FORCEFILESYSTEM | FOS_NOCHANGEDIR;
        if (op == DialogOperation.SaveFile) {
            flags |= FOS_OVERWRITEPROMPT;
        } else {
            flags |= FOS_PATHMUSTEXIST | FOS_FILEMUSTEXIST;
        }
        if (op == DialogOperation.PickFolder or op == DialogOperation.PickFolders) {
            flags |= FOS_PICKFOLDERS;
        }
        if (op == DialogOperation.PickFiles or op == DialogOperation.PickFolders) {
            flags |= FOS_ALLOWMULTISELECT;
        }
        if (cfg.show_hidden_files orelse false) {
            flags |= FOS_FORCESHOWHIDDEN;
        }

        let title: ([]u8)? = null;
        if (t := cfg.title) title = try unsafe { allocator.dupe(u8, t) };
        errdefer if (s := title) unsafe { allocator.free(s); }

        let fname: ([]u8)? = null;
        if (n := cfg.file_name) fname = try unsafe { allocator.dupe(u8, n) };
        errdefer if (s := fname) unsafe { allocator.free(s); }

        let folder: ([]u8)? = null;
        if (d := cfg.starting_directory) {
            folder = try normalizeWin32Path(allocator, d);
        }
        errdefer if (s := folder) unsafe { allocator.free(s); }

        let def_ext: ([]u8)? = null;
        if (cfg.filters.items.len > 0 and cfg.filters.items[0].extensions.items.len > 0) {
            const first_ext = cfg.filters.items[0].extensions.items[0];
            if (!std.mem.eql(u8, first_ext, "*")) {
                def_ext = try unsafe { allocator.dupe(u8, first_ext) };
            }
        }
        errdefer if (s := def_ext) unsafe { allocator.free(s); }

        let specs = ManagedVec<ComDlgFilterSpec>.init(allocator);
        errdefer {
            for (*sp of specs.items) sp.deinit(allocator);
            specs.deinit();
        }
        for (f of cfg.filters.items) {
            try specs.push(try ComDlgFilterSpec.fromFileFilter(allocator, f));
        }

        return Win32FileDialogSpec {
            is_save: op == DialogOperation.SaveFile,
            options_flags: flags,
            parent_hwnd: cfg.parent.handle,
            title: title,
            file_name: fname,
            default_folder: folder,
            default_extension: def_ext,
            filter_specs: specs,
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        if (s := _.title) unsafe { allocator.free(s); }
        if (s := _.file_name) unsafe { allocator.free(s); }
        if (s := _.default_folder) unsafe { allocator.free(s); }
        if (s := _.default_extension) unsafe { allocator.free(s); }
        for (*sp of _.filter_specs.items) sp.deinit(allocator);
        _.filter_specs.deinit(allocator);
    }

    pub fn hasOption(flag: u32): bool {
        return (_.options_flags & flag) != 0;
    }
}

/// Convert forward slashes to Windows backslashes for `SHCreateItemFromParsingName`.
pub fn normalizeWin32Path(allocator: std.mem.Allocator, path: []const u8): ![]u8 {
    let out = try unsafe { allocator.dupe(u8, path) };
    let i: usize = 0;
    while (i < out.len) : (i += 1) {
        if (out[i] == '/') out[i] = '\\';
    }
    return out;
}

/// Compute Win32 MessageBoxW flags (`MB_*`) from MessageDialogConfig.
pub fn buildWin32MessageBoxFlags(cfg: MessageDialogConfig): u32 {
    const icon_flag: u32 = switch (cfg.level) {
        .Info => MB_ICONINFORMATION,
        .Warning => MB_ICONWARNING,
        .Error => MB_ICONERROR,
    };
    const btn_flag: u32 = switch (cfg.buttons.kind) {
        .Ok, .OkCustom => MB_OK,
        .OkCancel, .OkCancelCustom => MB_OKCANCEL,
        .YesNo => MB_YESNO,
        .YesNoCancel, .YesNoCancelCustom => MB_YESNOCANCEL,
    };
    return icon_flag | btn_flag;
}

pub fn mapWin32MessageBoxResult(allocator: std.mem.Allocator, ret: i32, cfg: MessageDialogConfig): !MessageDialogResult {
    if (ret == IDOK) {
        if (cfg.buttons.kind == MessageButtonsKind.OkCustom or cfg.buttons.kind == MessageButtonsKind.OkCancelCustom) {
            return MessageDialogResult.custom(allocator, cfg.buttons.primaryLabel());
        }
        return MessageDialogResult.ok();
    }
    if (ret == IDYES) {
        if (cfg.buttons.kind == MessageButtonsKind.YesNoCancelCustom) {
            return MessageDialogResult.custom(allocator, cfg.buttons.primaryLabel());
        }
        return MessageDialogResult.yes();
    }
    if (ret == IDNO) {
        if (cfg.buttons.kind == MessageButtonsKind.YesNoCancelCustom) {
            return MessageDialogResult.custom(allocator, cfg.buttons.secondaryLabel() orelse "No");
        }
        return MessageDialogResult.no();
    }
    return MessageDialogResult.cancel();
}
