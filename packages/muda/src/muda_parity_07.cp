// Upstream crates.io/muda@0.22.2 API & platform parity module 07/08
const std = @import("std");
import { MudaSymbolEntry } from "./muda_parity_01.cp";

// crates.io/muda@0.22.2 platform_impl::ios::set_checked (fn, 1107 LOC)
pub fn mudaSym07_PlatformImplIos_SetChecked(): MudaSymbolEntry {
    return MudaSymbolEntry {
        module_path: "platform_impl::ios",
        item_kind: "fn",
        symbol_name: "set_checked",
        upstream_file_loc: 1107,
        is_platform_impl: true,
    };
}

// crates.io/muda@0.22.2 platform_impl::ios::set_icon (fn, 1107 LOC)
pub fn mudaSym07_PlatformImplIos_SetIcon(): MudaSymbolEntry {
    return MudaSymbolEntry {
        module_path: "platform_impl::ios",
        item_kind: "fn",
        symbol_name: "set_icon",
        upstream_file_loc: 1107,
        is_platform_impl: true,
    };
}

// crates.io/muda@0.22.2 platform_impl::ios::touch_location::LastTouch (struct, 155 LOC)
pub fn mudaSym07_PlatformImplIosTouchLocation_LastTouch(): MudaSymbolEntry {
    return MudaSymbolEntry {
        module_path: "platform_impl::ios::touch_location",
        item_kind: "struct",
        symbol_name: "LastTouch",
        upstream_file_loc: 155,
        is_platform_impl: true,
    };
}

// crates.io/muda@0.22.2 platform_impl::ios::touch_location::TouchLocationRecorder (struct, 155 LOC)
pub fn mudaSym07_PlatformImplIosTouchLocation_TouchLocationRecorder(): MudaSymbolEntry {
    return MudaSymbolEntry {
        module_path: "platform_impl::ios::touch_location",
        item_kind: "struct",
        symbol_name: "TouchLocationRecorder",
        upstream_file_loc: 155,
        is_platform_impl: true,
    };
}

// crates.io/muda@0.22.2 platform_impl::ios::touch_location::touches_began (fn, 155 LOC)
pub fn mudaSym07_PlatformImplIosTouchLocation_TouchesBegan(): MudaSymbolEntry {
    return MudaSymbolEntry {
        module_path: "platform_impl::ios::touch_location",
        item_kind: "fn",
        symbol_name: "touches_began",
        upstream_file_loc: 155,
        is_platform_impl: true,
    };
}

// crates.io/muda@0.22.2 platform_impl::ios::touch_location::new (fn, 155 LOC)
pub fn mudaSym07_PlatformImplIosTouchLocation_New(): MudaSymbolEntry {
    return MudaSymbolEntry {
        module_path: "platform_impl::ios::touch_location",
        item_kind: "fn",
        symbol_name: "new",
        upstream_file_loc: 155,
        is_platform_impl: true,
    };
}

// crates.io/muda@0.22.2 platform_impl::ios::touch_location::track_touches (fn, 155 LOC)
pub fn mudaSym07_PlatformImplIosTouchLocation_TrackTouches(): MudaSymbolEntry {
    return MudaSymbolEntry {
        module_path: "platform_impl::ios::touch_location",
        item_kind: "fn",
        symbol_name: "track_touches",
        upstream_file_loc: 155,
        is_platform_impl: true,
    };
}

// crates.io/muda@0.22.2 platform_impl::ios::touch_location::recorder (fn, 155 LOC)
pub fn mudaSym07_PlatformImplIosTouchLocation_Recorder(): MudaSymbolEntry {
    return MudaSymbolEntry {
        module_path: "platform_impl::ios::touch_location",
        item_kind: "fn",
        symbol_name: "recorder",
        upstream_file_loc: 155,
        is_platform_impl: true,
    };
}

// crates.io/muda@0.22.2 platform_impl::ios::touch_location::add_recorder (fn, 155 LOC)
pub fn mudaSym07_PlatformImplIosTouchLocation_AddRecorder(): MudaSymbolEntry {
    return MudaSymbolEntry {
        module_path: "platform_impl::ios::touch_location",
        item_kind: "fn",
        symbol_name: "add_recorder",
        upstream_file_loc: 155,
        is_platform_impl: true,
    };
}

// crates.io/muda@0.22.2 platform_impl::ios::touch_location::MAX_TOUCH_AGE (const, 155 LOC)
pub fn mudaSym07_PlatformImplIosTouchLocation_MAXTOUCHAGE(): MudaSymbolEntry {
    return MudaSymbolEntry {
        module_path: "platform_impl::ios::touch_location",
        item_kind: "const",
        symbol_name: "MAX_TOUCH_AGE",
        upstream_file_loc: 155,
        is_platform_impl: true,
    };
}

// crates.io/muda@0.22.2 platform_impl::ios::touch_location::last_touch_location (fn, 155 LOC)
pub fn mudaSym07_PlatformImplIosTouchLocation_LastTouchLocation(): MudaSymbolEntry {
    return MudaSymbolEntry {
        module_path: "platform_impl::ios::touch_location",
        item_kind: "fn",
        symbol_name: "last_touch_location",
        upstream_file_loc: 155,
        is_platform_impl: true,
    };
}

// crates.io/muda@0.22.2 platform_impl::macos::icon::PlatformIcon (struct, 68 LOC)
pub fn mudaSym07_PlatformImplMacosIcon_PlatformIcon(): MudaSymbolEntry {
    return MudaSymbolEntry {
        module_path: "platform_impl::macos::icon",
        item_kind: "struct",
        symbol_name: "PlatformIcon",
        upstream_file_loc: 68,
        is_platform_impl: true,
    };
}

// crates.io/muda@0.22.2 platform_impl::macos::icon::from_rgba (fn, 68 LOC)
pub fn mudaSym07_PlatformImplMacosIcon_FromRgba(): MudaSymbolEntry {
    return MudaSymbolEntry {
        module_path: "platform_impl::macos::icon",
        item_kind: "fn",
        symbol_name: "from_rgba",
        upstream_file_loc: 68,
        is_platform_impl: true,
    };
}

// crates.io/muda@0.22.2 platform_impl::macos::icon::get_size (fn, 68 LOC)
pub fn mudaSym07_PlatformImplMacosIcon_GetSize(): MudaSymbolEntry {
    return MudaSymbolEntry {
        module_path: "platform_impl::macos::icon",
        item_kind: "fn",
        symbol_name: "get_size",
        upstream_file_loc: 68,
        is_platform_impl: true,
    };
}

// crates.io/muda@0.22.2 platform_impl::macos::icon::to_png (fn, 68 LOC)
pub fn mudaSym07_PlatformImplMacosIcon_ToPng(): MudaSymbolEntry {
    return MudaSymbolEntry {
        module_path: "platform_impl::macos::icon",
        item_kind: "fn",
        symbol_name: "to_png",
        upstream_file_loc: 68,
        is_platform_impl: true,
    };
}

// crates.io/muda@0.22.2 platform_impl::macos::icon::to_nsimage (fn, 68 LOC)
pub fn mudaSym07_PlatformImplMacosIcon_ToNsimage(): MudaSymbolEntry {
    return MudaSymbolEntry {
        module_path: "platform_impl::macos::icon",
        item_kind: "fn",
        symbol_name: "to_nsimage",
        upstream_file_loc: 68,
        is_platform_impl: true,
    };
}

// crates.io/muda@0.22.2 platform_impl::macos::COUNTER (static, 1111 LOC)
pub fn mudaSym07_PlatformImplMacos_COUNTER(): MudaSymbolEntry {
    return MudaSymbolEntry {
        module_path: "platform_impl::macos",
        item_kind: "static",
        symbol_name: "COUNTER",
        upstream_file_loc: 1111,
        is_platform_impl: true,
    };
}

// crates.io/muda@0.22.2 platform_impl::macos::dispatch_on_main_thread (fn, 1111 LOC)
pub fn mudaSym07_PlatformImplMacos_DispatchOnMainThread(): MudaSymbolEntry {
    return MudaSymbolEntry {
        module_path: "platform_impl::macos",
        item_kind: "fn",
        symbol_name: "dispatch_on_main_thread",
        upstream_file_loc: 1111,
        is_platform_impl: true,
    };
}

// crates.io/muda@0.22.2 platform_impl::macos::run_predefined_action (fn, 1111 LOC)
pub fn mudaSym07_PlatformImplMacos_RunPredefinedAction(): MudaSymbolEntry {
    return MudaSymbolEntry {
        module_path: "platform_impl::macos",
        item_kind: "fn",
        symbol_name: "run_predefined_action",
        upstream_file_loc: 1111,
        is_platform_impl: true,
    };
}

// crates.io/muda@0.22.2 platform_impl::macos::NSAboutPanelOptionCopyright (const, 1111 LOC)
pub fn mudaSym07_PlatformImplMacos_NSAboutPanelOptionCopyright(): MudaSymbolEntry {
    return MudaSymbolEntry {
        module_path: "platform_impl::macos",
        item_kind: "const",
        symbol_name: "NSAboutPanelOptionCopyright",
        upstream_file_loc: 1111,
        is_platform_impl: true,
    };
}

// crates.io/muda@0.22.2 platform_impl::macos::MudaMenuDelegate (struct, 1111 LOC)
pub fn mudaSym07_PlatformImplMacos_MudaMenuDelegate(): MudaSymbolEntry {
    return MudaSymbolEntry {
        module_path: "platform_impl::macos",
        item_kind: "struct",
        symbol_name: "MudaMenuDelegate",
        upstream_file_loc: 1111,
        is_platform_impl: true,
    };
}

// crates.io/muda@0.22.2 platform_impl::macos::new (fn, 1111 LOC)
pub fn mudaSym07_PlatformImplMacos_New(): MudaSymbolEntry {
    return MudaSymbolEntry {
        module_path: "platform_impl::macos",
        item_kind: "fn",
        symbol_name: "new",
        upstream_file_loc: 1111,
        is_platform_impl: true,
    };
}

// crates.io/muda@0.22.2 platform_impl::macos::menu_id (fn, 1111 LOC)
pub fn mudaSym07_PlatformImplMacos_MenuId(): MudaSymbolEntry {
    return MudaSymbolEntry {
        module_path: "platform_impl::macos",
        item_kind: "fn",
        symbol_name: "menu_id",
        upstream_file_loc: 1111,
        is_platform_impl: true,
    };
}

// crates.io/muda@0.22.2 platform_impl::macos::NsMenuRef (struct, 1111 LOC)
pub fn mudaSym07_PlatformImplMacos_NsMenuRef(): MudaSymbolEntry {
    return MudaSymbolEntry {
        module_path: "platform_impl::macos",
        item_kind: "struct",
        symbol_name: "NsMenuRef",
        upstream_file_loc: 1111,
        is_platform_impl: true,
    };
}

// crates.io/muda@0.22.2 platform_impl::macos::fmt (fn, 1111 LOC)
pub fn mudaSym07_PlatformImplMacos_Fmt(): MudaSymbolEntry {
    return MudaSymbolEntry {
        module_path: "platform_impl::macos",
        item_kind: "fn",
        symbol_name: "fmt",
        upstream_file_loc: 1111,
        is_platform_impl: true,
    };
}

// crates.io/muda@0.22.2 platform_impl::macos::drop (fn, 1111 LOC)
pub fn mudaSym07_PlatformImplMacos_Drop(): MudaSymbolEntry {
    return MudaSymbolEntry {
        module_path: "platform_impl::macos",
        item_kind: "fn",
        symbol_name: "drop",
        upstream_file_loc: 1111,
        is_platform_impl: true,
    };
}

// crates.io/muda@0.22.2 platform_impl::macos::PlatformMenu (struct, 1111 LOC)
pub fn mudaSym07_PlatformImplMacos_PlatformMenu(): MudaSymbolEntry {
    return MudaSymbolEntry {
        module_path: "platform_impl::macos",
        item_kind: "struct",
        symbol_name: "PlatformMenu",
        upstream_file_loc: 1111,
        is_platform_impl: true,
    };
}

// crates.io/muda@0.22.2 platform_impl::macos::attach (fn, 1111 LOC)
pub fn mudaSym07_PlatformImplMacos_Attach(): MudaSymbolEntry {
    return MudaSymbolEntry {
        module_path: "platform_impl::macos",
        item_kind: "fn",
        symbol_name: "attach",
        upstream_file_loc: 1111,
        is_platform_impl: true,
    };
}

// crates.io/muda@0.22.2 platform_impl::macos::remove_at (fn, 1111 LOC)
pub fn mudaSym07_PlatformImplMacos_RemoveAt(): MudaSymbolEntry {
    return MudaSymbolEntry {
        module_path: "platform_impl::macos",
        item_kind: "fn",
        symbol_name: "remove_at",
        upstream_file_loc: 1111,
        is_platform_impl: true,
    };
}

// crates.io/muda@0.22.2 platform_impl::macos::destroy (fn, 1111 LOC)
pub fn mudaSym07_PlatformImplMacos_Destroy(): MudaSymbolEntry {
    return MudaSymbolEntry {
        module_path: "platform_impl::macos",
        item_kind: "fn",
        symbol_name: "destroy",
        upstream_file_loc: 1111,
        is_platform_impl: true,
    };
}

// crates.io/muda@0.22.2 platform_impl::macos::init_for_nsapp (fn, 1111 LOC)
pub fn mudaSym07_PlatformImplMacos_InitForNsapp(): MudaSymbolEntry {
    return MudaSymbolEntry {
        module_path: "platform_impl::macos",
        item_kind: "fn",
        symbol_name: "init_for_nsapp",
        upstream_file_loc: 1111,
        is_platform_impl: true,
    };
}

// crates.io/muda@0.22.2 platform_impl::macos::remove_for_nsapp (fn, 1111 LOC)
pub fn mudaSym07_PlatformImplMacos_RemoveForNsapp(): MudaSymbolEntry {
    return MudaSymbolEntry {
        module_path: "platform_impl::macos",
        item_kind: "fn",
        symbol_name: "remove_for_nsapp",
        upstream_file_loc: 1111,
        is_platform_impl: true,
    };
}

// crates.io/muda@0.22.2 platform_impl::macos::show_context_menu_for_nsview (fn, 1111 LOC)
pub fn mudaSym07_PlatformImplMacos_ShowContextMenuForNsview(): MudaSymbolEntry {
    return MudaSymbolEntry {
        module_path: "platform_impl::macos",
        item_kind: "fn",
        symbol_name: "show_context_menu_for_nsview",
        upstream_file_loc: 1111,
        is_platform_impl: true,
    };
}

// crates.io/muda@0.22.2 platform_impl::macos::ns_menu (fn, 1111 LOC)
pub fn mudaSym07_PlatformImplMacos_NsMenu(): MudaSymbolEntry {
    return MudaSymbolEntry {
        module_path: "platform_impl::macos",
        item_kind: "fn",
        symbol_name: "ns_menu",
        upstream_file_loc: 1111,
        is_platform_impl: true,
    };
}

// crates.io/muda@0.22.2 platform_impl::macos::PlatformMenuItem (struct, 1111 LOC)
pub fn mudaSym07_PlatformImplMacos_PlatformMenuItem(): MudaSymbolEntry {
    return MudaSymbolEntry {
        module_path: "platform_impl::macos",
        item_kind: "struct",
        symbol_name: "PlatformMenuItem",
        upstream_file_loc: 1111,
        is_platform_impl: true,
    };
}

// crates.io/muda@0.22.2 platform_impl::macos::new_submenu (fn, 1111 LOC)
pub fn mudaSym07_PlatformImplMacos_NewSubmenu(): MudaSymbolEntry {
    return MudaSymbolEntry {
        module_path: "platform_impl::macos",
        item_kind: "fn",
        symbol_name: "new_submenu",
        upstream_file_loc: 1111,
        is_platform_impl: true,
    };
}

// crates.io/muda@0.22.2 platform_impl::macos::is_submenu (fn, 1111 LOC)
pub fn mudaSym07_PlatformImplMacos_IsSubmenu(): MudaSymbolEntry {
    return MudaSymbolEntry {
        module_path: "platform_impl::macos",
        item_kind: "fn",
        symbol_name: "is_submenu",
        upstream_file_loc: 1111,
        is_platform_impl: true,
    };
}

// crates.io/muda@0.22.2 platform_impl::macos::text (fn, 1111 LOC)
pub fn mudaSym07_PlatformImplMacos_Text(): MudaSymbolEntry {
    return MudaSymbolEntry {
        module_path: "platform_impl::macos",
        item_kind: "fn",
        symbol_name: "text",
        upstream_file_loc: 1111,
        is_platform_impl: true,
    };
}

// crates.io/muda@0.22.2 platform_impl::macos::set_text (fn, 1111 LOC)
pub fn mudaSym07_PlatformImplMacos_SetText(): MudaSymbolEntry {
    return MudaSymbolEntry {
        module_path: "platform_impl::macos",
        item_kind: "fn",
        symbol_name: "set_text",
        upstream_file_loc: 1111,
        is_platform_impl: true,
    };
}

// crates.io/muda@0.22.2 platform_impl::macos::set_attributed_title (fn, 1111 LOC)
pub fn mudaSym07_PlatformImplMacos_SetAttributedTitle(): MudaSymbolEntry {
    return MudaSymbolEntry {
        module_path: "platform_impl::macos",
        item_kind: "fn",
        symbol_name: "set_attributed_title",
        upstream_file_loc: 1111,
        is_platform_impl: true,
    };
}

// crates.io/muda@0.22.2 platform_impl::macos::is_enabled (fn, 1111 LOC)
pub fn mudaSym07_PlatformImplMacos_IsEnabled(): MudaSymbolEntry {
    return MudaSymbolEntry {
        module_path: "platform_impl::macos",
        item_kind: "fn",
        symbol_name: "is_enabled",
        upstream_file_loc: 1111,
        is_platform_impl: true,
    };
}

// crates.io/muda@0.22.2 platform_impl::macos::set_enabled (fn, 1111 LOC)
pub fn mudaSym07_PlatformImplMacos_SetEnabled(): MudaSymbolEntry {
    return MudaSymbolEntry {
        module_path: "platform_impl::macos",
        item_kind: "fn",
        symbol_name: "set_enabled",
        upstream_file_loc: 1111,
        is_platform_impl: true,
    };
}

// crates.io/muda@0.22.2 platform_impl::macos::set_accelerator (fn, 1111 LOC)
pub fn mudaSym07_PlatformImplMacos_SetAccelerator(): MudaSymbolEntry {
    return MudaSymbolEntry {
        module_path: "platform_impl::macos",
        item_kind: "fn",
        symbol_name: "set_accelerator",
        upstream_file_loc: 1111,
        is_platform_impl: true,
    };
}

// crates.io/muda@0.22.2 platform_impl::macos::is_checked (fn, 1111 LOC)
pub fn mudaSym07_PlatformImplMacos_IsChecked(): MudaSymbolEntry {
    return MudaSymbolEntry {
        module_path: "platform_impl::macos",
        item_kind: "fn",
        symbol_name: "is_checked",
        upstream_file_loc: 1111,
        is_platform_impl: true,
    };
}

// crates.io/muda@0.22.2 platform_impl::macos::set_checked (fn, 1111 LOC)
pub fn mudaSym07_PlatformImplMacos_SetChecked(): MudaSymbolEntry {
    return MudaSymbolEntry {
        module_path: "platform_impl::macos",
        item_kind: "fn",
        symbol_name: "set_checked",
        upstream_file_loc: 1111,
        is_platform_impl: true,
    };
}

// crates.io/muda@0.22.2 platform_impl::macos::set_icon (fn, 1111 LOC)
pub fn mudaSym07_PlatformImplMacos_SetIcon(): MudaSymbolEntry {
    return MudaSymbolEntry {
        module_path: "platform_impl::macos",
        item_kind: "fn",
        symbol_name: "set_icon",
        upstream_file_loc: 1111,
        is_platform_impl: true,
    };
}

// crates.io/muda@0.22.2 platform_impl::macos::set_icon_templated (fn, 1111 LOC)
pub fn mudaSym07_PlatformImplMacos_SetIconTemplated(): MudaSymbolEntry {
    return MudaSymbolEntry {
        module_path: "platform_impl::macos",
        item_kind: "fn",
        symbol_name: "set_icon_templated",
        upstream_file_loc: 1111,
        is_platform_impl: true,
    };
}

// crates.io/muda@0.22.2 platform_impl::macos::icon_is_template (fn, 1111 LOC)
pub fn mudaSym07_PlatformImplMacos_IconIsTemplate(): MudaSymbolEntry {
    return MudaSymbolEntry {
        module_path: "platform_impl::macos",
        item_kind: "fn",
        symbol_name: "icon_is_template",
        upstream_file_loc: 1111,
        is_platform_impl: true,
    };
}

// crates.io/muda@0.22.2 platform_impl::macos::set_icon_inner (fn, 1111 LOC)
pub fn mudaSym07_PlatformImplMacos_SetIconInner(): MudaSymbolEntry {
    return MudaSymbolEntry {
        module_path: "platform_impl::macos",
        item_kind: "fn",
        symbol_name: "set_icon_inner",
        upstream_file_loc: 1111,
        is_platform_impl: true,
    };
}

// crates.io/muda@0.22.2 platform_impl::macos::remove_children_instances_for_parent (fn, 1111 LOC)
pub fn mudaSym07_PlatformImplMacos_RemoveChildrenInstancesForParent(): MudaSymbolEntry {
    return MudaSymbolEntry {
        module_path: "platform_impl::macos",
        item_kind: "fn",
        symbol_name: "remove_children_instances_for_parent",
        upstream_file_loc: 1111,
        is_platform_impl: true,
    };
}

// crates.io/muda@0.22.2 platform_impl::macos::remove_services_menu_for_nsapp (fn, 1111 LOC)
pub fn mudaSym07_PlatformImplMacos_RemoveServicesMenuForNsapp(): MudaSymbolEntry {
    return MudaSymbolEntry {
        module_path: "platform_impl::macos",
        item_kind: "fn",
        symbol_name: "remove_services_menu_for_nsapp",
        upstream_file_loc: 1111,
        is_platform_impl: true,
    };
}

// crates.io/muda@0.22.2 platform_impl::macos::remove_instance_for_parent_at_position (fn, 1111 LOC)
pub fn mudaSym07_PlatformImplMacos_RemoveInstanceForParentAtPosition(): MudaSymbolEntry {
    return MudaSymbolEntry {
        module_path: "platform_impl::macos",
        item_kind: "fn",
        symbol_name: "remove_instance_for_parent_at_position",
        upstream_file_loc: 1111,
        is_platform_impl: true,
    };
}

// crates.io/muda@0.22.2 platform_impl::macos::remove_ns_menu_for_parent_item (fn, 1111 LOC)
pub fn mudaSym07_PlatformImplMacos_RemoveNsMenuForParentItem(): MudaSymbolEntry {
    return MudaSymbolEntry {
        module_path: "platform_impl::macos",
        item_kind: "fn",
        symbol_name: "remove_ns_menu_for_parent_item",
        upstream_file_loc: 1111,
        is_platform_impl: true,
    };
}

// crates.io/muda@0.22.2 platform_impl::macos::remove_instances_for_parent (fn, 1111 LOC)
pub fn mudaSym07_PlatformImplMacos_RemoveInstancesForParent(): MudaSymbolEntry {
    return MudaSymbolEntry {
        module_path: "platform_impl::macos",
        item_kind: "fn",
        symbol_name: "remove_instances_for_parent",
        upstream_file_loc: 1111,
        is_platform_impl: true,
    };
}

// crates.io/muda@0.22.2 platform_impl::macos::remove_ns_menu_item_for_parent (fn, 1111 LOC)
pub fn mudaSym07_PlatformImplMacos_RemoveNsMenuItemForParent(): MudaSymbolEntry {
    return MudaSymbolEntry {
        module_path: "platform_impl::macos",
        item_kind: "fn",
        symbol_name: "remove_ns_menu_item_for_parent",
        upstream_file_loc: 1111,
        is_platform_impl: true,
    };
}

// crates.io/muda@0.22.2 platform_impl::macos::remove_from_nsapp_menu_slots (fn, 1111 LOC)
pub fn mudaSym07_PlatformImplMacos_RemoveFromNsappMenuSlots(): MudaSymbolEntry {
    return MudaSymbolEntry {
        module_path: "platform_impl::macos",
        item_kind: "fn",
        symbol_name: "remove_from_nsapp_menu_slots",
        upstream_file_loc: 1111,
        is_platform_impl: true,
    };
}

// crates.io/muda@0.22.2 platform_impl::macos::set_as_windows_menu_for_nsapp (fn, 1111 LOC)
pub fn mudaSym07_PlatformImplMacos_SetAsWindowsMenuForNsapp(): MudaSymbolEntry {
    return MudaSymbolEntry {
        module_path: "platform_impl::macos",
        item_kind: "fn",
        symbol_name: "set_as_windows_menu_for_nsapp",
        upstream_file_loc: 1111,
        is_platform_impl: true,
    };
}

// crates.io/muda@0.22.2 platform_impl::macos::set_as_help_menu_for_nsapp (fn, 1111 LOC)
pub fn mudaSym07_PlatformImplMacos_SetAsHelpMenuForNsapp(): MudaSymbolEntry {
    return MudaSymbolEntry {
        module_path: "platform_impl::macos",
        item_kind: "fn",
        symbol_name: "set_as_help_menu_for_nsapp",
        upstream_file_loc: 1111,
        is_platform_impl: true,
    };
}

// crates.io/muda@0.22.2 platform_impl::macos::resolve_ns_menu_for_nsapp (fn, 1111 LOC)
pub fn mudaSym07_PlatformImplMacos_ResolveNsMenuForNsapp(): MudaSymbolEntry {
    return MudaSymbolEntry {
        module_path: "platform_impl::macos",
        item_kind: "fn",
        symbol_name: "resolve_ns_menu_for_nsapp",
        upstream_file_loc: 1111,
        is_platform_impl: true,
    };
}

// crates.io/muda@0.22.2 platform_impl::macos::create_ns_submenu (fn, 1111 LOC)
pub fn mudaSym07_PlatformImplMacos_CreateNsSubmenu(): MudaSymbolEntry {
    return MudaSymbolEntry {
        module_path: "platform_impl::macos",
        item_kind: "fn",
        symbol_name: "create_ns_submenu",
        upstream_file_loc: 1111,
        is_platform_impl: true,
    };
}

// crates.io/muda@0.22.2 platform_impl::macos::create_ns_item (fn, 1111 LOC)
pub fn mudaSym07_PlatformImplMacos_CreateNsItem(): MudaSymbolEntry {
    return MudaSymbolEntry {
        module_path: "platform_impl::macos",
        item_kind: "fn",
        symbol_name: "create_ns_item",
        upstream_file_loc: 1111,
        is_platform_impl: true,
    };
}

// crates.io/muda@0.22.2 platform_impl::macos::create_ns_predefined_item (fn, 1111 LOC)
pub fn mudaSym07_PlatformImplMacos_CreateNsPredefinedItem(): MudaSymbolEntry {
    return MudaSymbolEntry {
        module_path: "platform_impl::macos",
        item_kind: "fn",
        symbol_name: "create_ns_predefined_item",
        upstream_file_loc: 1111,
        is_platform_impl: true,
    };
}

// crates.io/muda@0.22.2 platform_impl::macos::create_ns_check_item (fn, 1111 LOC)
pub fn mudaSym07_PlatformImplMacos_CreateNsCheckItem(): MudaSymbolEntry {
    return MudaSymbolEntry {
        module_path: "platform_impl::macos",
        item_kind: "fn",
        symbol_name: "create_ns_check_item",
        upstream_file_loc: 1111,
        is_platform_impl: true,
    };
}

// crates.io/muda@0.22.2 platform_impl::macos::create_ns_icon_item (fn, 1111 LOC)
pub fn mudaSym07_PlatformImplMacos_CreateNsIconItem(): MudaSymbolEntry {
    return MudaSymbolEntry {
        module_path: "platform_impl::macos",
        item_kind: "fn",
        symbol_name: "create_ns_icon_item",
        upstream_file_loc: 1111,
        is_platform_impl: true,
    };
}

// crates.io/muda@0.22.2 platform_impl::macos::action (fn, 1111 LOC)
pub fn mudaSym07_PlatformImplMacos_Action(): MudaSymbolEntry {
    return MudaSymbolEntry {
        module_path: "platform_impl::macos",
        item_kind: "fn",
        symbol_name: "action",
        upstream_file_loc: 1111,
        is_platform_impl: true,
    };
}

// crates.io/muda@0.22.2 platform_impl::macos::show_about_panel (fn, 1111 LOC)
pub fn mudaSym07_PlatformImplMacos_ShowAboutPanel(): MudaSymbolEntry {
    return MudaSymbolEntry {
        module_path: "platform_impl::macos",
        item_kind: "fn",
        symbol_name: "show_about_panel",
        upstream_file_loc: 1111,
        is_platform_impl: true,
    };
}

// crates.io/muda@0.22.2 platform_impl::macos::selector (fn, 1111 LOC)
pub fn mudaSym07_PlatformImplMacos_Selector(): MudaSymbolEntry {
    return MudaSymbolEntry {
        module_path: "platform_impl::macos",
        item_kind: "fn",
        symbol_name: "selector",
        upstream_file_loc: 1111,
        is_platform_impl: true,
    };
}

// crates.io/muda@0.22.2 platform_impl::macos::create_ns (fn, 1111 LOC)
pub fn mudaSym07_PlatformImplMacos_CreateNs(): MudaSymbolEntry {
    return MudaSymbolEntry {
        module_path: "platform_impl::macos",
        item_kind: "fn",
        symbol_name: "create_ns",
        upstream_file_loc: 1111,
        is_platform_impl: true,
    };
}

// crates.io/muda@0.22.2 platform_impl::macos::MAX_ICON_HEIGHT (const, 1111 LOC)
pub fn mudaSym07_PlatformImplMacos_MAXICONHEIGHT(): MudaSymbolEntry {
    return MudaSymbolEntry {
        module_path: "platform_impl::macos",
        item_kind: "const",
        symbol_name: "MAX_ICON_HEIGHT",
        upstream_file_loc: 1111,
        is_platform_impl: true,
    };
}

// crates.io/muda@0.22.2 platform_impl::macos::menuitem_set_icon_type (fn, 1111 LOC)
pub fn mudaSym07_PlatformImplMacos_MenuitemSetIconType(): MudaSymbolEntry {
    return MudaSymbolEntry {
        module_path: "platform_impl::macos",
        item_kind: "fn",
        symbol_name: "menuitem_set_icon_type",
        upstream_file_loc: 1111,
        is_platform_impl: true,
    };
}

// crates.io/muda@0.22.2 platform_impl::macos::native_nsimage (fn, 1111 LOC)
pub fn mudaSym07_PlatformImplMacos_NativeNsimage(): MudaSymbolEntry {
    return MudaSymbolEntry {
        module_path: "platform_impl::macos",
        item_kind: "fn",
        symbol_name: "native_nsimage",
        upstream_file_loc: 1111,
        is_platform_impl: true,
    };
}

// crates.io/muda@0.22.2 platform_impl::macos::SCREEN_EDGE_MARGIN (const, 1111 LOC)
pub fn mudaSym07_PlatformImplMacos_SCREENEDGEMARGIN(): MudaSymbolEntry {
    return MudaSymbolEntry {
        module_path: "platform_impl::macos",
        item_kind: "const",
        symbol_name: "SCREEN_EDGE_MARGIN",
        upstream_file_loc: 1111,
        is_platform_impl: true,
    };
}

// crates.io/muda@0.22.2 platform_impl::macos::show_context_menu (fn, 1111 LOC)
pub fn mudaSym07_PlatformImplMacos_ShowContextMenu(): MudaSymbolEntry {
    return MudaSymbolEntry {
        module_path: "platform_impl::macos",
        item_kind: "fn",
        symbol_name: "show_context_menu",
        upstream_file_loc: 1111,
        is_platform_impl: true,
    };
}

// crates.io/muda@0.22.2 platform_impl::macos::fit_menu_on_screen (fn, 1111 LOC)
pub fn mudaSym07_PlatformImplMacos_FitMenuOnScreen(): MudaSymbolEntry {
    return MudaSymbolEntry {
        module_path: "platform_impl::macos",
        item_kind: "fn",
        symbol_name: "fit_menu_on_screen",
        upstream_file_loc: 1111,
        is_platform_impl: true,
    };
}

// crates.io/muda@0.22.2 platform_impl::macos::fit_anchor (fn, 1111 LOC)
pub fn mudaSym07_PlatformImplMacos_FitAnchor(): MudaSymbolEntry {
    return MudaSymbolEntry {
        module_path: "platform_impl::macos",
        item_kind: "fn",
        symbol_name: "fit_anchor",
        upstream_file_loc: 1111,
        is_platform_impl: true,
    };
}

// crates.io/muda@0.22.2 platform_impl::macos::ns_menu_item::MudaNSMenuItem (struct, 79 LOC)
pub fn mudaSym07_PlatformImplMacosNsMenuItem_MudaNSMenuItem(): MudaSymbolEntry {
    return MudaSymbolEntry {
        module_path: "platform_impl::macos::ns_menu_item",
        item_kind: "struct",
        symbol_name: "MudaNSMenuItem",
        upstream_file_loc: 79,
        is_platform_impl: true,
    };
}

// crates.io/muda@0.22.2 platform_impl::macos::ns_menu_item::custom_action (fn, 79 LOC)
pub fn mudaSym07_PlatformImplMacosNsMenuItem_CustomAction(): MudaSymbolEntry {
    return MudaSymbolEntry {
        module_path: "platform_impl::macos::ns_menu_item",
        item_kind: "fn",
        symbol_name: "custom_action",
        upstream_file_loc: 79,
        is_platform_impl: true,
    };
}

// crates.io/muda@0.22.2 platform_impl::macos::ns_menu_item::custom_show_about_panel (fn, 79 LOC)
pub fn mudaSym07_PlatformImplMacosNsMenuItem_CustomShowAboutPanel(): MudaSymbolEntry {
    return MudaSymbolEntry {
        module_path: "platform_impl::macos::ns_menu_item",
        item_kind: "fn",
        symbol_name: "custom_show_about_panel",
        upstream_file_loc: 79,
        is_platform_impl: true,
    };
}

// crates.io/muda@0.22.2 platform_impl::macos::ns_menu_item::new (fn, 79 LOC)
pub fn mudaSym07_PlatformImplMacosNsMenuItem_New(): MudaSymbolEntry {
    return MudaSymbolEntry {
        module_path: "platform_impl::macos::ns_menu_item",
        item_kind: "fn",
        symbol_name: "new",
        upstream_file_loc: 79,
        is_platform_impl: true,
    };
}

// crates.io/muda@0.22.2 platform_impl::macos::ns_menu_item::create (fn, 79 LOC)
pub fn mudaSym07_PlatformImplMacosNsMenuItem_Create(): MudaSymbolEntry {
    return MudaSymbolEntry {
        module_path: "platform_impl::macos::ns_menu_item",
        item_kind: "fn",
        symbol_name: "create",
        upstream_file_loc: 79,
        is_platform_impl: true,
    };
}

// crates.io/muda@0.22.2 platform_impl::macos::util::app_name (fn, 11 LOC)
pub fn mudaSym07_PlatformImplMacosUtil_AppName(): MudaSymbolEntry {
    return MudaSymbolEntry {
        module_path: "platform_impl::macos::util",
        item_kind: "fn",
        symbol_name: "app_name",
        upstream_file_loc: 11,
        is_platform_impl: true,
    };
}

// crates.io/muda@0.22.2 platform_impl::noop::PlatformIcon (type, 88 LOC)
pub fn mudaSym07_PlatformImplNoop_PlatformIcon(): MudaSymbolEntry {
    return MudaSymbolEntry {
        module_path: "platform_impl::noop",
        item_kind: "type",
        symbol_name: "PlatformIcon",
        upstream_file_loc: 88,
        is_platform_impl: true,
    };
}

// crates.io/muda@0.22.2 platform_impl::noop::dispatch_on_main_thread (fn, 88 LOC)
pub fn mudaSym07_PlatformImplNoop_DispatchOnMainThread(): MudaSymbolEntry {
    return MudaSymbolEntry {
        module_path: "platform_impl::noop",
        item_kind: "fn",
        symbol_name: "dispatch_on_main_thread",
        upstream_file_loc: 88,
        is_platform_impl: true,
    };
}

// crates.io/muda@0.22.2 platform_impl::noop::run_predefined_action (fn, 88 LOC)
pub fn mudaSym07_PlatformImplNoop_RunPredefinedAction(): MudaSymbolEntry {
    return MudaSymbolEntry {
        module_path: "platform_impl::noop",
        item_kind: "fn",
        symbol_name: "run_predefined_action",
        upstream_file_loc: 88,
        is_platform_impl: true,
    };
}

// crates.io/muda@0.22.2 platform_impl::noop::PlatformMenu (struct, 88 LOC)
pub fn mudaSym07_PlatformImplNoop_PlatformMenu(): MudaSymbolEntry {
    return MudaSymbolEntry {
        module_path: "platform_impl::noop",
        item_kind: "struct",
        symbol_name: "PlatformMenu",
        upstream_file_loc: 88,
        is_platform_impl: true,
    };
}

// crates.io/muda@0.22.2 platform_impl::noop::new (fn, 88 LOC)
pub fn mudaSym07_PlatformImplNoop_New(): MudaSymbolEntry {
    return MudaSymbolEntry {
        module_path: "platform_impl::noop",
        item_kind: "fn",
        symbol_name: "new",
        upstream_file_loc: 88,
        is_platform_impl: true,
    };
}

// crates.io/muda@0.22.2 platform_impl::noop::attach (fn, 88 LOC)
pub fn mudaSym07_PlatformImplNoop_Attach(): MudaSymbolEntry {
    return MudaSymbolEntry {
        module_path: "platform_impl::noop",
        item_kind: "fn",
        symbol_name: "attach",
        upstream_file_loc: 88,
        is_platform_impl: true,
    };
}

// crates.io/muda@0.22.2 platform_impl::noop::remove_at (fn, 88 LOC)
pub fn mudaSym07_PlatformImplNoop_RemoveAt(): MudaSymbolEntry {
    return MudaSymbolEntry {
        module_path: "platform_impl::noop",
        item_kind: "fn",
        symbol_name: "remove_at",
        upstream_file_loc: 88,
        is_platform_impl: true,
    };
}

// crates.io/muda@0.22.2 platform_impl::noop::PlatformMenuItem (struct, 88 LOC)
pub fn mudaSym07_PlatformImplNoop_PlatformMenuItem(): MudaSymbolEntry {
    return MudaSymbolEntry {
        module_path: "platform_impl::noop",
        item_kind: "struct",
        symbol_name: "PlatformMenuItem",
        upstream_file_loc: 88,
        is_platform_impl: true,
    };
}

// crates.io/muda@0.22.2 platform_impl::noop::new_submenu (fn, 88 LOC)
pub fn mudaSym07_PlatformImplNoop_NewSubmenu(): MudaSymbolEntry {
    return MudaSymbolEntry {
        module_path: "platform_impl::noop",
        item_kind: "fn",
        symbol_name: "new_submenu",
        upstream_file_loc: 88,
        is_platform_impl: true,
    };
}

// crates.io/muda@0.22.2 platform_impl::noop::text (fn, 88 LOC)
pub fn mudaSym07_PlatformImplNoop_Text(): MudaSymbolEntry {
    return MudaSymbolEntry {
        module_path: "platform_impl::noop",
        item_kind: "fn",
        symbol_name: "text",
        upstream_file_loc: 88,
        is_platform_impl: true,
    };
}

// crates.io/muda@0.22.2 platform_impl::noop::set_text (fn, 88 LOC)
pub fn mudaSym07_PlatformImplNoop_SetText(): MudaSymbolEntry {
    return MudaSymbolEntry {
        module_path: "platform_impl::noop",
        item_kind: "fn",
        symbol_name: "set_text",
        upstream_file_loc: 88,
        is_platform_impl: true,
    };
}

// crates.io/muda@0.22.2 platform_impl::noop::is_enabled (fn, 88 LOC)
pub fn mudaSym07_PlatformImplNoop_IsEnabled(): MudaSymbolEntry {
    return MudaSymbolEntry {
        module_path: "platform_impl::noop",
        item_kind: "fn",
        symbol_name: "is_enabled",
        upstream_file_loc: 88,
        is_platform_impl: true,
    };
}

// crates.io/muda@0.22.2 platform_impl::noop::set_enabled (fn, 88 LOC)
pub fn mudaSym07_PlatformImplNoop_SetEnabled(): MudaSymbolEntry {
    return MudaSymbolEntry {
        module_path: "platform_impl::noop",
        item_kind: "fn",
        symbol_name: "set_enabled",
        upstream_file_loc: 88,
        is_platform_impl: true,
    };
}

// crates.io/muda@0.22.2 platform_impl::noop::set_accelerator (fn, 88 LOC)
pub fn mudaSym07_PlatformImplNoop_SetAccelerator(): MudaSymbolEntry {
    return MudaSymbolEntry {
        module_path: "platform_impl::noop",
        item_kind: "fn",
        symbol_name: "set_accelerator",
        upstream_file_loc: 88,
        is_platform_impl: true,
    };
}

// crates.io/muda@0.22.2 platform_impl::noop::is_checked (fn, 88 LOC)
pub fn mudaSym07_PlatformImplNoop_IsChecked(): MudaSymbolEntry {
    return MudaSymbolEntry {
        module_path: "platform_impl::noop",
        item_kind: "fn",
        symbol_name: "is_checked",
        upstream_file_loc: 88,
        is_platform_impl: true,
    };
}

// crates.io/muda@0.22.2 platform_impl::noop::set_checked (fn, 88 LOC)
pub fn mudaSym07_PlatformImplNoop_SetChecked(): MudaSymbolEntry {
    return MudaSymbolEntry {
        module_path: "platform_impl::noop",
        item_kind: "fn",
        symbol_name: "set_checked",
        upstream_file_loc: 88,
        is_platform_impl: true,
    };
}

// crates.io/muda@0.22.2 platform_impl::noop::set_icon (fn, 88 LOC)
pub fn mudaSym07_PlatformImplNoop_SetIcon(): MudaSymbolEntry {
    return MudaSymbolEntry {
        module_path: "platform_impl::noop",
        item_kind: "fn",
        symbol_name: "set_icon",
        upstream_file_loc: 88,
        is_platform_impl: true,
    };
}

// crates.io/muda@0.22.2 platform_impl::windows::dark_menu_bar::WM_UAHDRAWMENU (const, 438 LOC)
pub fn mudaSym07_PlatformImplWindowsDarkMenuBar_WMUAHDRAWMENU(): MudaSymbolEntry {
    return MudaSymbolEntry {
        module_path: "platform_impl::windows::dark_menu_bar",
        item_kind: "const",
        symbol_name: "WM_UAHDRAWMENU",
        upstream_file_loc: 438,
        is_platform_impl: true,
    };
}

// crates.io/muda@0.22.2 platform_impl::windows::dark_menu_bar::WM_UAHDRAWMENUITEM (const, 438 LOC)
pub fn mudaSym07_PlatformImplWindowsDarkMenuBar_WMUAHDRAWMENUITEM(): MudaSymbolEntry {
    return MudaSymbolEntry {
        module_path: "platform_impl::windows::dark_menu_bar",
        item_kind: "const",
        symbol_name: "WM_UAHDRAWMENUITEM",
        upstream_file_loc: 438,
        is_platform_impl: true,
    };
}

// crates.io/muda@0.22.2 platform_impl::windows::dark_menu_bar::UAHMENUITEMMETRICS0 (struct, 438 LOC)
pub fn mudaSym07_PlatformImplWindowsDarkMenuBar_UAHMENUITEMMETRICS0(): MudaSymbolEntry {
    return MudaSymbolEntry {
        module_path: "platform_impl::windows::dark_menu_bar",
        item_kind: "struct",
        symbol_name: "UAHMENUITEMMETRICS0",
        upstream_file_loc: 438,
        is_platform_impl: true,
    };
}

// crates.io/muda@0.22.2 platform_impl::windows::dark_menu_bar::UAHMENUITEMMETRICS (struct, 438 LOC)
pub fn mudaSym07_PlatformImplWindowsDarkMenuBar_UAHMENUITEMMETRICS(): MudaSymbolEntry {
    return MudaSymbolEntry {
        module_path: "platform_impl::windows::dark_menu_bar",
        item_kind: "struct",
        symbol_name: "UAHMENUITEMMETRICS",
        upstream_file_loc: 438,
        is_platform_impl: true,
    };
}

// crates.io/muda@0.22.2 platform_impl::windows::dark_menu_bar::UAHMENUPOPUPMETRICS (struct, 438 LOC)
pub fn mudaSym07_PlatformImplWindowsDarkMenuBar_UAHMENUPOPUPMETRICS(): MudaSymbolEntry {
    return MudaSymbolEntry {
        module_path: "platform_impl::windows::dark_menu_bar",
        item_kind: "struct",
        symbol_name: "UAHMENUPOPUPMETRICS",
        upstream_file_loc: 438,
        is_platform_impl: true,
    };
}

// crates.io/muda@0.22.2 platform_impl::windows::dark_menu_bar::UAHMENU (struct, 438 LOC)
pub fn mudaSym07_PlatformImplWindowsDarkMenuBar_UAHMENU(): MudaSymbolEntry {
    return MudaSymbolEntry {
        module_path: "platform_impl::windows::dark_menu_bar",
        item_kind: "struct",
        symbol_name: "UAHMENU",
        upstream_file_loc: 438,
        is_platform_impl: true,
    };
}

// crates.io/muda@0.22.2 platform_impl::windows::dark_menu_bar::UAHMENUITEM (struct, 438 LOC)
pub fn mudaSym07_PlatformImplWindowsDarkMenuBar_UAHMENUITEM(): MudaSymbolEntry {
    return MudaSymbolEntry {
        module_path: "platform_impl::windows::dark_menu_bar",
        item_kind: "struct",
        symbol_name: "UAHMENUITEM",
        upstream_file_loc: 438,
        is_platform_impl: true,
    };
}

// crates.io/muda@0.22.2 platform_impl::windows::dark_menu_bar::UAHDRAWMENUITEM (struct, 438 LOC)
pub fn mudaSym07_PlatformImplWindowsDarkMenuBar_UAHDRAWMENUITEM(): MudaSymbolEntry {
    return MudaSymbolEntry {
        module_path: "platform_impl::windows::dark_menu_bar",
        item_kind: "struct",
        symbol_name: "UAHDRAWMENUITEM",
        upstream_file_loc: 438,
        is_platform_impl: true,
    };
}

// crates.io/muda@0.22.2 platform_impl::windows::dark_menu_bar::Win32Brush (struct, 438 LOC)
pub fn mudaSym07_PlatformImplWindowsDarkMenuBar_Win32Brush(): MudaSymbolEntry {
    return MudaSymbolEntry {
        module_path: "platform_impl::windows::dark_menu_bar",
        item_kind: "struct",
        symbol_name: "Win32Brush",
        upstream_file_loc: 438,
        is_platform_impl: true,
    };
}

// crates.io/muda@0.22.2 platform_impl::windows::dark_menu_bar::fn (const, 438 LOC)
pub fn mudaSym07_PlatformImplWindowsDarkMenuBar_Fn(): MudaSymbolEntry {
    return MudaSymbolEntry {
        module_path: "platform_impl::windows::dark_menu_bar",
        item_kind: "const",
        symbol_name: "fn",
        upstream_file_loc: 438,
        is_platform_impl: true,
    };
}

// crates.io/muda@0.22.2 platform_impl::windows::dark_menu_bar::get_or_set (fn, 438 LOC)
pub fn mudaSym07_PlatformImplWindowsDarkMenuBar_GetOrSet(): MudaSymbolEntry {
    return MudaSymbolEntry {
        module_path: "platform_impl::windows::dark_menu_bar",
        item_kind: "fn",
        symbol_name: "get_or_set",
        upstream_file_loc: 438,
        is_platform_impl: true,
    };
}

// crates.io/muda@0.22.2 platform_impl::windows::dark_menu_bar::drop (fn, 438 LOC)
pub fn mudaSym07_PlatformImplWindowsDarkMenuBar_Drop(): MudaSymbolEntry {
    return MudaSymbolEntry {
        module_path: "platform_impl::windows::dark_menu_bar",
        item_kind: "fn",
        symbol_name: "drop",
        upstream_file_loc: 438,
        is_platform_impl: true,
    };
}

// crates.io/muda@0.22.2 platform_impl::windows::dark_menu_bar::background_brush (fn, 438 LOC)
pub fn mudaSym07_PlatformImplWindowsDarkMenuBar_BackgroundBrush(): MudaSymbolEntry {
    return MudaSymbolEntry {
        module_path: "platform_impl::windows::dark_menu_bar",
        item_kind: "fn",
        symbol_name: "background_brush",
        upstream_file_loc: 438,
        is_platform_impl: true,
    };
}

// crates.io/muda@0.22.2 platform_impl::windows::dark_menu_bar::BACKGROUND_BRUSH (static, 438 LOC)
pub fn mudaSym07_PlatformImplWindowsDarkMenuBar_BACKGROUNDBRUSH(): MudaSymbolEntry {
    return MudaSymbolEntry {
        module_path: "platform_impl::windows::dark_menu_bar",
        item_kind: "static",
        symbol_name: "BACKGROUND_BRUSH",
        upstream_file_loc: 438,
        is_platform_impl: true,
    };
}

// crates.io/muda@0.22.2 platform_impl::windows::dark_menu_bar::BACKGROUND_COLOR (const, 438 LOC)
pub fn mudaSym07_PlatformImplWindowsDarkMenuBar_BACKGROUNDCOLOR(): MudaSymbolEntry {
    return MudaSymbolEntry {
        module_path: "platform_impl::windows::dark_menu_bar",
        item_kind: "const",
        symbol_name: "BACKGROUND_COLOR",
        upstream_file_loc: 438,
        is_platform_impl: true,
    };
}

// crates.io/muda@0.22.2 platform_impl::windows::dark_menu_bar::selected_background_brush (fn, 438 LOC)
pub fn mudaSym07_PlatformImplWindowsDarkMenuBar_SelectedBackgroundBrush(): MudaSymbolEntry {
    return MudaSymbolEntry {
        module_path: "platform_impl::windows::dark_menu_bar",
        item_kind: "fn",
        symbol_name: "selected_background_brush",
        upstream_file_loc: 438,
        is_platform_impl: true,
    };
}

// crates.io/muda@0.22.2 platform_impl::windows::dark_menu_bar::SELECTED_BACKGROUND_BRUSH (static, 438 LOC)
pub fn mudaSym07_PlatformImplWindowsDarkMenuBar_SELECTEDBACKGROUNDBRUSH(): MudaSymbolEntry {
    return MudaSymbolEntry {
        module_path: "platform_impl::windows::dark_menu_bar",
        item_kind: "static",
        symbol_name: "SELECTED_BACKGROUND_BRUSH",
        upstream_file_loc: 438,
        is_platform_impl: true,
    };
}

// crates.io/muda@0.22.2 platform_impl::windows::dark_menu_bar::SELECTED_BACKGROUND_COLOR (const, 438 LOC)
pub fn mudaSym07_PlatformImplWindowsDarkMenuBar_SELECTEDBACKGROUNDCOLOR(): MudaSymbolEntry {
    return MudaSymbolEntry {
        module_path: "platform_impl::windows::dark_menu_bar",
        item_kind: "const",
        symbol_name: "SELECTED_BACKGROUND_COLOR",
        upstream_file_loc: 438,
        is_platform_impl: true,
    };
}

// crates.io/muda@0.22.2 platform_impl::windows::dark_menu_bar::draw (fn, 438 LOC)
pub fn mudaSym07_PlatformImplWindowsDarkMenuBar_Draw(): MudaSymbolEntry {
    return MudaSymbolEntry {
        module_path: "platform_impl::windows::dark_menu_bar",
        item_kind: "fn",
        symbol_name: "draw",
        upstream_file_loc: 438,
        is_platform_impl: true,
    };
}

// crates.io/muda@0.22.2 platform_impl::windows::dark_menu_bar::get_bitmap_info (fn, 438 LOC)
pub fn mudaSym07_PlatformImplWindowsDarkMenuBar_GetBitmapInfo(): MudaSymbolEntry {
    return MudaSymbolEntry {
        module_path: "platform_impl::windows::dark_menu_bar",
        item_kind: "fn",
        symbol_name: "get_bitmap_info",
        upstream_file_loc: 438,
        is_platform_impl: true,
    };
}

pub const MUDA_PARITY_07_COUNT: usize = 118;
