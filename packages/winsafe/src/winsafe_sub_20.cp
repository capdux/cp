// Upstream crates.io/winsafe@0.0.29 Win32 subsystem parity module 20/45
const std = @import("std");
import { WinSafeSymbolEntry } from "./winsafe_sub_01.cp";

// crates.io/winsafe@0.0.29 gui::windows::raw_base::register_class (fn, 188 LOC)
pub fn ws20_GuiWindowsRawBase_RegisterClass(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "gui",
        module_path: "gui::windows::raw_base",
        item_kind: "fn",
        symbol_name: "register_class",
        upstream_file_loc: 188,
    };
}

// crates.io/winsafe@0.0.29 gui::windows::raw_base::create_window (fn, 188 LOC)
pub fn ws20_GuiWindowsRawBase_CreateWindow(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "gui",
        module_path: "gui::windows::raw_base",
        item_kind: "fn",
        symbol_name: "create_window",
        upstream_file_loc: 188,
    };
}

// crates.io/winsafe@0.0.29 gui::windows::raw_base::delegate_focus_to_first_child (fn, 188 LOC)
pub fn ws20_GuiWindowsRawBase_DelegateFocusToFirstChild(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "gui",
        module_path: "gui::windows::raw_base",
        item_kind: "fn",
        symbol_name: "delegate_focus_to_first_child",
        upstream_file_loc: 188,
    };
}

// crates.io/winsafe@0.0.29 gui::windows::raw_base::wnd_proc_proc (fn, 188 LOC)
pub fn ws20_GuiWindowsRawBase_WndProcProc(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "gui",
        module_path: "gui::windows::raw_base",
        item_kind: "fn",
        symbol_name: "wnd_proc_proc",
        upstream_file_loc: 188,
    };
}

// crates.io/winsafe@0.0.29 gui::windows::raw_control::RawControlObj (struct, 201 LOC)
pub fn ws20_GuiWindowsRawControl_RawControlObj(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "gui",
        module_path: "gui::windows::raw_control",
        item_kind: "struct",
        symbol_name: "RawControlObj",
        upstream_file_loc: 201,
    };
}

// crates.io/winsafe@0.0.29 gui::windows::raw_control::RawControl (struct, 201 LOC)
pub fn ws20_GuiWindowsRawControl_RawControl(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "gui",
        module_path: "gui::windows::raw_control",
        item_kind: "struct",
        symbol_name: "RawControl",
        upstream_file_loc: 201,
    };
}

// crates.io/winsafe@0.0.29 gui::windows::raw_control::default_message_handlers (fn, 201 LOC)
pub fn ws20_GuiWindowsRawControl_DefaultMessageHandlers(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "gui",
        module_path: "gui::windows::raw_control",
        item_kind: "fn",
        symbol_name: "default_message_handlers",
        upstream_file_loc: 201,
    };
}

// crates.io/winsafe@0.0.29 gui::windows::raw_control::raw_base (fn, 201 LOC)
pub fn ws20_GuiWindowsRawControl_RawBase(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "gui",
        module_path: "gui::windows::raw_control",
        item_kind: "fn",
        symbol_name: "raw_base",
        upstream_file_loc: 201,
    };
}

// crates.io/winsafe@0.0.29 gui::windows::raw_control::ctrl_id (fn, 201 LOC)
pub fn ws20_GuiWindowsRawControl_CtrlId(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "gui",
        module_path: "gui::windows::raw_control",
        item_kind: "fn",
        symbol_name: "ctrl_id",
        upstream_file_loc: 201,
    };
}

// crates.io/winsafe@0.0.29 gui::windows::raw_control::WindowControlOpts (struct, 201 LOC)
pub fn ws20_GuiWindowsRawControl_WindowControlOpts(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "gui",
        module_path: "gui::windows::raw_control",
        item_kind: "struct",
        symbol_name: "WindowControlOpts",
        upstream_file_loc: 201,
    };
}

// crates.io/winsafe@0.0.29 gui::windows::raw_control::WindowControlOptsObj (struct, 201 LOC)
pub fn ws20_GuiWindowsRawControl_WindowControlOptsObj(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "gui",
        module_path: "gui::windows::raw_control",
        item_kind: "struct",
        symbol_name: "WindowControlOptsObj",
        upstream_file_loc: 201,
    };
}

// crates.io/winsafe@0.0.29 gui::windows::raw_main::RawMainObj (struct, 267 LOC)
pub fn ws20_GuiWindowsRawMain_RawMainObj(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "gui",
        module_path: "gui::windows::raw_main",
        item_kind: "struct",
        symbol_name: "RawMainObj",
        upstream_file_loc: 267,
    };
}

// crates.io/winsafe@0.0.29 gui::windows::raw_main::RawMain (struct, 267 LOC)
pub fn ws20_GuiWindowsRawMain_RawMain(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "gui",
        module_path: "gui::windows::raw_main",
        item_kind: "struct",
        symbol_name: "RawMain",
        upstream_file_loc: 267,
    };
}

// crates.io/winsafe@0.0.29 gui::windows::raw_main::default_message_handlers (fn, 267 LOC)
pub fn ws20_GuiWindowsRawMain_DefaultMessageHandlers(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "gui",
        module_path: "gui::windows::raw_main",
        item_kind: "fn",
        symbol_name: "default_message_handlers",
        upstream_file_loc: 267,
    };
}

// crates.io/winsafe@0.0.29 gui::windows::raw_main::raw_base (fn, 267 LOC)
pub fn ws20_GuiWindowsRawMain_RawBase(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "gui",
        module_path: "gui::windows::raw_main",
        item_kind: "fn",
        symbol_name: "raw_base",
        upstream_file_loc: 267,
    };
}

// crates.io/winsafe@0.0.29 gui::windows::raw_main::run_main (fn, 267 LOC)
pub fn ws20_GuiWindowsRawMain_RunMain(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "gui",
        module_path: "gui::windows::raw_main",
        item_kind: "fn",
        symbol_name: "run_main",
        upstream_file_loc: 267,
    };
}

// crates.io/winsafe@0.0.29 gui::windows::raw_main::WindowMainOpts (struct, 267 LOC)
pub fn ws20_GuiWindowsRawMain_WindowMainOpts(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "gui",
        module_path: "gui::windows::raw_main",
        item_kind: "struct",
        symbol_name: "WindowMainOpts",
        upstream_file_loc: 267,
    };
}

// crates.io/winsafe@0.0.29 gui::windows::raw_main::WindowMainOptsObj (struct, 267 LOC)
pub fn ws20_GuiWindowsRawMain_WindowMainOptsObj(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "gui",
        module_path: "gui::windows::raw_main",
        item_kind: "struct",
        symbol_name: "WindowMainOptsObj",
        upstream_file_loc: 267,
    };
}

// crates.io/winsafe@0.0.29 gui::windows::raw_modal::RawModalObj (struct, 244 LOC)
pub fn ws20_GuiWindowsRawModal_RawModalObj(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "gui",
        module_path: "gui::windows::raw_modal",
        item_kind: "struct",
        symbol_name: "RawModalObj",
        upstream_file_loc: 244,
    };
}

// crates.io/winsafe@0.0.29 gui::windows::raw_modal::RawModal (struct, 244 LOC)
pub fn ws20_GuiWindowsRawModal_RawModal(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "gui",
        module_path: "gui::windows::raw_modal",
        item_kind: "struct",
        symbol_name: "RawModal",
        upstream_file_loc: 244,
    };
}

// crates.io/winsafe@0.0.29 gui::windows::raw_modal::default_message_handlers (fn, 244 LOC)
pub fn ws20_GuiWindowsRawModal_DefaultMessageHandlers(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "gui",
        module_path: "gui::windows::raw_modal",
        item_kind: "fn",
        symbol_name: "default_message_handlers",
        upstream_file_loc: 244,
    };
}

// crates.io/winsafe@0.0.29 gui::windows::raw_modal::raw_base (fn, 244 LOC)
pub fn ws20_GuiWindowsRawModal_RawBase(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "gui",
        module_path: "gui::windows::raw_modal",
        item_kind: "fn",
        symbol_name: "raw_base",
        upstream_file_loc: 244,
    };
}

// crates.io/winsafe@0.0.29 gui::windows::raw_modal::show_modal (fn, 244 LOC)
pub fn ws20_GuiWindowsRawModal_ShowModal(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "gui",
        module_path: "gui::windows::raw_modal",
        item_kind: "fn",
        symbol_name: "show_modal",
        upstream_file_loc: 244,
    };
}

// crates.io/winsafe@0.0.29 gui::windows::raw_modal::WindowModalOpts (struct, 244 LOC)
pub fn ws20_GuiWindowsRawModal_WindowModalOpts(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "gui",
        module_path: "gui::windows::raw_modal",
        item_kind: "struct",
        symbol_name: "WindowModalOpts",
        upstream_file_loc: 244,
    };
}

// crates.io/winsafe@0.0.29 gui::windows::raw_modal::WindowModalOptsObj (struct, 244 LOC)
pub fn ws20_GuiWindowsRawModal_WindowModalOptsObj(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "gui",
        module_path: "gui::windows::raw_modal",
        item_kind: "struct",
        symbol_name: "WindowModalOptsObj",
        upstream_file_loc: 244,
    };
}

// crates.io/winsafe@0.0.29 gui::windows::raw_modeless::RawModelessObj (struct, 193 LOC)
pub fn ws20_GuiWindowsRawModeless_RawModelessObj(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "gui",
        module_path: "gui::windows::raw_modeless",
        item_kind: "struct",
        symbol_name: "RawModelessObj",
        upstream_file_loc: 193,
    };
}

// crates.io/winsafe@0.0.29 gui::windows::raw_modeless::RawModeless (struct, 193 LOC)
pub fn ws20_GuiWindowsRawModeless_RawModeless(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "gui",
        module_path: "gui::windows::raw_modeless",
        item_kind: "struct",
        symbol_name: "RawModeless",
        upstream_file_loc: 193,
    };
}

// crates.io/winsafe@0.0.29 gui::windows::raw_modeless::raw_base (fn, 193 LOC)
pub fn ws20_GuiWindowsRawModeless_RawBase(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "gui",
        module_path: "gui::windows::raw_modeless",
        item_kind: "fn",
        symbol_name: "raw_base",
        upstream_file_loc: 193,
    };
}

// crates.io/winsafe@0.0.29 gui::windows::raw_modeless::WindowModelessOpts (struct, 193 LOC)
pub fn ws20_GuiWindowsRawModeless_WindowModelessOpts(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "gui",
        module_path: "gui::windows::raw_modeless",
        item_kind: "struct",
        symbol_name: "WindowModelessOpts",
        upstream_file_loc: 193,
    };
}

// crates.io/winsafe@0.0.29 gui::windows::raw_modeless::WindowModelessOptsObj (struct, 193 LOC)
pub fn ws20_GuiWindowsRawModeless_WindowModelessOptsObj(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "gui",
        module_path: "gui::windows::raw_modeless",
        item_kind: "struct",
        symbol_name: "WindowModelessOptsObj",
        upstream_file_loc: 193,
    };
}

// crates.io/winsafe@0.0.29 gui::windows::window_control::RawDlg (enum, 107 LOC)
pub fn ws20_GuiWindowsWindowControl_RawDlg(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "gui",
        module_path: "gui::windows::window_control",
        item_kind: "enum",
        symbol_name: "RawDlg",
        upstream_file_loc: 107,
    };
}

// crates.io/winsafe@0.0.29 gui::windows::window_control::WindowControl (struct, 107 LOC)
pub fn ws20_GuiWindowsWindowControl_WindowControl(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "gui",
        module_path: "gui::windows::window_control",
        item_kind: "struct",
        symbol_name: "WindowControl",
        upstream_file_loc: 107,
    };
}

// crates.io/winsafe@0.0.29 gui::windows::window_control::as_ref (fn, 107 LOC)
pub fn ws20_GuiWindowsWindowControl_AsRef(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "gui",
        module_path: "gui::windows::window_control",
        item_kind: "fn",
        symbol_name: "as_ref",
        upstream_file_loc: 107,
    };
}

// crates.io/winsafe@0.0.29 gui::windows::window_control::hwnd (fn, 107 LOC)
pub fn ws20_GuiWindowsWindowControl_Hwnd(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "gui",
        module_path: "gui::windows::window_control",
        item_kind: "fn",
        symbol_name: "hwnd",
        upstream_file_loc: 107,
    };
}

// crates.io/winsafe@0.0.29 gui::windows::window_control::as_any (fn, 107 LOC)
pub fn ws20_GuiWindowsWindowControl_AsAny(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "gui",
        module_path: "gui::windows::window_control",
        item_kind: "fn",
        symbol_name: "as_any",
        upstream_file_loc: 107,
    };
}

// crates.io/winsafe@0.0.29 gui::windows::window_control::ctrl_id (fn, 107 LOC)
pub fn ws20_GuiWindowsWindowControl_CtrlId(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "gui",
        module_path: "gui::windows::window_control",
        item_kind: "fn",
        symbol_name: "ctrl_id",
        upstream_file_loc: 107,
    };
}

// crates.io/winsafe@0.0.29 gui::windows::window_control::new_dlg (fn, 107 LOC)
pub fn ws20_GuiWindowsWindowControl_NewDlg(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "gui",
        module_path: "gui::windows::window_control",
        item_kind: "fn",
        symbol_name: "new_dlg",
        upstream_file_loc: 107,
    };
}

// crates.io/winsafe@0.0.29 gui::windows::window_control::on (fn, 107 LOC)
pub fn ws20_GuiWindowsWindowControl_On(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "gui",
        module_path: "gui::windows::window_control",
        item_kind: "fn",
        symbol_name: "on",
        upstream_file_loc: 107,
    };
}

// crates.io/winsafe@0.0.29 gui::windows::window_main::RawDlg (enum, 150 LOC)
pub fn ws20_GuiWindowsWindowMain_RawDlg(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "gui",
        module_path: "gui::windows::window_main",
        item_kind: "enum",
        symbol_name: "RawDlg",
        upstream_file_loc: 150,
    };
}

// crates.io/winsafe@0.0.29 gui::windows::window_main::WindowMain (struct, 150 LOC)
pub fn ws20_GuiWindowsWindowMain_WindowMain(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "gui",
        module_path: "gui::windows::window_main",
        item_kind: "struct",
        symbol_name: "WindowMain",
        upstream_file_loc: 150,
    };
}

// crates.io/winsafe@0.0.29 gui::windows::window_main::as_ref (fn, 150 LOC)
pub fn ws20_GuiWindowsWindowMain_AsRef(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "gui",
        module_path: "gui::windows::window_main",
        item_kind: "fn",
        symbol_name: "as_ref",
        upstream_file_loc: 150,
    };
}

// crates.io/winsafe@0.0.29 gui::windows::window_main::hwnd (fn, 150 LOC)
pub fn ws20_GuiWindowsWindowMain_Hwnd(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "gui",
        module_path: "gui::windows::window_main",
        item_kind: "fn",
        symbol_name: "hwnd",
        upstream_file_loc: 150,
    };
}

// crates.io/winsafe@0.0.29 gui::windows::window_main::as_any (fn, 150 LOC)
pub fn ws20_GuiWindowsWindowMain_AsAny(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "gui",
        module_path: "gui::windows::window_main",
        item_kind: "fn",
        symbol_name: "as_any",
        upstream_file_loc: 150,
    };
}

// crates.io/winsafe@0.0.29 gui::windows::window_main::new_dlg (fn, 150 LOC)
pub fn ws20_GuiWindowsWindowMain_NewDlg(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "gui",
        module_path: "gui::windows::window_main",
        item_kind: "fn",
        symbol_name: "new_dlg",
        upstream_file_loc: 150,
    };
}

// crates.io/winsafe@0.0.29 gui::windows::window_main::run_main (fn, 150 LOC)
pub fn ws20_GuiWindowsWindowMain_RunMain(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "gui",
        module_path: "gui::windows::window_main",
        item_kind: "fn",
        symbol_name: "run_main",
        upstream_file_loc: 150,
    };
}

// crates.io/winsafe@0.0.29 gui::windows::window_main::on (fn, 150 LOC)
pub fn ws20_GuiWindowsWindowMain_On(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "gui",
        module_path: "gui::windows::window_main",
        item_kind: "fn",
        symbol_name: "on",
        upstream_file_loc: 150,
    };
}

// crates.io/winsafe@0.0.29 gui::windows::window_main::close (fn, 150 LOC)
pub fn ws20_GuiWindowsWindowMain_Close(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "gui",
        module_path: "gui::windows::window_main",
        item_kind: "fn",
        symbol_name: "close",
        upstream_file_loc: 150,
    };
}

// crates.io/winsafe@0.0.29 gui::windows::window_message_only::WindowMessageOnly (struct, 92 LOC)
pub fn ws20_GuiWindowsWindowMessageOnly_WindowMessageOnly(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "gui",
        module_path: "gui::windows::window_message_only",
        item_kind: "struct",
        symbol_name: "WindowMessageOnly",
        upstream_file_loc: 92,
    };
}

// crates.io/winsafe@0.0.29 gui::windows::window_message_only::as_ref (fn, 92 LOC)
pub fn ws20_GuiWindowsWindowMessageOnly_AsRef(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "gui",
        module_path: "gui::windows::window_message_only",
        item_kind: "fn",
        symbol_name: "as_ref",
        upstream_file_loc: 92,
    };
}

// crates.io/winsafe@0.0.29 gui::windows::window_message_only::hwnd (fn, 92 LOC)
pub fn ws20_GuiWindowsWindowMessageOnly_Hwnd(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "gui",
        module_path: "gui::windows::window_message_only",
        item_kind: "fn",
        symbol_name: "hwnd",
        upstream_file_loc: 92,
    };
}

// crates.io/winsafe@0.0.29 gui::windows::window_message_only::as_any (fn, 92 LOC)
pub fn ws20_GuiWindowsWindowMessageOnly_AsAny(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "gui",
        module_path: "gui::windows::window_message_only",
        item_kind: "fn",
        symbol_name: "as_any",
        upstream_file_loc: 92,
    };
}

// crates.io/winsafe@0.0.29 gui::windows::window_message_only::create (fn, 92 LOC)
pub fn ws20_GuiWindowsWindowMessageOnly_Create(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "gui",
        module_path: "gui::windows::window_message_only",
        item_kind: "fn",
        symbol_name: "create",
        upstream_file_loc: 92,
    };
}

// crates.io/winsafe@0.0.29 gui::windows::window_message_only::on (fn, 92 LOC)
pub fn ws20_GuiWindowsWindowMessageOnly_On(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "gui",
        module_path: "gui::windows::window_message_only",
        item_kind: "fn",
        symbol_name: "on",
        upstream_file_loc: 92,
    };
}

// crates.io/winsafe@0.0.29 gui::windows::window_modal::RawDlg (enum, 100 LOC)
pub fn ws20_GuiWindowsWindowModal_RawDlg(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "gui",
        module_path: "gui::windows::window_modal",
        item_kind: "enum",
        symbol_name: "RawDlg",
        upstream_file_loc: 100,
    };
}

// crates.io/winsafe@0.0.29 gui::windows::window_modal::WindowModal (struct, 100 LOC)
pub fn ws20_GuiWindowsWindowModal_WindowModal(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "gui",
        module_path: "gui::windows::window_modal",
        item_kind: "struct",
        symbol_name: "WindowModal",
        upstream_file_loc: 100,
    };
}

// crates.io/winsafe@0.0.29 gui::windows::window_modal::as_ref (fn, 100 LOC)
pub fn ws20_GuiWindowsWindowModal_AsRef(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "gui",
        module_path: "gui::windows::window_modal",
        item_kind: "fn",
        symbol_name: "as_ref",
        upstream_file_loc: 100,
    };
}

// crates.io/winsafe@0.0.29 gui::windows::window_modal::hwnd (fn, 100 LOC)
pub fn ws20_GuiWindowsWindowModal_Hwnd(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "gui",
        module_path: "gui::windows::window_modal",
        item_kind: "fn",
        symbol_name: "hwnd",
        upstream_file_loc: 100,
    };
}

// crates.io/winsafe@0.0.29 gui::windows::window_modal::as_any (fn, 100 LOC)
pub fn ws20_GuiWindowsWindowModal_AsAny(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "gui",
        module_path: "gui::windows::window_modal",
        item_kind: "fn",
        symbol_name: "as_any",
        upstream_file_loc: 100,
    };
}

// crates.io/winsafe@0.0.29 gui::windows::window_modal::new_dlg (fn, 100 LOC)
pub fn ws20_GuiWindowsWindowModal_NewDlg(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "gui",
        module_path: "gui::windows::window_modal",
        item_kind: "fn",
        symbol_name: "new_dlg",
        upstream_file_loc: 100,
    };
}

// crates.io/winsafe@0.0.29 gui::windows::window_modal::show_modal (fn, 100 LOC)
pub fn ws20_GuiWindowsWindowModal_ShowModal(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "gui",
        module_path: "gui::windows::window_modal",
        item_kind: "fn",
        symbol_name: "show_modal",
        upstream_file_loc: 100,
    };
}

// crates.io/winsafe@0.0.29 gui::windows::window_modal::on (fn, 100 LOC)
pub fn ws20_GuiWindowsWindowModal_On(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "gui",
        module_path: "gui::windows::window_modal",
        item_kind: "fn",
        symbol_name: "on",
        upstream_file_loc: 100,
    };
}

// crates.io/winsafe@0.0.29 gui::windows::window_modal::close (fn, 100 LOC)
pub fn ws20_GuiWindowsWindowModal_Close(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "gui",
        module_path: "gui::windows::window_modal",
        item_kind: "fn",
        symbol_name: "close",
        upstream_file_loc: 100,
    };
}

// crates.io/winsafe@0.0.29 gui::windows::window_modeless::RawDlg (enum, 98 LOC)
pub fn ws20_GuiWindowsWindowModeless_RawDlg(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "gui",
        module_path: "gui::windows::window_modeless",
        item_kind: "enum",
        symbol_name: "RawDlg",
        upstream_file_loc: 98,
    };
}

// crates.io/winsafe@0.0.29 gui::windows::window_modeless::WindowModeless (struct, 98 LOC)
pub fn ws20_GuiWindowsWindowModeless_WindowModeless(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "gui",
        module_path: "gui::windows::window_modeless",
        item_kind: "struct",
        symbol_name: "WindowModeless",
        upstream_file_loc: 98,
    };
}

// crates.io/winsafe@0.0.29 gui::windows::window_modeless::as_ref (fn, 98 LOC)
pub fn ws20_GuiWindowsWindowModeless_AsRef(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "gui",
        module_path: "gui::windows::window_modeless",
        item_kind: "fn",
        symbol_name: "as_ref",
        upstream_file_loc: 98,
    };
}

// crates.io/winsafe@0.0.29 gui::windows::window_modeless::hwnd (fn, 98 LOC)
pub fn ws20_GuiWindowsWindowModeless_Hwnd(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "gui",
        module_path: "gui::windows::window_modeless",
        item_kind: "fn",
        symbol_name: "hwnd",
        upstream_file_loc: 98,
    };
}

// crates.io/winsafe@0.0.29 gui::windows::window_modeless::as_any (fn, 98 LOC)
pub fn ws20_GuiWindowsWindowModeless_AsAny(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "gui",
        module_path: "gui::windows::window_modeless",
        item_kind: "fn",
        symbol_name: "as_any",
        upstream_file_loc: 98,
    };
}

// crates.io/winsafe@0.0.29 gui::windows::window_modeless::new_dlg (fn, 98 LOC)
pub fn ws20_GuiWindowsWindowModeless_NewDlg(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "gui",
        module_path: "gui::windows::window_modeless",
        item_kind: "fn",
        symbol_name: "new_dlg",
        upstream_file_loc: 98,
    };
}

// crates.io/winsafe@0.0.29 gui::windows::window_modeless::on (fn, 98 LOC)
pub fn ws20_GuiWindowsWindowModeless_On(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "gui",
        module_path: "gui::windows::window_modeless",
        item_kind: "fn",
        symbol_name: "on",
        upstream_file_loc: 98,
    };
}

// crates.io/winsafe@0.0.29 gui::windows::window_modeless::close (fn, 98 LOC)
pub fn ws20_GuiWindowsWindowModeless_Close(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "gui",
        module_path: "gui::windows::window_modeless",
        item_kind: "fn",
        symbol_name: "close",
        upstream_file_loc: 98,
    };
}

// crates.io/winsafe@0.0.29 htmlhelp::co::DISPLAY_TOPIC (const, 39 LOC)
pub fn ws20_HtmlhelpCo_DISPLAYTOPIC(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "htmlhelp",
        module_path: "htmlhelp::co",
        item_kind: "const",
        symbol_name: "DISPLAY_TOPIC",
        upstream_file_loc: 39,
    };
}

// crates.io/winsafe@0.0.29 htmlhelp::co::HELP_FINDER (const, 39 LOC)
pub fn ws20_HtmlhelpCo_HELPFINDER(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "htmlhelp",
        module_path: "htmlhelp::co",
        item_kind: "const",
        symbol_name: "HELP_FINDER",
        upstream_file_loc: 39,
    };
}

// crates.io/winsafe@0.0.29 htmlhelp::co::DISPLAY_TOC (const, 39 LOC)
pub fn ws20_HtmlhelpCo_DISPLAYTOC(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "htmlhelp",
        module_path: "htmlhelp::co",
        item_kind: "const",
        symbol_name: "DISPLAY_TOC",
        upstream_file_loc: 39,
    };
}

// crates.io/winsafe@0.0.29 htmlhelp::co::DISPLAY_INDEX (const, 39 LOC)
pub fn ws20_HtmlhelpCo_DISPLAYINDEX(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "htmlhelp",
        module_path: "htmlhelp::co",
        item_kind: "const",
        symbol_name: "DISPLAY_INDEX",
        upstream_file_loc: 39,
    };
}

// crates.io/winsafe@0.0.29 htmlhelp::co::DISPLAY_SEARCH (const, 39 LOC)
pub fn ws20_HtmlhelpCo_DISPLAYSEARCH(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "htmlhelp",
        module_path: "htmlhelp::co",
        item_kind: "const",
        symbol_name: "DISPLAY_SEARCH",
        upstream_file_loc: 39,
    };
}

// crates.io/winsafe@0.0.29 htmlhelp::co::SET_WIN_TYPE (const, 39 LOC)
pub fn ws20_HtmlhelpCo_SETWINTYPE(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "htmlhelp",
        module_path: "htmlhelp::co",
        item_kind: "const",
        symbol_name: "SET_WIN_TYPE",
        upstream_file_loc: 39,
    };
}

// crates.io/winsafe@0.0.29 htmlhelp::co::GET_WIN_TYPE (const, 39 LOC)
pub fn ws20_HtmlhelpCo_GETWINTYPE(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "htmlhelp",
        module_path: "htmlhelp::co",
        item_kind: "const",
        symbol_name: "GET_WIN_TYPE",
        upstream_file_loc: 39,
    };
}

// crates.io/winsafe@0.0.29 htmlhelp::co::GET_WIN_HANDLE (const, 39 LOC)
pub fn ws20_HtmlhelpCo_GETWINHANDLE(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "htmlhelp",
        module_path: "htmlhelp::co",
        item_kind: "const",
        symbol_name: "GET_WIN_HANDLE",
        upstream_file_loc: 39,
    };
}

// crates.io/winsafe@0.0.29 htmlhelp::co::ENUM_INFO_TYPE (const, 39 LOC)
pub fn ws20_HtmlhelpCo_ENUMINFOTYPE(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "htmlhelp",
        module_path: "htmlhelp::co",
        item_kind: "const",
        symbol_name: "ENUM_INFO_TYPE",
        upstream_file_loc: 39,
    };
}

// crates.io/winsafe@0.0.29 htmlhelp::co::SET_INFO_TYPE (const, 39 LOC)
pub fn ws20_HtmlhelpCo_SETINFOTYPE(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "htmlhelp",
        module_path: "htmlhelp::co",
        item_kind: "const",
        symbol_name: "SET_INFO_TYPE",
        upstream_file_loc: 39,
    };
}

// crates.io/winsafe@0.0.29 htmlhelp::co::SYNC (const, 39 LOC)
pub fn ws20_HtmlhelpCo_SYNC(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "htmlhelp",
        module_path: "htmlhelp::co",
        item_kind: "const",
        symbol_name: "SYNC",
        upstream_file_loc: 39,
    };
}

// crates.io/winsafe@0.0.29 htmlhelp::co::RESERVED1 (const, 39 LOC)
pub fn ws20_HtmlhelpCo_RESERVED1(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "htmlhelp",
        module_path: "htmlhelp::co",
        item_kind: "const",
        symbol_name: "RESERVED1",
        upstream_file_loc: 39,
    };
}

// crates.io/winsafe@0.0.29 htmlhelp::co::RESERVED2 (const, 39 LOC)
pub fn ws20_HtmlhelpCo_RESERVED2(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "htmlhelp",
        module_path: "htmlhelp::co",
        item_kind: "const",
        symbol_name: "RESERVED2",
        upstream_file_loc: 39,
    };
}

// crates.io/winsafe@0.0.29 htmlhelp::co::RESERVED3 (const, 39 LOC)
pub fn ws20_HtmlhelpCo_RESERVED3(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "htmlhelp",
        module_path: "htmlhelp::co",
        item_kind: "const",
        symbol_name: "RESERVED3",
        upstream_file_loc: 39,
    };
}

// crates.io/winsafe@0.0.29 htmlhelp::co::KEYWORD_LOOKUP (const, 39 LOC)
pub fn ws20_HtmlhelpCo_KEYWORDLOOKUP(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "htmlhelp",
        module_path: "htmlhelp::co",
        item_kind: "const",
        symbol_name: "KEYWORD_LOOKUP",
        upstream_file_loc: 39,
    };
}

// crates.io/winsafe@0.0.29 htmlhelp::co::DISPLAY_TEXT_POPUP (const, 39 LOC)
pub fn ws20_HtmlhelpCo_DISPLAYTEXTPOPUP(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "htmlhelp",
        module_path: "htmlhelp::co",
        item_kind: "const",
        symbol_name: "DISPLAY_TEXT_POPUP",
        upstream_file_loc: 39,
    };
}

// crates.io/winsafe@0.0.29 htmlhelp::co::HELP_CONTEXT (const, 39 LOC)
pub fn ws20_HtmlhelpCo_HELPCONTEXT(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "htmlhelp",
        module_path: "htmlhelp::co",
        item_kind: "const",
        symbol_name: "HELP_CONTEXT",
        upstream_file_loc: 39,
    };
}

// crates.io/winsafe@0.0.29 htmlhelp::co::TP_HELP_CONTEXTMENU (const, 39 LOC)
pub fn ws20_HtmlhelpCo_TPHELPCONTEXTMENU(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "htmlhelp",
        module_path: "htmlhelp::co",
        item_kind: "const",
        symbol_name: "TP_HELP_CONTEXTMENU",
        upstream_file_loc: 39,
    };
}

// crates.io/winsafe@0.0.29 htmlhelp::co::TP_HELP_WM_HELP (const, 39 LOC)
pub fn ws20_HtmlhelpCo_TPHELPWMHELP(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "htmlhelp",
        module_path: "htmlhelp::co",
        item_kind: "const",
        symbol_name: "TP_HELP_WM_HELP",
        upstream_file_loc: 39,
    };
}

// crates.io/winsafe@0.0.29 htmlhelp::co::CLOSE_ALL (const, 39 LOC)
pub fn ws20_HtmlhelpCo_CLOSEALL(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "htmlhelp",
        module_path: "htmlhelp::co",
        item_kind: "const",
        symbol_name: "CLOSE_ALL",
        upstream_file_loc: 39,
    };
}

// crates.io/winsafe@0.0.29 htmlhelp::co::ALINK_LOOKUP (const, 39 LOC)
pub fn ws20_HtmlhelpCo_ALINKLOOKUP(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "htmlhelp",
        module_path: "htmlhelp::co",
        item_kind: "const",
        symbol_name: "ALINK_LOOKUP",
        upstream_file_loc: 39,
    };
}

// crates.io/winsafe@0.0.29 htmlhelp::co::GET_LAST_ERROR (const, 39 LOC)
pub fn ws20_HtmlhelpCo_GETLASTERROR(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "htmlhelp",
        module_path: "htmlhelp::co",
        item_kind: "const",
        symbol_name: "GET_LAST_ERROR",
        upstream_file_loc: 39,
    };
}

// crates.io/winsafe@0.0.29 htmlhelp::co::ENUM_CATEGORY (const, 39 LOC)
pub fn ws20_HtmlhelpCo_ENUMCATEGORY(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "htmlhelp",
        module_path: "htmlhelp::co",
        item_kind: "const",
        symbol_name: "ENUM_CATEGORY",
        upstream_file_loc: 39,
    };
}

// crates.io/winsafe@0.0.29 htmlhelp::co::ENUM_CATEGORY_IT (const, 39 LOC)
pub fn ws20_HtmlhelpCo_ENUMCATEGORYIT(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "htmlhelp",
        module_path: "htmlhelp::co",
        item_kind: "const",
        symbol_name: "ENUM_CATEGORY_IT",
        upstream_file_loc: 39,
    };
}

// crates.io/winsafe@0.0.29 htmlhelp::co::RESET_IT_FILTER (const, 39 LOC)
pub fn ws20_HtmlhelpCo_RESETITFILTER(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "htmlhelp",
        module_path: "htmlhelp::co",
        item_kind: "const",
        symbol_name: "RESET_IT_FILTER",
        upstream_file_loc: 39,
    };
}

// crates.io/winsafe@0.0.29 htmlhelp::co::SET_INCLUSIVE_FILTER (const, 39 LOC)
pub fn ws20_HtmlhelpCo_SETINCLUSIVEFILTER(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "htmlhelp",
        module_path: "htmlhelp::co",
        item_kind: "const",
        symbol_name: "SET_INCLUSIVE_FILTER",
        upstream_file_loc: 39,
    };
}

// crates.io/winsafe@0.0.29 htmlhelp::co::SET_EXCLUSIVE_FILTER (const, 39 LOC)
pub fn ws20_HtmlhelpCo_SETEXCLUSIVEFILTER(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "htmlhelp",
        module_path: "htmlhelp::co",
        item_kind: "const",
        symbol_name: "SET_EXCLUSIVE_FILTER",
        upstream_file_loc: 39,
    };
}

// crates.io/winsafe@0.0.29 htmlhelp::co::INITIALIZE (const, 39 LOC)
pub fn ws20_HtmlhelpCo_INITIALIZE(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "htmlhelp",
        module_path: "htmlhelp::co",
        item_kind: "const",
        symbol_name: "INITIALIZE",
        upstream_file_loc: 39,
    };
}

// crates.io/winsafe@0.0.29 htmlhelp::co::UNINITIALIZE (const, 39 LOC)
pub fn ws20_HtmlhelpCo_UNINITIALIZE(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "htmlhelp",
        module_path: "htmlhelp::co",
        item_kind: "const",
        symbol_name: "UNINITIALIZE",
        upstream_file_loc: 39,
    };
}

// crates.io/winsafe@0.0.29 htmlhelp::co::SET_QUERYSERVICE (const, 39 LOC)
pub fn ws20_HtmlhelpCo_SETQUERYSERVICE(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "htmlhelp",
        module_path: "htmlhelp::co",
        item_kind: "const",
        symbol_name: "SET_QUERYSERVICE",
        upstream_file_loc: 39,
    };
}

// crates.io/winsafe@0.0.29 htmlhelp::co::PRETRANSLATEMESSAGE (const, 39 LOC)
pub fn ws20_HtmlhelpCo_PRETRANSLATEMESSAGE(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "htmlhelp",
        module_path: "htmlhelp::co",
        item_kind: "const",
        symbol_name: "PRETRANSLATEMESSAGE",
        upstream_file_loc: 39,
    };
}

// crates.io/winsafe@0.0.29 htmlhelp::co::SET_GLOBAL_PROPERTY (const, 39 LOC)
pub fn ws20_HtmlhelpCo_SETGLOBALPROPERTY(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "htmlhelp",
        module_path: "htmlhelp::co",
        item_kind: "const",
        symbol_name: "SET_GLOBAL_PROPERTY",
        upstream_file_loc: 39,
    };
}

// crates.io/winsafe@0.0.29 htmlhelp::co::SAFE_DISPLAY_TOPIC (const, 39 LOC)
pub fn ws20_HtmlhelpCo_SAFEDISPLAYTOPIC(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "htmlhelp",
        module_path: "htmlhelp::co",
        item_kind: "const",
        symbol_name: "SAFE_DISPLAY_TOPIC",
        upstream_file_loc: 39,
    };
}

// crates.io/winsafe@0.0.29 htmlhelp::enums::HhCmd (enum, 85 LOC)
pub fn ws20_HtmlhelpEnums_HhCmd(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "htmlhelp",
        module_path: "htmlhelp::enums",
        item_kind: "enum",
        symbol_name: "HhCmd",
        upstream_file_loc: 85,
    };
}

// crates.io/winsafe@0.0.29 htmlhelp::enums::as_data (fn, 85 LOC)
pub fn ws20_HtmlhelpEnums_AsData(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "htmlhelp",
        module_path: "htmlhelp::enums",
        item_kind: "fn",
        symbol_name: "as_data",
        upstream_file_loc: 85,
    };
}

// crates.io/winsafe@0.0.29 htmlhelp::enums::gen_str (fn, 85 LOC)
pub fn ws20_HtmlhelpEnums_GenStr(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "htmlhelp",
        module_path: "htmlhelp::enums",
        item_kind: "fn",
        symbol_name: "gen_str",
        upstream_file_loc: 85,
    };
}

// crates.io/winsafe@0.0.29 htmlhelp::enums::gen_vec (fn, 85 LOC)
pub fn ws20_HtmlhelpEnums_GenVec(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "htmlhelp",
        module_path: "htmlhelp::enums",
        item_kind: "fn",
        symbol_name: "gen_vec",
        upstream_file_loc: 85,
    };
}

// crates.io/winsafe@0.0.29 htmlhelp::enums::HhCmdData (enum, 85 LOC)
pub fn ws20_HtmlhelpEnums_HhCmdData(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "htmlhelp",
        module_path: "htmlhelp::enums",
        item_kind: "enum",
        symbol_name: "HhCmdData",
        upstream_file_loc: 85,
    };
}

// crates.io/winsafe@0.0.29 htmlhelp::enums::serialize (fn, 85 LOC)
pub fn ws20_HtmlhelpEnums_Serialize(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "htmlhelp",
        module_path: "htmlhelp::enums",
        item_kind: "fn",
        symbol_name: "serialize",
        upstream_file_loc: 85,
    };
}

// crates.io/winsafe@0.0.29 htmlhelp::ffi::HtmlHelpW (fn, 16 LOC)
pub fn ws20_HtmlhelpFfi_HtmlHelpW(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "htmlhelp",
        module_path: "htmlhelp::ffi",
        item_kind: "fn",
        symbol_name: "HtmlHelpW",
        upstream_file_loc: 16,
    };
}

// crates.io/winsafe@0.0.29 htmlhelp::handles::hwnd::HtmlHelp (fn, 20 LOC)
pub fn ws20_HtmlhelpHandlesHwnd_HtmlHelp(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "htmlhelp",
        module_path: "htmlhelp::handles::hwnd",
        item_kind: "fn",
        symbol_name: "HtmlHelp",
        upstream_file_loc: 20,
    };
}

// crates.io/winsafe@0.0.29 kernel::aliases::AnyResult (type, 24 LOC)
pub fn ws20_KernelAliases_AnyResult(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "kernel",
        module_path: "kernel::aliases",
        item_kind: "type",
        symbol_name: "AnyResult",
        upstream_file_loc: 24,
    };
}

// crates.io/winsafe@0.0.29 kernel::aliases::SysResult (type, 24 LOC)
pub fn ws20_KernelAliases_SysResult(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "kernel",
        module_path: "kernel::aliases",
        item_kind: "type",
        symbol_name: "SysResult",
        upstream_file_loc: 24,
    };
}

// crates.io/winsafe@0.0.29 kernel::enums::AddrStr (enum, 221 LOC)
pub fn ws20_KernelEnums_AddrStr(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "kernel",
        module_path: "kernel::enums",
        item_kind: "enum",
        symbol_name: "AddrStr",
        upstream_file_loc: 221,
    };
}

// crates.io/winsafe@0.0.29 kernel::enums::from_str (fn, 221 LOC)
pub fn ws20_KernelEnums_FromStr(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "kernel",
        module_path: "kernel::enums",
        item_kind: "fn",
        symbol_name: "from_str",
        upstream_file_loc: 221,
    };
}

// crates.io/winsafe@0.0.29 kernel::enums::ClaimSecurityAttr (enum, 221 LOC)
pub fn ws20_KernelEnums_ClaimSecurityAttr(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "kernel",
        module_path: "kernel::enums",
        item_kind: "enum",
        symbol_name: "ClaimSecurityAttr",
        upstream_file_loc: 221,
    };
}

// crates.io/winsafe@0.0.29 kernel::enums::IdStr (enum, 221 LOC)
pub fn ws20_KernelEnums_IdStr(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "kernel",
        module_path: "kernel::enums",
        item_kind: "enum",
        symbol_name: "IdStr",
        upstream_file_loc: 221,
    };
}

// crates.io/winsafe@0.0.29 kernel::enums::from_ptr (fn, 221 LOC)
pub fn ws20_KernelEnums_FromPtr(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "kernel",
        module_path: "kernel::enums",
        item_kind: "fn",
        symbol_name: "from_ptr",
        upstream_file_loc: 221,
    };
}

// crates.io/winsafe@0.0.29 kernel::enums::as_ptr (fn, 221 LOC)
pub fn ws20_KernelEnums_AsPtr(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "kernel",
        module_path: "kernel::enums",
        item_kind: "fn",
        symbol_name: "as_ptr",
        upstream_file_loc: 221,
    };
}

// crates.io/winsafe@0.0.29 kernel::enums::PidParent (enum, 221 LOC)
pub fn ws20_KernelEnums_PidParent(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "kernel",
        module_path: "kernel::enums",
        item_kind: "enum",
        symbol_name: "PidParent",
        upstream_file_loc: 221,
    };
}

// crates.io/winsafe@0.0.29 kernel::enums::fn (const, 221 LOC)
pub fn ws20_KernelEnums_Fn(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "kernel",
        module_path: "kernel::enums",
        item_kind: "const",
        symbol_name: "fn",
        upstream_file_loc: 221,
    };
}

// crates.io/winsafe@0.0.29 kernel::enums::PowerSetting (enum, 221 LOC)
pub fn ws20_KernelEnums_PowerSetting(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "kernel",
        module_path: "kernel::enums",
        item_kind: "enum",
        symbol_name: "PowerSetting",
        upstream_file_loc: 221,
    };
}

// crates.io/winsafe@0.0.29 kernel::enums::PowerSettingAwayMode (enum, 221 LOC)
pub fn ws20_KernelEnums_PowerSettingAwayMode(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "kernel",
        module_path: "kernel::enums",
        item_kind: "enum",
        symbol_name: "PowerSettingAwayMode",
        upstream_file_loc: 221,
    };
}

// crates.io/winsafe@0.0.29 kernel::enums::PowerSettingLid (enum, 221 LOC)
pub fn ws20_KernelEnums_PowerSettingLid(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "kernel",
        module_path: "kernel::enums",
        item_kind: "enum",
        symbol_name: "PowerSettingLid",
        upstream_file_loc: 221,
    };
}

// crates.io/winsafe@0.0.29 kernel::enums::RtStr (enum, 221 LOC)
pub fn ws20_KernelEnums_RtStr(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "kernel",
        module_path: "kernel::enums",
        item_kind: "enum",
        symbol_name: "RtStr",
        upstream_file_loc: 221,
    };
}

// crates.io/winsafe@0.0.29 kernel::ffi_types::BOOL (type, 13 LOC)
pub fn ws20_KernelFfiTypes_BOOL(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "kernel",
        module_path: "kernel::ffi_types",
        item_kind: "type",
        symbol_name: "BOOL",
        upstream_file_loc: 13,
    };
}

// crates.io/winsafe@0.0.29 kernel::ffi_types::COMPTR (type, 13 LOC)
pub fn ws20_KernelFfiTypes_COMPTR(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "kernel",
        module_path: "kernel::ffi_types",
        item_kind: "type",
        symbol_name: "COMPTR",
        upstream_file_loc: 13,
    };
}

// crates.io/winsafe@0.0.29 kernel::ffi_types::HANDLE (type, 13 LOC)
pub fn ws20_KernelFfiTypes_HANDLE(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "kernel",
        module_path: "kernel::ffi_types",
        item_kind: "type",
        symbol_name: "HANDLE",
        upstream_file_loc: 13,
    };
}

// crates.io/winsafe@0.0.29 kernel::ffi_types::HRES (type, 13 LOC)
pub fn ws20_KernelFfiTypes_HRES(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "kernel",
        module_path: "kernel::ffi_types",
        item_kind: "type",
        symbol_name: "HRES",
        upstream_file_loc: 13,
    };
}

// crates.io/winsafe@0.0.29 kernel::ffi_types::PCSTR (type, 13 LOC)
pub fn ws20_KernelFfiTypes_PCSTR(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "kernel",
        module_path: "kernel::ffi_types",
        item_kind: "type",
        symbol_name: "PCSTR",
        upstream_file_loc: 13,
    };
}

// crates.io/winsafe@0.0.29 kernel::ffi_types::PCVOID (type, 13 LOC)
pub fn ws20_KernelFfiTypes_PCVOID(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "kernel",
        module_path: "kernel::ffi_types",
        item_kind: "type",
        symbol_name: "PCVOID",
        upstream_file_loc: 13,
    };
}

// crates.io/winsafe@0.0.29 kernel::ffi_types::PFUNC (type, 13 LOC)
pub fn ws20_KernelFfiTypes_PFUNC(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "kernel",
        module_path: "kernel::ffi_types",
        item_kind: "type",
        symbol_name: "PFUNC",
        upstream_file_loc: 13,
    };
}

// crates.io/winsafe@0.0.29 kernel::ffi_types::PSTR (type, 13 LOC)
pub fn ws20_KernelFfiTypes_PSTR(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "kernel",
        module_path: "kernel::ffi_types",
        item_kind: "type",
        symbol_name: "PSTR",
        upstream_file_loc: 13,
    };
}

// crates.io/winsafe@0.0.29 kernel::ffi_types::PVOID (type, 13 LOC)
pub fn ws20_KernelFfiTypes_PVOID(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "kernel",
        module_path: "kernel::ffi_types",
        item_kind: "type",
        symbol_name: "PVOID",
        upstream_file_loc: 13,
    };
}

// crates.io/winsafe@0.0.29 kernel::funcs::AttachConsole (fn, 1791 LOC)
pub fn ws20_KernelFuncs_AttachConsole(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "kernel",
        module_path: "kernel::funcs",
        item_kind: "fn",
        symbol_name: "AttachConsole",
        upstream_file_loc: 1791,
    };
}

// crates.io/winsafe@0.0.29 kernel::funcs::FreeConsole (fn, 1791 LOC)
pub fn ws20_KernelFuncs_FreeConsole(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "kernel",
        module_path: "kernel::funcs",
        item_kind: "fn",
        symbol_name: "FreeConsole",
        upstream_file_loc: 1791,
    };
}

// crates.io/winsafe@0.0.29 kernel::funcs::CopyFile (fn, 1791 LOC)
pub fn ws20_KernelFuncs_CopyFile(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "kernel",
        module_path: "kernel::funcs",
        item_kind: "fn",
        symbol_name: "CopyFile",
        upstream_file_loc: 1791,
    };
}

// crates.io/winsafe@0.0.29 kernel::funcs::CreateDirectory (fn, 1791 LOC)
pub fn ws20_KernelFuncs_CreateDirectory(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "kernel",
        module_path: "kernel::funcs",
        item_kind: "fn",
        symbol_name: "CreateDirectory",
        upstream_file_loc: 1791,
    };
}

// crates.io/winsafe@0.0.29 kernel::funcs::CreateProcess (fn, 1791 LOC)
pub fn ws20_KernelFuncs_CreateProcess(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "kernel",
        module_path: "kernel::funcs",
        item_kind: "fn",
        symbol_name: "CreateProcess",
        upstream_file_loc: 1791,
    };
}

// crates.io/winsafe@0.0.29 kernel::funcs::DeleteFile (fn, 1791 LOC)
pub fn ws20_KernelFuncs_DeleteFile(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "kernel",
        module_path: "kernel::funcs",
        item_kind: "fn",
        symbol_name: "DeleteFile",
        upstream_file_loc: 1791,
    };
}

// crates.io/winsafe@0.0.29 kernel::funcs::ExitProcess (fn, 1791 LOC)
pub fn ws20_KernelFuncs_ExitProcess(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "kernel",
        module_path: "kernel::funcs",
        item_kind: "fn",
        symbol_name: "ExitProcess",
        upstream_file_loc: 1791,
    };
}

// crates.io/winsafe@0.0.29 kernel::funcs::ExitThread (fn, 1791 LOC)
pub fn ws20_KernelFuncs_ExitThread(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "kernel",
        module_path: "kernel::funcs",
        item_kind: "fn",
        symbol_name: "ExitThread",
        upstream_file_loc: 1791,
    };
}

// crates.io/winsafe@0.0.29 kernel::funcs::ExpandEnvironmentStrings (fn, 1791 LOC)
pub fn ws20_KernelFuncs_ExpandEnvironmentStrings(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "kernel",
        module_path: "kernel::funcs",
        item_kind: "fn",
        symbol_name: "ExpandEnvironmentStrings",
        upstream_file_loc: 1791,
    };
}

// crates.io/winsafe@0.0.29 kernel::funcs::FileTimeToSystemTime (fn, 1791 LOC)
pub fn ws20_KernelFuncs_FileTimeToSystemTime(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "kernel",
        module_path: "kernel::funcs",
        item_kind: "fn",
        symbol_name: "FileTimeToSystemTime",
        upstream_file_loc: 1791,
    };
}

// crates.io/winsafe@0.0.29 kernel::funcs::FlushProcessWriteBuffers (fn, 1791 LOC)
pub fn ws20_KernelFuncs_FlushProcessWriteBuffers(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "kernel",
        module_path: "kernel::funcs",
        item_kind: "fn",
        symbol_name: "FlushProcessWriteBuffers",
        upstream_file_loc: 1791,
    };
}

// crates.io/winsafe@0.0.29 kernel::funcs::FormatMessage (fn, 1791 LOC)
pub fn ws20_KernelFuncs_FormatMessage(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "kernel",
        module_path: "kernel::funcs",
        item_kind: "fn",
        symbol_name: "FormatMessage",
        upstream_file_loc: 1791,
    };
}

// crates.io/winsafe@0.0.29 kernel::funcs::GetBinaryType (fn, 1791 LOC)
pub fn ws20_KernelFuncs_GetBinaryType(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "kernel",
        module_path: "kernel::funcs",
        item_kind: "fn",
        symbol_name: "GetBinaryType",
        upstream_file_loc: 1791,
    };
}

// crates.io/winsafe@0.0.29 kernel::funcs::GetCommandLine (fn, 1791 LOC)
pub fn ws20_KernelFuncs_GetCommandLine(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "kernel",
        module_path: "kernel::funcs",
        item_kind: "fn",
        symbol_name: "GetCommandLine",
        upstream_file_loc: 1791,
    };
}

// crates.io/winsafe@0.0.29 kernel::funcs::GetComputerName (fn, 1791 LOC)
pub fn ws20_KernelFuncs_GetComputerName(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "kernel",
        module_path: "kernel::funcs",
        item_kind: "fn",
        symbol_name: "GetComputerName",
        upstream_file_loc: 1791,
    };
}

// crates.io/winsafe@0.0.29 kernel::funcs::GetCurrentDirectory (fn, 1791 LOC)
pub fn ws20_KernelFuncs_GetCurrentDirectory(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "kernel",
        module_path: "kernel::funcs",
        item_kind: "fn",
        symbol_name: "GetCurrentDirectory",
        upstream_file_loc: 1791,
    };
}

// crates.io/winsafe@0.0.29 kernel::funcs::GetCurrentProcessId (fn, 1791 LOC)
pub fn ws20_KernelFuncs_GetCurrentProcessId(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "kernel",
        module_path: "kernel::funcs",
        item_kind: "fn",
        symbol_name: "GetCurrentProcessId",
        upstream_file_loc: 1791,
    };
}

// crates.io/winsafe@0.0.29 kernel::funcs::GetCurrentThreadId (fn, 1791 LOC)
pub fn ws20_KernelFuncs_GetCurrentThreadId(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "kernel",
        module_path: "kernel::funcs",
        item_kind: "fn",
        symbol_name: "GetCurrentThreadId",
        upstream_file_loc: 1791,
    };
}

// crates.io/winsafe@0.0.29 kernel::funcs::GetDriveType (fn, 1791 LOC)
pub fn ws20_KernelFuncs_GetDriveType(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "kernel",
        module_path: "kernel::funcs",
        item_kind: "fn",
        symbol_name: "GetDriveType",
        upstream_file_loc: 1791,
    };
}

// crates.io/winsafe@0.0.29 kernel::funcs::GetDiskFreeSpaceEx (fn, 1791 LOC)
pub fn ws20_KernelFuncs_GetDiskFreeSpaceEx(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "kernel",
        module_path: "kernel::funcs",
        item_kind: "fn",
        symbol_name: "GetDiskFreeSpaceEx",
        upstream_file_loc: 1791,
    };
}

// crates.io/winsafe@0.0.29 kernel::funcs::GetDiskSpaceInformation (fn, 1791 LOC)
pub fn ws20_KernelFuncs_GetDiskSpaceInformation(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "kernel",
        module_path: "kernel::funcs",
        item_kind: "fn",
        symbol_name: "GetDiskSpaceInformation",
        upstream_file_loc: 1791,
    };
}

// crates.io/winsafe@0.0.29 kernel::funcs::GetEnvironmentStrings (fn, 1791 LOC)
pub fn ws20_KernelFuncs_GetEnvironmentStrings(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "kernel",
        module_path: "kernel::funcs",
        item_kind: "fn",
        symbol_name: "GetEnvironmentStrings",
        upstream_file_loc: 1791,
    };
}

// crates.io/winsafe@0.0.29 kernel::funcs::GetFileAttributes (fn, 1791 LOC)
pub fn ws20_KernelFuncs_GetFileAttributes(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "kernel",
        module_path: "kernel::funcs",
        item_kind: "fn",
        symbol_name: "GetFileAttributes",
        upstream_file_loc: 1791,
    };
}

// crates.io/winsafe@0.0.29 kernel::funcs::INVALID (const, 1791 LOC)
pub fn ws20_KernelFuncs_INVALID(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "kernel",
        module_path: "kernel::funcs",
        item_kind: "const",
        symbol_name: "INVALID",
        upstream_file_loc: 1791,
    };
}

// crates.io/winsafe@0.0.29 kernel::funcs::GetFileAttributesEx (fn, 1791 LOC)
pub fn ws20_KernelFuncs_GetFileAttributesEx(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "kernel",
        module_path: "kernel::funcs",
        item_kind: "fn",
        symbol_name: "GetFileAttributesEx",
        upstream_file_loc: 1791,
    };
}

// crates.io/winsafe@0.0.29 kernel::funcs::GetFirmwareType (fn, 1791 LOC)
pub fn ws20_KernelFuncs_GetFirmwareType(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "kernel",
        module_path: "kernel::funcs",
        item_kind: "fn",
        symbol_name: "GetFirmwareType",
        upstream_file_loc: 1791,
    };
}

// crates.io/winsafe@0.0.29 kernel::funcs::GetLargePageMinimum (fn, 1791 LOC)
pub fn ws20_KernelFuncs_GetLargePageMinimum(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "kernel",
        module_path: "kernel::funcs",
        item_kind: "fn",
        symbol_name: "GetLargePageMinimum",
        upstream_file_loc: 1791,
    };
}

// crates.io/winsafe@0.0.29 kernel::funcs::GetLastError (fn, 1791 LOC)
pub fn ws20_KernelFuncs_GetLastError(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "kernel",
        module_path: "kernel::funcs",
        item_kind: "fn",
        symbol_name: "GetLastError",
        upstream_file_loc: 1791,
    };
}

// crates.io/winsafe@0.0.29 kernel::funcs::GetLocalTime (fn, 1791 LOC)
pub fn ws20_KernelFuncs_GetLocalTime(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "kernel",
        module_path: "kernel::funcs",
        item_kind: "fn",
        symbol_name: "GetLocalTime",
        upstream_file_loc: 1791,
    };
}

// crates.io/winsafe@0.0.29 kernel::funcs::GetLogicalDrives (fn, 1791 LOC)
pub fn ws20_KernelFuncs_GetLogicalDrives(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "kernel",
        module_path: "kernel::funcs",
        item_kind: "fn",
        symbol_name: "GetLogicalDrives",
        upstream_file_loc: 1791,
    };
}

// crates.io/winsafe@0.0.29 kernel::funcs::GetLogicalDriveStrings (fn, 1791 LOC)
pub fn ws20_KernelFuncs_GetLogicalDriveStrings(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "kernel",
        module_path: "kernel::funcs",
        item_kind: "fn",
        symbol_name: "GetLogicalDriveStrings",
        upstream_file_loc: 1791,
    };
}

// crates.io/winsafe@0.0.29 kernel::funcs::GetLongPathName (fn, 1791 LOC)
pub fn ws20_KernelFuncs_GetLongPathName(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "kernel",
        module_path: "kernel::funcs",
        item_kind: "fn",
        symbol_name: "GetLongPathName",
        upstream_file_loc: 1791,
    };
}

// crates.io/winsafe@0.0.29 kernel::funcs::GetNativeSystemInfo (fn, 1791 LOC)
pub fn ws20_KernelFuncs_GetNativeSystemInfo(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "kernel",
        module_path: "kernel::funcs",
        item_kind: "fn",
        symbol_name: "GetNativeSystemInfo",
        upstream_file_loc: 1791,
    };
}

// crates.io/winsafe@0.0.29 kernel::funcs::GetPrivateProfileSection (fn, 1791 LOC)
pub fn ws20_KernelFuncs_GetPrivateProfileSection(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "kernel",
        module_path: "kernel::funcs",
        item_kind: "fn",
        symbol_name: "GetPrivateProfileSection",
        upstream_file_loc: 1791,
    };
}

// crates.io/winsafe@0.0.29 kernel::funcs::GetPrivateProfileSectionNames (fn, 1791 LOC)
pub fn ws20_KernelFuncs_GetPrivateProfileSectionNames(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "kernel",
        module_path: "kernel::funcs",
        item_kind: "fn",
        symbol_name: "GetPrivateProfileSectionNames",
        upstream_file_loc: 1791,
    };
}

// crates.io/winsafe@0.0.29 kernel::funcs::GetPrivateProfileString (fn, 1791 LOC)
pub fn ws20_KernelFuncs_GetPrivateProfileString(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "kernel",
        module_path: "kernel::funcs",
        item_kind: "fn",
        symbol_name: "GetPrivateProfileString",
        upstream_file_loc: 1791,
    };
}

// crates.io/winsafe@0.0.29 kernel::funcs::GetStartupInfo (fn, 1791 LOC)
pub fn ws20_KernelFuncs_GetStartupInfo(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "kernel",
        module_path: "kernel::funcs",
        item_kind: "fn",
        symbol_name: "GetStartupInfo",
        upstream_file_loc: 1791,
    };
}

// crates.io/winsafe@0.0.29 kernel::funcs::GetSystemDirectory (fn, 1791 LOC)
pub fn ws20_KernelFuncs_GetSystemDirectory(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "kernel",
        module_path: "kernel::funcs",
        item_kind: "fn",
        symbol_name: "GetSystemDirectory",
        upstream_file_loc: 1791,
    };
}

// crates.io/winsafe@0.0.29 kernel::funcs::GetSystemFileCacheSize (fn, 1791 LOC)
pub fn ws20_KernelFuncs_GetSystemFileCacheSize(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "kernel",
        module_path: "kernel::funcs",
        item_kind: "fn",
        symbol_name: "GetSystemFileCacheSize",
        upstream_file_loc: 1791,
    };
}

// crates.io/winsafe@0.0.29 kernel::funcs::GetSystemInfo (fn, 1791 LOC)
pub fn ws20_KernelFuncs_GetSystemInfo(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "kernel",
        module_path: "kernel::funcs",
        item_kind: "fn",
        symbol_name: "GetSystemInfo",
        upstream_file_loc: 1791,
    };
}

pub const WINSAFE_SUB_20_COUNT: usize = 174;
