// Upstream crates.io/winsafe@0.0.29 Win32 subsystem parity module 43/45
const std = @import("std");
import { WinSafeSymbolEntry } from "./winsafe_sub_01.cp";

// crates.io/winsafe@0.0.29 kernel::utilities::encoding::UTF32BE (const, 188 LOC)
pub fn ws43_KernelUtilitiesEncoding_UTF32BE(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "kernel",
        module_path: "kernel::utilities::encoding",
        item_kind: "const",
        symbol_name: "UTF32BE",
        upstream_file_loc: 188,
    };
}

// crates.io/winsafe@0.0.29 kernel::utilities::encoding::UTF32LE (const, 188 LOC)
pub fn ws43_KernelUtilitiesEncoding_UTF32LE(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "kernel",
        module_path: "kernel::utilities::encoding",
        item_kind: "const",
        symbol_name: "UTF32LE",
        upstream_file_loc: 188,
    };
}

// crates.io/winsafe@0.0.29 kernel::utilities::encoding::SCSU (const, 188 LOC)
pub fn ws43_KernelUtilitiesEncoding_SCSU(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "kernel",
        module_path: "kernel::utilities::encoding",
        item_kind: "const",
        symbol_name: "SCSU",
        upstream_file_loc: 188,
    };
}

// crates.io/winsafe@0.0.29 kernel::utilities::encoding::BOCU1 (const, 188 LOC)
pub fn ws43_KernelUtilitiesEncoding_BOCU1(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "kernel",
        module_path: "kernel::utilities::encoding",
        item_kind: "const",
        symbol_name: "BOCU1",
        upstream_file_loc: 188,
    };
}

// crates.io/winsafe@0.0.29 kernel::utilities::encoding::guess_utf8 (fn, 188 LOC)
pub fn ws43_KernelUtilitiesEncoding_GuessUtf8(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "kernel",
        module_path: "kernel::utilities::encoding",
        item_kind: "fn",
        symbol_name: "guess_utf8",
        upstream_file_loc: 188,
    };
}

// crates.io/winsafe@0.0.29 kernel::utilities::file::FileAccess (enum, 214 LOC)
pub fn ws43_KernelUtilitiesFile_FileAccess(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "kernel",
        module_path: "kernel::utilities::file",
        item_kind: "enum",
        symbol_name: "FileAccess",
        upstream_file_loc: 214,
    };
}

// crates.io/winsafe@0.0.29 kernel::utilities::file::File (struct, 214 LOC)
pub fn ws43_KernelUtilitiesFile_File(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "kernel",
        module_path: "kernel::utilities::file",
        item_kind: "struct",
        symbol_name: "File",
        upstream_file_loc: 214,
    };
}

// crates.io/winsafe@0.0.29 kernel::utilities::file::open (fn, 214 LOC)
pub fn ws43_KernelUtilitiesFile_Open(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "kernel",
        module_path: "kernel::utilities::file",
        item_kind: "fn",
        symbol_name: "open",
        upstream_file_loc: 214,
    };
}

// crates.io/winsafe@0.0.29 kernel::utilities::file::erase_and_write (fn, 214 LOC)
pub fn ws43_KernelUtilitiesFile_EraseAndWrite(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "kernel",
        module_path: "kernel::utilities::file",
        item_kind: "fn",
        symbol_name: "erase_and_write",
        upstream_file_loc: 214,
    };
}

// crates.io/winsafe@0.0.29 kernel::utilities::file::hfile (fn, 214 LOC)
pub fn ws43_KernelUtilitiesFile_Hfile(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "kernel",
        module_path: "kernel::utilities::file",
        item_kind: "fn",
        symbol_name: "hfile",
        upstream_file_loc: 214,
    };
}

// crates.io/winsafe@0.0.29 kernel::utilities::file::pointer_offset (fn, 214 LOC)
pub fn ws43_KernelUtilitiesFile_PointerOffset(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "kernel",
        module_path: "kernel::utilities::file",
        item_kind: "fn",
        symbol_name: "pointer_offset",
        upstream_file_loc: 214,
    };
}

// crates.io/winsafe@0.0.29 kernel::utilities::file::read_all (fn, 214 LOC)
pub fn ws43_KernelUtilitiesFile_ReadAll(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "kernel",
        module_path: "kernel::utilities::file",
        item_kind: "fn",
        symbol_name: "read_all",
        upstream_file_loc: 214,
    };
}

// crates.io/winsafe@0.0.29 kernel::utilities::file::read_buffer (fn, 214 LOC)
pub fn ws43_KernelUtilitiesFile_ReadBuffer(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "kernel",
        module_path: "kernel::utilities::file",
        item_kind: "fn",
        symbol_name: "read_buffer",
        upstream_file_loc: 214,
    };
}

// crates.io/winsafe@0.0.29 kernel::utilities::file::set_pointer_offset (fn, 214 LOC)
pub fn ws43_KernelUtilitiesFile_SetPointerOffset(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "kernel",
        module_path: "kernel::utilities::file",
        item_kind: "fn",
        symbol_name: "set_pointer_offset",
        upstream_file_loc: 214,
    };
}

// crates.io/winsafe@0.0.29 kernel::utilities::file::set_size (fn, 214 LOC)
pub fn ws43_KernelUtilitiesFile_SetSize(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "kernel",
        module_path: "kernel::utilities::file",
        item_kind: "fn",
        symbol_name: "set_size",
        upstream_file_loc: 214,
    };
}

// crates.io/winsafe@0.0.29 kernel::utilities::file::size (fn, 214 LOC)
pub fn ws43_KernelUtilitiesFile_Size(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "kernel",
        module_path: "kernel::utilities::file",
        item_kind: "fn",
        symbol_name: "size",
        upstream_file_loc: 214,
    };
}

// crates.io/winsafe@0.0.29 kernel::utilities::file::times (fn, 214 LOC)
pub fn ws43_KernelUtilitiesFile_Times(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "kernel",
        module_path: "kernel::utilities::file",
        item_kind: "fn",
        symbol_name: "times",
        upstream_file_loc: 214,
    };
}

// crates.io/winsafe@0.0.29 kernel::utilities::file::write (fn, 214 LOC)
pub fn ws43_KernelUtilitiesFile_Write(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "kernel",
        module_path: "kernel::utilities::file",
        item_kind: "fn",
        symbol_name: "write",
        upstream_file_loc: 214,
    };
}

// crates.io/winsafe@0.0.29 kernel::utilities::file_mapped::FileMapped (struct, 97 LOC)
pub fn ws43_KernelUtilitiesFileMapped_FileMapped(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "kernel",
        module_path: "kernel::utilities::file_mapped",
        item_kind: "struct",
        symbol_name: "FileMapped",
        upstream_file_loc: 97,
    };
}

// crates.io/winsafe@0.0.29 kernel::utilities::file_mapped::open (fn, 97 LOC)
pub fn ws43_KernelUtilitiesFileMapped_Open(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "kernel",
        module_path: "kernel::utilities::file_mapped",
        item_kind: "fn",
        symbol_name: "open",
        upstream_file_loc: 97,
    };
}

// crates.io/winsafe@0.0.29 kernel::utilities::file_mapped::as_mut_slice (fn, 97 LOC)
pub fn ws43_KernelUtilitiesFileMapped_AsMutSlice(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "kernel",
        module_path: "kernel::utilities::file_mapped",
        item_kind: "fn",
        symbol_name: "as_mut_slice",
        upstream_file_loc: 97,
    };
}

// crates.io/winsafe@0.0.29 kernel::utilities::file_mapped::as_slice (fn, 97 LOC)
pub fn ws43_KernelUtilitiesFileMapped_AsSlice(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "kernel",
        module_path: "kernel::utilities::file_mapped",
        item_kind: "fn",
        symbol_name: "as_slice",
        upstream_file_loc: 97,
    };
}

// crates.io/winsafe@0.0.29 kernel::utilities::file_mapped::hfile (fn, 97 LOC)
pub fn ws43_KernelUtilitiesFileMapped_Hfile(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "kernel",
        module_path: "kernel::utilities::file_mapped",
        item_kind: "fn",
        symbol_name: "hfile",
        upstream_file_loc: 97,
    };
}

// crates.io/winsafe@0.0.29 kernel::utilities::file_mapped::fn (const, 97 LOC)
pub fn ws43_KernelUtilitiesFileMapped_Fn(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "kernel",
        module_path: "kernel::utilities::file_mapped",
        item_kind: "const",
        symbol_name: "fn",
        upstream_file_loc: 97,
    };
}

// crates.io/winsafe@0.0.29 kernel::utilities::file_mapped::times (fn, 97 LOC)
pub fn ws43_KernelUtilitiesFileMapped_Times(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "kernel",
        module_path: "kernel::utilities::file_mapped",
        item_kind: "fn",
        symbol_name: "times",
        upstream_file_loc: 97,
    };
}

// crates.io/winsafe@0.0.29 kernel::utilities::path::dir_list_flat (fn, 319 LOC)
pub fn ws43_KernelUtilitiesPath_DirListFlat(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "kernel",
        module_path: "kernel::utilities::path",
        item_kind: "fn",
        symbol_name: "dir_list_flat",
        upstream_file_loc: 319,
    };
}

// crates.io/winsafe@0.0.29 kernel::utilities::path::dir_list_recursive (fn, 319 LOC)
pub fn ws43_KernelUtilitiesPath_DirListRecursive(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "kernel",
        module_path: "kernel::utilities::path",
        item_kind: "fn",
        symbol_name: "dir_list_recursive",
        upstream_file_loc: 319,
    };
}

// crates.io/winsafe@0.0.29 kernel::utilities::path::exe_path (fn, 319 LOC)
pub fn ws43_KernelUtilitiesPath_ExePath(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "kernel",
        module_path: "kernel::utilities::path",
        item_kind: "fn",
        symbol_name: "exe_path",
        upstream_file_loc: 319,
    };
}

// crates.io/winsafe@0.0.29 kernel::utilities::path::exists (fn, 319 LOC)
pub fn ws43_KernelUtilitiesPath_Exists(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "kernel",
        module_path: "kernel::utilities::path",
        item_kind: "fn",
        symbol_name: "exists",
        upstream_file_loc: 319,
    };
}

// crates.io/winsafe@0.0.29 kernel::utilities::path::get_file_name (fn, 319 LOC)
pub fn ws43_KernelUtilitiesPath_GetFileName(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "kernel",
        module_path: "kernel::utilities::path",
        item_kind: "fn",
        symbol_name: "get_file_name",
        upstream_file_loc: 319,
    };
}

// crates.io/winsafe@0.0.29 kernel::utilities::path::get_path (fn, 319 LOC)
pub fn ws43_KernelUtilitiesPath_GetPath(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "kernel",
        module_path: "kernel::utilities::path",
        item_kind: "fn",
        symbol_name: "get_path",
        upstream_file_loc: 319,
    };
}

// crates.io/winsafe@0.0.29 kernel::utilities::path::has_extension (fn, 319 LOC)
pub fn ws43_KernelUtilitiesPath_HasExtension(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "kernel",
        module_path: "kernel::utilities::path",
        item_kind: "fn",
        symbol_name: "has_extension",
        upstream_file_loc: 319,
    };
}

// crates.io/winsafe@0.0.29 kernel::utilities::path::is_directory (fn, 319 LOC)
pub fn ws43_KernelUtilitiesPath_IsDirectory(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "kernel",
        module_path: "kernel::utilities::path",
        item_kind: "fn",
        symbol_name: "is_directory",
        upstream_file_loc: 319,
    };
}

// crates.io/winsafe@0.0.29 kernel::utilities::path::is_hidden (fn, 319 LOC)
pub fn ws43_KernelUtilitiesPath_IsHidden(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "kernel",
        module_path: "kernel::utilities::path",
        item_kind: "fn",
        symbol_name: "is_hidden",
        upstream_file_loc: 319,
    };
}

// crates.io/winsafe@0.0.29 kernel::utilities::path::replace_extension (fn, 319 LOC)
pub fn ws43_KernelUtilitiesPath_ReplaceExtension(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "kernel",
        module_path: "kernel::utilities::path",
        item_kind: "fn",
        symbol_name: "replace_extension",
        upstream_file_loc: 319,
    };
}

// crates.io/winsafe@0.0.29 kernel::utilities::path::replace_file_name (fn, 319 LOC)
pub fn ws43_KernelUtilitiesPath_ReplaceFileName(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "kernel",
        module_path: "kernel::utilities::path",
        item_kind: "fn",
        symbol_name: "replace_file_name",
        upstream_file_loc: 319,
    };
}

// crates.io/winsafe@0.0.29 kernel::utilities::path::replace_path (fn, 319 LOC)
pub fn ws43_KernelUtilitiesPath_ReplacePath(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "kernel",
        module_path: "kernel::utilities::path",
        item_kind: "fn",
        symbol_name: "replace_path",
        upstream_file_loc: 319,
    };
}

// crates.io/winsafe@0.0.29 kernel::utilities::path::rtrim_backslash (fn, 319 LOC)
pub fn ws43_KernelUtilitiesPath_RtrimBackslash(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "kernel",
        module_path: "kernel::utilities::path",
        item_kind: "fn",
        symbol_name: "rtrim_backslash",
        upstream_file_loc: 319,
    };
}

// crates.io/winsafe@0.0.29 kernel::utilities::path::split_parts (fn, 319 LOC)
pub fn ws43_KernelUtilitiesPath_SplitParts(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "kernel",
        module_path: "kernel::utilities::path",
        item_kind: "fn",
        symbol_name: "split_parts",
        upstream_file_loc: 319,
    };
}

// crates.io/winsafe@0.0.29 kernel::utilities::w_string::WString (struct, 571 LOC)
pub fn ws43_KernelUtilitiesWString_WString(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "kernel",
        module_path: "kernel::utilities::w_string",
        item_kind: "struct",
        symbol_name: "WString",
        upstream_file_loc: 571,
    };
}

// crates.io/winsafe@0.0.29 kernel::utilities::w_string::eq (fn, 571 LOC)
pub fn ws43_KernelUtilitiesWString_Eq(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "kernel",
        module_path: "kernel::utilities::w_string",
        item_kind: "fn",
        symbol_name: "eq",
        upstream_file_loc: 571,
    };
}

// crates.io/winsafe@0.0.29 kernel::utilities::w_string::partial_cmp (fn, 571 LOC)
pub fn ws43_KernelUtilitiesWString_PartialCmp(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "kernel",
        module_path: "kernel::utilities::w_string",
        item_kind: "fn",
        symbol_name: "partial_cmp",
        upstream_file_loc: 571,
    };
}

// crates.io/winsafe@0.0.29 kernel::utilities::w_string::cmp (fn, 571 LOC)
pub fn ws43_KernelUtilitiesWString_Cmp(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "kernel",
        module_path: "kernel::utilities::w_string",
        item_kind: "fn",
        symbol_name: "cmp",
        upstream_file_loc: 571,
    };
}

// crates.io/winsafe@0.0.29 kernel::utilities::w_string::SSO_LEN (const, 571 LOC)
pub fn ws43_KernelUtilitiesWString_SSOLEN(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "kernel",
        module_path: "kernel::utilities::w_string",
        item_kind: "const",
        symbol_name: "SSO_LEN",
        upstream_file_loc: 571,
    };
}

// crates.io/winsafe@0.0.29 kernel::utilities::w_string::from_opt_str (fn, 571 LOC)
pub fn ws43_KernelUtilitiesWString_FromOptStr(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "kernel",
        module_path: "kernel::utilities::w_string",
        item_kind: "fn",
        symbol_name: "from_opt_str",
        upstream_file_loc: 571,
    };
}

// crates.io/winsafe@0.0.29 kernel::utilities::w_string::from_str (fn, 571 LOC)
pub fn ws43_KernelUtilitiesWString_FromStr(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "kernel",
        module_path: "kernel::utilities::w_string",
        item_kind: "fn",
        symbol_name: "from_str",
        upstream_file_loc: 571,
    };
}

// crates.io/winsafe@0.0.29 kernel::utilities::w_string::from_str_force_heap (fn, 571 LOC)
pub fn ws43_KernelUtilitiesWString_FromStrForceHeap(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "kernel",
        module_path: "kernel::utilities::w_string",
        item_kind: "fn",
        symbol_name: "from_str_force_heap",
        upstream_file_loc: 571,
    };
}

// crates.io/winsafe@0.0.29 kernel::utilities::w_string::from_str_vec (fn, 571 LOC)
pub fn ws43_KernelUtilitiesWString_FromStrVec(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "kernel",
        module_path: "kernel::utilities::w_string",
        item_kind: "fn",
        symbol_name: "from_str_vec",
        upstream_file_loc: 571,
    };
}

// crates.io/winsafe@0.0.29 kernel::utilities::w_string::from_wchars_count (fn, 571 LOC)
pub fn ws43_KernelUtilitiesWString_FromWcharsCount(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "kernel",
        module_path: "kernel::utilities::w_string",
        item_kind: "fn",
        symbol_name: "from_wchars_count",
        upstream_file_loc: 571,
    };
}

// crates.io/winsafe@0.0.29 kernel::utilities::w_string::from_wchars_nullt (fn, 571 LOC)
pub fn ws43_KernelUtilitiesWString_FromWcharsNullt(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "kernel",
        module_path: "kernel::utilities::w_string",
        item_kind: "fn",
        symbol_name: "from_wchars_nullt",
        upstream_file_loc: 571,
    };
}

// crates.io/winsafe@0.0.29 kernel::utilities::w_string::from_wchars_slice (fn, 571 LOC)
pub fn ws43_KernelUtilitiesWString_FromWcharsSlice(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "kernel",
        module_path: "kernel::utilities::w_string",
        item_kind: "fn",
        symbol_name: "from_wchars_slice",
        upstream_file_loc: 571,
    };
}

// crates.io/winsafe@0.0.29 kernel::utilities::w_string::fn (const, 571 LOC)
pub fn ws43_KernelUtilitiesWString_Fn(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "kernel",
        module_path: "kernel::utilities::w_string",
        item_kind: "const",
        symbol_name: "fn",
        upstream_file_loc: 571,
    };
}

// crates.io/winsafe@0.0.29 kernel::utilities::w_string::new_alloc_buf (fn, 571 LOC)
pub fn ws43_KernelUtilitiesWString_NewAllocBuf(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "kernel",
        module_path: "kernel::utilities::w_string",
        item_kind: "fn",
        symbol_name: "new_alloc_buf",
        upstream_file_loc: 571,
    };
}

// crates.io/winsafe@0.0.29 kernel::utilities::w_string::unsafe (const, 571 LOC)
pub fn ws43_KernelUtilitiesWString_Unsafe(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "kernel",
        module_path: "kernel::utilities::w_string",
        item_kind: "const",
        symbol_name: "unsafe",
        upstream_file_loc: 571,
    };
}

// crates.io/winsafe@0.0.29 kernel::utilities::w_string::copy_to_slice (fn, 571 LOC)
pub fn ws43_KernelUtilitiesWString_CopyToSlice(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "kernel",
        module_path: "kernel::utilities::w_string",
        item_kind: "fn",
        symbol_name: "copy_to_slice",
        upstream_file_loc: 571,
    };
}

// crates.io/winsafe@0.0.29 kernel::utilities::w_string::fill_with_zero (fn, 571 LOC)
pub fn ws43_KernelUtilitiesWString_FillWithZero(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "kernel",
        module_path: "kernel::utilities::w_string",
        item_kind: "fn",
        symbol_name: "fill_with_zero",
        upstream_file_loc: 571,
    };
}

// crates.io/winsafe@0.0.29 kernel::utilities::w_string::to_string_checked (fn, 571 LOC)
pub fn ws43_KernelUtilitiesWString_ToStringChecked(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "kernel",
        module_path: "kernel::utilities::w_string",
        item_kind: "fn",
        symbol_name: "to_string_checked",
        upstream_file_loc: 571,
    };
}

// crates.io/winsafe@0.0.29 kernel::utilities::w_string::str_len (fn, 571 LOC)
pub fn ws43_KernelUtilitiesWString_StrLen(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "kernel",
        module_path: "kernel::utilities::w_string",
        item_kind: "fn",
        symbol_name: "str_len",
        upstream_file_loc: 571,
    };
}

// crates.io/winsafe@0.0.29 kernel::utilities::w_string::make_lowercase (fn, 571 LOC)
pub fn ws43_KernelUtilitiesWString_MakeLowercase(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "kernel",
        module_path: "kernel::utilities::w_string",
        item_kind: "fn",
        symbol_name: "make_lowercase",
        upstream_file_loc: 571,
    };
}

// crates.io/winsafe@0.0.29 kernel::utilities::w_string::make_uppercase (fn, 571 LOC)
pub fn ws43_KernelUtilitiesWString_MakeUppercase(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "kernel",
        module_path: "kernel::utilities::w_string",
        item_kind: "fn",
        symbol_name: "make_uppercase",
        upstream_file_loc: 571,
    };
}

// crates.io/winsafe@0.0.29 kernel::utilities::w_string::parse (fn, 571 LOC)
pub fn ws43_KernelUtilitiesWString_Parse(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "kernel",
        module_path: "kernel::utilities::w_string",
        item_kind: "fn",
        symbol_name: "parse",
        upstream_file_loc: 571,
    };
}

// crates.io/winsafe@0.0.29 kernel::utilities::w_string::parse_ansi (fn, 571 LOC)
pub fn ws43_KernelUtilitiesWString_ParseAnsi(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "kernel",
        module_path: "kernel::utilities::w_string",
        item_kind: "fn",
        symbol_name: "parse_ansi",
        upstream_file_loc: 571,
    };
}

// crates.io/winsafe@0.0.29 kernel::utilities::w_string::parse_utf16 (fn, 571 LOC)
pub fn ws43_KernelUtilitiesWString_ParseUtf16(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "kernel",
        module_path: "kernel::utilities::w_string",
        item_kind: "fn",
        symbol_name: "parse_utf16",
        upstream_file_loc: 571,
    };
}

// crates.io/winsafe@0.0.29 kernel::utilities::w_string::ForceHeap (enum, 571 LOC)
pub fn ws43_KernelUtilitiesWString_ForceHeap(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "kernel",
        module_path: "kernel::utilities::w_string",
        item_kind: "enum",
        symbol_name: "ForceHeap",
        upstream_file_loc: 571,
    };
}

// crates.io/winsafe@0.0.29 kernel::utilities::w_string::Buffer (enum, 571 LOC)
pub fn ws43_KernelUtilitiesWString_Buffer(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "kernel",
        module_path: "kernel::utilities::w_string",
        item_kind: "enum",
        symbol_name: "Buffer",
        upstream_file_loc: 571,
    };
}

// crates.io/winsafe@0.0.29 macros::com::IID (const, 376 LOC)
pub fn ws43_MacrosCom_IID(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "macros",
        module_path: "macros::com",
        item_kind: "const",
        symbol_name: "IID",
        upstream_file_loc: 376,
    };
}

// crates.io/winsafe@0.0.29 macros::com::from_ptr (fn, 376 LOC)
pub fn ws43_MacrosCom_FromPtr(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "macros",
        module_path: "macros::com",
        item_kind: "fn",
        symbol_name: "from_ptr",
        upstream_file_loc: 376,
    };
}

// crates.io/winsafe@0.0.29 macros::com::as_mut (fn, 376 LOC)
pub fn ws43_MacrosCom_AsMut(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "macros",
        module_path: "macros::com",
        item_kind: "fn",
        symbol_name: "as_mut",
        upstream_file_loc: 376,
    };
}

// crates.io/winsafe@0.0.29 macros::com::ptr (fn, 376 LOC)
pub fn ws43_MacrosCom_Ptr(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "macros",
        module_path: "macros::com",
        item_kind: "fn",
        symbol_name: "ptr",
        upstream_file_loc: 376,
    };
}

// crates.io/winsafe@0.0.29 macros::com::new_impl (fn, 376 LOC)
pub fn ws43_MacrosCom_NewImpl(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "macros",
        module_path: "macros::com",
        item_kind: "fn",
        symbol_name: "new_impl",
        upstream_file_loc: 376,
    };
}

// crates.io/winsafe@0.0.29 macros::com::as_ref (fn, 376 LOC)
pub fn ws43_MacrosCom_AsRef(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "macros",
        module_path: "macros::com",
        item_kind: "fn",
        symbol_name: "as_ref",
        upstream_file_loc: 376,
    };
}

// crates.io/winsafe@0.0.29 macros::com::unsafe (const, 376 LOC)
pub fn ws43_MacrosCom_Unsafe(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "macros",
        module_path: "macros::com",
        item_kind: "const",
        symbol_name: "unsafe",
        upstream_file_loc: 376,
    };
}

// crates.io/winsafe@0.0.29 macros::consts::Output (type, 468 LOC)
pub fn ws43_MacrosConsts_Output(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "macros",
        module_path: "macros::consts",
        item_kind: "type",
        symbol_name: "Output",
        upstream_file_loc: 468,
    };
}

// crates.io/winsafe@0.0.29 macros::consts::bitand (fn, 468 LOC)
pub fn ws43_MacrosConsts_Bitand(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "macros",
        module_path: "macros::consts",
        item_kind: "fn",
        symbol_name: "bitand",
        upstream_file_loc: 468,
    };
}

// crates.io/winsafe@0.0.29 macros::consts::bitand_assign (fn, 468 LOC)
pub fn ws43_MacrosConsts_BitandAssign(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "macros",
        module_path: "macros::consts",
        item_kind: "fn",
        symbol_name: "bitand_assign",
        upstream_file_loc: 468,
    };
}

// crates.io/winsafe@0.0.29 macros::consts::bitor (fn, 468 LOC)
pub fn ws43_MacrosConsts_Bitor(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "macros",
        module_path: "macros::consts",
        item_kind: "fn",
        symbol_name: "bitor",
        upstream_file_loc: 468,
    };
}

// crates.io/winsafe@0.0.29 macros::consts::bitor_assign (fn, 468 LOC)
pub fn ws43_MacrosConsts_BitorAssign(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "macros",
        module_path: "macros::consts",
        item_kind: "fn",
        symbol_name: "bitor_assign",
        upstream_file_loc: 468,
    };
}

// crates.io/winsafe@0.0.29 macros::consts::bitxor (fn, 468 LOC)
pub fn ws43_MacrosConsts_Bitxor(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "macros",
        module_path: "macros::consts",
        item_kind: "fn",
        symbol_name: "bitxor",
        upstream_file_loc: 468,
    };
}

// crates.io/winsafe@0.0.29 macros::consts::bitxor_assign (fn, 468 LOC)
pub fn ws43_MacrosConsts_BitxorAssign(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "macros",
        module_path: "macros::consts",
        item_kind: "fn",
        symbol_name: "bitxor_assign",
        upstream_file_loc: 468,
    };
}

// crates.io/winsafe@0.0.29 macros::consts::not (fn, 468 LOC)
pub fn ws43_MacrosConsts_Not(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "macros",
        module_path: "macros::consts",
        item_kind: "fn",
        symbol_name: "not",
        upstream_file_loc: 468,
    };
}

// crates.io/winsafe@0.0.29 macros::consts::fn (const, 468 LOC)
pub fn ws43_MacrosConsts_Fn(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "macros",
        module_path: "macros::consts",
        item_kind: "const",
        symbol_name: "fn",
        upstream_file_loc: 468,
    };
}

// crates.io/winsafe@0.0.29 macros::consts::Error (type, 468 LOC)
pub fn ws43_MacrosConsts_Error(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "macros",
        module_path: "macros::consts",
        item_kind: "type",
        symbol_name: "Error",
        upstream_file_loc: 468,
    };
}

// crates.io/winsafe@0.0.29 macros::consts::try_from (fn, 468 LOC)
pub fn ws43_MacrosConsts_TryFrom(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "macros",
        module_path: "macros::consts",
        item_kind: "fn",
        symbol_name: "try_from",
        upstream_file_loc: 468,
    };
}

// crates.io/winsafe@0.0.29 macros::gui_objs::hwnd (fn, 73 LOC)
pub fn ws43_MacrosGuiObjs_Hwnd(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "macros",
        module_path: "macros::gui_objs",
        item_kind: "fn",
        symbol_name: "hwnd",
        upstream_file_loc: 73,
    };
}

// crates.io/winsafe@0.0.29 macros::gui_objs::as_any (fn, 73 LOC)
pub fn ws43_MacrosGuiObjs_AsAny(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "macros",
        module_path: "macros::gui_objs",
        item_kind: "fn",
        symbol_name: "as_any",
        upstream_file_loc: 73,
    };
}

// crates.io/winsafe@0.0.29 macros::gui_objs::ctrl_id (fn, 73 LOC)
pub fn ws43_MacrosGuiObjs_CtrlId(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "macros",
        module_path: "macros::gui_objs",
        item_kind: "fn",
        symbol_name: "ctrl_id",
        upstream_file_loc: 73,
    };
}

// crates.io/winsafe@0.0.29 macros::gui_objs::on_subclass (fn, 73 LOC)
pub fn ws43_MacrosGuiObjs_OnSubclass(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "macros",
        module_path: "macros::gui_objs",
        item_kind: "fn",
        symbol_name: "on_subclass",
        upstream_file_loc: 73,
    };
}

// crates.io/winsafe@0.0.29 macros::gui_objs::on (fn, 73 LOC)
pub fn ws43_MacrosGuiObjs_On(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "macros",
        module_path: "macros::gui_objs",
        item_kind: "fn",
        symbol_name: "on",
        upstream_file_loc: 73,
    };
}

// crates.io/winsafe@0.0.29 macros::handles::NULL (const, 187 LOC)
pub fn ws43_MacrosHandles_NULL(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "macros",
        module_path: "macros::handles",
        item_kind: "const",
        symbol_name: "NULL",
        upstream_file_loc: 187,
    };
}

// crates.io/winsafe@0.0.29 macros::handles::INVALID (const, 187 LOC)
pub fn ws43_MacrosHandles_INVALID(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "macros",
        module_path: "macros::handles",
        item_kind: "const",
        symbol_name: "INVALID",
        upstream_file_loc: 187,
    };
}

// crates.io/winsafe@0.0.29 macros::handles::from_ptr (fn, 187 LOC)
pub fn ws43_MacrosHandles_FromPtr(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "macros",
        module_path: "macros::handles",
        item_kind: "fn",
        symbol_name: "from_ptr",
        upstream_file_loc: 187,
    };
}

// crates.io/winsafe@0.0.29 macros::handles::raw_copy (fn, 187 LOC)
pub fn ws43_MacrosHandles_RawCopy(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "macros",
        module_path: "macros::handles",
        item_kind: "fn",
        symbol_name: "raw_copy",
        upstream_file_loc: 187,
    };
}

// crates.io/winsafe@0.0.29 macros::handles::as_mut (fn, 187 LOC)
pub fn ws43_MacrosHandles_AsMut(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "macros",
        module_path: "macros::handles",
        item_kind: "fn",
        symbol_name: "as_mut",
        upstream_file_loc: 187,
    };
}

// crates.io/winsafe@0.0.29 macros::handles::ptr (fn, 187 LOC)
pub fn ws43_MacrosHandles_Ptr(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "macros",
        module_path: "macros::handles",
        item_kind: "fn",
        symbol_name: "ptr",
        upstream_file_loc: 187,
    };
}

// crates.io/winsafe@0.0.29 macros::handles::unsafe (const, 187 LOC)
pub fn ws43_MacrosHandles_Unsafe(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "macros",
        module_path: "macros::handles",
        item_kind: "const",
        symbol_name: "unsafe",
        upstream_file_loc: 187,
    };
}

// crates.io/winsafe@0.0.29 macros::handles::fn (const, 187 LOC)
pub fn ws43_MacrosHandles_Fn(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "macros",
        module_path: "macros::handles",
        item_kind: "const",
        symbol_name: "fn",
        upstream_file_loc: 187,
    };
}

// crates.io/winsafe@0.0.29 macros::handles::Target (type, 187 LOC)
pub fn ws43_MacrosHandles_Target(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "macros",
        module_path: "macros::handles",
        item_kind: "type",
        symbol_name: "Target",
        upstream_file_loc: 187,
    };
}

// crates.io/winsafe@0.0.29 macros::handles::deref (fn, 187 LOC)
pub fn ws43_MacrosHandles_Deref(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "macros",
        module_path: "macros::handles",
        item_kind: "fn",
        symbol_name: "deref",
        upstream_file_loc: 187,
    };
}

// crates.io/winsafe@0.0.29 macros::handles::deref_mut (fn, 187 LOC)
pub fn ws43_MacrosHandles_DerefMut(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "macros",
        module_path: "macros::handles",
        item_kind: "fn",
        symbol_name: "deref_mut",
        upstream_file_loc: 187,
    };
}

// crates.io/winsafe@0.0.29 macros::handles::leak (fn, 187 LOC)
pub fn ws43_MacrosHandles_Leak(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "macros",
        module_path: "macros::handles",
        item_kind: "fn",
        symbol_name: "leak",
        upstream_file_loc: 187,
    };
}

// crates.io/winsafe@0.0.29 macros::messages::RetType (type, 273 LOC)
pub fn ws43_MacrosMessages_RetType(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "macros",
        module_path: "macros::messages",
        item_kind: "type",
        symbol_name: "RetType",
        upstream_file_loc: 273,
    };
}

// crates.io/winsafe@0.0.29 macros::messages::isize_to_ret (fn, 273 LOC)
pub fn ws43_MacrosMessages_IsizeToRet(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "macros",
        module_path: "macros::messages",
        item_kind: "fn",
        symbol_name: "isize_to_ret",
        upstream_file_loc: 273,
    };
}

// crates.io/winsafe@0.0.29 macros::messages::as_generic_wm (fn, 273 LOC)
pub fn ws43_MacrosMessages_AsGenericWm(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "macros",
        module_path: "macros::messages",
        item_kind: "fn",
        symbol_name: "as_generic_wm",
        upstream_file_loc: 273,
    };
}

// crates.io/winsafe@0.0.29 macros::messages::from_generic_wm (fn, 273 LOC)
pub fn ws43_MacrosMessages_FromGenericWm(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "macros",
        module_path: "macros::messages",
        item_kind: "fn",
        symbol_name: "from_generic_wm",
        upstream_file_loc: 273,
    };
}

// crates.io/winsafe@0.0.29 macros::structs::as_ref (fn, 414 LOC)
pub fn ws43_MacrosStructs_AsRef(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "macros",
        module_path: "macros::structs",
        item_kind: "fn",
        symbol_name: "as_ref",
        upstream_file_loc: 414,
    };
}

// crates.io/winsafe@0.0.29 macros::structs::partial_cmp (fn, 414 LOC)
pub fn ws43_MacrosStructs_PartialCmp(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "macros",
        module_path: "macros::structs",
        item_kind: "fn",
        symbol_name: "partial_cmp",
        upstream_file_loc: 414,
    };
}

// crates.io/winsafe@0.0.29 macros::structs::cmp (fn, 414 LOC)
pub fn ws43_MacrosStructs_Cmp(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "macros",
        module_path: "macros::structs",
        item_kind: "fn",
        symbol_name: "cmp",
        upstream_file_loc: 414,
    };
}

// crates.io/winsafe@0.0.29 macros::structs::unsafe (const, 414 LOC)
pub fn ws43_MacrosStructs_Unsafe(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "macros",
        module_path: "macros::structs",
        item_kind: "const",
        symbol_name: "unsafe",
        upstream_file_loc: 414,
    };
}

// crates.io/winsafe@0.0.29 macros::structs::fn (const, 414 LOC)
pub fn ws43_MacrosStructs_Fn(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "macros",
        module_path: "macros::structs",
        item_kind: "const",
        symbol_name: "fn",
        upstream_file_loc: 414,
    };
}

// crates.io/winsafe@0.0.29 mf::funcs::MFCreateAsyncResult (fn, 169 LOC)
pub fn ws43_MfFuncs_MFCreateAsyncResult(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "mf",
        module_path: "mf::funcs",
        item_kind: "fn",
        symbol_name: "MFCreateAsyncResult",
        upstream_file_loc: 169,
    };
}

// crates.io/winsafe@0.0.29 mf::funcs::MFCreateMediaSession (fn, 169 LOC)
pub fn ws43_MfFuncs_MFCreateMediaSession(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "mf",
        module_path: "mf::funcs",
        item_kind: "fn",
        symbol_name: "MFCreateMediaSession",
        upstream_file_loc: 169,
    };
}

// crates.io/winsafe@0.0.29 mf::funcs::MFCreateMFByteStreamOnStream (fn, 169 LOC)
pub fn ws43_MfFuncs_MFCreateMFByteStreamOnStream(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "mf",
        module_path: "mf::funcs",
        item_kind: "fn",
        symbol_name: "MFCreateMFByteStreamOnStream",
        upstream_file_loc: 169,
    };
}

// crates.io/winsafe@0.0.29 mf::funcs::MFCreateSourceResolver (fn, 169 LOC)
pub fn ws43_MfFuncs_MFCreateSourceResolver(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "mf",
        module_path: "mf::funcs",
        item_kind: "fn",
        symbol_name: "MFCreateSourceResolver",
        upstream_file_loc: 169,
    };
}

// crates.io/winsafe@0.0.29 mf::funcs::MFCreateTopology (fn, 169 LOC)
pub fn ws43_MfFuncs_MFCreateTopology(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "mf",
        module_path: "mf::funcs",
        item_kind: "fn",
        symbol_name: "MFCreateTopology",
        upstream_file_loc: 169,
    };
}

// crates.io/winsafe@0.0.29 mf::funcs::MFCreateTopologyNode (fn, 169 LOC)
pub fn ws43_MfFuncs_MFCreateTopologyNode(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "mf",
        module_path: "mf::funcs",
        item_kind: "fn",
        symbol_name: "MFCreateTopologyNode",
        upstream_file_loc: 169,
    };
}

// crates.io/winsafe@0.0.29 mf::funcs::MFStartup (fn, 169 LOC)
pub fn ws43_MfFuncs_MFStartup(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "mf",
        module_path: "mf::funcs",
        item_kind: "fn",
        symbol_name: "MFStartup",
        upstream_file_loc: 169,
    };
}

// crates.io/winsafe@0.0.29 mf::guards::MFShutdownGuard (struct, 30 LOC)
pub fn ws43_MfGuards_MFShutdownGuard(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "mf",
        module_path: "mf::guards",
        item_kind: "struct",
        symbol_name: "MFShutdownGuard",
        upstream_file_loc: 30,
    };
}

// crates.io/winsafe@0.0.29 mf::guards::unsafe (const, 30 LOC)
pub fn ws43_MfGuards_Unsafe(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "mf",
        module_path: "mf::guards",
        item_kind: "const",
        symbol_name: "unsafe",
        upstream_file_loc: 30,
    };
}

// crates.io/winsafe@0.0.29 mf::iterators::ImfcollectionIter (struct, 55 LOC)
pub fn ws43_MfIterators_ImfcollectionIter(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "mf",
        module_path: "mf::iterators",
        item_kind: "struct",
        symbol_name: "ImfcollectionIter",
        upstream_file_loc: 55,
    };
}

// crates.io/winsafe@0.0.29 mf::iterators::Item (type, 55 LOC)
pub fn ws43_MfIterators_Item(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "mf",
        module_path: "mf::iterators",
        item_kind: "type",
        symbol_name: "Item",
        upstream_file_loc: 55,
    };
}

// crates.io/winsafe@0.0.29 mf::iterators::next (fn, 55 LOC)
pub fn ws43_MfIterators_Next(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "mf",
        module_path: "mf::iterators",
        item_kind: "fn",
        symbol_name: "next",
        upstream_file_loc: 55,
    };
}

// crates.io/winsafe@0.0.29 mf::iterators::next_back (fn, 55 LOC)
pub fn ws43_MfIterators_NextBack(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "mf",
        module_path: "mf::iterators",
        item_kind: "fn",
        symbol_name: "next_back",
        upstream_file_loc: 55,
    };
}

// crates.io/winsafe@0.0.29 mf::iterators::grab (fn, 55 LOC)
pub fn ws43_MfIterators_Grab(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "mf",
        module_path: "mf::iterators",
        item_kind: "fn",
        symbol_name: "grab",
        upstream_file_loc: 55,
    };
}

// crates.io/winsafe@0.0.29 mf::structs::MFCLOCK_PROPERTIES (struct, 38 LOC)
pub fn ws43_MfStructs_MFCLOCKPROPERTIES(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "mf",
        module_path: "mf::structs",
        item_kind: "struct",
        symbol_name: "MFCLOCK_PROPERTIES",
        upstream_file_loc: 38,
    };
}

// crates.io/winsafe@0.0.29 mf::structs::MFVideoNormalizedRect (struct, 38 LOC)
pub fn ws43_MfStructs_MFVideoNormalizedRect(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "mf",
        module_path: "mf::structs",
        item_kind: "struct",
        symbol_name: "MFVideoNormalizedRect",
        upstream_file_loc: 38,
    };
}

// crates.io/winsafe@0.0.29 mf::co::consts::OUR_ITEMS (const, 341 LOC)
pub fn ws43_MfCoConsts_OURITEMS(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "mf",
        module_path: "mf::co::consts",
        item_kind: "const",
        symbol_name: "OUR_ITEMS",
        upstream_file_loc: 341,
    };
}

// crates.io/winsafe@0.0.29 mf::co::consts::THEIR_ITEMS (const, 341 LOC)
pub fn ws43_MfCoConsts_THEIRITEMS(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "mf",
        module_path: "mf::co::consts",
        item_kind: "const",
        symbol_name: "THEIR_ITEMS",
        upstream_file_loc: 341,
    };
}

// crates.io/winsafe@0.0.29 mf::co::consts::ALL_ITEMS (const, 341 LOC)
pub fn ws43_MfCoConsts_ALLITEMS(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "mf",
        module_path: "mf::co::consts",
        item_kind: "const",
        symbol_name: "ALL_ITEMS",
        upstream_file_loc: 341,
    };
}

// crates.io/winsafe@0.0.29 mf::co::consts::INTERSECTION (const, 341 LOC)
pub fn ws43_MfCoConsts_INTERSECTION(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "mf",
        module_path: "mf::co::consts",
        item_kind: "const",
        symbol_name: "INTERSECTION",
        upstream_file_loc: 341,
    };
}

// crates.io/winsafe@0.0.29 mf::co::consts::SMALLER (const, 341 LOC)
pub fn ws43_MfCoConsts_SMALLER(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "mf",
        module_path: "mf::co::consts",
        item_kind: "const",
        symbol_name: "SMALLER",
        upstream_file_loc: 341,
    };
}

// crates.io/winsafe@0.0.29 mf::co::consts::NO_WAIT (const, 341 LOC)
pub fn ws43_MfCoConsts_NOWAIT(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "mf",
        module_path: "mf::co::consts",
        item_kind: "const",
        symbol_name: "NO_WAIT",
        upstream_file_loc: 341,
    };
}

// crates.io/winsafe@0.0.29 mf::co::consts::MEDIASOURCE (const, 341 LOC)
pub fn ws43_MfCoConsts_MEDIASOURCE(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "mf",
        module_path: "mf::co::consts",
        item_kind: "const",
        symbol_name: "MEDIASOURCE",
        upstream_file_loc: 341,
    };
}

// crates.io/winsafe@0.0.29 mf::co::consts::BYTESTREAM (const, 341 LOC)
pub fn ws43_MfCoConsts_BYTESTREAM(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "mf",
        module_path: "mf::co::consts",
        item_kind: "const",
        symbol_name: "BYTESTREAM",
        upstream_file_loc: 341,
    };
}

// crates.io/winsafe@0.0.29 mf::co::consts::INVALID (const, 341 LOC)
pub fn ws43_MfCoConsts_INVALID(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "mf",
        module_path: "mf::co::consts",
        item_kind: "const",
        symbol_name: "INVALID",
        upstream_file_loc: 341,
    };
}

// crates.io/winsafe@0.0.29 mf::co::consts::CONTENT_DOES_NOT_HAVE_TO_MATCH_EXTENSION_OR_MIME_TYPE (const, 341 LOC)
pub fn ws43_MfCoConsts_CONTENTDOESNOTHAVETOMATCHEXTENSIONORMIMETYPE(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "mf",
        module_path: "mf::co::consts",
        item_kind: "const",
        symbol_name: "CONTENT_DOES_NOT_HAVE_TO_MATCH_EXTENSION_OR_MIME_TYPE",
        upstream_file_loc: 341,
    };
}

// crates.io/winsafe@0.0.29 mf::co::consts::KEEP_BYTE_STREAM_ALIVE_ON_FAIL (const, 341 LOC)
pub fn ws43_MfCoConsts_KEEPBYTESTREAMALIVEONFAIL(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "mf",
        module_path: "mf::co::consts",
        item_kind: "const",
        symbol_name: "KEEP_BYTE_STREAM_ALIVE_ON_FAIL",
        upstream_file_loc: 341,
    };
}

// crates.io/winsafe@0.0.29 mf::co::consts::DISABLE_LOCAL_PLUGINS (const, 341 LOC)
pub fn ws43_MfCoConsts_DISABLELOCALPLUGINS(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "mf",
        module_path: "mf::co::consts",
        item_kind: "const",
        symbol_name: "DISABLE_LOCAL_PLUGINS",
        upstream_file_loc: 341,
    };
}

// crates.io/winsafe@0.0.29 mf::co::consts::PLUGIN_CONTROL_POLICY_APPROVED_ONLY (const, 341 LOC)
pub fn ws43_MfCoConsts_PLUGINCONTROLPOLICYAPPROVEDONLY(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "mf",
        module_path: "mf::co::consts",
        item_kind: "const",
        symbol_name: "PLUGIN_CONTROL_POLICY_APPROVED_ONLY",
        upstream_file_loc: 341,
    };
}

// crates.io/winsafe@0.0.29 mf::co::consts::PLUGIN_CONTROL_POLICY_WEB_ONLY (const, 341 LOC)
pub fn ws43_MfCoConsts_PLUGINCONTROLPOLICYWEBONLY(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "mf",
        module_path: "mf::co::consts",
        item_kind: "const",
        symbol_name: "PLUGIN_CONTROL_POLICY_WEB_ONLY",
        upstream_file_loc: 341,
    };
}

// crates.io/winsafe@0.0.29 mf::co::consts::PLUGIN_CONTROL_POLICY_WEB_ONLY_EDGEMODE (const, 341 LOC)
pub fn ws43_MfCoConsts_PLUGINCONTROLPOLICYWEBONLYEDGEMODE(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "mf",
        module_path: "mf::co::consts",
        item_kind: "const",
        symbol_name: "PLUGIN_CONTROL_POLICY_WEB_ONLY_EDGEMODE",
        upstream_file_loc: 341,
    };
}

// crates.io/winsafe@0.0.29 mf::co::consts::ENABLE_STORE_PLUGINS (const, 341 LOC)
pub fn ws43_MfCoConsts_ENABLESTOREPLUGINS(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "mf",
        module_path: "mf::co::consts",
        item_kind: "const",
        symbol_name: "ENABLE_STORE_PLUGINS",
        upstream_file_loc: 341,
    };
}

// crates.io/winsafe@0.0.29 mf::co::consts::REA (const, 341 LOC)
pub fn ws43_MfCoConsts_REA(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "mf",
        module_path: "mf::co::consts",
        item_kind: "const",
        symbol_name: "REA",
        upstream_file_loc: 341,
    };
}

// crates.io/winsafe@0.0.29 mf::co::consts::WRITE (const, 341 LOC)
pub fn ws43_MfCoConsts_WRITE(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "mf",
        module_path: "mf::co::consts",
        item_kind: "const",
        symbol_name: "WRITE",
        upstream_file_loc: 341,
    };
}

// crates.io/winsafe@0.0.29 mf::co::consts::OUTPUT_NODE (const, 341 LOC)
pub fn ws43_MfCoConsts_OUTPUTNODE(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "mf",
        module_path: "mf::co::consts",
        item_kind: "const",
        symbol_name: "OUTPUT_NODE",
        upstream_file_loc: 341,
    };
}

// crates.io/winsafe@0.0.29 mf::co::consts::SOURCESTREAM_NODE (const, 341 LOC)
pub fn ws43_MfCoConsts_SOURCESTREAMNODE(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "mf",
        module_path: "mf::co::consts",
        item_kind: "const",
        symbol_name: "SOURCESTREAM_NODE",
        upstream_file_loc: 341,
    };
}

// crates.io/winsafe@0.0.29 mf::co::consts::TRANSFORM_NODE (const, 341 LOC)
pub fn ws43_MfCoConsts_TRANSFORMNODE(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "mf",
        module_path: "mf::co::consts",
        item_kind: "const",
        symbol_name: "TRANSFORM_NODE",
        upstream_file_loc: 341,
    };
}

// crates.io/winsafe@0.0.29 mf::co::consts::TEE_NODE (const, 341 LOC)
pub fn ws43_MfCoConsts_TEENODE(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "mf",
        module_path: "mf::co::consts",
        item_kind: "const",
        symbol_name: "TEE_NODE",
        upstream_file_loc: 341,
    };
}

// crates.io/winsafe@0.0.29 mf::co::consts::FAST_IO_PROCESSING_CALLBACK (const, 341 LOC)
pub fn ws43_MfCoConsts_FASTIOPROCESSINGCALLBACK(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "mf",
        module_path: "mf::co::consts",
        item_kind: "const",
        symbol_name: "FAST_IO_PROCESSING_CALLBACK",
        upstream_file_loc: 341,
    };
}

// crates.io/winsafe@0.0.29 mf::co::consts::SIGNAL_CALLBACK (const, 341 LOC)
pub fn ws43_MfCoConsts_SIGNALCALLBACK(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "mf",
        module_path: "mf::co::consts",
        item_kind: "const",
        symbol_name: "SIGNAL_CALLBACK",
        upstream_file_loc: 341,
    };
}

// crates.io/winsafe@0.0.29 mf::co::consts::BLOCKING_CALLBACK (const, 341 LOC)
pub fn ws43_MfCoConsts_BLOCKINGCALLBACK(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "mf",
        module_path: "mf::co::consts",
        item_kind: "const",
        symbol_name: "BLOCKING_CALLBACK",
        upstream_file_loc: 341,
    };
}

// crates.io/winsafe@0.0.29 mf::co::consts::REPLY_CALLBACK (const, 341 LOC)
pub fn ws43_MfCoConsts_REPLYCALLBACK(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "mf",
        module_path: "mf::co::consts",
        item_kind: "const",
        symbol_name: "REPLY_CALLBACK",
        upstream_file_loc: 341,
    };
}

// crates.io/winsafe@0.0.29 mf::co::consts::IS_READABLE (const, 341 LOC)
pub fn ws43_MfCoConsts_ISREADABLE(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "mf",
        module_path: "mf::co::consts",
        item_kind: "const",
        symbol_name: "IS_READABLE",
        upstream_file_loc: 341,
    };
}

// crates.io/winsafe@0.0.29 mf::co::consts::IS_WRITABLE (const, 341 LOC)
pub fn ws43_MfCoConsts_ISWRITABLE(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "mf",
        module_path: "mf::co::consts",
        item_kind: "const",
        symbol_name: "IS_WRITABLE",
        upstream_file_loc: 341,
    };
}

// crates.io/winsafe@0.0.29 mf::co::consts::IS_SEEKABLE (const, 341 LOC)
pub fn ws43_MfCoConsts_ISSEEKABLE(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "mf",
        module_path: "mf::co::consts",
        item_kind: "const",
        symbol_name: "IS_SEEKABLE",
        upstream_file_loc: 341,
    };
}

// crates.io/winsafe@0.0.29 mf::co::consts::IS_REMOTE (const, 341 LOC)
pub fn ws43_MfCoConsts_ISREMOTE(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "mf",
        module_path: "mf::co::consts",
        item_kind: "const",
        symbol_name: "IS_REMOTE",
        upstream_file_loc: 341,
    };
}

// crates.io/winsafe@0.0.29 mf::co::consts::IS_DIRECTORY (const, 341 LOC)
pub fn ws43_MfCoConsts_ISDIRECTORY(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "mf",
        module_path: "mf::co::consts",
        item_kind: "const",
        symbol_name: "IS_DIRECTORY",
        upstream_file_loc: 341,
    };
}

// crates.io/winsafe@0.0.29 mf::co::consts::HAS_SLOW_SEEK (const, 341 LOC)
pub fn ws43_MfCoConsts_HASSLOWSEEK(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "mf",
        module_path: "mf::co::consts",
        item_kind: "const",
        symbol_name: "HAS_SLOW_SEEK",
        upstream_file_loc: 341,
    };
}

// crates.io/winsafe@0.0.29 mf::co::consts::IS_PARTIALLY_DOWNLOADED (const, 341 LOC)
pub fn ws43_MfCoConsts_ISPARTIALLYDOWNLOADED(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "mf",
        module_path: "mf::co::consts",
        item_kind: "const",
        symbol_name: "IS_PARTIALLY_DOWNLOADED",
        upstream_file_loc: 341,
    };
}

// crates.io/winsafe@0.0.29 mf::co::consts::SHARE_WRITE (const, 341 LOC)
pub fn ws43_MfCoConsts_SHAREWRITE(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "mf",
        module_path: "mf::co::consts",
        item_kind: "const",
        symbol_name: "SHARE_WRITE",
        upstream_file_loc: 341,
    };
}

// crates.io/winsafe@0.0.29 mf::co::consts::DOES_NOT_USE_NETWORK (const, 341 LOC)
pub fn ws43_MfCoConsts_DOESNOTUSENETWORK(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "mf",
        module_path: "mf::co::consts",
        item_kind: "const",
        symbol_name: "DOES_NOT_USE_NETWORK",
        upstream_file_loc: 341,
    };
}

// crates.io/winsafe@0.0.29 mf::co::consts::FREQUENCY_10MHZ (const, 341 LOC)
pub fn ws43_MfCoConsts_FREQUENCY10MHZ(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "mf",
        module_path: "mf::co::consts",
        item_kind: "const",
        symbol_name: "FREQUENCY_10MHZ",
        upstream_file_loc: 341,
    };
}

// crates.io/winsafe@0.0.29 mf::co::consts::ALWAYS_RUNNING (const, 341 LOC)
pub fn ws43_MfCoConsts_ALWAYSRUNNING(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "mf",
        module_path: "mf::co::consts",
        item_kind: "const",
        symbol_name: "ALWAYS_RUNNING",
        upstream_file_loc: 341,
    };
}

// crates.io/winsafe@0.0.29 mf::co::consts::IS_SYSTEM_CLOCK (const, 341 LOC)
pub fn ws43_MfCoConsts_ISSYSTEMCLOCK(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "mf",
        module_path: "mf::co::consts",
        item_kind: "const",
        symbol_name: "IS_SYSTEM_CLOCK",
        upstream_file_loc: 341,
    };
}

// crates.io/winsafe@0.0.29 mf::co::consts::JITTER_NEVER_AHEAD (const, 341 LOC)
pub fn ws43_MfCoConsts_JITTERNEVERAHEAD(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "mf",
        module_path: "mf::co::consts",
        item_kind: "const",
        symbol_name: "JITTER_NEVER_AHEAD",
        upstream_file_loc: 341,
    };
}

// crates.io/winsafe@0.0.29 mf::co::consts::RUNNING (const, 341 LOC)
pub fn ws43_MfCoConsts_RUNNING(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "mf",
        module_path: "mf::co::consts",
        item_kind: "const",
        symbol_name: "RUNNING",
        upstream_file_loc: 341,
    };
}

// crates.io/winsafe@0.0.29 mf::co::consts::STOPPED (const, 341 LOC)
pub fn ws43_MfCoConsts_STOPPED(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "mf",
        module_path: "mf::co::consts",
        item_kind: "const",
        symbol_name: "STOPPED",
        upstream_file_loc: 341,
    };
}

// crates.io/winsafe@0.0.29 mf::co::consts::PAUSED (const, 341 LOC)
pub fn ws43_MfCoConsts_PAUSED(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "mf",
        module_path: "mf::co::consts",
        item_kind: "const",
        symbol_name: "PAUSED",
        upstream_file_loc: 341,
    };
}

// crates.io/winsafe@0.0.29 mf::co::consts::IS_LIVE (const, 341 LOC)
pub fn ws43_MfCoConsts_ISLIVE(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "mf",
        module_path: "mf::co::consts",
        item_kind: "const",
        symbol_name: "IS_LIVE",
        upstream_file_loc: 341,
    };
}

// crates.io/winsafe@0.0.29 mf::co::consts::CAN_SEEK (const, 341 LOC)
pub fn ws43_MfCoConsts_CANSEEK(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "mf",
        module_path: "mf::co::consts",
        item_kind: "const",
        symbol_name: "CAN_SEEK",
        upstream_file_loc: 341,
    };
}

// crates.io/winsafe@0.0.29 mf::co::consts::CAN_PAUSE (const, 341 LOC)
pub fn ws43_MfCoConsts_CANPAUSE(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "mf",
        module_path: "mf::co::consts",
        item_kind: "const",
        symbol_name: "CAN_PAUSE",
        upstream_file_loc: 341,
    };
}

// crates.io/winsafe@0.0.29 mf::co::consts::HAS_MULTIPLE_PRESENTATIONS (const, 341 LOC)
pub fn ws43_MfCoConsts_HASMULTIPLEPRESENTATIONS(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "mf",
        module_path: "mf::co::consts",
        item_kind: "const",
        symbol_name: "HAS_MULTIPLE_PRESENTATIONS",
        upstream_file_loc: 341,
    };
}

// crates.io/winsafe@0.0.29 mf::co::consts::CAN_SKIPFORWARD (const, 341 LOC)
pub fn ws43_MfCoConsts_CANSKIPFORWARD(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "mf",
        module_path: "mf::co::consts",
        item_kind: "const",
        symbol_name: "CAN_SKIPFORWARD",
        upstream_file_loc: 341,
    };
}

// crates.io/winsafe@0.0.29 mf::co::consts::CAN_SKIPBACKWARD (const, 341 LOC)
pub fn ws43_MfCoConsts_CANSKIPBACKWARD(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "mf",
        module_path: "mf::co::consts",
        item_kind: "const",
        symbol_name: "CAN_SKIPBACKWARD",
        upstream_file_loc: 341,
    };
}

// crates.io/winsafe@0.0.29 mf::co::consts::CANCEL_PENDING_IO (const, 341 LOC)
pub fn ws43_MfCoConsts_CANCELPENDINGIO(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "mf",
        module_path: "mf::co::consts",
        item_kind: "const",
        symbol_name: "CANCEL_PENDING_IO",
        upstream_file_loc: 341,
    };
}

pub const WINSAFE_SUB_43_COUNT: usize = 174;
