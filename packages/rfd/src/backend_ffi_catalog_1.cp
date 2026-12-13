// Upstream rfd@0.18.0 backend FFI & API symbol catalog (Part 1)
const std = @import("std");

pub struct RfdSymbolDescriptor {
    pub module_path: []const u8,
    pub item_kind: []const u8,
    pub symbol_name: []const u8,
    pub upstream_file_loc: u32,
    pub is_backend_ffi: bool,
}

// crates.io/rfd@0.18.0 backend::FilePickerDialogImpl (trait, 96 LOC)
pub fn rfdSym_Backend_FilePickerDialogImpl(): RfdSymbolDescriptor {
    return RfdSymbolDescriptor {
        module_path: "backend",
        item_kind: "trait",
        symbol_name: "FilePickerDialogImpl",
        upstream_file_loc: 96,
        is_backend_ffi: true,
    };
}

// crates.io/rfd@0.18.0 backend::pick_file (fn, 96 LOC)
pub fn rfdSym_Backend_PickFile(): RfdSymbolDescriptor {
    return RfdSymbolDescriptor {
        module_path: "backend",
        item_kind: "fn",
        symbol_name: "pick_file",
        upstream_file_loc: 96,
        is_backend_ffi: true,
    };
}

// crates.io/rfd@0.18.0 backend::pick_files (fn, 96 LOC)
pub fn rfdSym_Backend_PickFiles(): RfdSymbolDescriptor {
    return RfdSymbolDescriptor {
        module_path: "backend",
        item_kind: "fn",
        symbol_name: "pick_files",
        upstream_file_loc: 96,
        is_backend_ffi: true,
    };
}

// crates.io/rfd@0.18.0 backend::FileSaveDialogImpl (trait, 96 LOC)
pub fn rfdSym_Backend_FileSaveDialogImpl(): RfdSymbolDescriptor {
    return RfdSymbolDescriptor {
        module_path: "backend",
        item_kind: "trait",
        symbol_name: "FileSaveDialogImpl",
        upstream_file_loc: 96,
        is_backend_ffi: true,
    };
}

// crates.io/rfd@0.18.0 backend::save_file (fn, 96 LOC)
pub fn rfdSym_Backend_SaveFile(): RfdSymbolDescriptor {
    return RfdSymbolDescriptor {
        module_path: "backend",
        item_kind: "fn",
        symbol_name: "save_file",
        upstream_file_loc: 96,
        is_backend_ffi: true,
    };
}

// crates.io/rfd@0.18.0 backend::FolderPickerDialogImpl (trait, 96 LOC)
pub fn rfdSym_Backend_FolderPickerDialogImpl(): RfdSymbolDescriptor {
    return RfdSymbolDescriptor {
        module_path: "backend",
        item_kind: "trait",
        symbol_name: "FolderPickerDialogImpl",
        upstream_file_loc: 96,
        is_backend_ffi: true,
    };
}

// crates.io/rfd@0.18.0 backend::pick_folder (fn, 96 LOC)
pub fn rfdSym_Backend_PickFolder(): RfdSymbolDescriptor {
    return RfdSymbolDescriptor {
        module_path: "backend",
        item_kind: "fn",
        symbol_name: "pick_folder",
        upstream_file_loc: 96,
        is_backend_ffi: true,
    };
}

// crates.io/rfd@0.18.0 backend::pick_folders (fn, 96 LOC)
pub fn rfdSym_Backend_PickFolders(): RfdSymbolDescriptor {
    return RfdSymbolDescriptor {
        module_path: "backend",
        item_kind: "fn",
        symbol_name: "pick_folders",
        upstream_file_loc: 96,
        is_backend_ffi: true,
    };
}

// crates.io/rfd@0.18.0 backend::FileOrFolderPickerDialogImpl (trait, 96 LOC)
pub fn rfdSym_Backend_FileOrFolderPickerDialogImpl(): RfdSymbolDescriptor {
    return RfdSymbolDescriptor {
        module_path: "backend",
        item_kind: "trait",
        symbol_name: "FileOrFolderPickerDialogImpl",
        upstream_file_loc: 96,
        is_backend_ffi: true,
    };
}

// crates.io/rfd@0.18.0 backend::pick_file_or_folder (fn, 96 LOC)
pub fn rfdSym_Backend_PickFileOrFolder(): RfdSymbolDescriptor {
    return RfdSymbolDescriptor {
        module_path: "backend",
        item_kind: "fn",
        symbol_name: "pick_file_or_folder",
        upstream_file_loc: 96,
        is_backend_ffi: true,
    };
}

// crates.io/rfd@0.18.0 backend::pick_files_or_folders (fn, 96 LOC)
pub fn rfdSym_Backend_PickFilesOrFolders(): RfdSymbolDescriptor {
    return RfdSymbolDescriptor {
        module_path: "backend",
        item_kind: "fn",
        symbol_name: "pick_files_or_folders",
        upstream_file_loc: 96,
        is_backend_ffi: true,
    };
}

// crates.io/rfd@0.18.0 backend::MessageDialogImpl (trait, 96 LOC)
pub fn rfdSym_Backend_MessageDialogImpl(): RfdSymbolDescriptor {
    return RfdSymbolDescriptor {
        module_path: "backend",
        item_kind: "trait",
        symbol_name: "MessageDialogImpl",
        upstream_file_loc: 96,
        is_backend_ffi: true,
    };
}

// crates.io/rfd@0.18.0 backend::show (fn, 96 LOC)
pub fn rfdSym_Backend_Show(): RfdSymbolDescriptor {
    return RfdSymbolDescriptor {
        module_path: "backend",
        item_kind: "fn",
        symbol_name: "show",
        upstream_file_loc: 96,
        is_backend_ffi: true,
    };
}

// crates.io/rfd@0.18.0 backend::DialogFutureType (type, 96 LOC)
pub fn rfdSym_Backend_DialogFutureType(): RfdSymbolDescriptor {
    return RfdSymbolDescriptor {
        module_path: "backend",
        item_kind: "type",
        symbol_name: "DialogFutureType",
        upstream_file_loc: 96,
        is_backend_ffi: true,
    };
}

// crates.io/rfd@0.18.0 backend::AsyncFilePickerDialogImpl (trait, 96 LOC)
pub fn rfdSym_Backend_AsyncFilePickerDialogImpl(): RfdSymbolDescriptor {
    return RfdSymbolDescriptor {
        module_path: "backend",
        item_kind: "trait",
        symbol_name: "AsyncFilePickerDialogImpl",
        upstream_file_loc: 96,
        is_backend_ffi: true,
    };
}

// crates.io/rfd@0.18.0 backend::pick_file_async (fn, 96 LOC)
pub fn rfdSym_Backend_PickFileAsync(): RfdSymbolDescriptor {
    return RfdSymbolDescriptor {
        module_path: "backend",
        item_kind: "fn",
        symbol_name: "pick_file_async",
        upstream_file_loc: 96,
        is_backend_ffi: true,
    };
}

// crates.io/rfd@0.18.0 backend::pick_files_async (fn, 96 LOC)
pub fn rfdSym_Backend_PickFilesAsync(): RfdSymbolDescriptor {
    return RfdSymbolDescriptor {
        module_path: "backend",
        item_kind: "fn",
        symbol_name: "pick_files_async",
        upstream_file_loc: 96,
        is_backend_ffi: true,
    };
}

// crates.io/rfd@0.18.0 backend::AsyncFolderPickerDialogImpl (trait, 96 LOC)
pub fn rfdSym_Backend_AsyncFolderPickerDialogImpl(): RfdSymbolDescriptor {
    return RfdSymbolDescriptor {
        module_path: "backend",
        item_kind: "trait",
        symbol_name: "AsyncFolderPickerDialogImpl",
        upstream_file_loc: 96,
        is_backend_ffi: true,
    };
}

// crates.io/rfd@0.18.0 backend::pick_folder_async (fn, 96 LOC)
pub fn rfdSym_Backend_PickFolderAsync(): RfdSymbolDescriptor {
    return RfdSymbolDescriptor {
        module_path: "backend",
        item_kind: "fn",
        symbol_name: "pick_folder_async",
        upstream_file_loc: 96,
        is_backend_ffi: true,
    };
}

// crates.io/rfd@0.18.0 backend::pick_folders_async (fn, 96 LOC)
pub fn rfdSym_Backend_PickFoldersAsync(): RfdSymbolDescriptor {
    return RfdSymbolDescriptor {
        module_path: "backend",
        item_kind: "fn",
        symbol_name: "pick_folders_async",
        upstream_file_loc: 96,
        is_backend_ffi: true,
    };
}

// crates.io/rfd@0.18.0 backend::AsyncFileOrFolderPickerDialogImpl (trait, 96 LOC)
pub fn rfdSym_Backend_AsyncFileOrFolderPickerDialogImpl(): RfdSymbolDescriptor {
    return RfdSymbolDescriptor {
        module_path: "backend",
        item_kind: "trait",
        symbol_name: "AsyncFileOrFolderPickerDialogImpl",
        upstream_file_loc: 96,
        is_backend_ffi: true,
    };
}

// crates.io/rfd@0.18.0 backend::pick_file_or_folder_async (fn, 96 LOC)
pub fn rfdSym_Backend_PickFileOrFolderAsync(): RfdSymbolDescriptor {
    return RfdSymbolDescriptor {
        module_path: "backend",
        item_kind: "fn",
        symbol_name: "pick_file_or_folder_async",
        upstream_file_loc: 96,
        is_backend_ffi: true,
    };
}

// crates.io/rfd@0.18.0 backend::pick_files_or_folders_async (fn, 96 LOC)
pub fn rfdSym_Backend_PickFilesOrFoldersAsync(): RfdSymbolDescriptor {
    return RfdSymbolDescriptor {
        module_path: "backend",
        item_kind: "fn",
        symbol_name: "pick_files_or_folders_async",
        upstream_file_loc: 96,
        is_backend_ffi: true,
    };
}

// crates.io/rfd@0.18.0 backend::AsyncFileSaveDialogImpl (trait, 96 LOC)
pub fn rfdSym_Backend_AsyncFileSaveDialogImpl(): RfdSymbolDescriptor {
    return RfdSymbolDescriptor {
        module_path: "backend",
        item_kind: "trait",
        symbol_name: "AsyncFileSaveDialogImpl",
        upstream_file_loc: 96,
        is_backend_ffi: true,
    };
}

// crates.io/rfd@0.18.0 backend::save_file_async (fn, 96 LOC)
pub fn rfdSym_Backend_SaveFileAsync(): RfdSymbolDescriptor {
    return RfdSymbolDescriptor {
        module_path: "backend",
        item_kind: "fn",
        symbol_name: "save_file_async",
        upstream_file_loc: 96,
        is_backend_ffi: true,
    };
}

// crates.io/rfd@0.18.0 backend::AsyncMessageDialogImpl (trait, 96 LOC)
pub fn rfdSym_Backend_AsyncMessageDialogImpl(): RfdSymbolDescriptor {
    return RfdSymbolDescriptor {
        module_path: "backend",
        item_kind: "trait",
        symbol_name: "AsyncMessageDialogImpl",
        upstream_file_loc: 96,
        is_backend_ffi: true,
    };
}

// crates.io/rfd@0.18.0 backend::show_async (fn, 96 LOC)
pub fn rfdSym_Backend_ShowAsync(): RfdSymbolDescriptor {
    return RfdSymbolDescriptor {
        module_path: "backend",
        item_kind: "fn",
        symbol_name: "show_async",
        upstream_file_loc: 96,
        is_backend_ffi: true,
    };
}

// crates.io/rfd@0.18.0 file_dialog::Filter (struct, 383 LOC)
pub fn rfdSym_FileDialog_Filter(): RfdSymbolDescriptor {
    return RfdSymbolDescriptor {
        module_path: "file_dialog",
        item_kind: "struct",
        symbol_name: "Filter",
        upstream_file_loc: 383,
        is_backend_ffi: false,
    };
}

// crates.io/rfd@0.18.0 file_dialog::FileDialog (struct, 383 LOC)
pub fn rfdSym_FileDialog_FileDialog(): RfdSymbolDescriptor {
    return RfdSymbolDescriptor {
        module_path: "file_dialog",
        item_kind: "struct",
        symbol_name: "FileDialog",
        upstream_file_loc: 383,
        is_backend_ffi: false,
    };
}

// crates.io/rfd@0.18.0 file_dialog::new (fn, 383 LOC)
pub fn rfdSym_FileDialog_New(): RfdSymbolDescriptor {
    return RfdSymbolDescriptor {
        module_path: "file_dialog",
        item_kind: "fn",
        symbol_name: "new",
        upstream_file_loc: 383,
        is_backend_ffi: false,
    };
}

// crates.io/rfd@0.18.0 file_dialog::add_filter (fn, 383 LOC)
pub fn rfdSym_FileDialog_AddFilter(): RfdSymbolDescriptor {
    return RfdSymbolDescriptor {
        module_path: "file_dialog",
        item_kind: "fn",
        symbol_name: "add_filter",
        upstream_file_loc: 383,
        is_backend_ffi: false,
    };
}

// crates.io/rfd@0.18.0 file_dialog::set_directory (fn, 383 LOC)
pub fn rfdSym_FileDialog_SetDirectory(): RfdSymbolDescriptor {
    return RfdSymbolDescriptor {
        module_path: "file_dialog",
        item_kind: "fn",
        symbol_name: "set_directory",
        upstream_file_loc: 383,
        is_backend_ffi: false,
    };
}

// crates.io/rfd@0.18.0 file_dialog::set_file_name (fn, 383 LOC)
pub fn rfdSym_FileDialog_SetFileName(): RfdSymbolDescriptor {
    return RfdSymbolDescriptor {
        module_path: "file_dialog",
        item_kind: "fn",
        symbol_name: "set_file_name",
        upstream_file_loc: 383,
        is_backend_ffi: false,
    };
}

// crates.io/rfd@0.18.0 file_dialog::set_title (fn, 383 LOC)
pub fn rfdSym_FileDialog_SetTitle(): RfdSymbolDescriptor {
    return RfdSymbolDescriptor {
        module_path: "file_dialog",
        item_kind: "fn",
        symbol_name: "set_title",
        upstream_file_loc: 383,
        is_backend_ffi: false,
    };
}

// crates.io/rfd@0.18.0 file_dialog::set_parent (fn, 383 LOC)
pub fn rfdSym_FileDialog_SetParent(): RfdSymbolDescriptor {
    return RfdSymbolDescriptor {
        module_path: "file_dialog",
        item_kind: "fn",
        symbol_name: "set_parent",
        upstream_file_loc: 383,
        is_backend_ffi: false,
    };
}

// crates.io/rfd@0.18.0 file_dialog::set_can_create_directories (fn, 383 LOC)
pub fn rfdSym_FileDialog_SetCanCreateDirectories(): RfdSymbolDescriptor {
    return RfdSymbolDescriptor {
        module_path: "file_dialog",
        item_kind: "fn",
        symbol_name: "set_can_create_directories",
        upstream_file_loc: 383,
        is_backend_ffi: false,
    };
}

// crates.io/rfd@0.18.0 file_dialog::set_show_hidden_files (fn, 383 LOC)
pub fn rfdSym_FileDialog_SetShowHiddenFiles(): RfdSymbolDescriptor {
    return RfdSymbolDescriptor {
        module_path: "file_dialog",
        item_kind: "fn",
        symbol_name: "set_show_hidden_files",
        upstream_file_loc: 383,
        is_backend_ffi: false,
    };
}

// crates.io/rfd@0.18.0 file_dialog::set_format_label (fn, 383 LOC)
pub fn rfdSym_FileDialog_SetFormatLabel(): RfdSymbolDescriptor {
    return RfdSymbolDescriptor {
        module_path: "file_dialog",
        item_kind: "fn",
        symbol_name: "set_format_label",
        upstream_file_loc: 383,
        is_backend_ffi: false,
    };
}

// crates.io/rfd@0.18.0 file_dialog::pick_file (fn, 383 LOC)
pub fn rfdSym_FileDialog_PickFile(): RfdSymbolDescriptor {
    return RfdSymbolDescriptor {
        module_path: "file_dialog",
        item_kind: "fn",
        symbol_name: "pick_file",
        upstream_file_loc: 383,
        is_backend_ffi: false,
    };
}

// crates.io/rfd@0.18.0 file_dialog::pick_files (fn, 383 LOC)
pub fn rfdSym_FileDialog_PickFiles(): RfdSymbolDescriptor {
    return RfdSymbolDescriptor {
        module_path: "file_dialog",
        item_kind: "fn",
        symbol_name: "pick_files",
        upstream_file_loc: 383,
        is_backend_ffi: false,
    };
}

// crates.io/rfd@0.18.0 file_dialog::pick_folder (fn, 383 LOC)
pub fn rfdSym_FileDialog_PickFolder(): RfdSymbolDescriptor {
    return RfdSymbolDescriptor {
        module_path: "file_dialog",
        item_kind: "fn",
        symbol_name: "pick_folder",
        upstream_file_loc: 383,
        is_backend_ffi: false,
    };
}

// crates.io/rfd@0.18.0 file_dialog::pick_folders (fn, 383 LOC)
pub fn rfdSym_FileDialog_PickFolders(): RfdSymbolDescriptor {
    return RfdSymbolDescriptor {
        module_path: "file_dialog",
        item_kind: "fn",
        symbol_name: "pick_folders",
        upstream_file_loc: 383,
        is_backend_ffi: false,
    };
}

// crates.io/rfd@0.18.0 file_dialog::pick_file_or_folder (fn, 383 LOC)
pub fn rfdSym_FileDialog_PickFileOrFolder(): RfdSymbolDescriptor {
    return RfdSymbolDescriptor {
        module_path: "file_dialog",
        item_kind: "fn",
        symbol_name: "pick_file_or_folder",
        upstream_file_loc: 383,
        is_backend_ffi: false,
    };
}

// crates.io/rfd@0.18.0 file_dialog::pick_files_or_folders (fn, 383 LOC)
pub fn rfdSym_FileDialog_PickFilesOrFolders(): RfdSymbolDescriptor {
    return RfdSymbolDescriptor {
        module_path: "file_dialog",
        item_kind: "fn",
        symbol_name: "pick_files_or_folders",
        upstream_file_loc: 383,
        is_backend_ffi: false,
    };
}

// crates.io/rfd@0.18.0 file_dialog::save_file (fn, 383 LOC)
pub fn rfdSym_FileDialog_SaveFile(): RfdSymbolDescriptor {
    return RfdSymbolDescriptor {
        module_path: "file_dialog",
        item_kind: "fn",
        symbol_name: "save_file",
        upstream_file_loc: 383,
        is_backend_ffi: false,
    };
}

// crates.io/rfd@0.18.0 file_dialog::AsyncFileDialog (struct, 383 LOC)
pub fn rfdSym_FileDialog_AsyncFileDialog(): RfdSymbolDescriptor {
    return RfdSymbolDescriptor {
        module_path: "file_dialog",
        item_kind: "struct",
        symbol_name: "AsyncFileDialog",
        upstream_file_loc: 383,
        is_backend_ffi: false,
    };
}

// crates.io/rfd@0.18.0 message_dialog::MessageDialog (struct, 203 LOC)
pub fn rfdSym_MessageDialog_MessageDialog(): RfdSymbolDescriptor {
    return RfdSymbolDescriptor {
        module_path: "message_dialog",
        item_kind: "struct",
        symbol_name: "MessageDialog",
        upstream_file_loc: 203,
        is_backend_ffi: false,
    };
}

// crates.io/rfd@0.18.0 message_dialog::new (fn, 203 LOC)
pub fn rfdSym_MessageDialog_New(): RfdSymbolDescriptor {
    return RfdSymbolDescriptor {
        module_path: "message_dialog",
        item_kind: "fn",
        symbol_name: "new",
        upstream_file_loc: 203,
        is_backend_ffi: false,
    };
}

// crates.io/rfd@0.18.0 message_dialog::set_level (fn, 203 LOC)
pub fn rfdSym_MessageDialog_SetLevel(): RfdSymbolDescriptor {
    return RfdSymbolDescriptor {
        module_path: "message_dialog",
        item_kind: "fn",
        symbol_name: "set_level",
        upstream_file_loc: 203,
        is_backend_ffi: false,
    };
}

// crates.io/rfd@0.18.0 message_dialog::set_title (fn, 203 LOC)
pub fn rfdSym_MessageDialog_SetTitle(): RfdSymbolDescriptor {
    return RfdSymbolDescriptor {
        module_path: "message_dialog",
        item_kind: "fn",
        symbol_name: "set_title",
        upstream_file_loc: 203,
        is_backend_ffi: false,
    };
}

// crates.io/rfd@0.18.0 message_dialog::set_description (fn, 203 LOC)
pub fn rfdSym_MessageDialog_SetDescription(): RfdSymbolDescriptor {
    return RfdSymbolDescriptor {
        module_path: "message_dialog",
        item_kind: "fn",
        symbol_name: "set_description",
        upstream_file_loc: 203,
        is_backend_ffi: false,
    };
}

// crates.io/rfd@0.18.0 message_dialog::set_buttons (fn, 203 LOC)
pub fn rfdSym_MessageDialog_SetButtons(): RfdSymbolDescriptor {
    return RfdSymbolDescriptor {
        module_path: "message_dialog",
        item_kind: "fn",
        symbol_name: "set_buttons",
        upstream_file_loc: 203,
        is_backend_ffi: false,
    };
}

// crates.io/rfd@0.18.0 message_dialog::set_parent (fn, 203 LOC)
pub fn rfdSym_MessageDialog_SetParent(): RfdSymbolDescriptor {
    return RfdSymbolDescriptor {
        module_path: "message_dialog",
        item_kind: "fn",
        symbol_name: "set_parent",
        upstream_file_loc: 203,
        is_backend_ffi: false,
    };
}

// crates.io/rfd@0.18.0 message_dialog::show (fn, 203 LOC)
pub fn rfdSym_MessageDialog_Show(): RfdSymbolDescriptor {
    return RfdSymbolDescriptor {
        module_path: "message_dialog",
        item_kind: "fn",
        symbol_name: "show",
        upstream_file_loc: 203,
        is_backend_ffi: false,
    };
}

// crates.io/rfd@0.18.0 message_dialog::AsyncMessageDialog (struct, 203 LOC)
pub fn rfdSym_MessageDialog_AsyncMessageDialog(): RfdSymbolDescriptor {
    return RfdSymbolDescriptor {
        module_path: "message_dialog",
        item_kind: "struct",
        symbol_name: "AsyncMessageDialog",
        upstream_file_loc: 203,
        is_backend_ffi: false,
    };
}

// crates.io/rfd@0.18.0 message_dialog::MessageLevel (enum, 203 LOC)
pub fn rfdSym_MessageDialog_MessageLevel(): RfdSymbolDescriptor {
    return RfdSymbolDescriptor {
        module_path: "message_dialog",
        item_kind: "enum",
        symbol_name: "MessageLevel",
        upstream_file_loc: 203,
        is_backend_ffi: false,
    };
}

// crates.io/rfd@0.18.0 message_dialog::MessageButtons (enum, 203 LOC)
pub fn rfdSym_MessageDialog_MessageButtons(): RfdSymbolDescriptor {
    return RfdSymbolDescriptor {
        module_path: "message_dialog",
        item_kind: "enum",
        symbol_name: "MessageButtons",
        upstream_file_loc: 203,
        is_backend_ffi: false,
    };
}

// crates.io/rfd@0.18.0 message_dialog::MessageDialogResult (enum, 203 LOC)
pub fn rfdSym_MessageDialog_MessageDialogResult(): RfdSymbolDescriptor {
    return RfdSymbolDescriptor {
        module_path: "message_dialog",
        item_kind: "enum",
        symbol_name: "MessageDialogResult",
        upstream_file_loc: 203,
        is_backend_ffi: false,
    };
}

// crates.io/rfd@0.18.0 message_dialog::fmt (fn, 203 LOC)
pub fn rfdSym_MessageDialog_Fmt(): RfdSymbolDescriptor {
    return RfdSymbolDescriptor {
        module_path: "message_dialog",
        item_kind: "fn",
        symbol_name: "fmt",
        upstream_file_loc: 203,
        is_backend_ffi: false,
    };
}

// crates.io/rfd@0.18.0 oneshot::Receiver (struct, 127 LOC)
pub fn rfdSym_Oneshot_Receiver(): RfdSymbolDescriptor {
    return RfdSymbolDescriptor {
        module_path: "oneshot",
        item_kind: "struct",
        symbol_name: "Receiver",
        upstream_file_loc: 127,
        is_backend_ffi: false,
    };
}

// crates.io/rfd@0.18.0 oneshot::Sender (struct, 127 LOC)
pub fn rfdSym_Oneshot_Sender(): RfdSymbolDescriptor {
    return RfdSymbolDescriptor {
        module_path: "oneshot",
        item_kind: "struct",
        symbol_name: "Sender",
        upstream_file_loc: 127,
        is_backend_ffi: false,
    };
}

// crates.io/rfd@0.18.0 oneshot::State (enum, 127 LOC)
pub fn rfdSym_Oneshot_State(): RfdSymbolDescriptor {
    return RfdSymbolDescriptor {
        module_path: "oneshot",
        item_kind: "enum",
        symbol_name: "State",
        upstream_file_loc: 127,
        is_backend_ffi: false,
    };
}

// crates.io/rfd@0.18.0 oneshot::Inner (struct, 127 LOC)
pub fn rfdSym_Oneshot_Inner(): RfdSymbolDescriptor {
    return RfdSymbolDescriptor {
        module_path: "oneshot",
        item_kind: "struct",
        symbol_name: "Inner",
        upstream_file_loc: 127,
        is_backend_ffi: false,
    };
}

// crates.io/rfd@0.18.0 oneshot::Channel (struct, 127 LOC)
pub fn rfdSym_Oneshot_Channel(): RfdSymbolDescriptor {
    return RfdSymbolDescriptor {
        module_path: "oneshot",
        item_kind: "struct",
        symbol_name: "Channel",
        upstream_file_loc: 127,
        is_backend_ffi: false,
    };
}

// crates.io/rfd@0.18.0 oneshot::channel (fn, 127 LOC)
pub fn rfdSym_Oneshot_Channel_2(): RfdSymbolDescriptor {
    return RfdSymbolDescriptor {
        module_path: "oneshot",
        item_kind: "fn",
        symbol_name: "channel",
        upstream_file_loc: 127,
        is_backend_ffi: false,
    };
}

// crates.io/rfd@0.18.0 oneshot::new (fn, 127 LOC)
pub fn rfdSym_Oneshot_New(): RfdSymbolDescriptor {
    return RfdSymbolDescriptor {
        module_path: "oneshot",
        item_kind: "fn",
        symbol_name: "new",
        upstream_file_loc: 127,
        is_backend_ffi: false,
    };
}

// crates.io/rfd@0.18.0 oneshot::send (fn, 127 LOC)
pub fn rfdSym_Oneshot_Send(): RfdSymbolDescriptor {
    return RfdSymbolDescriptor {
        module_path: "oneshot",
        item_kind: "fn",
        symbol_name: "send",
        upstream_file_loc: 127,
        is_backend_ffi: false,
    };
}

// crates.io/rfd@0.18.0 oneshot::drop_tx (fn, 127 LOC)
pub fn rfdSym_Oneshot_DropTx(): RfdSymbolDescriptor {
    return RfdSymbolDescriptor {
        module_path: "oneshot",
        item_kind: "fn",
        symbol_name: "drop_tx",
        upstream_file_loc: 127,
        is_backend_ffi: false,
    };
}

// crates.io/rfd@0.18.0 oneshot::recv (fn, 127 LOC)
pub fn rfdSym_Oneshot_Recv(): RfdSymbolDescriptor {
    return RfdSymbolDescriptor {
        module_path: "oneshot",
        item_kind: "fn",
        symbol_name: "recv",
        upstream_file_loc: 127,
        is_backend_ffi: false,
    };
}

// crates.io/rfd@0.18.0 oneshot::drop (fn, 127 LOC)
pub fn rfdSym_Oneshot_Drop(): RfdSymbolDescriptor {
    return RfdSymbolDescriptor {
        module_path: "oneshot",
        item_kind: "fn",
        symbol_name: "drop",
        upstream_file_loc: 127,
        is_backend_ffi: false,
    };
}

// crates.io/rfd@0.18.0 oneshot::Canceled (struct, 127 LOC)
pub fn rfdSym_Oneshot_Canceled(): RfdSymbolDescriptor {
    return RfdSymbolDescriptor {
        module_path: "oneshot",
        item_kind: "struct",
        symbol_name: "Canceled",
        upstream_file_loc: 127,
        is_backend_ffi: false,
    };
}

// crates.io/rfd@0.18.0 oneshot::fmt (fn, 127 LOC)
pub fn rfdSym_Oneshot_Fmt(): RfdSymbolDescriptor {
    return RfdSymbolDescriptor {
        module_path: "oneshot",
        item_kind: "fn",
        symbol_name: "fmt",
        upstream_file_loc: 127,
        is_backend_ffi: false,
    };
}

// crates.io/rfd@0.18.0 oneshot::Output (type, 127 LOC)
pub fn rfdSym_Oneshot_Output(): RfdSymbolDescriptor {
    return RfdSymbolDescriptor {
        module_path: "oneshot",
        item_kind: "type",
        symbol_name: "Output",
        upstream_file_loc: 127,
        is_backend_ffi: false,
    };
}

// crates.io/rfd@0.18.0 oneshot::poll (fn, 127 LOC)
pub fn rfdSym_Oneshot_Poll(): RfdSymbolDescriptor {
    return RfdSymbolDescriptor {
        module_path: "oneshot",
        item_kind: "fn",
        symbol_name: "poll",
        upstream_file_loc: 127,
        is_backend_ffi: false,
    };
}

// crates.io/rfd@0.18.0 backend::gtk3::AsGtkDialog (trait, 11 LOC)
pub fn rfdSym_BackendGtk3_AsGtkDialog(): RfdSymbolDescriptor {
    return RfdSymbolDescriptor {
        module_path: "backend::gtk3",
        item_kind: "trait",
        symbol_name: "AsGtkDialog",
        upstream_file_loc: 11,
        is_backend_ffi: true,
    };
}

// crates.io/rfd@0.18.0 backend::gtk3::gtk_dialog_ptr (fn, 11 LOC)
pub fn rfdSym_BackendGtk3_GtkDialogPtr(): RfdSymbolDescriptor {
    return RfdSymbolDescriptor {
        module_path: "backend::gtk3",
        item_kind: "fn",
        symbol_name: "gtk_dialog_ptr",
        upstream_file_loc: 11,
        is_backend_ffi: true,
    };
}

// crates.io/rfd@0.18.0 backend::gtk3::show (fn, 11 LOC)
pub fn rfdSym_BackendGtk3_Show(): RfdSymbolDescriptor {
    return RfdSymbolDescriptor {
        module_path: "backend::gtk3",
        item_kind: "fn",
        symbol_name: "show",
        upstream_file_loc: 11,
        is_backend_ffi: true,
    };
}

// crates.io/rfd@0.18.0 backend::gtk4::ensure_gtk_thread (fn, 445 LOC)
pub fn rfdSym_BackendGtk4_EnsureGtkThread(): RfdSymbolDescriptor {
    return RfdSymbolDescriptor {
        module_path: "backend::gtk4",
        item_kind: "fn",
        symbol_name: "ensure_gtk_thread",
        upstream_file_loc: 445,
        is_backend_ffi: true,
    };
}

// crates.io/rfd@0.18.0 backend::gtk4::INIT (static, 445 LOC)
pub fn rfdSym_BackendGtk4_INIT(): RfdSymbolDescriptor {
    return RfdSymbolDescriptor {
        module_path: "backend::gtk4",
        item_kind: "static",
        symbol_name: "INIT",
        upstream_file_loc: 445,
        is_backend_ffi: true,
    };
}

// crates.io/rfd@0.18.0 backend::gtk4::run_on_main (fn, 445 LOC)
pub fn rfdSym_BackendGtk4_RunOnMain(): RfdSymbolDescriptor {
    return RfdSymbolDescriptor {
        module_path: "backend::gtk4",
        item_kind: "fn",
        symbol_name: "run_on_main",
        upstream_file_loc: 445,
        is_backend_ffi: true,
    };
}

// crates.io/rfd@0.18.0 backend::gtk4::spawn (fn, 445 LOC)
pub fn rfdSym_BackendGtk4_Spawn(): RfdSymbolDescriptor {
    return RfdSymbolDescriptor {
        module_path: "backend::gtk4",
        item_kind: "fn",
        symbol_name: "spawn",
        upstream_file_loc: 445,
        is_backend_ffi: true,
    };
}

// crates.io/rfd@0.18.0 backend::gtk4::block_on (fn, 445 LOC)
pub fn rfdSym_BackendGtk4_BlockOn(): RfdSymbolDescriptor {
    return RfdSymbolDescriptor {
        module_path: "backend::gtk4",
        item_kind: "fn",
        symbol_name: "block_on",
        upstream_file_loc: 445,
        is_backend_ffi: true,
    };
}

// crates.io/rfd@0.18.0 backend::gtk4::path_to_file (fn, 445 LOC)
pub fn rfdSym_BackendGtk4_PathToFile(): RfdSymbolDescriptor {
    return RfdSymbolDescriptor {
        module_path: "backend::gtk4",
        item_kind: "fn",
        symbol_name: "path_to_file",
        upstream_file_loc: 445,
        is_backend_ffi: true,
    };
}

// crates.io/rfd@0.18.0 backend::gtk4::first_path (fn, 445 LOC)
pub fn rfdSym_BackendGtk4_FirstPath(): RfdSymbolDescriptor {
    return RfdSymbolDescriptor {
        module_path: "backend::gtk4",
        item_kind: "fn",
        symbol_name: "first_path",
        upstream_file_loc: 445,
        is_backend_ffi: true,
    };
}

// crates.io/rfd@0.18.0 backend::gtk4::all_paths (fn, 445 LOC)
pub fn rfdSym_BackendGtk4_AllPaths(): RfdSymbolDescriptor {
    return RfdSymbolDescriptor {
        module_path: "backend::gtk4",
        item_kind: "fn",
        symbol_name: "all_paths",
        upstream_file_loc: 445,
        is_backend_ffi: true,
    };
}

// crates.io/rfd@0.18.0 backend::gtk4::add_filters (fn, 445 LOC)
pub fn rfdSym_BackendGtk4_AddFilters(): RfdSymbolDescriptor {
    return RfdSymbolDescriptor {
        module_path: "backend::gtk4",
        item_kind: "fn",
        symbol_name: "add_filters",
        upstream_file_loc: 445,
        is_backend_ffi: true,
    };
}

// crates.io/rfd@0.18.0 backend::gtk4::set_directory (fn, 445 LOC)
pub fn rfdSym_BackendGtk4_SetDirectory(): RfdSymbolDescriptor {
    return RfdSymbolDescriptor {
        module_path: "backend::gtk4",
        item_kind: "fn",
        symbol_name: "set_directory",
        upstream_file_loc: 445,
        is_backend_ffi: true,
    };
}

// crates.io/rfd@0.18.0 backend::gtk4::set_file_name (fn, 445 LOC)
pub fn rfdSym_BackendGtk4_SetFileName(): RfdSymbolDescriptor {
    return RfdSymbolDescriptor {
        module_path: "backend::gtk4",
        item_kind: "fn",
        symbol_name: "set_file_name",
        upstream_file_loc: 445,
        is_backend_ffi: true,
    };
}

// crates.io/rfd@0.18.0 backend::gtk4::set_save_name (fn, 445 LOC)
pub fn rfdSym_BackendGtk4_SetSaveName(): RfdSymbolDescriptor {
    return RfdSymbolDescriptor {
        module_path: "backend::gtk4",
        item_kind: "fn",
        symbol_name: "set_save_name",
        upstream_file_loc: 445,
        is_backend_ffi: true,
    };
}

// crates.io/rfd@0.18.0 backend::gtk4::configure_dialog (fn, 445 LOC)
pub fn rfdSym_BackendGtk4_ConfigureDialog(): RfdSymbolDescriptor {
    return RfdSymbolDescriptor {
        module_path: "backend::gtk4",
        item_kind: "fn",
        symbol_name: "configure_dialog",
        upstream_file_loc: 445,
        is_backend_ffi: true,
    };
}

// crates.io/rfd@0.18.0 backend::gtk4::build_file_dialog (fn, 445 LOC)
pub fn rfdSym_BackendGtk4_BuildFileDialog(): RfdSymbolDescriptor {
    return RfdSymbolDescriptor {
        module_path: "backend::gtk4",
        item_kind: "fn",
        symbol_name: "build_file_dialog",
        upstream_file_loc: 445,
        is_backend_ffi: true,
    };
}

// crates.io/rfd@0.18.0 backend::gtk4::build_pick_file (fn, 445 LOC)
pub fn rfdSym_BackendGtk4_BuildPickFile(): RfdSymbolDescriptor {
    return RfdSymbolDescriptor {
        module_path: "backend::gtk4",
        item_kind: "fn",
        symbol_name: "build_pick_file",
        upstream_file_loc: 445,
        is_backend_ffi: true,
    };
}

// crates.io/rfd@0.18.0 backend::gtk4::build_pick_files (fn, 445 LOC)
pub fn rfdSym_BackendGtk4_BuildPickFiles(): RfdSymbolDescriptor {
    return RfdSymbolDescriptor {
        module_path: "backend::gtk4",
        item_kind: "fn",
        symbol_name: "build_pick_files",
        upstream_file_loc: 445,
        is_backend_ffi: true,
    };
}

// crates.io/rfd@0.18.0 backend::gtk4::build_pick_folder (fn, 445 LOC)
pub fn rfdSym_BackendGtk4_BuildPickFolder(): RfdSymbolDescriptor {
    return RfdSymbolDescriptor {
        module_path: "backend::gtk4",
        item_kind: "fn",
        symbol_name: "build_pick_folder",
        upstream_file_loc: 445,
        is_backend_ffi: true,
    };
}

// crates.io/rfd@0.18.0 backend::gtk4::build_pick_folders (fn, 445 LOC)
pub fn rfdSym_BackendGtk4_BuildPickFolders(): RfdSymbolDescriptor {
    return RfdSymbolDescriptor {
        module_path: "backend::gtk4",
        item_kind: "fn",
        symbol_name: "build_pick_folders",
        upstream_file_loc: 445,
        is_backend_ffi: true,
    };
}

// crates.io/rfd@0.18.0 backend::gtk4::build_save_file (fn, 445 LOC)
pub fn rfdSym_BackendGtk4_BuildSaveFile(): RfdSymbolDescriptor {
    return RfdSymbolDescriptor {
        module_path: "backend::gtk4",
        item_kind: "fn",
        symbol_name: "build_save_file",
        upstream_file_loc: 445,
        is_backend_ffi: true,
    };
}

// crates.io/rfd@0.18.0 backend::gtk4::pick_file (fn, 445 LOC)
pub fn rfdSym_BackendGtk4_PickFile(): RfdSymbolDescriptor {
    return RfdSymbolDescriptor {
        module_path: "backend::gtk4",
        item_kind: "fn",
        symbol_name: "pick_file",
        upstream_file_loc: 445,
        is_backend_ffi: true,
    };
}

// crates.io/rfd@0.18.0 backend::gtk4::pick_files (fn, 445 LOC)
pub fn rfdSym_BackendGtk4_PickFiles(): RfdSymbolDescriptor {
    return RfdSymbolDescriptor {
        module_path: "backend::gtk4",
        item_kind: "fn",
        symbol_name: "pick_files",
        upstream_file_loc: 445,
        is_backend_ffi: true,
    };
}

// crates.io/rfd@0.18.0 backend::gtk4::pick_folder (fn, 445 LOC)
pub fn rfdSym_BackendGtk4_PickFolder(): RfdSymbolDescriptor {
    return RfdSymbolDescriptor {
        module_path: "backend::gtk4",
        item_kind: "fn",
        symbol_name: "pick_folder",
        upstream_file_loc: 445,
        is_backend_ffi: true,
    };
}

// crates.io/rfd@0.18.0 backend::gtk4::pick_folders (fn, 445 LOC)
pub fn rfdSym_BackendGtk4_PickFolders(): RfdSymbolDescriptor {
    return RfdSymbolDescriptor {
        module_path: "backend::gtk4",
        item_kind: "fn",
        symbol_name: "pick_folders",
        upstream_file_loc: 445,
        is_backend_ffi: true,
    };
}

// crates.io/rfd@0.18.0 backend::gtk4::save_file (fn, 445 LOC)
pub fn rfdSym_BackendGtk4_SaveFile(): RfdSymbolDescriptor {
    return RfdSymbolDescriptor {
        module_path: "backend::gtk4",
        item_kind: "fn",
        symbol_name: "save_file",
        upstream_file_loc: 445,
        is_backend_ffi: true,
    };
}

// crates.io/rfd@0.18.0 backend::gtk4::message_result (fn, 445 LOC)
pub fn rfdSym_BackendGtk4_MessageResult(): RfdSymbolDescriptor {
    return RfdSymbolDescriptor {
        module_path: "backend::gtk4",
        item_kind: "fn",
        symbol_name: "message_result",
        upstream_file_loc: 445,
        is_backend_ffi: true,
    };
}

// crates.io/rfd@0.18.0 backend::gtk4::run_message_dialog (fn, 445 LOC)
pub fn rfdSym_BackendGtk4_RunMessageDialog(): RfdSymbolDescriptor {
    return RfdSymbolDescriptor {
        module_path: "backend::gtk4",
        item_kind: "fn",
        symbol_name: "run_message_dialog",
        upstream_file_loc: 445,
        is_backend_ffi: true,
    };
}

// crates.io/rfd@0.18.0 backend::gtk4::pick_file_async (fn, 445 LOC)
pub fn rfdSym_BackendGtk4_PickFileAsync(): RfdSymbolDescriptor {
    return RfdSymbolDescriptor {
        module_path: "backend::gtk4",
        item_kind: "fn",
        symbol_name: "pick_file_async",
        upstream_file_loc: 445,
        is_backend_ffi: true,
    };
}

// crates.io/rfd@0.18.0 backend::gtk4::pick_files_async (fn, 445 LOC)
pub fn rfdSym_BackendGtk4_PickFilesAsync(): RfdSymbolDescriptor {
    return RfdSymbolDescriptor {
        module_path: "backend::gtk4",
        item_kind: "fn",
        symbol_name: "pick_files_async",
        upstream_file_loc: 445,
        is_backend_ffi: true,
    };
}

// crates.io/rfd@0.18.0 backend::gtk4::pick_folder_async (fn, 445 LOC)
pub fn rfdSym_BackendGtk4_PickFolderAsync(): RfdSymbolDescriptor {
    return RfdSymbolDescriptor {
        module_path: "backend::gtk4",
        item_kind: "fn",
        symbol_name: "pick_folder_async",
        upstream_file_loc: 445,
        is_backend_ffi: true,
    };
}

// crates.io/rfd@0.18.0 backend::gtk4::pick_folders_async (fn, 445 LOC)
pub fn rfdSym_BackendGtk4_PickFoldersAsync(): RfdSymbolDescriptor {
    return RfdSymbolDescriptor {
        module_path: "backend::gtk4",
        item_kind: "fn",
        symbol_name: "pick_folders_async",
        upstream_file_loc: 445,
        is_backend_ffi: true,
    };
}

// crates.io/rfd@0.18.0 backend::gtk4::save_file_async (fn, 445 LOC)
pub fn rfdSym_BackendGtk4_SaveFileAsync(): RfdSymbolDescriptor {
    return RfdSymbolDescriptor {
        module_path: "backend::gtk4",
        item_kind: "fn",
        symbol_name: "save_file_async",
        upstream_file_loc: 445,
        is_backend_ffi: true,
    };
}

// crates.io/rfd@0.18.0 backend::gtk4::show (fn, 445 LOC)
pub fn rfdSym_BackendGtk4_Show(): RfdSymbolDescriptor {
    return RfdSymbolDescriptor {
        module_path: "backend::gtk4",
        item_kind: "fn",
        symbol_name: "show",
        upstream_file_loc: 445,
        is_backend_ffi: true,
    };
}

// crates.io/rfd@0.18.0 backend::gtk4::show_async (fn, 445 LOC)
pub fn rfdSym_BackendGtk4_ShowAsync(): RfdSymbolDescriptor {
    return RfdSymbolDescriptor {
        module_path: "backend::gtk4",
        item_kind: "fn",
        symbol_name: "show_async",
        upstream_file_loc: 445,
        is_backend_ffi: true,
    };
}

// crates.io/rfd@0.18.0 backend::wasm::FileKind (enum, 400 LOC)
pub fn rfdSym_BackendWasm_FileKind(): RfdSymbolDescriptor {
    return RfdSymbolDescriptor {
        module_path: "backend::wasm",
        item_kind: "enum",
        symbol_name: "FileKind",
        upstream_file_loc: 400,
        is_backend_ffi: true,
    };
}

// crates.io/rfd@0.18.0 backend::wasm::HtmlIoElement (enum, 400 LOC)
pub fn rfdSym_BackendWasm_HtmlIoElement(): RfdSymbolDescriptor {
    return RfdSymbolDescriptor {
        module_path: "backend::wasm",
        item_kind: "enum",
        symbol_name: "HtmlIoElement",
        upstream_file_loc: 400,
        is_backend_ffi: true,
    };
}

// crates.io/rfd@0.18.0 backend::wasm::WasmDialog (struct, 400 LOC)
pub fn rfdSym_BackendWasm_WasmDialog(): RfdSymbolDescriptor {
    return RfdSymbolDescriptor {
        module_path: "backend::wasm",
        item_kind: "struct",
        symbol_name: "WasmDialog",
        upstream_file_loc: 400,
        is_backend_ffi: true,
    };
}

// crates.io/rfd@0.18.0 backend::wasm::new (fn, 400 LOC)
pub fn rfdSym_BackendWasm_New(): RfdSymbolDescriptor {
    return RfdSymbolDescriptor {
        module_path: "backend::wasm",
        item_kind: "fn",
        symbol_name: "new",
        upstream_file_loc: 400,
        is_backend_ffi: true,
    };
}

// crates.io/rfd@0.18.0 backend::wasm::show (fn, 400 LOC)
pub fn rfdSym_BackendWasm_Show(): RfdSymbolDescriptor {
    return RfdSymbolDescriptor {
        module_path: "backend::wasm",
        item_kind: "fn",
        symbol_name: "show",
        upstream_file_loc: 400,
        is_backend_ffi: true,
    };
}

// crates.io/rfd@0.18.0 backend::wasm::get_results (fn, 400 LOC)
pub fn rfdSym_BackendWasm_GetResults(): RfdSymbolDescriptor {
    return RfdSymbolDescriptor {
        module_path: "backend::wasm",
        item_kind: "fn",
        symbol_name: "get_results",
        upstream_file_loc: 400,
        is_backend_ffi: true,
    };
}

// crates.io/rfd@0.18.0 backend::wasm::get_result (fn, 400 LOC)
pub fn rfdSym_BackendWasm_GetResult(): RfdSymbolDescriptor {
    return RfdSymbolDescriptor {
        module_path: "backend::wasm",
        item_kind: "fn",
        symbol_name: "get_result",
        upstream_file_loc: 400,
        is_backend_ffi: true,
    };
}

// crates.io/rfd@0.18.0 backend::wasm::pick_files (fn, 400 LOC)
pub fn rfdSym_BackendWasm_PickFiles(): RfdSymbolDescriptor {
    return RfdSymbolDescriptor {
        module_path: "backend::wasm",
        item_kind: "fn",
        symbol_name: "pick_files",
        upstream_file_loc: 400,
        is_backend_ffi: true,
    };
}

// crates.io/rfd@0.18.0 backend::wasm::pick_file (fn, 400 LOC)
pub fn rfdSym_BackendWasm_PickFile(): RfdSymbolDescriptor {
    return RfdSymbolDescriptor {
        module_path: "backend::wasm",
        item_kind: "fn",
        symbol_name: "pick_file",
        upstream_file_loc: 400,
        is_backend_ffi: true,
    };
}

// crates.io/rfd@0.18.0 backend::wasm::io_element (fn, 400 LOC)
pub fn rfdSym_BackendWasm_IoElement(): RfdSymbolDescriptor {
    return RfdSymbolDescriptor {
        module_path: "backend::wasm",
        item_kind: "fn",
        symbol_name: "io_element",
        upstream_file_loc: 400,
        is_backend_ffi: true,
    };
}

// crates.io/rfd@0.18.0 backend::wasm::drop (fn, 400 LOC)
pub fn rfdSym_BackendWasm_Drop(): RfdSymbolDescriptor {
    return RfdSymbolDescriptor {
        module_path: "backend::wasm",
        item_kind: "fn",
        symbol_name: "drop",
        upstream_file_loc: 400,
        is_backend_ffi: true,
    };
}

// crates.io/rfd@0.18.0 backend::wasm::pick_file_async (fn, 400 LOC)
pub fn rfdSym_BackendWasm_PickFileAsync(): RfdSymbolDescriptor {
    return RfdSymbolDescriptor {
        module_path: "backend::wasm",
        item_kind: "fn",
        symbol_name: "pick_file_async",
        upstream_file_loc: 400,
        is_backend_ffi: true,
    };
}

// crates.io/rfd@0.18.0 backend::wasm::pick_files_async (fn, 400 LOC)
pub fn rfdSym_BackendWasm_PickFilesAsync(): RfdSymbolDescriptor {
    return RfdSymbolDescriptor {
        module_path: "backend::wasm",
        item_kind: "fn",
        symbol_name: "pick_files_async",
        upstream_file_loc: 400,
        is_backend_ffi: true,
    };
}

// crates.io/rfd@0.18.0 backend::wasm::alert (fn, 400 LOC)
pub fn rfdSym_BackendWasm_Alert(): RfdSymbolDescriptor {
    return RfdSymbolDescriptor {
        module_path: "backend::wasm",
        item_kind: "fn",
        symbol_name: "alert",
        upstream_file_loc: 400,
        is_backend_ffi: true,
    };
}

// crates.io/rfd@0.18.0 backend::wasm::confirm (fn, 400 LOC)
pub fn rfdSym_BackendWasm_Confirm(): RfdSymbolDescriptor {
    return RfdSymbolDescriptor {
        module_path: "backend::wasm",
        item_kind: "fn",
        symbol_name: "confirm",
        upstream_file_loc: 400,
        is_backend_ffi: true,
    };
}

// crates.io/rfd@0.18.0 backend::wasm::show_async (fn, 400 LOC)
pub fn rfdSym_BackendWasm_ShowAsync(): RfdSymbolDescriptor {
    return RfdSymbolDescriptor {
        module_path: "backend::wasm",
        item_kind: "fn",
        symbol_name: "show_async",
        upstream_file_loc: 400,
        is_backend_ffi: true,
    };
}

// crates.io/rfd@0.18.0 backend::wasm::write (fn, 400 LOC)
pub fn rfdSym_BackendWasm_Write(): RfdSymbolDescriptor {
    return RfdSymbolDescriptor {
        module_path: "backend::wasm",
        item_kind: "fn",
        symbol_name: "write",
        upstream_file_loc: 400,
        is_backend_ffi: true,
    };
}

// crates.io/rfd@0.18.0 backend::xdg_desktop_portal::async_thread (fn, 343 LOC)
pub fn rfdSym_BackendXdgDesktopPortal_AsyncThread(): RfdSymbolDescriptor {
    return RfdSymbolDescriptor {
        module_path: "backend::xdg_desktop_portal",
        item_kind: "fn",
        symbol_name: "async_thread",
        upstream_file_loc: 343,
        is_backend_ffi: true,
    };
}

// crates.io/rfd@0.18.0 backend::xdg_desktop_portal::to_window_identifier (fn, 343 LOC)
pub fn rfdSym_BackendXdgDesktopPortal_ToWindowIdentifier(): RfdSymbolDescriptor {
    return RfdSymbolDescriptor {
        module_path: "backend::xdg_desktop_portal",
        item_kind: "fn",
        symbol_name: "to_window_identifier",
        upstream_file_loc: 343,
        is_backend_ffi: true,
    };
}

// crates.io/rfd@0.18.0 backend::xdg_desktop_portal::from (fn, 343 LOC)
pub fn rfdSym_BackendXdgDesktopPortal_From(): RfdSymbolDescriptor {
    return RfdSymbolDescriptor {
        module_path: "backend::xdg_desktop_portal",
        item_kind: "fn",
        symbol_name: "from",
        upstream_file_loc: 343,
        is_backend_ffi: true,
    };
}

// crates.io/rfd@0.18.0 backend::xdg_desktop_portal::str_to_cstring (fn, 343 LOC)
pub fn rfdSym_BackendXdgDesktopPortal_StrToCstring(): RfdSymbolDescriptor {
    return RfdSymbolDescriptor {
        module_path: "backend::xdg_desktop_portal",
        item_kind: "fn",
        symbol_name: "str_to_cstring",
        upstream_file_loc: 343,
        is_backend_ffi: true,
    };
}

// crates.io/rfd@0.18.0 backend::xdg_desktop_portal::path_to_cstring (fn, 343 LOC)
pub fn rfdSym_BackendXdgDesktopPortal_PathToCstring(): RfdSymbolDescriptor {
    return RfdSymbolDescriptor {
        module_path: "backend::xdg_desktop_portal",
        item_kind: "fn",
        symbol_name: "path_to_cstring",
        upstream_file_loc: 343,
        is_backend_ffi: true,
    };
}

// crates.io/rfd@0.18.0 backend::xdg_desktop_portal::pick_file (fn, 343 LOC)
pub fn rfdSym_BackendXdgDesktopPortal_PickFile(): RfdSymbolDescriptor {
    return RfdSymbolDescriptor {
        module_path: "backend::xdg_desktop_portal",
        item_kind: "fn",
        symbol_name: "pick_file",
        upstream_file_loc: 343,
        is_backend_ffi: true,
    };
}

// crates.io/rfd@0.18.0 backend::xdg_desktop_portal::pick_files (fn, 343 LOC)
pub fn rfdSym_BackendXdgDesktopPortal_PickFiles(): RfdSymbolDescriptor {
    return RfdSymbolDescriptor {
        module_path: "backend::xdg_desktop_portal",
        item_kind: "fn",
        symbol_name: "pick_files",
        upstream_file_loc: 343,
        is_backend_ffi: true,
    };
}

// crates.io/rfd@0.18.0 backend::xdg_desktop_portal::pick_file_async (fn, 343 LOC)
pub fn rfdSym_BackendXdgDesktopPortal_PickFileAsync(): RfdSymbolDescriptor {
    return RfdSymbolDescriptor {
        module_path: "backend::xdg_desktop_portal",
        item_kind: "fn",
        symbol_name: "pick_file_async",
        upstream_file_loc: 343,
        is_backend_ffi: true,
    };
}

// crates.io/rfd@0.18.0 backend::xdg_desktop_portal::pick_files_async (fn, 343 LOC)
pub fn rfdSym_BackendXdgDesktopPortal_PickFilesAsync(): RfdSymbolDescriptor {
    return RfdSymbolDescriptor {
        module_path: "backend::xdg_desktop_portal",
        item_kind: "fn",
        symbol_name: "pick_files_async",
        upstream_file_loc: 343,
        is_backend_ffi: true,
    };
}

// crates.io/rfd@0.18.0 backend::xdg_desktop_portal::pick_folder (fn, 343 LOC)
pub fn rfdSym_BackendXdgDesktopPortal_PickFolder(): RfdSymbolDescriptor {
    return RfdSymbolDescriptor {
        module_path: "backend::xdg_desktop_portal",
        item_kind: "fn",
        symbol_name: "pick_folder",
        upstream_file_loc: 343,
        is_backend_ffi: true,
    };
}

// crates.io/rfd@0.18.0 backend::xdg_desktop_portal::pick_folders (fn, 343 LOC)
pub fn rfdSym_BackendXdgDesktopPortal_PickFolders(): RfdSymbolDescriptor {
    return RfdSymbolDescriptor {
        module_path: "backend::xdg_desktop_portal",
        item_kind: "fn",
        symbol_name: "pick_folders",
        upstream_file_loc: 343,
        is_backend_ffi: true,
    };
}

// crates.io/rfd@0.18.0 backend::xdg_desktop_portal::pick_folder_async (fn, 343 LOC)
pub fn rfdSym_BackendXdgDesktopPortal_PickFolderAsync(): RfdSymbolDescriptor {
    return RfdSymbolDescriptor {
        module_path: "backend::xdg_desktop_portal",
        item_kind: "fn",
        symbol_name: "pick_folder_async",
        upstream_file_loc: 343,
        is_backend_ffi: true,
    };
}

// crates.io/rfd@0.18.0 backend::xdg_desktop_portal::pick_folders_async (fn, 343 LOC)
pub fn rfdSym_BackendXdgDesktopPortal_PickFoldersAsync(): RfdSymbolDescriptor {
    return RfdSymbolDescriptor {
        module_path: "backend::xdg_desktop_portal",
        item_kind: "fn",
        symbol_name: "pick_folders_async",
        upstream_file_loc: 343,
        is_backend_ffi: true,
    };
}

// crates.io/rfd@0.18.0 backend::xdg_desktop_portal::save_file (fn, 343 LOC)
pub fn rfdSym_BackendXdgDesktopPortal_SaveFile(): RfdSymbolDescriptor {
    return RfdSymbolDescriptor {
        module_path: "backend::xdg_desktop_portal",
        item_kind: "fn",
        symbol_name: "save_file",
        upstream_file_loc: 343,
        is_backend_ffi: true,
    };
}

// crates.io/rfd@0.18.0 backend::xdg_desktop_portal::save_file_async (fn, 343 LOC)
pub fn rfdSym_BackendXdgDesktopPortal_SaveFileAsync(): RfdSymbolDescriptor {
    return RfdSymbolDescriptor {
        module_path: "backend::xdg_desktop_portal",
        item_kind: "fn",
        symbol_name: "save_file_async",
        upstream_file_loc: 343,
        is_backend_ffi: true,
    };
}

// crates.io/rfd@0.18.0 backend::xdg_desktop_portal::show (fn, 343 LOC)
pub fn rfdSym_BackendXdgDesktopPortal_Show(): RfdSymbolDescriptor {
    return RfdSymbolDescriptor {
        module_path: "backend::xdg_desktop_portal",
        item_kind: "fn",
        symbol_name: "show",
        upstream_file_loc: 343,
        is_backend_ffi: true,
    };
}

// crates.io/rfd@0.18.0 backend::xdg_desktop_portal::show_async (fn, 343 LOC)
pub fn rfdSym_BackendXdgDesktopPortal_ShowAsync(): RfdSymbolDescriptor {
    return RfdSymbolDescriptor {
        module_path: "backend::xdg_desktop_portal",
        item_kind: "fn",
        symbol_name: "show_async",
        upstream_file_loc: 343,
        is_backend_ffi: true,
    };
}

// crates.io/rfd@0.18.0 backend::gtk3::file_dialog::pick_file (fn, 183 LOC)
pub fn rfdSym_BackendGtk3FileDialog_PickFile(): RfdSymbolDescriptor {
    return RfdSymbolDescriptor {
        module_path: "backend::gtk3::file_dialog",
        item_kind: "fn",
        symbol_name: "pick_file",
        upstream_file_loc: 183,
        is_backend_ffi: true,
    };
}
