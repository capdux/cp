// Upstream crates.io/muda@0.22.2 API & platform parity module 01/08
const std = @import("std");

pub struct MudaSymbolEntry {
    pub module_path: []const u8,
    pub item_kind: []const u8,
    pub symbol_name: []const u8,
    pub upstream_file_loc: u32,
    pub is_platform_impl: bool,
}

// crates.io/muda@0.22.2 about_metadata::AboutMetadata (struct, 239 LOC)
pub fn mudaSym01_AboutMetadata_AboutMetadata(): MudaSymbolEntry {
    return MudaSymbolEntry {
        module_path: "about_metadata",
        item_kind: "struct",
        symbol_name: "AboutMetadata",
        upstream_file_loc: 239,
        is_platform_impl: false,
    };
}

// crates.io/muda@0.22.2 about_metadata::full_version (fn, 239 LOC)
pub fn mudaSym01_AboutMetadata_FullVersion(): MudaSymbolEntry {
    return MudaSymbolEntry {
        module_path: "about_metadata",
        item_kind: "fn",
        symbol_name: "full_version",
        upstream_file_loc: 239,
        is_platform_impl: false,
    };
}

// crates.io/muda@0.22.2 about_metadata::non_empty (fn, 239 LOC)
pub fn mudaSym01_AboutMetadata_NonEmpty(): MudaSymbolEntry {
    return MudaSymbolEntry {
        module_path: "about_metadata",
        item_kind: "fn",
        symbol_name: "non_empty",
        upstream_file_loc: 239,
        is_platform_impl: false,
    };
}

// crates.io/muda@0.22.2 about_metadata::AboutMetadataBuilder (struct, 239 LOC)
pub fn mudaSym01_AboutMetadata_AboutMetadataBuilder(): MudaSymbolEntry {
    return MudaSymbolEntry {
        module_path: "about_metadata",
        item_kind: "struct",
        symbol_name: "AboutMetadataBuilder",
        upstream_file_loc: 239,
        is_platform_impl: false,
    };
}

// crates.io/muda@0.22.2 about_metadata::new (fn, 239 LOC)
pub fn mudaSym01_AboutMetadata_New(): MudaSymbolEntry {
    return MudaSymbolEntry {
        module_path: "about_metadata",
        item_kind: "fn",
        symbol_name: "new",
        upstream_file_loc: 239,
        is_platform_impl: false,
    };
}

// crates.io/muda@0.22.2 about_metadata::name (fn, 239 LOC)
pub fn mudaSym01_AboutMetadata_Name(): MudaSymbolEntry {
    return MudaSymbolEntry {
        module_path: "about_metadata",
        item_kind: "fn",
        symbol_name: "name",
        upstream_file_loc: 239,
        is_platform_impl: false,
    };
}

// crates.io/muda@0.22.2 about_metadata::version (fn, 239 LOC)
pub fn mudaSym01_AboutMetadata_Version(): MudaSymbolEntry {
    return MudaSymbolEntry {
        module_path: "about_metadata",
        item_kind: "fn",
        symbol_name: "version",
        upstream_file_loc: 239,
        is_platform_impl: false,
    };
}

// crates.io/muda@0.22.2 about_metadata::short_version (fn, 239 LOC)
pub fn mudaSym01_AboutMetadata_ShortVersion(): MudaSymbolEntry {
    return MudaSymbolEntry {
        module_path: "about_metadata",
        item_kind: "fn",
        symbol_name: "short_version",
        upstream_file_loc: 239,
        is_platform_impl: false,
    };
}

// crates.io/muda@0.22.2 about_metadata::authors (fn, 239 LOC)
pub fn mudaSym01_AboutMetadata_Authors(): MudaSymbolEntry {
    return MudaSymbolEntry {
        module_path: "about_metadata",
        item_kind: "fn",
        symbol_name: "authors",
        upstream_file_loc: 239,
        is_platform_impl: false,
    };
}

// crates.io/muda@0.22.2 about_metadata::comments (fn, 239 LOC)
pub fn mudaSym01_AboutMetadata_Comments(): MudaSymbolEntry {
    return MudaSymbolEntry {
        module_path: "about_metadata",
        item_kind: "fn",
        symbol_name: "comments",
        upstream_file_loc: 239,
        is_platform_impl: false,
    };
}

// crates.io/muda@0.22.2 about_metadata::copyright (fn, 239 LOC)
pub fn mudaSym01_AboutMetadata_Copyright(): MudaSymbolEntry {
    return MudaSymbolEntry {
        module_path: "about_metadata",
        item_kind: "fn",
        symbol_name: "copyright",
        upstream_file_loc: 239,
        is_platform_impl: false,
    };
}

// crates.io/muda@0.22.2 about_metadata::license (fn, 239 LOC)
pub fn mudaSym01_AboutMetadata_License(): MudaSymbolEntry {
    return MudaSymbolEntry {
        module_path: "about_metadata",
        item_kind: "fn",
        symbol_name: "license",
        upstream_file_loc: 239,
        is_platform_impl: false,
    };
}

// crates.io/muda@0.22.2 about_metadata::website (fn, 239 LOC)
pub fn mudaSym01_AboutMetadata_Website(): MudaSymbolEntry {
    return MudaSymbolEntry {
        module_path: "about_metadata",
        item_kind: "fn",
        symbol_name: "website",
        upstream_file_loc: 239,
        is_platform_impl: false,
    };
}

// crates.io/muda@0.22.2 about_metadata::website_label (fn, 239 LOC)
pub fn mudaSym01_AboutMetadata_WebsiteLabel(): MudaSymbolEntry {
    return MudaSymbolEntry {
        module_path: "about_metadata",
        item_kind: "fn",
        symbol_name: "website_label",
        upstream_file_loc: 239,
        is_platform_impl: false,
    };
}

// crates.io/muda@0.22.2 about_metadata::credits (fn, 239 LOC)
pub fn mudaSym01_AboutMetadata_Credits(): MudaSymbolEntry {
    return MudaSymbolEntry {
        module_path: "about_metadata",
        item_kind: "fn",
        symbol_name: "credits",
        upstream_file_loc: 239,
        is_platform_impl: false,
    };
}

// crates.io/muda@0.22.2 about_metadata::icon (fn, 239 LOC)
pub fn mudaSym01_AboutMetadata_Icon(): MudaSymbolEntry {
    return MudaSymbolEntry {
        module_path: "about_metadata",
        item_kind: "fn",
        symbol_name: "icon",
        upstream_file_loc: 239,
        is_platform_impl: false,
    };
}

// crates.io/muda@0.22.2 about_metadata::build (fn, 239 LOC)
pub fn mudaSym01_AboutMetadata_Build(): MudaSymbolEntry {
    return MudaSymbolEntry {
        module_path: "about_metadata",
        item_kind: "fn",
        symbol_name: "build",
        upstream_file_loc: 239,
        is_platform_impl: false,
    };
}

// crates.io/muda@0.22.2 context_menu::ContextMenu (trait, 183 LOC)
pub fn mudaSym01_ContextMenu_ContextMenu(): MudaSymbolEntry {
    return MudaSymbolEntry {
        module_path: "context_menu",
        item_kind: "trait",
        symbol_name: "ContextMenu",
        upstream_file_loc: 183,
        is_platform_impl: false,
    };
}

// crates.io/muda@0.22.2 context_menu::hpopupmenu (fn, 183 LOC)
pub fn mudaSym01_ContextMenu_Hpopupmenu(): MudaSymbolEntry {
    return MudaSymbolEntry {
        module_path: "context_menu",
        item_kind: "fn",
        symbol_name: "hpopupmenu",
        upstream_file_loc: 183,
        is_platform_impl: false,
    };
}

// crates.io/muda@0.22.2 context_menu::show_context_menu_for_hwnd (fn, 183 LOC)
pub fn mudaSym01_ContextMenu_ShowContextMenuForHwnd(): MudaSymbolEntry {
    return MudaSymbolEntry {
        module_path: "context_menu",
        item_kind: "fn",
        symbol_name: "show_context_menu_for_hwnd",
        upstream_file_loc: 183,
        is_platform_impl: false,
    };
}

// crates.io/muda@0.22.2 context_menu::attach_menu_subclass_for_hwnd (fn, 183 LOC)
pub fn mudaSym01_ContextMenu_AttachMenuSubclassForHwnd(): MudaSymbolEntry {
    return MudaSymbolEntry {
        module_path: "context_menu",
        item_kind: "fn",
        symbol_name: "attach_menu_subclass_for_hwnd",
        upstream_file_loc: 183,
        is_platform_impl: false,
    };
}

// crates.io/muda@0.22.2 context_menu::detach_menu_subclass_from_hwnd (fn, 183 LOC)
pub fn mudaSym01_ContextMenu_DetachMenuSubclassFromHwnd(): MudaSymbolEntry {
    return MudaSymbolEntry {
        module_path: "context_menu",
        item_kind: "fn",
        symbol_name: "detach_menu_subclass_from_hwnd",
        upstream_file_loc: 183,
        is_platform_impl: false,
    };
}

// crates.io/muda@0.22.2 context_menu::show_context_menu_for_gtk_window (fn, 183 LOC)
pub fn mudaSym01_ContextMenu_ShowContextMenuForGtkWindow(): MudaSymbolEntry {
    return MudaSymbolEntry {
        module_path: "context_menu",
        item_kind: "fn",
        symbol_name: "show_context_menu_for_gtk_window",
        upstream_file_loc: 183,
        is_platform_impl: false,
    };
}

// crates.io/muda@0.22.2 context_menu::gtk_context_menu (fn, 183 LOC)
pub fn mudaSym01_ContextMenu_GtkContextMenu(): MudaSymbolEntry {
    return MudaSymbolEntry {
        module_path: "context_menu",
        item_kind: "fn",
        symbol_name: "gtk_context_menu",
        upstream_file_loc: 183,
        is_platform_impl: false,
    };
}

// crates.io/muda@0.22.2 context_menu::show_context_menu_for_nsview (fn, 183 LOC)
pub fn mudaSym01_ContextMenu_ShowContextMenuForNsview(): MudaSymbolEntry {
    return MudaSymbolEntry {
        module_path: "context_menu",
        item_kind: "fn",
        symbol_name: "show_context_menu_for_nsview",
        upstream_file_loc: 183,
        is_platform_impl: false,
    };
}

// crates.io/muda@0.22.2 context_menu::ns_menu (fn, 183 LOC)
pub fn mudaSym01_ContextMenu_NsMenu(): MudaSymbolEntry {
    return MudaSymbolEntry {
        module_path: "context_menu",
        item_kind: "fn",
        symbol_name: "ns_menu",
        upstream_file_loc: 183,
        is_platform_impl: false,
    };
}

// crates.io/muda@0.22.2 context_menu::show_context_menu_for_uiview (fn, 183 LOC)
pub fn mudaSym01_ContextMenu_ShowContextMenuForUiview(): MudaSymbolEntry {
    return MudaSymbolEntry {
        module_path: "context_menu",
        item_kind: "fn",
        symbol_name: "show_context_menu_for_uiview",
        upstream_file_loc: 183,
        is_platform_impl: false,
    };
}

// crates.io/muda@0.22.2 context_menu::as_menu (fn, 183 LOC)
pub fn mudaSym01_ContextMenu_AsMenu(): MudaSymbolEntry {
    return MudaSymbolEntry {
        module_path: "context_menu",
        item_kind: "fn",
        symbol_name: "as_menu",
        upstream_file_loc: 183,
        is_platform_impl: false,
    };
}

// crates.io/muda@0.22.2 context_menu::as_menu_unchecked (fn, 183 LOC)
pub fn mudaSym01_ContextMenu_AsMenuUnchecked(): MudaSymbolEntry {
    return MudaSymbolEntry {
        module_path: "context_menu",
        item_kind: "fn",
        symbol_name: "as_menu_unchecked",
        upstream_file_loc: 183,
        is_platform_impl: false,
    };
}

// crates.io/muda@0.22.2 context_menu::as_submenu (fn, 183 LOC)
pub fn mudaSym01_ContextMenu_AsSubmenu(): MudaSymbolEntry {
    return MudaSymbolEntry {
        module_path: "context_menu",
        item_kind: "fn",
        symbol_name: "as_submenu",
        upstream_file_loc: 183,
        is_platform_impl: false,
    };
}

// crates.io/muda@0.22.2 context_menu::as_submenu_unchecked (fn, 183 LOC)
pub fn mudaSym01_ContextMenu_AsSubmenuUnchecked(): MudaSymbolEntry {
    return MudaSymbolEntry {
        module_path: "context_menu",
        item_kind: "fn",
        symbol_name: "as_submenu_unchecked",
        upstream_file_loc: 183,
        is_platform_impl: false,
    };
}

// crates.io/muda@0.22.2 context_menu::snapshot_handle (fn, 183 LOC)
pub fn mudaSym01_ContextMenu_SnapshotHandle(): MudaSymbolEntry {
    return MudaSymbolEntry {
        module_path: "context_menu",
        item_kind: "fn",
        symbol_name: "snapshot_handle",
        upstream_file_loc: 183,
        is_platform_impl: false,
    };
}

// crates.io/muda@0.22.2 error::Error (enum, 76 LOC)
pub fn mudaSym01_Error_Error(): MudaSymbolEntry {
    return MudaSymbolEntry {
        module_path: "error",
        item_kind: "enum",
        symbol_name: "Error",
        upstream_file_loc: 76,
        is_platform_impl: false,
    };
}

// crates.io/muda@0.22.2 error::Result (type, 76 LOC)
pub fn mudaSym01_Error_Result(): MudaSymbolEntry {
    return MudaSymbolEntry {
        module_path: "error",
        item_kind: "type",
        symbol_name: "Result",
        upstream_file_loc: 76,
        is_platform_impl: false,
    };
}

// crates.io/muda@0.22.2 icon::Pixel (struct, 655 LOC)
pub fn mudaSym01_Icon_Pixel(): MudaSymbolEntry {
    return MudaSymbolEntry {
        module_path: "icon",
        item_kind: "struct",
        symbol_name: "Pixel",
        upstream_file_loc: 655,
        is_platform_impl: false,
    };
}

// crates.io/muda@0.22.2 icon::PIXEL_SIZE (const, 655 LOC)
pub fn mudaSym01_Icon_PIXELSIZE(): MudaSymbolEntry {
    return MudaSymbolEntry {
        module_path: "icon",
        item_kind: "const",
        symbol_name: "PIXEL_SIZE",
        upstream_file_loc: 655,
        is_platform_impl: false,
    };
}

// crates.io/muda@0.22.2 icon::BadIcon (enum, 655 LOC)
pub fn mudaSym01_Icon_BadIcon(): MudaSymbolEntry {
    return MudaSymbolEntry {
        module_path: "icon",
        item_kind: "enum",
        symbol_name: "BadIcon",
        upstream_file_loc: 655,
        is_platform_impl: false,
    };
}

// crates.io/muda@0.22.2 icon::fmt (fn, 655 LOC)
pub fn mudaSym01_Icon_Fmt(): MudaSymbolEntry {
    return MudaSymbolEntry {
        module_path: "icon",
        item_kind: "fn",
        symbol_name: "fmt",
        upstream_file_loc: 655,
        is_platform_impl: false,
    };
}

// crates.io/muda@0.22.2 icon::source (fn, 655 LOC)
pub fn mudaSym01_Icon_Source(): MudaSymbolEntry {
    return MudaSymbolEntry {
        module_path: "icon",
        item_kind: "fn",
        symbol_name: "source",
        upstream_file_loc: 655,
        is_platform_impl: false,
    };
}

// crates.io/muda@0.22.2 icon::RgbaIcon (struct, 655 LOC)
pub fn mudaSym01_Icon_RgbaIcon(): MudaSymbolEntry {
    return MudaSymbolEntry {
        module_path: "icon",
        item_kind: "struct",
        symbol_name: "RgbaIcon",
        upstream_file_loc: 655,
        is_platform_impl: false,
    };
}

// crates.io/muda@0.22.2 icon::NoIcon (struct, 655 LOC)
pub fn mudaSym01_Icon_NoIcon(): MudaSymbolEntry {
    return MudaSymbolEntry {
        module_path: "icon",
        item_kind: "struct",
        symbol_name: "NoIcon",
        upstream_file_loc: 655,
        is_platform_impl: false,
    };
}

// crates.io/muda@0.22.2 icon::from_rgba (fn, 655 LOC)
pub fn mudaSym01_Icon_FromRgba(): MudaSymbolEntry {
    return MudaSymbolEntry {
        module_path: "icon",
        item_kind: "fn",
        symbol_name: "from_rgba",
        upstream_file_loc: 655,
        is_platform_impl: false,
    };
}

// crates.io/muda@0.22.2 icon::Icon (struct, 655 LOC)
pub fn mudaSym01_Icon_Icon(): MudaSymbolEntry {
    return MudaSymbolEntry {
        module_path: "icon",
        item_kind: "struct",
        symbol_name: "Icon",
        upstream_file_loc: 655,
        is_platform_impl: false,
    };
}

// crates.io/muda@0.22.2 icon::from_path (fn, 655 LOC)
pub fn mudaSym01_Icon_FromPath(): MudaSymbolEntry {
    return MudaSymbolEntry {
        module_path: "icon",
        item_kind: "fn",
        symbol_name: "from_path",
        upstream_file_loc: 655,
        is_platform_impl: false,
    };
}

// crates.io/muda@0.22.2 icon::from_resource (fn, 655 LOC)
pub fn mudaSym01_Icon_FromResource(): MudaSymbolEntry {
    return MudaSymbolEntry {
        module_path: "icon",
        item_kind: "fn",
        symbol_name: "from_resource",
        upstream_file_loc: 655,
        is_platform_impl: false,
    };
}

// crates.io/muda@0.22.2 icon::NativeIcon (enum, 655 LOC)
pub fn mudaSym01_Icon_NativeIcon(): MudaSymbolEntry {
    return MudaSymbolEntry {
        module_path: "icon",
        item_kind: "enum",
        symbol_name: "NativeIcon",
        upstream_file_loc: 655,
        is_platform_impl: false,
    };
}

// crates.io/muda@0.22.2 icon::from_id (fn, 655 LOC)
pub fn mudaSym01_Icon_FromId(): MudaSymbolEntry {
    return MudaSymbolEntry {
        module_path: "icon",
        item_kind: "fn",
        symbol_name: "from_id",
        upstream_file_loc: 655,
        is_platform_impl: false,
    };
}

// crates.io/muda@0.22.2 icon::from_name (fn, 655 LOC)
pub fn mudaSym01_Icon_FromName(): MudaSymbolEntry {
    return MudaSymbolEntry {
        module_path: "icon",
        item_kind: "fn",
        symbol_name: "from_name",
        upstream_file_loc: 655,
        is_platform_impl: false,
    };
}

// crates.io/muda@0.22.2 icon::from (fn, 655 LOC)
pub fn mudaSym01_Icon_From(): MudaSymbolEntry {
    return MudaSymbolEntry {
        module_path: "icon",
        item_kind: "fn",
        symbol_name: "from",
        upstream_file_loc: 655,
        is_platform_impl: false,
    };
}

// crates.io/muda@0.22.2 icon::freedesktop_name (fn, 655 LOC)
pub fn mudaSym01_Icon_FreedesktopName(): MudaSymbolEntry {
    return MudaSymbolEntry {
        module_path: "icon",
        item_kind: "fn",
        symbol_name: "freedesktop_name",
        upstream_file_loc: 655,
        is_platform_impl: false,
    };
}

// crates.io/muda@0.22.2 icon::stock_icon_id (fn, 655 LOC)
pub fn mudaSym01_Icon_StockIconId(): MudaSymbolEntry {
    return MudaSymbolEntry {
        module_path: "icon",
        item_kind: "fn",
        symbol_name: "stock_icon_id",
        upstream_file_loc: 655,
        is_platform_impl: false,
    };
}

// crates.io/muda@0.22.2 icon::to_hicon (fn, 655 LOC)
pub fn mudaSym01_Icon_ToHicon(): MudaSymbolEntry {
    return MudaSymbolEntry {
        module_path: "icon",
        item_kind: "fn",
        symbol_name: "to_hicon",
        upstream_file_loc: 655,
        is_platform_impl: false,
    };
}

// crates.io/muda@0.22.2 icon::appkit_name (fn, 655 LOC)
pub fn mudaSym01_Icon_AppkitName(): MudaSymbolEntry {
    return MudaSymbolEntry {
        module_path: "icon",
        item_kind: "fn",
        symbol_name: "appkit_name",
        upstream_file_loc: 655,
        is_platform_impl: false,
    };
}

// crates.io/muda@0.22.2 icon::sf_symbol_name (fn, 655 LOC)
pub fn mudaSym01_Icon_SfSymbolName(): MudaSymbolEntry {
    return MudaSymbolEntry {
        module_path: "icon",
        item_kind: "fn",
        symbol_name: "sf_symbol_name",
        upstream_file_loc: 655,
        is_platform_impl: false,
    };
}

// crates.io/muda@0.22.2 icon::to_nsimage (fn, 655 LOC)
pub fn mudaSym01_Icon_ToNsimage(): MudaSymbolEntry {
    return MudaSymbolEntry {
        module_path: "icon",
        item_kind: "fn",
        symbol_name: "to_nsimage",
        upstream_file_loc: 655,
        is_platform_impl: false,
    };
}

// crates.io/muda@0.22.2 icon::named_img (fn, 655 LOC)
pub fn mudaSym01_Icon_NamedImg(): MudaSymbolEntry {
    return MudaSymbolEntry {
        module_path: "icon",
        item_kind: "fn",
        symbol_name: "named_img",
        upstream_file_loc: 655,
        is_platform_impl: false,
    };
}

// crates.io/muda@0.22.2 menu_event::MenuEvent (struct, 114 LOC)
pub fn mudaSym01_MenuEvent_MenuEvent(): MudaSymbolEntry {
    return MudaSymbolEntry {
        module_path: "menu_event",
        item_kind: "struct",
        symbol_name: "MenuEvent",
        upstream_file_loc: 114,
        is_platform_impl: false,
    };
}

// crates.io/muda@0.22.2 menu_event::MenuEventReceiver (type, 114 LOC)
pub fn mudaSym01_MenuEvent_MenuEventReceiver(): MudaSymbolEntry {
    return MudaSymbolEntry {
        module_path: "menu_event",
        item_kind: "type",
        symbol_name: "MenuEventReceiver",
        upstream_file_loc: 114,
        is_platform_impl: false,
    };
}

// crates.io/muda@0.22.2 menu_event::MenuEventHandler (type, 114 LOC)
pub fn mudaSym01_MenuEvent_MenuEventHandler(): MudaSymbolEntry {
    return MudaSymbolEntry {
        module_path: "menu_event",
        item_kind: "type",
        symbol_name: "MenuEventHandler",
        upstream_file_loc: 114,
        is_platform_impl: false,
    };
}

// crates.io/muda@0.22.2 menu_event::MENU_CHANNEL (static, 114 LOC)
pub fn mudaSym01_MenuEvent_MENUCHANNEL(): MudaSymbolEntry {
    return MudaSymbolEntry {
        module_path: "menu_event",
        item_kind: "static",
        symbol_name: "MENU_CHANNEL",
        upstream_file_loc: 114,
        is_platform_impl: false,
    };
}

// crates.io/muda@0.22.2 menu_event::MENU_EVENT_HANDLER (static, 114 LOC)
pub fn mudaSym01_MenuEvent_MENUEVENTHANDLER(): MudaSymbolEntry {
    return MudaSymbolEntry {
        module_path: "menu_event",
        item_kind: "static",
        symbol_name: "MENU_EVENT_HANDLER",
        upstream_file_loc: 114,
        is_platform_impl: false,
    };
}

// crates.io/muda@0.22.2 menu_event::id (fn, 114 LOC)
pub fn mudaSym01_MenuEvent_Id(): MudaSymbolEntry {
    return MudaSymbolEntry {
        module_path: "menu_event",
        item_kind: "fn",
        symbol_name: "id",
        upstream_file_loc: 114,
        is_platform_impl: false,
    };
}

// crates.io/muda@0.22.2 menu_event::receiver (fn, 114 LOC)
pub fn mudaSym01_MenuEvent_Receiver(): MudaSymbolEntry {
    return MudaSymbolEntry {
        module_path: "menu_event",
        item_kind: "fn",
        symbol_name: "receiver",
        upstream_file_loc: 114,
        is_platform_impl: false,
    };
}

// crates.io/muda@0.22.2 menu_event::set_event_handler (fn, 114 LOC)
pub fn mudaSym01_MenuEvent_SetEventHandler(): MudaSymbolEntry {
    return MudaSymbolEntry {
        module_path: "menu_event",
        item_kind: "fn",
        symbol_name: "set_event_handler",
        upstream_file_loc: 114,
        is_platform_impl: false,
    };
}

// crates.io/muda@0.22.2 menu_event::send (fn, 114 LOC)
pub fn mudaSym01_MenuEvent_Send(): MudaSymbolEntry {
    return MudaSymbolEntry {
        module_path: "menu_event",
        item_kind: "fn",
        symbol_name: "send",
        upstream_file_loc: 114,
        is_platform_impl: false,
    };
}

// crates.io/muda@0.22.2 menu_id::MenuId (struct, 70 LOC)
pub fn mudaSym01_MenuId_MenuId(): MudaSymbolEntry {
    return MudaSymbolEntry {
        module_path: "menu_id",
        item_kind: "struct",
        symbol_name: "MenuId",
        upstream_file_loc: 70,
        is_platform_impl: false,
    };
}

// crates.io/muda@0.22.2 menu_id::new (fn, 70 LOC)
pub fn mudaSym01_MenuId_New(): MudaSymbolEntry {
    return MudaSymbolEntry {
        module_path: "menu_id",
        item_kind: "fn",
        symbol_name: "new",
        upstream_file_loc: 70,
        is_platform_impl: false,
    };
}

// crates.io/muda@0.22.2 menu_id::as_ref (fn, 70 LOC)
pub fn mudaSym01_MenuId_AsRef(): MudaSymbolEntry {
    return MudaSymbolEntry {
        module_path: "menu_id",
        item_kind: "fn",
        symbol_name: "as_ref",
        upstream_file_loc: 70,
        is_platform_impl: false,
    };
}

// crates.io/muda@0.22.2 menu_id::from (fn, 70 LOC)
pub fn mudaSym01_MenuId_From(): MudaSymbolEntry {
    return MudaSymbolEntry {
        module_path: "menu_id",
        item_kind: "fn",
        symbol_name: "from",
        upstream_file_loc: 70,
        is_platform_impl: false,
    };
}

// crates.io/muda@0.22.2 menu_id::Err (type, 70 LOC)
pub fn mudaSym01_MenuId_Err(): MudaSymbolEntry {
    return MudaSymbolEntry {
        module_path: "menu_id",
        item_kind: "type",
        symbol_name: "Err",
        upstream_file_loc: 70,
        is_platform_impl: false,
    };
}

// crates.io/muda@0.22.2 menu_id::from_str (fn, 70 LOC)
pub fn mudaSym01_MenuId_FromStr(): MudaSymbolEntry {
    return MudaSymbolEntry {
        module_path: "menu_id",
        item_kind: "fn",
        symbol_name: "from_str",
        upstream_file_loc: 70,
        is_platform_impl: false,
    };
}

// crates.io/muda@0.22.2 menu_id::eq (fn, 70 LOC)
pub fn mudaSym01_MenuId_Eq(): MudaSymbolEntry {
    return MudaSymbolEntry {
        module_path: "menu_id",
        item_kind: "fn",
        symbol_name: "eq",
        upstream_file_loc: 70,
        is_platform_impl: false,
    };
}

// crates.io/muda@0.22.2 sealed::Sealed (trait, 5 LOC)
pub fn mudaSym01_Sealed_Sealed(): MudaSymbolEntry {
    return MudaSymbolEntry {
        module_path: "sealed",
        item_kind: "trait",
        symbol_name: "Sealed",
        upstream_file_loc: 5,
        is_platform_impl: false,
    };
}

// crates.io/muda@0.22.2 snapshot::MenuChangeEvent (struct, 370 LOC)
pub fn mudaSym01_Snapshot_MenuChangeEvent(): MudaSymbolEntry {
    return MudaSymbolEntry {
        module_path: "snapshot",
        item_kind: "struct",
        symbol_name: "MenuChangeEvent",
        upstream_file_loc: 370,
        is_platform_impl: false,
    };
}

// crates.io/muda@0.22.2 snapshot::MenuChangeEventReceiver (type, 370 LOC)
pub fn mudaSym01_Snapshot_MenuChangeEventReceiver(): MudaSymbolEntry {
    return MudaSymbolEntry {
        module_path: "snapshot",
        item_kind: "type",
        symbol_name: "MenuChangeEventReceiver",
        upstream_file_loc: 370,
        is_platform_impl: false,
    };
}

// crates.io/muda@0.22.2 snapshot::MENU_CHANGE_CHANNEL (static, 370 LOC)
pub fn mudaSym01_Snapshot_MENUCHANGECHANNEL(): MudaSymbolEntry {
    return MudaSymbolEntry {
        module_path: "snapshot",
        item_kind: "static",
        symbol_name: "MENU_CHANGE_CHANNEL",
        upstream_file_loc: 370,
        is_platform_impl: false,
    };
}

// crates.io/muda@0.22.2 snapshot::receiver (fn, 370 LOC)
pub fn mudaSym01_Snapshot_Receiver(): MudaSymbolEntry {
    return MudaSymbolEntry {
        module_path: "snapshot",
        item_kind: "fn",
        symbol_name: "receiver",
        upstream_file_loc: 370,
        is_platform_impl: false,
    };
}

// crates.io/muda@0.22.2 snapshot::send (fn, 370 LOC)
pub fn mudaSym01_Snapshot_Send(): MudaSymbolEntry {
    return MudaSymbolEntry {
        module_path: "snapshot",
        item_kind: "fn",
        symbol_name: "send",
        upstream_file_loc: 370,
        is_platform_impl: false,
    };
}

// crates.io/muda@0.22.2 snapshot::UnsafeSend (struct, 370 LOC)
pub fn mudaSym01_Snapshot_UnsafeSend(): MudaSymbolEntry {
    return MudaSymbolEntry {
        module_path: "snapshot",
        item_kind: "struct",
        symbol_name: "UnsafeSend",
        upstream_file_loc: 370,
        is_platform_impl: false,
    };
}

// crates.io/muda@0.22.2 snapshot::UnsafeSendDrop (struct, 370 LOC)
pub fn mudaSym01_Snapshot_UnsafeSendDrop(): MudaSymbolEntry {
    return MudaSymbolEntry {
        module_path: "snapshot",
        item_kind: "struct",
        symbol_name: "UnsafeSendDrop",
        upstream_file_loc: 370,
        is_platform_impl: false,
    };
}

// crates.io/muda@0.22.2 snapshot::new (fn, 370 LOC)
pub fn mudaSym01_Snapshot_New(): MudaSymbolEntry {
    return MudaSymbolEntry {
        module_path: "snapshot",
        item_kind: "fn",
        symbol_name: "new",
        upstream_file_loc: 370,
        is_platform_impl: false,
    };
}

// crates.io/muda@0.22.2 snapshot::local (fn, 370 LOC)
pub fn mudaSym01_Snapshot_Local(): MudaSymbolEntry {
    return MudaSymbolEntry {
        module_path: "snapshot",
        item_kind: "fn",
        symbol_name: "local",
        upstream_file_loc: 370,
        is_platform_impl: false,
    };
}

// crates.io/muda@0.22.2 snapshot::drop (fn, 370 LOC)
pub fn mudaSym01_Snapshot_Drop(): MudaSymbolEntry {
    return MudaSymbolEntry {
        module_path: "snapshot",
        item_kind: "fn",
        symbol_name: "drop",
        upstream_file_loc: 370,
        is_platform_impl: false,
    };
}

// crates.io/muda@0.22.2 snapshot::MenuSnapshotHandle (struct, 370 LOC)
pub fn mudaSym01_Snapshot_MenuSnapshotHandle(): MudaSymbolEntry {
    return MudaSymbolEntry {
        module_path: "snapshot",
        item_kind: "struct",
        symbol_name: "MenuSnapshotHandle",
        upstream_file_loc: 370,
        is_platform_impl: false,
    };
}

// crates.io/muda@0.22.2 snapshot::MenuSnapshotSource (enum, 370 LOC)
pub fn mudaSym01_Snapshot_MenuSnapshotSource(): MudaSymbolEntry {
    return MudaSymbolEntry {
        module_path: "snapshot",
        item_kind: "enum",
        symbol_name: "MenuSnapshotSource",
        upstream_file_loc: 370,
        is_platform_impl: false,
    };
}

// crates.io/muda@0.22.2 snapshot::MenuItemSnapshot (struct, 370 LOC)
pub fn mudaSym01_Snapshot_MenuItemSnapshot(): MudaSymbolEntry {
    return MudaSymbolEntry {
        module_path: "snapshot",
        item_kind: "struct",
        symbol_name: "MenuItemSnapshot",
        upstream_file_loc: 370,
        is_platform_impl: false,
    };
}

// crates.io/muda@0.22.2 snapshot::SubmenuSnapshot (struct, 370 LOC)
pub fn mudaSym01_Snapshot_SubmenuSnapshot(): MudaSymbolEntry {
    return MudaSymbolEntry {
        module_path: "snapshot",
        item_kind: "struct",
        symbol_name: "SubmenuSnapshot",
        upstream_file_loc: 370,
        is_platform_impl: false,
    };
}

// crates.io/muda@0.22.2 snapshot::PredefinedMenuItemSnapshot (struct, 370 LOC)
pub fn mudaSym01_Snapshot_PredefinedMenuItemSnapshot(): MudaSymbolEntry {
    return MudaSymbolEntry {
        module_path: "snapshot",
        item_kind: "struct",
        symbol_name: "PredefinedMenuItemSnapshot",
        upstream_file_loc: 370,
        is_platform_impl: false,
    };
}

// crates.io/muda@0.22.2 snapshot::CheckMenuItemSnapshot (struct, 370 LOC)
pub fn mudaSym01_Snapshot_CheckMenuItemSnapshot(): MudaSymbolEntry {
    return MudaSymbolEntry {
        module_path: "snapshot",
        item_kind: "struct",
        symbol_name: "CheckMenuItemSnapshot",
        upstream_file_loc: 370,
        is_platform_impl: false,
    };
}

// crates.io/muda@0.22.2 snapshot::IconMenuItemSnapshot (struct, 370 LOC)
pub fn mudaSym01_Snapshot_IconMenuItemSnapshot(): MudaSymbolEntry {
    return MudaSymbolEntry {
        module_path: "snapshot",
        item_kind: "struct",
        symbol_name: "IconMenuItemSnapshot",
        upstream_file_loc: 370,
        is_platform_impl: false,
    };
}

// crates.io/muda@0.22.2 snapshot::MenuItemKindSnapshot (enum, 370 LOC)
pub fn mudaSym01_Snapshot_MenuItemKindSnapshot(): MudaSymbolEntry {
    return MudaSymbolEntry {
        module_path: "snapshot",
        item_kind: "enum",
        symbol_name: "MenuItemKindSnapshot",
        upstream_file_loc: 370,
        is_platform_impl: false,
    };
}

// crates.io/muda@0.22.2 snapshot::SnapshotIcon (enum, 370 LOC)
pub fn mudaSym01_Snapshot_SnapshotIcon(): MudaSymbolEntry {
    return MudaSymbolEntry {
        module_path: "snapshot",
        item_kind: "enum",
        symbol_name: "SnapshotIcon",
        upstream_file_loc: 370,
        is_platform_impl: false,
    };
}

// crates.io/muda@0.22.2 snapshot::from_menu (fn, 370 LOC)
pub fn mudaSym01_Snapshot_FromMenu(): MudaSymbolEntry {
    return MudaSymbolEntry {
        module_path: "snapshot",
        item_kind: "fn",
        symbol_name: "from_menu",
        upstream_file_loc: 370,
        is_platform_impl: false,
    };
}

// crates.io/muda@0.22.2 snapshot::from_submenu (fn, 370 LOC)
pub fn mudaSym01_Snapshot_FromSubmenu(): MudaSymbolEntry {
    return MudaSymbolEntry {
        module_path: "snapshot",
        item_kind: "fn",
        symbol_name: "from_submenu",
        upstream_file_loc: 370,
        is_platform_impl: false,
    };
}

// crates.io/muda@0.22.2 snapshot::items (fn, 370 LOC)
pub fn mudaSym01_Snapshot_Items(): MudaSymbolEntry {
    return MudaSymbolEntry {
        module_path: "snapshot",
        item_kind: "fn",
        symbol_name: "items",
        upstream_file_loc: 370,
        is_platform_impl: false,
    };
}

// crates.io/muda@0.22.2 snapshot::text (fn, 370 LOC)
pub fn mudaSym01_Snapshot_Text(): MudaSymbolEntry {
    return MudaSymbolEntry {
        module_path: "snapshot",
        item_kind: "fn",
        symbol_name: "text",
        upstream_file_loc: 370,
        is_platform_impl: false,
    };
}

// crates.io/muda@0.22.2 snapshot::is_enabled (fn, 370 LOC)
pub fn mudaSym01_Snapshot_IsEnabled(): MudaSymbolEntry {
    return MudaSymbolEntry {
        module_path: "snapshot",
        item_kind: "fn",
        symbol_name: "is_enabled",
        upstream_file_loc: 370,
        is_platform_impl: false,
    };
}

// crates.io/muda@0.22.2 snapshot::icon (fn, 370 LOC)
pub fn mudaSym01_Snapshot_Icon(): MudaSymbolEntry {
    return MudaSymbolEntry {
        module_path: "snapshot",
        item_kind: "fn",
        symbol_name: "icon",
        upstream_file_loc: 370,
        is_platform_impl: false,
    };
}

// crates.io/muda@0.22.2 snapshot::is_separator (fn, 370 LOC)
pub fn mudaSym01_Snapshot_IsSeparator(): MudaSymbolEntry {
    return MudaSymbolEntry {
        module_path: "snapshot",
        item_kind: "fn",
        symbol_name: "is_separator",
        upstream_file_loc: 370,
        is_platform_impl: false,
    };
}

// crates.io/muda@0.22.2 snapshot::is_checked (fn, 370 LOC)
pub fn mudaSym01_Snapshot_IsChecked(): MudaSymbolEntry {
    return MudaSymbolEntry {
        module_path: "snapshot",
        item_kind: "fn",
        symbol_name: "is_checked",
        upstream_file_loc: 370,
        is_platform_impl: false,
    };
}

// crates.io/muda@0.22.2 snapshot::from (fn, 370 LOC)
pub fn mudaSym01_Snapshot_From(): MudaSymbolEntry {
    return MudaSymbolEntry {
        module_path: "snapshot",
        item_kind: "fn",
        symbol_name: "from",
        upstream_file_loc: 370,
        is_platform_impl: false,
    };
}

// crates.io/muda@0.22.2 state_cell::StateCell (struct, 145 LOC)
pub fn mudaSym01_StateCell_StateCell(): MudaSymbolEntry {
    return MudaSymbolEntry {
        module_path: "state_cell",
        item_kind: "struct",
        symbol_name: "StateCell",
        upstream_file_loc: 145,
        is_platform_impl: false,
    };
}

// crates.io/muda@0.22.2 state_cell::WeakStateCell (struct, 145 LOC)
pub fn mudaSym01_StateCell_WeakStateCell(): MudaSymbolEntry {
    return MudaSymbolEntry {
        module_path: "state_cell",
        item_kind: "struct",
        symbol_name: "WeakStateCell",
        upstream_file_loc: 145,
        is_platform_impl: false,
    };
}

// crates.io/muda@0.22.2 state_cell::StateRef (struct, 145 LOC)
pub fn mudaSym01_StateCell_StateRef(): MudaSymbolEntry {
    return MudaSymbolEntry {
        module_path: "state_cell",
        item_kind: "struct",
        symbol_name: "StateRef",
        upstream_file_loc: 145,
        is_platform_impl: false,
    };
}

// crates.io/muda@0.22.2 state_cell::StateRefMut (struct, 145 LOC)
pub fn mudaSym01_StateCell_StateRefMut(): MudaSymbolEntry {
    return MudaSymbolEntry {
        module_path: "state_cell",
        item_kind: "struct",
        symbol_name: "StateRefMut",
        upstream_file_loc: 145,
        is_platform_impl: false,
    };
}

// crates.io/muda@0.22.2 state_cell::clone (fn, 145 LOC)
pub fn mudaSym01_StateCell_Clone(): MudaSymbolEntry {
    return MudaSymbolEntry {
        module_path: "state_cell",
        item_kind: "fn",
        symbol_name: "clone",
        upstream_file_loc: 145,
        is_platform_impl: false,
    };
}

// crates.io/muda@0.22.2 state_cell::new (fn, 145 LOC)
pub fn mudaSym01_StateCell_New(): MudaSymbolEntry {
    return MudaSymbolEntry {
        module_path: "state_cell",
        item_kind: "fn",
        symbol_name: "new",
        upstream_file_loc: 145,
        is_platform_impl: false,
    };
}

// crates.io/muda@0.22.2 state_cell::borrow (fn, 145 LOC)
pub fn mudaSym01_StateCell_Borrow(): MudaSymbolEntry {
    return MudaSymbolEntry {
        module_path: "state_cell",
        item_kind: "fn",
        symbol_name: "borrow",
        upstream_file_loc: 145,
        is_platform_impl: false,
    };
}

// crates.io/muda@0.22.2 state_cell::borrow_mut (fn, 145 LOC)
pub fn mudaSym01_StateCell_BorrowMut(): MudaSymbolEntry {
    return MudaSymbolEntry {
        module_path: "state_cell",
        item_kind: "fn",
        symbol_name: "borrow_mut",
        upstream_file_loc: 145,
        is_platform_impl: false,
    };
}

// crates.io/muda@0.22.2 state_cell::downgrade (fn, 145 LOC)
pub fn mudaSym01_StateCell_Downgrade(): MudaSymbolEntry {
    return MudaSymbolEntry {
        module_path: "state_cell",
        item_kind: "fn",
        symbol_name: "downgrade",
        upstream_file_loc: 145,
        is_platform_impl: false,
    };
}

// crates.io/muda@0.22.2 state_cell::ptr_eq (fn, 145 LOC)
pub fn mudaSym01_StateCell_PtrEq(): MudaSymbolEntry {
    return MudaSymbolEntry {
        module_path: "state_cell",
        item_kind: "fn",
        symbol_name: "ptr_eq",
        upstream_file_loc: 145,
        is_platform_impl: false,
    };
}

// crates.io/muda@0.22.2 state_cell::upgrade (fn, 145 LOC)
pub fn mudaSym01_StateCell_Upgrade(): MudaSymbolEntry {
    return MudaSymbolEntry {
        module_path: "state_cell",
        item_kind: "fn",
        symbol_name: "upgrade",
        upstream_file_loc: 145,
        is_platform_impl: false,
    };
}

// crates.io/muda@0.22.2 state_cell::Target (type, 145 LOC)
pub fn mudaSym01_StateCell_Target(): MudaSymbolEntry {
    return MudaSymbolEntry {
        module_path: "state_cell",
        item_kind: "type",
        symbol_name: "Target",
        upstream_file_loc: 145,
        is_platform_impl: false,
    };
}

// crates.io/muda@0.22.2 state_cell::deref (fn, 145 LOC)
pub fn mudaSym01_StateCell_Deref(): MudaSymbolEntry {
    return MudaSymbolEntry {
        module_path: "state_cell",
        item_kind: "fn",
        symbol_name: "deref",
        upstream_file_loc: 145,
        is_platform_impl: false,
    };
}

// crates.io/muda@0.22.2 state_cell::deref_mut (fn, 145 LOC)
pub fn mudaSym01_StateCell_DerefMut(): MudaSymbolEntry {
    return MudaSymbolEntry {
        module_path: "state_cell",
        item_kind: "fn",
        symbol_name: "deref_mut",
        upstream_file_loc: 145,
        is_platform_impl: false,
    };
}

// crates.io/muda@0.22.2 state_cell::drop (fn, 145 LOC)
pub fn mudaSym01_StateCell_Drop(): MudaSymbolEntry {
    return MudaSymbolEntry {
        module_path: "state_cell",
        item_kind: "fn",
        symbol_name: "drop",
        upstream_file_loc: 145,
        is_platform_impl: false,
    };
}

// crates.io/muda@0.22.2 util::AddOp (enum, 74 LOC)
pub fn mudaSym01_Util_AddOp(): MudaSymbolEntry {
    return MudaSymbolEntry {
        module_path: "util",
        item_kind: "enum",
        symbol_name: "AddOp",
        upstream_file_loc: 74,
        is_platform_impl: false,
    };
}

// crates.io/muda@0.22.2 util::ID_COUNTER (static, 74 LOC)
pub fn mudaSym01_Util_IDCOUNTER(): MudaSymbolEntry {
    return MudaSymbolEntry {
        module_path: "util",
        item_kind: "static",
        symbol_name: "ID_COUNTER",
        upstream_file_loc: 74,
        is_platform_impl: false,
    };
}

pub const MUDA_PARITY_01_COUNT: usize = 118;
