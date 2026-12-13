// Upstream crates.io/winsafe@0.0.29 Win32 subsystem parity module 21/45
const std = @import("std");
import { WinSafeSymbolEntry } from "./winsafe_sub_01.cp";

// crates.io/winsafe@0.0.29 kernel::funcs::GetSystemTime (fn, 1791 LOC)
pub fn ws21_KernelFuncs_GetSystemTime(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "kernel",
        module_path: "kernel::funcs",
        item_kind: "fn",
        symbol_name: "GetSystemTime",
        upstream_file_loc: 1791,
    };
}

// crates.io/winsafe@0.0.29 kernel::funcs::GetSystemTimeAsFileTime (fn, 1791 LOC)
pub fn ws21_KernelFuncs_GetSystemTimeAsFileTime(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "kernel",
        module_path: "kernel::funcs",
        item_kind: "fn",
        symbol_name: "GetSystemTimeAsFileTime",
        upstream_file_loc: 1791,
    };
}

// crates.io/winsafe@0.0.29 kernel::funcs::GetSystemTimePreciseAsFileTime (fn, 1791 LOC)
pub fn ws21_KernelFuncs_GetSystemTimePreciseAsFileTime(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "kernel",
        module_path: "kernel::funcs",
        item_kind: "fn",
        symbol_name: "GetSystemTimePreciseAsFileTime",
        upstream_file_loc: 1791,
    };
}

// crates.io/winsafe@0.0.29 kernel::funcs::GetSystemTimes (fn, 1791 LOC)
pub fn ws21_KernelFuncs_GetSystemTimes(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "kernel",
        module_path: "kernel::funcs",
        item_kind: "fn",
        symbol_name: "GetSystemTimes",
        upstream_file_loc: 1791,
    };
}

// crates.io/winsafe@0.0.29 kernel::funcs::GetSystemWow64Directory (fn, 1791 LOC)
pub fn ws21_KernelFuncs_GetSystemWow64Directory(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "kernel",
        module_path: "kernel::funcs",
        item_kind: "fn",
        symbol_name: "GetSystemWow64Directory",
        upstream_file_loc: 1791,
    };
}

// crates.io/winsafe@0.0.29 kernel::funcs::GetTempFileName (fn, 1791 LOC)
pub fn ws21_KernelFuncs_GetTempFileName(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "kernel",
        module_path: "kernel::funcs",
        item_kind: "fn",
        symbol_name: "GetTempFileName",
        upstream_file_loc: 1791,
    };
}

// crates.io/winsafe@0.0.29 kernel::funcs::GetTempPath (fn, 1791 LOC)
pub fn ws21_KernelFuncs_GetTempPath(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "kernel",
        module_path: "kernel::funcs",
        item_kind: "fn",
        symbol_name: "GetTempPath",
        upstream_file_loc: 1791,
    };
}

// crates.io/winsafe@0.0.29 kernel::funcs::GetTickCount64 (fn, 1791 LOC)
pub fn ws21_KernelFuncs_GetTickCount64(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "kernel",
        module_path: "kernel::funcs",
        item_kind: "fn",
        symbol_name: "GetTickCount64",
        upstream_file_loc: 1791,
    };
}

// crates.io/winsafe@0.0.29 kernel::funcs::GetVolumeInformation (fn, 1791 LOC)
pub fn ws21_KernelFuncs_GetVolumeInformation(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "kernel",
        module_path: "kernel::funcs",
        item_kind: "fn",
        symbol_name: "GetVolumeInformation",
        upstream_file_loc: 1791,
    };
}

// crates.io/winsafe@0.0.29 kernel::funcs::GetVolumePathName (fn, 1791 LOC)
pub fn ws21_KernelFuncs_GetVolumePathName(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "kernel",
        module_path: "kernel::funcs",
        item_kind: "fn",
        symbol_name: "GetVolumePathName",
        upstream_file_loc: 1791,
    };
}

// crates.io/winsafe@0.0.29 kernel::funcs::GlobalMemoryStatusEx (fn, 1791 LOC)
pub fn ws21_KernelFuncs_GlobalMemoryStatusEx(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "kernel",
        module_path: "kernel::funcs",
        item_kind: "fn",
        symbol_name: "GlobalMemoryStatusEx",
        upstream_file_loc: 1791,
    };
}

// crates.io/winsafe@0.0.29 kernel::funcs::fn (const, 1791 LOC)
pub fn ws21_KernelFuncs_Fn(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "kernel",
        module_path: "kernel::funcs",
        item_kind: "const",
        symbol_name: "fn",
        upstream_file_loc: 1791,
    };
}

// crates.io/winsafe@0.0.29 kernel::funcs::IsDebuggerPresent (fn, 1791 LOC)
pub fn ws21_KernelFuncs_IsDebuggerPresent(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "kernel",
        module_path: "kernel::funcs",
        item_kind: "fn",
        symbol_name: "IsDebuggerPresent",
        upstream_file_loc: 1791,
    };
}

// crates.io/winsafe@0.0.29 kernel::funcs::IsNativeVhdBoot (fn, 1791 LOC)
pub fn ws21_KernelFuncs_IsNativeVhdBoot(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "kernel",
        module_path: "kernel::funcs",
        item_kind: "fn",
        symbol_name: "IsNativeVhdBoot",
        upstream_file_loc: 1791,
    };
}

// crates.io/winsafe@0.0.29 kernel::funcs::IsWindows10OrGreater (fn, 1791 LOC)
pub fn ws21_KernelFuncs_IsWindows10OrGreater(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "kernel",
        module_path: "kernel::funcs",
        item_kind: "fn",
        symbol_name: "IsWindows10OrGreater",
        upstream_file_loc: 1791,
    };
}

// crates.io/winsafe@0.0.29 kernel::funcs::IsWindows7OrGreater (fn, 1791 LOC)
pub fn ws21_KernelFuncs_IsWindows7OrGreater(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "kernel",
        module_path: "kernel::funcs",
        item_kind: "fn",
        symbol_name: "IsWindows7OrGreater",
        upstream_file_loc: 1791,
    };
}

// crates.io/winsafe@0.0.29 kernel::funcs::IsWindows8OrGreater (fn, 1791 LOC)
pub fn ws21_KernelFuncs_IsWindows8OrGreater(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "kernel",
        module_path: "kernel::funcs",
        item_kind: "fn",
        symbol_name: "IsWindows8OrGreater",
        upstream_file_loc: 1791,
    };
}

// crates.io/winsafe@0.0.29 kernel::funcs::IsWindows8Point1OrGreater (fn, 1791 LOC)
pub fn ws21_KernelFuncs_IsWindows8Point1OrGreater(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "kernel",
        module_path: "kernel::funcs",
        item_kind: "fn",
        symbol_name: "IsWindows8Point1OrGreater",
        upstream_file_loc: 1791,
    };
}

// crates.io/winsafe@0.0.29 kernel::funcs::IsWindowsServer (fn, 1791 LOC)
pub fn ws21_KernelFuncs_IsWindowsServer(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "kernel",
        module_path: "kernel::funcs",
        item_kind: "fn",
        symbol_name: "IsWindowsServer",
        upstream_file_loc: 1791,
    };
}

// crates.io/winsafe@0.0.29 kernel::funcs::IsWindowsVersionOrGreater (fn, 1791 LOC)
pub fn ws21_KernelFuncs_IsWindowsVersionOrGreater(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "kernel",
        module_path: "kernel::funcs",
        item_kind: "fn",
        symbol_name: "IsWindowsVersionOrGreater",
        upstream_file_loc: 1791,
    };
}

// crates.io/winsafe@0.0.29 kernel::funcs::IsWindowsVistaOrGreater (fn, 1791 LOC)
pub fn ws21_KernelFuncs_IsWindowsVistaOrGreater(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "kernel",
        module_path: "kernel::funcs",
        item_kind: "fn",
        symbol_name: "IsWindowsVistaOrGreater",
        upstream_file_loc: 1791,
    };
}

// crates.io/winsafe@0.0.29 kernel::funcs::MoveFile (fn, 1791 LOC)
pub fn ws21_KernelFuncs_MoveFile(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "kernel",
        module_path: "kernel::funcs",
        item_kind: "fn",
        symbol_name: "MoveFile",
        upstream_file_loc: 1791,
    };
}

// crates.io/winsafe@0.0.29 kernel::funcs::MoveFileEx (fn, 1791 LOC)
pub fn ws21_KernelFuncs_MoveFileEx(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "kernel",
        module_path: "kernel::funcs",
        item_kind: "fn",
        symbol_name: "MoveFileEx",
        upstream_file_loc: 1791,
    };
}

// crates.io/winsafe@0.0.29 kernel::funcs::MulDiv (fn, 1791 LOC)
pub fn ws21_KernelFuncs_MulDiv(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "kernel",
        module_path: "kernel::funcs",
        item_kind: "fn",
        symbol_name: "MulDiv",
        upstream_file_loc: 1791,
    };
}

// crates.io/winsafe@0.0.29 kernel::funcs::MultiByteToWideChar (fn, 1791 LOC)
pub fn ws21_KernelFuncs_MultiByteToWideChar(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "kernel",
        module_path: "kernel::funcs",
        item_kind: "fn",
        symbol_name: "MultiByteToWideChar",
        upstream_file_loc: 1791,
    };
}

// crates.io/winsafe@0.0.29 kernel::funcs::OutputDebugString (fn, 1791 LOC)
pub fn ws21_KernelFuncs_OutputDebugString(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "kernel",
        module_path: "kernel::funcs",
        item_kind: "fn",
        symbol_name: "OutputDebugString",
        upstream_file_loc: 1791,
    };
}

// crates.io/winsafe@0.0.29 kernel::funcs::QueryPerformanceCounter (fn, 1791 LOC)
pub fn ws21_KernelFuncs_QueryPerformanceCounter(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "kernel",
        module_path: "kernel::funcs",
        item_kind: "fn",
        symbol_name: "QueryPerformanceCounter",
        upstream_file_loc: 1791,
    };
}

// crates.io/winsafe@0.0.29 kernel::funcs::QueryPerformanceFrequency (fn, 1791 LOC)
pub fn ws21_KernelFuncs_QueryPerformanceFrequency(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "kernel",
        module_path: "kernel::funcs",
        item_kind: "fn",
        symbol_name: "QueryPerformanceFrequency",
        upstream_file_loc: 1791,
    };
}

// crates.io/winsafe@0.0.29 kernel::funcs::QueryUnbiasedInterruptTime (fn, 1791 LOC)
pub fn ws21_KernelFuncs_QueryUnbiasedInterruptTime(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "kernel",
        module_path: "kernel::funcs",
        item_kind: "fn",
        symbol_name: "QueryUnbiasedInterruptTime",
        upstream_file_loc: 1791,
    };
}

// crates.io/winsafe@0.0.29 kernel::funcs::ReplaceFile (fn, 1791 LOC)
pub fn ws21_KernelFuncs_ReplaceFile(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "kernel",
        module_path: "kernel::funcs",
        item_kind: "fn",
        symbol_name: "ReplaceFile",
        upstream_file_loc: 1791,
    };
}

// crates.io/winsafe@0.0.29 kernel::funcs::SetCurrentDirectory (fn, 1791 LOC)
pub fn ws21_KernelFuncs_SetCurrentDirectory(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "kernel",
        module_path: "kernel::funcs",
        item_kind: "fn",
        symbol_name: "SetCurrentDirectory",
        upstream_file_loc: 1791,
    };
}

// crates.io/winsafe@0.0.29 kernel::funcs::SetDllDirectory (fn, 1791 LOC)
pub fn ws21_KernelFuncs_SetDllDirectory(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "kernel",
        module_path: "kernel::funcs",
        item_kind: "fn",
        symbol_name: "SetDllDirectory",
        upstream_file_loc: 1791,
    };
}

// crates.io/winsafe@0.0.29 kernel::funcs::SetFileAttributes (fn, 1791 LOC)
pub fn ws21_KernelFuncs_SetFileAttributes(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "kernel",
        module_path: "kernel::funcs",
        item_kind: "fn",
        symbol_name: "SetFileAttributes",
        upstream_file_loc: 1791,
    };
}

// crates.io/winsafe@0.0.29 kernel::funcs::SetLastError (fn, 1791 LOC)
pub fn ws21_KernelFuncs_SetLastError(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "kernel",
        module_path: "kernel::funcs",
        item_kind: "fn",
        symbol_name: "SetLastError",
        upstream_file_loc: 1791,
    };
}

// crates.io/winsafe@0.0.29 kernel::funcs::SetThreadStackGuarantee (fn, 1791 LOC)
pub fn ws21_KernelFuncs_SetThreadStackGuarantee(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "kernel",
        module_path: "kernel::funcs",
        item_kind: "fn",
        symbol_name: "SetThreadStackGuarantee",
        upstream_file_loc: 1791,
    };
}

// crates.io/winsafe@0.0.29 kernel::funcs::Sleep (fn, 1791 LOC)
pub fn ws21_KernelFuncs_Sleep(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "kernel",
        module_path: "kernel::funcs",
        item_kind: "fn",
        symbol_name: "Sleep",
        upstream_file_loc: 1791,
    };
}

// crates.io/winsafe@0.0.29 kernel::funcs::SwitchToThread (fn, 1791 LOC)
pub fn ws21_KernelFuncs_SwitchToThread(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "kernel",
        module_path: "kernel::funcs",
        item_kind: "fn",
        symbol_name: "SwitchToThread",
        upstream_file_loc: 1791,
    };
}

// crates.io/winsafe@0.0.29 kernel::funcs::SystemTimeToFileTime (fn, 1791 LOC)
pub fn ws21_KernelFuncs_SystemTimeToFileTime(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "kernel",
        module_path: "kernel::funcs",
        item_kind: "fn",
        symbol_name: "SystemTimeToFileTime",
        upstream_file_loc: 1791,
    };
}

// crates.io/winsafe@0.0.29 kernel::funcs::SystemTimeToTzSpecificLocalTime (fn, 1791 LOC)
pub fn ws21_KernelFuncs_SystemTimeToTzSpecificLocalTime(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "kernel",
        module_path: "kernel::funcs",
        item_kind: "fn",
        symbol_name: "SystemTimeToTzSpecificLocalTime",
        upstream_file_loc: 1791,
    };
}

// crates.io/winsafe@0.0.29 kernel::funcs::VerifyVersionInfo (fn, 1791 LOC)
pub fn ws21_KernelFuncs_VerifyVersionInfo(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "kernel",
        module_path: "kernel::funcs",
        item_kind: "fn",
        symbol_name: "VerifyVersionInfo",
        upstream_file_loc: 1791,
    };
}

// crates.io/winsafe@0.0.29 kernel::funcs::VerSetConditionMask (fn, 1791 LOC)
pub fn ws21_KernelFuncs_VerSetConditionMask(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "kernel",
        module_path: "kernel::funcs",
        item_kind: "fn",
        symbol_name: "VerSetConditionMask",
        upstream_file_loc: 1791,
    };
}

// crates.io/winsafe@0.0.29 kernel::funcs::WideCharToMultiByte (fn, 1791 LOC)
pub fn ws21_KernelFuncs_WideCharToMultiByte(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "kernel",
        module_path: "kernel::funcs",
        item_kind: "fn",
        symbol_name: "WideCharToMultiByte",
        upstream_file_loc: 1791,
    };
}

// crates.io/winsafe@0.0.29 kernel::funcs::WritePrivateProfileString (fn, 1791 LOC)
pub fn ws21_KernelFuncs_WritePrivateProfileString(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "kernel",
        module_path: "kernel::funcs",
        item_kind: "fn",
        symbol_name: "WritePrivateProfileString",
        upstream_file_loc: 1791,
    };
}

// crates.io/winsafe@0.0.29 kernel::guards::CloseHandleGuard (struct, 457 LOC)
pub fn ws21_KernelGuards_CloseHandleGuard(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "kernel",
        module_path: "kernel::guards",
        item_kind: "struct",
        symbol_name: "CloseHandleGuard",
        upstream_file_loc: 457,
    };
}

// crates.io/winsafe@0.0.29 kernel::guards::Target (type, 457 LOC)
pub fn ws21_KernelGuards_Target(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "kernel",
        module_path: "kernel::guards",
        item_kind: "type",
        symbol_name: "Target",
        upstream_file_loc: 457,
    };
}

// crates.io/winsafe@0.0.29 kernel::guards::deref (fn, 457 LOC)
pub fn ws21_KernelGuards_Deref(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "kernel",
        module_path: "kernel::guards",
        item_kind: "fn",
        symbol_name: "deref",
        upstream_file_loc: 457,
    };
}

// crates.io/winsafe@0.0.29 kernel::guards::deref_mut (fn, 457 LOC)
pub fn ws21_KernelGuards_DerefMut(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "kernel",
        module_path: "kernel::guards",
        item_kind: "fn",
        symbol_name: "deref_mut",
        upstream_file_loc: 457,
    };
}

// crates.io/winsafe@0.0.29 kernel::guards::unsafe (const, 457 LOC)
pub fn ws21_KernelGuards_Unsafe(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "kernel",
        module_path: "kernel::guards",
        item_kind: "const",
        symbol_name: "unsafe",
        upstream_file_loc: 457,
    };
}

// crates.io/winsafe@0.0.29 kernel::guards::leak (fn, 457 LOC)
pub fn ws21_KernelGuards_Leak(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "kernel",
        module_path: "kernel::guards",
        item_kind: "fn",
        symbol_name: "leak",
        upstream_file_loc: 457,
    };
}

// crates.io/winsafe@0.0.29 kernel::guards::CloseHandlePiGuard (struct, 457 LOC)
pub fn ws21_KernelGuards_CloseHandlePiGuard(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "kernel",
        module_path: "kernel::guards",
        item_kind: "struct",
        symbol_name: "CloseHandlePiGuard",
        upstream_file_loc: 457,
    };
}

// crates.io/winsafe@0.0.29 kernel::guards::EndUpdateResourceGuard (struct, 457 LOC)
pub fn ws21_KernelGuards_EndUpdateResourceGuard(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "kernel",
        module_path: "kernel::guards",
        item_kind: "struct",
        symbol_name: "EndUpdateResourceGuard",
        upstream_file_loc: 457,
    };
}

// crates.io/winsafe@0.0.29 kernel::guards::GlobalUnlockGuard (struct, 457 LOC)
pub fn ws21_KernelGuards_GlobalUnlockGuard(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "kernel",
        module_path: "kernel::guards",
        item_kind: "struct",
        symbol_name: "GlobalUnlockGuard",
        upstream_file_loc: 457,
    };
}

// crates.io/winsafe@0.0.29 kernel::guards::HeapFreeGuard (struct, 457 LOC)
pub fn ws21_KernelGuards_HeapFreeGuard(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "kernel",
        module_path: "kernel::guards",
        item_kind: "struct",
        symbol_name: "HeapFreeGuard",
        upstream_file_loc: 457,
    };
}

// crates.io/winsafe@0.0.29 kernel::guards::HeapUnlockGuard (struct, 457 LOC)
pub fn ws21_KernelGuards_HeapUnlockGuard(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "kernel",
        module_path: "kernel::guards",
        item_kind: "struct",
        symbol_name: "HeapUnlockGuard",
        upstream_file_loc: 457,
    };
}

// crates.io/winsafe@0.0.29 kernel::guards::LocalUnlockGuard (struct, 457 LOC)
pub fn ws21_KernelGuards_LocalUnlockGuard(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "kernel",
        module_path: "kernel::guards",
        item_kind: "struct",
        symbol_name: "LocalUnlockGuard",
        upstream_file_loc: 457,
    };
}

// crates.io/winsafe@0.0.29 kernel::guards::UnlockFileGuard (struct, 457 LOC)
pub fn ws21_KernelGuards_UnlockFileGuard(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "kernel",
        module_path: "kernel::guards",
        item_kind: "struct",
        symbol_name: "UnlockFileGuard",
        upstream_file_loc: 457,
    };
}

// crates.io/winsafe@0.0.29 kernel::guards::fn (const, 457 LOC)
pub fn ws21_KernelGuards_Fn(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "kernel",
        module_path: "kernel::guards",
        item_kind: "const",
        symbol_name: "fn",
        upstream_file_loc: 457,
    };
}

// crates.io/winsafe@0.0.29 kernel::iterators::DirListFlatIter (struct, 400 LOC)
pub fn ws21_KernelIterators_DirListFlatIter(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "kernel",
        module_path: "kernel::iterators",
        item_kind: "struct",
        symbol_name: "DirListFlatIter",
        upstream_file_loc: 400,
    };
}

// crates.io/winsafe@0.0.29 kernel::iterators::Item (type, 400 LOC)
pub fn ws21_KernelIterators_Item(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "kernel",
        module_path: "kernel::iterators",
        item_kind: "type",
        symbol_name: "Item",
        upstream_file_loc: 400,
    };
}

// crates.io/winsafe@0.0.29 kernel::iterators::next (fn, 400 LOC)
pub fn ws21_KernelIterators_Next(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "kernel",
        module_path: "kernel::iterators",
        item_kind: "fn",
        symbol_name: "next",
        upstream_file_loc: 400,
    };
}

// crates.io/winsafe@0.0.29 kernel::iterators::DirListRecursiveIter (struct, 400 LOC)
pub fn ws21_KernelIterators_DirListRecursiveIter(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "kernel",
        module_path: "kernel::iterators",
        item_kind: "struct",
        symbol_name: "DirListRecursiveIter",
        upstream_file_loc: 400,
    };
}

// crates.io/winsafe@0.0.29 kernel::iterators::HheapHeapwalkIter (struct, 400 LOC)
pub fn ws21_KernelIterators_HheapHeapwalkIter(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "kernel",
        module_path: "kernel::iterators",
        item_kind: "struct",
        symbol_name: "HheapHeapwalkIter",
        upstream_file_loc: 400,
    };
}

// crates.io/winsafe@0.0.29 kernel::iterators::HprocesslistHeapIter (struct, 400 LOC)
pub fn ws21_KernelIterators_HprocesslistHeapIter(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "kernel",
        module_path: "kernel::iterators",
        item_kind: "struct",
        symbol_name: "HprocesslistHeapIter",
        upstream_file_loc: 400,
    };
}

// crates.io/winsafe@0.0.29 kernel::iterators::HprocesslistModuleIter (struct, 400 LOC)
pub fn ws21_KernelIterators_HprocesslistModuleIter(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "kernel",
        module_path: "kernel::iterators",
        item_kind: "struct",
        symbol_name: "HprocesslistModuleIter",
        upstream_file_loc: 400,
    };
}

// crates.io/winsafe@0.0.29 kernel::iterators::HprocesslistProcessIter (struct, 400 LOC)
pub fn ws21_KernelIterators_HprocesslistProcessIter(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "kernel",
        module_path: "kernel::iterators",
        item_kind: "struct",
        symbol_name: "HprocesslistProcessIter",
        upstream_file_loc: 400,
    };
}

// crates.io/winsafe@0.0.29 kernel::iterators::HprocesslistThreadIter (struct, 400 LOC)
pub fn ws21_KernelIterators_HprocesslistThreadIter(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "kernel",
        module_path: "kernel::iterators",
        item_kind: "struct",
        symbol_name: "HprocesslistThreadIter",
        upstream_file_loc: 400,
    };
}

// crates.io/winsafe@0.0.29 kernel::privs::IS_INTRESOURCE (fn, 272 LOC)
pub fn ws21_KernelPrivs_ISINTRESOURCE(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "kernel",
        module_path: "kernel::privs",
        item_kind: "fn",
        symbol_name: "IS_INTRESOURCE",
        upstream_file_loc: 272,
    };
}

// crates.io/winsafe@0.0.29 kernel::privs::fn (const, 272 LOC)
pub fn ws21_KernelPrivs_Fn(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "kernel",
        module_path: "kernel::privs",
        item_kind: "const",
        symbol_name: "fn",
        upstream_file_loc: 272,
    };
}

// crates.io/winsafe@0.0.29 kernel::privs::BoolRet (struct, 272 LOC)
pub fn ws21_KernelPrivs_BoolRet(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "kernel",
        module_path: "kernel::privs",
        item_kind: "struct",
        symbol_name: "BoolRet",
        upstream_file_loc: 272,
    };
}

// crates.io/winsafe@0.0.29 kernel::privs::to_sysresult (fn, 272 LOC)
pub fn ws21_KernelPrivs_ToSysresult(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "kernel",
        module_path: "kernel::privs",
        item_kind: "fn",
        symbol_name: "to_sysresult",
        upstream_file_loc: 272,
    };
}

// crates.io/winsafe@0.0.29 kernel::privs::PtrRet (struct, 272 LOC)
pub fn ws21_KernelPrivs_PtrRet(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "kernel",
        module_path: "kernel::privs",
        item_kind: "struct",
        symbol_name: "PtrRet",
        upstream_file_loc: 272,
    };
}

// crates.io/winsafe@0.0.29 kernel::privs::to_sysresult_handle (fn, 272 LOC)
pub fn ws21_KernelPrivs_ToSysresultHandle(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "kernel",
        module_path: "kernel::privs",
        item_kind: "fn",
        symbol_name: "to_sysresult_handle",
        upstream_file_loc: 272,
    };
}

// crates.io/winsafe@0.0.29 kernel::privs::to_invalidparm_handle (fn, 272 LOC)
pub fn ws21_KernelPrivs_ToInvalidparmHandle(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "kernel",
        module_path: "kernel::privs",
        item_kind: "fn",
        symbol_name: "to_invalidparm_handle",
        upstream_file_loc: 272,
    };
}

// crates.io/winsafe@0.0.29 kernel::privs::to_opt_handle (fn, 272 LOC)
pub fn ws21_KernelPrivs_ToOptHandle(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "kernel",
        module_path: "kernel::privs",
        item_kind: "fn",
        symbol_name: "to_opt_handle",
        upstream_file_loc: 272,
    };
}

// crates.io/winsafe@0.0.29 kernel::privs::ErrorRet (struct, 272 LOC)
pub fn ws21_KernelPrivs_ErrorRet(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "kernel",
        module_path: "kernel::privs",
        item_kind: "struct",
        symbol_name: "ErrorRet",
        upstream_file_loc: 272,
    };
}

// crates.io/winsafe@0.0.29 kernel::privs::minus1_as_error (fn, 272 LOC)
pub fn ws21_KernelPrivs_Minus1AsError(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "kernel",
        module_path: "kernel::privs",
        item_kind: "fn",
        symbol_name: "minus1_as_error",
        upstream_file_loc: 272,
    };
}

// crates.io/winsafe@0.0.29 kernel::privs::MINUS_ONE (const, 272 LOC)
pub fn ws21_KernelPrivs_MINUSONE(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "kernel",
        module_path: "kernel::privs",
        item_kind: "const",
        symbol_name: "MINUS_ONE",
        upstream_file_loc: 272,
    };
}

// crates.io/winsafe@0.0.29 kernel::privs::DoubleIter (enum, 272 LOC)
pub fn ws21_KernelPrivs_DoubleIter(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "kernel",
        module_path: "kernel::privs",
        item_kind: "enum",
        symbol_name: "DoubleIter",
        upstream_file_loc: 272,
    };
}

// crates.io/winsafe@0.0.29 kernel::privs::DoubleIterIndex (struct, 272 LOC)
pub fn ws21_KernelPrivs_DoubleIterIndex(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "kernel",
        module_path: "kernel::privs",
        item_kind: "struct",
        symbol_name: "DoubleIterIndex",
        upstream_file_loc: 272,
    };
}

// crates.io/winsafe@0.0.29 kernel::privs::grab (fn, 272 LOC)
pub fn ws21_KernelPrivs_Grab(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "kernel",
        module_path: "kernel::privs",
        item_kind: "fn",
        symbol_name: "grab",
        upstream_file_loc: 272,
    };
}

// crates.io/winsafe@0.0.29 kernel::privs::parse_multi_z_str (fn, 272 LOC)
pub fn ws21_KernelPrivs_ParseMultiZStr(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "kernel",
        module_path: "kernel::privs",
        item_kind: "fn",
        symbol_name: "parse_multi_z_str",
        upstream_file_loc: 272,
    };
}

// crates.io/winsafe@0.0.29 kernel::privs::create_wstr_ptr_vecs (fn, 272 LOC)
pub fn ws21_KernelPrivs_CreateWstrPtrVecs(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "kernel",
        module_path: "kernel::privs",
        item_kind: "fn",
        symbol_name: "create_wstr_ptr_vecs",
        upstream_file_loc: 272,
    };
}

// crates.io/winsafe@0.0.29 kernel::structs::ACL (struct, 1151 LOC)
pub fn ws21_KernelStructs_ACL(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "kernel",
        module_path: "kernel::structs",
        item_kind: "struct",
        symbol_name: "ACL",
        upstream_file_loc: 1151,
    };
}

// crates.io/winsafe@0.0.29 kernel::structs::ACTCTX (struct, 1151 LOC)
pub fn ws21_KernelStructs_ACTCTX(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "kernel",
        module_path: "kernel::structs",
        item_kind: "struct",
        symbol_name: "ACTCTX",
        upstream_file_loc: 1151,
    };
}

// crates.io/winsafe@0.0.29 kernel::structs::BY_HANDLE_FILE_INFORMATION (struct, 1151 LOC)
pub fn ws21_KernelStructs_BYHANDLEFILEINFORMATION(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "kernel",
        module_path: "kernel::structs",
        item_kind: "struct",
        symbol_name: "BY_HANDLE_FILE_INFORMATION",
        upstream_file_loc: 1151,
    };
}

// crates.io/winsafe@0.0.29 kernel::structs::fn (const, 1151 LOC)
pub fn ws21_KernelStructs_Fn(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "kernel",
        module_path: "kernel::structs",
        item_kind: "const",
        symbol_name: "fn",
        upstream_file_loc: 1151,
    };
}

// crates.io/winsafe@0.0.29 kernel::structs::CLAIM_SECURITY_ATTRIBUTE_FQBN_VALUE (struct, 1151 LOC)
pub fn ws21_KernelStructs_CLAIMSECURITYATTRIBUTEFQBNVALUE(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "kernel",
        module_path: "kernel::structs",
        item_kind: "struct",
        symbol_name: "CLAIM_SECURITY_ATTRIBUTE_FQBN_VALUE",
        upstream_file_loc: 1151,
    };
}

// crates.io/winsafe@0.0.29 kernel::structs::CLAIM_SECURITY_ATTRIBUTE_OCTET_STRING_VALUE (struct, 1151 LOC)
pub fn ws21_KernelStructs_CLAIMSECURITYATTRIBUTEOCTETSTRINGVALUE(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "kernel",
        module_path: "kernel::structs",
        item_kind: "struct",
        symbol_name: "CLAIM_SECURITY_ATTRIBUTE_OCTET_STRING_VALUE",
        upstream_file_loc: 1151,
    };
}

// crates.io/winsafe@0.0.29 kernel::structs::CLAIM_SECURITY_ATTRIBUTE_V1 (struct, 1151 LOC)
pub fn ws21_KernelStructs_CLAIMSECURITYATTRIBUTEV1(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "kernel",
        module_path: "kernel::structs",
        item_kind: "struct",
        symbol_name: "CLAIM_SECURITY_ATTRIBUTE_V1",
        upstream_file_loc: 1151,
    };
}

// crates.io/winsafe@0.0.29 kernel::structs::Values (fn, 1151 LOC)
pub fn ws21_KernelStructs_Values(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "kernel",
        module_path: "kernel::structs",
        item_kind: "fn",
        symbol_name: "Values",
        upstream_file_loc: 1151,
    };
}

// crates.io/winsafe@0.0.29 kernel::structs::CONSOLE_READCONSOLE_CONTROL (struct, 1151 LOC)
pub fn ws21_KernelStructs_CONSOLEREADCONSOLECONTROL(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "kernel",
        module_path: "kernel::structs",
        item_kind: "struct",
        symbol_name: "CONSOLE_READCONSOLE_CONTROL",
        upstream_file_loc: 1151,
    };
}

// crates.io/winsafe@0.0.29 kernel::structs::DEV_BROADCAST_HDR (struct, 1151 LOC)
pub fn ws21_KernelStructs_DEVBROADCASTHDR(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "kernel",
        module_path: "kernel::structs",
        item_kind: "struct",
        symbol_name: "DEV_BROADCAST_HDR",
        upstream_file_loc: 1151,
    };
}

// crates.io/winsafe@0.0.29 kernel::structs::DISK_SPACE_INFORMATION (struct, 1151 LOC)
pub fn ws21_KernelStructs_DISKSPACEINFORMATION(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "kernel",
        module_path: "kernel::structs",
        item_kind: "struct",
        symbol_name: "DISK_SPACE_INFORMATION",
        upstream_file_loc: 1151,
    };
}

// crates.io/winsafe@0.0.29 kernel::structs::FILETIME (struct, 1151 LOC)
pub fn ws21_KernelStructs_FILETIME(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "kernel",
        module_path: "kernel::structs",
        item_kind: "struct",
        symbol_name: "FILETIME",
        upstream_file_loc: 1151,
    };
}

// crates.io/winsafe@0.0.29 kernel::structs::GUID (struct, 1151 LOC)
pub fn ws21_KernelStructs_GUID(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "kernel",
        module_path: "kernel::structs",
        item_kind: "struct",
        symbol_name: "GUID",
        upstream_file_loc: 1151,
    };
}

// crates.io/winsafe@0.0.29 kernel::structs::NULL (const, 1151 LOC)
pub fn ws21_KernelStructs_NULL(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "kernel",
        module_path: "kernel::structs",
        item_kind: "const",
        symbol_name: "NULL",
        upstream_file_loc: 1151,
    };
}

// crates.io/winsafe@0.0.29 kernel::structs::HEAPLIST32 (struct, 1151 LOC)
pub fn ws21_KernelStructs_HEAPLIST32(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "kernel",
        module_path: "kernel::structs",
        item_kind: "struct",
        symbol_name: "HEAPLIST32",
        upstream_file_loc: 1151,
    };
}

// crates.io/winsafe@0.0.29 kernel::structs::NEUTRAL (const, 1151 LOC)
pub fn ws21_KernelStructs_NEUTRAL(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "kernel",
        module_path: "kernel::structs",
        item_kind: "const",
        symbol_name: "NEUTRAL",
        upstream_file_loc: 1151,
    };
}

// crates.io/winsafe@0.0.29 kernel::structs::SYSTEM_DEFAULT (const, 1151 LOC)
pub fn ws21_KernelStructs_SYSTEMDEFAULT(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "kernel",
        module_path: "kernel::structs",
        item_kind: "const",
        symbol_name: "SYSTEM_DEFAULT",
        upstream_file_loc: 1151,
    };
}

// crates.io/winsafe@0.0.29 kernel::structs::USER_DEFAULT (const, 1151 LOC)
pub fn ws21_KernelStructs_USERDEFAULT(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "kernel",
        module_path: "kernel::structs",
        item_kind: "const",
        symbol_name: "USER_DEFAULT",
        upstream_file_loc: 1151,
    };
}

// crates.io/winsafe@0.0.29 kernel::structs::LUID (struct, 1151 LOC)
pub fn ws21_KernelStructs_LUID(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "kernel",
        module_path: "kernel::structs",
        item_kind: "struct",
        symbol_name: "LUID",
        upstream_file_loc: 1151,
    };
}

// crates.io/winsafe@0.0.29 kernel::structs::SYSTEM (const, 1151 LOC)
pub fn ws21_KernelStructs_SYSTEM(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "kernel",
        module_path: "kernel::structs",
        item_kind: "const",
        symbol_name: "SYSTEM",
        upstream_file_loc: 1151,
    };
}

// crates.io/winsafe@0.0.29 kernel::structs::ANONYMOUS_LOGON (const, 1151 LOC)
pub fn ws21_KernelStructs_ANONYMOUSLOGON(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "kernel",
        module_path: "kernel::structs",
        item_kind: "const",
        symbol_name: "ANONYMOUS_LOGON",
        upstream_file_loc: 1151,
    };
}

// crates.io/winsafe@0.0.29 kernel::structs::LOCALSERVICE (const, 1151 LOC)
pub fn ws21_KernelStructs_LOCALSERVICE(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "kernel",
        module_path: "kernel::structs",
        item_kind: "const",
        symbol_name: "LOCALSERVICE",
        upstream_file_loc: 1151,
    };
}

// crates.io/winsafe@0.0.29 kernel::structs::NETWORKSERVICE (const, 1151 LOC)
pub fn ws21_KernelStructs_NETWORKSERVICE(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "kernel",
        module_path: "kernel::structs",
        item_kind: "const",
        symbol_name: "NETWORKSERVICE",
        upstream_file_loc: 1151,
    };
}

// crates.io/winsafe@0.0.29 kernel::structs::IUSER (const, 1151 LOC)
pub fn ws21_KernelStructs_IUSER(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "kernel",
        module_path: "kernel::structs",
        item_kind: "const",
        symbol_name: "IUSER",
        upstream_file_loc: 1151,
    };
}

// crates.io/winsafe@0.0.29 kernel::structs::PROTECTED_TO_SYSTEM (const, 1151 LOC)
pub fn ws21_KernelStructs_PROTECTEDTOSYSTEM(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "kernel",
        module_path: "kernel::structs",
        item_kind: "const",
        symbol_name: "PROTECTED_TO_SYSTEM",
        upstream_file_loc: 1151,
    };
}

// crates.io/winsafe@0.0.29 kernel::structs::MEMORY_BASIC_INFORMATION (struct, 1151 LOC)
pub fn ws21_KernelStructs_MEMORYBASICINFORMATION(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "kernel",
        module_path: "kernel::structs",
        item_kind: "struct",
        symbol_name: "MEMORY_BASIC_INFORMATION",
        upstream_file_loc: 1151,
    };
}

// crates.io/winsafe@0.0.29 kernel::structs::MODULEENTRY32 (struct, 1151 LOC)
pub fn ws21_KernelStructs_MODULEENTRY32(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "kernel",
        module_path: "kernel::structs",
        item_kind: "struct",
        symbol_name: "MODULEENTRY32",
        upstream_file_loc: 1151,
    };
}

// crates.io/winsafe@0.0.29 kernel::structs::MEMORYSTATUSEX (struct, 1151 LOC)
pub fn ws21_KernelStructs_MEMORYSTATUSEX(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "kernel",
        module_path: "kernel::structs",
        item_kind: "struct",
        symbol_name: "MEMORYSTATUSEX",
        upstream_file_loc: 1151,
    };
}

// crates.io/winsafe@0.0.29 kernel::structs::OSVERSIONINFOEX (struct, 1151 LOC)
pub fn ws21_KernelStructs_OSVERSIONINFOEX(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "kernel",
        module_path: "kernel::structs",
        item_kind: "struct",
        symbol_name: "OSVERSIONINFOEX",
        upstream_file_loc: 1151,
    };
}

// crates.io/winsafe@0.0.29 kernel::structs::OVERLAPPED (struct, 1151 LOC)
pub fn ws21_KernelStructs_OVERLAPPED(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "kernel",
        module_path: "kernel::structs",
        item_kind: "struct",
        symbol_name: "OVERLAPPED",
        upstream_file_loc: 1151,
    };
}

// crates.io/winsafe@0.0.29 kernel::structs::POWERBROADCAST_SETTING (struct, 1151 LOC)
pub fn ws21_KernelStructs_POWERBROADCASTSETTING(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "kernel",
        module_path: "kernel::structs",
        item_kind: "struct",
        symbol_name: "POWERBROADCAST_SETTING",
        upstream_file_loc: 1151,
    };
}

// crates.io/winsafe@0.0.29 kernel::structs::unsafe (const, 1151 LOC)
pub fn ws21_KernelStructs_Unsafe(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "kernel",
        module_path: "kernel::structs",
        item_kind: "const",
        symbol_name: "unsafe",
        upstream_file_loc: 1151,
    };
}

// crates.io/winsafe@0.0.29 kernel::structs::PROCESS_HEAP_ENTRY (struct, 1151 LOC)
pub fn ws21_KernelStructs_PROCESSHEAPENTRY(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "kernel",
        module_path: "kernel::structs",
        item_kind: "struct",
        symbol_name: "PROCESS_HEAP_ENTRY",
        upstream_file_loc: 1151,
    };
}

// crates.io/winsafe@0.0.29 kernel::structs::PROCESS_HEAP_ENTRY_Block (struct, 1151 LOC)
pub fn ws21_KernelStructs_PROCESSHEAPENTRYBlock(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "kernel",
        module_path: "kernel::structs",
        item_kind: "struct",
        symbol_name: "PROCESS_HEAP_ENTRY_Block",
        upstream_file_loc: 1151,
    };
}

// crates.io/winsafe@0.0.29 kernel::structs::PROCESS_HEAP_ENTRY_Region (struct, 1151 LOC)
pub fn ws21_KernelStructs_PROCESSHEAPENTRYRegion(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "kernel",
        module_path: "kernel::structs",
        item_kind: "struct",
        symbol_name: "PROCESS_HEAP_ENTRY_Region",
        upstream_file_loc: 1151,
    };
}

// crates.io/winsafe@0.0.29 kernel::structs::PROCESS_INFORMATION (struct, 1151 LOC)
pub fn ws21_KernelStructs_PROCESSINFORMATION(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "kernel",
        module_path: "kernel::structs",
        item_kind: "struct",
        symbol_name: "PROCESS_INFORMATION",
        upstream_file_loc: 1151,
    };
}

// crates.io/winsafe@0.0.29 kernel::structs::PROCESSENTRY32 (struct, 1151 LOC)
pub fn ws21_KernelStructs_PROCESSENTRY32(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "kernel",
        module_path: "kernel::structs",
        item_kind: "struct",
        symbol_name: "PROCESSENTRY32",
        upstream_file_loc: 1151,
    };
}

// crates.io/winsafe@0.0.29 kernel::structs::PROCESSOR_NUMBER (struct, 1151 LOC)
pub fn ws21_KernelStructs_PROCESSORNUMBER(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "kernel",
        module_path: "kernel::structs",
        item_kind: "struct",
        symbol_name: "PROCESSOR_NUMBER",
        upstream_file_loc: 1151,
    };
}

// crates.io/winsafe@0.0.29 kernel::structs::SECURITY_ATTRIBUTES (struct, 1151 LOC)
pub fn ws21_KernelStructs_SECURITYATTRIBUTES(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "kernel",
        module_path: "kernel::structs",
        item_kind: "struct",
        symbol_name: "SECURITY_ATTRIBUTES",
        upstream_file_loc: 1151,
    };
}

// crates.io/winsafe@0.0.29 kernel::structs::SECURITY_DESCRIPTOR (struct, 1151 LOC)
pub fn ws21_KernelStructs_SECURITYDESCRIPTOR(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "kernel",
        module_path: "kernel::structs",
        item_kind: "struct",
        symbol_name: "SECURITY_DESCRIPTOR",
        upstream_file_loc: 1151,
    };
}

// crates.io/winsafe@0.0.29 kernel::structs::STARTUPINFO (struct, 1151 LOC)
pub fn ws21_KernelStructs_STARTUPINFO(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "kernel",
        module_path: "kernel::structs",
        item_kind: "struct",
        symbol_name: "STARTUPINFO",
        upstream_file_loc: 1151,
    };
}

// crates.io/winsafe@0.0.29 kernel::structs::SYSTEM_INFO (struct, 1151 LOC)
pub fn ws21_KernelStructs_SYSTEMINFO(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "kernel",
        module_path: "kernel::structs",
        item_kind: "struct",
        symbol_name: "SYSTEM_INFO",
        upstream_file_loc: 1151,
    };
}

// crates.io/winsafe@0.0.29 kernel::structs::SYSTEMTIME (struct, 1151 LOC)
pub fn ws21_KernelStructs_SYSTEMTIME(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "kernel",
        module_path: "kernel::structs",
        item_kind: "struct",
        symbol_name: "SYSTEMTIME",
        upstream_file_loc: 1151,
    };
}

// crates.io/winsafe@0.0.29 kernel::structs::add_ms (fn, 1151 LOC)
pub fn ws21_KernelStructs_AddMs(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "kernel",
        module_path: "kernel::structs",
        item_kind: "fn",
        symbol_name: "add_ms",
        upstream_file_loc: 1151,
    };
}

// crates.io/winsafe@0.0.29 kernel::structs::add_secs (fn, 1151 LOC)
pub fn ws21_KernelStructs_AddSecs(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "kernel",
        module_path: "kernel::structs",
        item_kind: "fn",
        symbol_name: "add_secs",
        upstream_file_loc: 1151,
    };
}

// crates.io/winsafe@0.0.29 kernel::structs::add_mins (fn, 1151 LOC)
pub fn ws21_KernelStructs_AddMins(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "kernel",
        module_path: "kernel::structs",
        item_kind: "fn",
        symbol_name: "add_mins",
        upstream_file_loc: 1151,
    };
}

// crates.io/winsafe@0.0.29 kernel::structs::add_hours (fn, 1151 LOC)
pub fn ws21_KernelStructs_AddHours(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "kernel",
        module_path: "kernel::structs",
        item_kind: "fn",
        symbol_name: "add_hours",
        upstream_file_loc: 1151,
    };
}

// crates.io/winsafe@0.0.29 kernel::structs::add_days (fn, 1151 LOC)
pub fn ws21_KernelStructs_AddDays(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "kernel",
        module_path: "kernel::structs",
        item_kind: "fn",
        symbol_name: "add_days",
        upstream_file_loc: 1151,
    };
}

// crates.io/winsafe@0.0.29 kernel::structs::THREADENTRY32 (struct, 1151 LOC)
pub fn ws21_KernelStructs_THREADENTRY32(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "kernel",
        module_path: "kernel::structs",
        item_kind: "struct",
        symbol_name: "THREADENTRY32",
        upstream_file_loc: 1151,
    };
}

// crates.io/winsafe@0.0.29 kernel::structs::TIME_ZONE_INFORMATION (struct, 1151 LOC)
pub fn ws21_KernelStructs_TIMEZONEINFORMATION(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "kernel",
        module_path: "kernel::structs",
        item_kind: "struct",
        symbol_name: "TIME_ZONE_INFORMATION",
        upstream_file_loc: 1151,
    };
}

// crates.io/winsafe@0.0.29 kernel::structs::WIN32_FILE_ATTRIBUTE_DATA (struct, 1151 LOC)
pub fn ws21_KernelStructs_WIN32FILEATTRIBUTEDATA(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "kernel",
        module_path: "kernel::structs",
        item_kind: "struct",
        symbol_name: "WIN32_FILE_ATTRIBUTE_DATA",
        upstream_file_loc: 1151,
    };
}

// crates.io/winsafe@0.0.29 kernel::structs::WIN32_FIND_DATA (struct, 1151 LOC)
pub fn ws21_KernelStructs_WIN32FINDDATA(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "kernel",
        module_path: "kernel::structs",
        item_kind: "struct",
        symbol_name: "WIN32_FIND_DATA",
        upstream_file_loc: 1151,
    };
}

// crates.io/winsafe@0.0.29 kernel::traits::Handle (trait, 170 LOC)
pub fn ws21_KernelTraits_Handle(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "kernel",
        module_path: "kernel::traits",
        item_kind: "trait",
        symbol_name: "Handle",
        upstream_file_loc: 170,
    };
}

// crates.io/winsafe@0.0.29 kernel::traits::NULL (const, 170 LOC)
pub fn ws21_KernelTraits_NULL(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "kernel",
        module_path: "kernel::traits",
        item_kind: "const",
        symbol_name: "NULL",
        upstream_file_loc: 170,
    };
}

// crates.io/winsafe@0.0.29 kernel::traits::INVALID (const, 170 LOC)
pub fn ws21_KernelTraits_INVALID(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "kernel",
        module_path: "kernel::traits",
        item_kind: "const",
        symbol_name: "INVALID",
        upstream_file_loc: 170,
    };
}

// crates.io/winsafe@0.0.29 kernel::traits::from_ptr (fn, 170 LOC)
pub fn ws21_KernelTraits_FromPtr(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "kernel",
        module_path: "kernel::traits",
        item_kind: "fn",
        symbol_name: "from_ptr",
        upstream_file_loc: 170,
    };
}

// crates.io/winsafe@0.0.29 kernel::traits::raw_copy (fn, 170 LOC)
pub fn ws21_KernelTraits_RawCopy(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "kernel",
        module_path: "kernel::traits",
        item_kind: "fn",
        symbol_name: "raw_copy",
        upstream_file_loc: 170,
    };
}

// crates.io/winsafe@0.0.29 kernel::traits::as_mut (fn, 170 LOC)
pub fn ws21_KernelTraits_AsMut(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "kernel",
        module_path: "kernel::traits",
        item_kind: "fn",
        symbol_name: "as_mut",
        upstream_file_loc: 170,
    };
}

// crates.io/winsafe@0.0.29 kernel::traits::ptr (fn, 170 LOC)
pub fn ws21_KernelTraits_Ptr(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "kernel",
        module_path: "kernel::traits",
        item_kind: "fn",
        symbol_name: "ptr",
        upstream_file_loc: 170,
    };
}

// crates.io/winsafe@0.0.29 kernel::traits::as_opt (fn, 170 LOC)
pub fn ws21_KernelTraits_AsOpt(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "kernel",
        module_path: "kernel::traits",
        item_kind: "fn",
        symbol_name: "as_opt",
        upstream_file_loc: 170,
    };
}

// crates.io/winsafe@0.0.29 kernel::traits::SystemError (trait, 170 LOC)
pub fn ws21_KernelTraits_SystemError(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "kernel",
        module_path: "kernel::traits",
        item_kind: "trait",
        symbol_name: "SystemError",
        upstream_file_loc: 170,
    };
}

// crates.io/winsafe@0.0.29 kernel::traits::FormatMessage (fn, 170 LOC)
pub fn ws21_KernelTraits_FormatMessage(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "kernel",
        module_path: "kernel::traits",
        item_kind: "fn",
        symbol_name: "FormatMessage",
        upstream_file_loc: 170,
    };
}

// crates.io/winsafe@0.0.29 kernel::co::consts::DELETE (const, 1826 LOC)
pub fn ws21_KernelCoConsts_DELETE(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "kernel",
        module_path: "kernel::co::consts",
        item_kind: "const",
        symbol_name: "DELETE",
        upstream_file_loc: 1826,
    };
}

// crates.io/winsafe@0.0.29 kernel::co::consts::READ_CONTROL (const, 1826 LOC)
pub fn ws21_KernelCoConsts_READCONTROL(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "kernel",
        module_path: "kernel::co::consts",
        item_kind: "const",
        symbol_name: "READ_CONTROL",
        upstream_file_loc: 1826,
    };
}

// crates.io/winsafe@0.0.29 kernel::co::consts::WRITE_DAC (const, 1826 LOC)
pub fn ws21_KernelCoConsts_WRITEDAC(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "kernel",
        module_path: "kernel::co::consts",
        item_kind: "const",
        symbol_name: "WRITE_DAC",
        upstream_file_loc: 1826,
    };
}

// crates.io/winsafe@0.0.29 kernel::co::consts::WRITE_OWNER (const, 1826 LOC)
pub fn ws21_KernelCoConsts_WRITEOWNER(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "kernel",
        module_path: "kernel::co::consts",
        item_kind: "const",
        symbol_name: "WRITE_OWNER",
        upstream_file_loc: 1826,
    };
}

// crates.io/winsafe@0.0.29 kernel::co::consts::SYNCHRONIZE (const, 1826 LOC)
pub fn ws21_KernelCoConsts_SYNCHRONIZE(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "kernel",
        module_path: "kernel::co::consts",
        item_kind: "const",
        symbol_name: "SYNCHRONIZE",
        upstream_file_loc: 1826,
    };
}

// crates.io/winsafe@0.0.29 kernel::co::consts::PROCESSOR_ARCHITECTURE_VALID (const, 1826 LOC)
pub fn ws21_KernelCoConsts_PROCESSORARCHITECTUREVALID(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "kernel",
        module_path: "kernel::co::consts",
        item_kind: "const",
        symbol_name: "PROCESSOR_ARCHITECTURE_VALID",
        upstream_file_loc: 1826,
    };
}

// crates.io/winsafe@0.0.29 kernel::co::consts::LANGID_VALID (const, 1826 LOC)
pub fn ws21_KernelCoConsts_LANGIDVALID(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "kernel",
        module_path: "kernel::co::consts",
        item_kind: "const",
        symbol_name: "LANGID_VALID",
        upstream_file_loc: 1826,
    };
}

// crates.io/winsafe@0.0.29 kernel::co::consts::ASSEMBLY_DIRECTORY_VALID (const, 1826 LOC)
pub fn ws21_KernelCoConsts_ASSEMBLYDIRECTORYVALID(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "kernel",
        module_path: "kernel::co::consts",
        item_kind: "const",
        symbol_name: "ASSEMBLY_DIRECTORY_VALID",
        upstream_file_loc: 1826,
    };
}

// crates.io/winsafe@0.0.29 kernel::co::consts::RESOURCE_NAME_VALID (const, 1826 LOC)
pub fn ws21_KernelCoConsts_RESOURCENAMEVALID(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "kernel",
        module_path: "kernel::co::consts",
        item_kind: "const",
        symbol_name: "RESOURCE_NAME_VALID",
        upstream_file_loc: 1826,
    };
}

// crates.io/winsafe@0.0.29 kernel::co::consts::SET_PROCESS_DEFAULT (const, 1826 LOC)
pub fn ws21_KernelCoConsts_SETPROCESSDEFAULT(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "kernel",
        module_path: "kernel::co::consts",
        item_kind: "const",
        symbol_name: "SET_PROCESS_DEFAULT",
        upstream_file_loc: 1826,
    };
}

// crates.io/winsafe@0.0.29 kernel::co::consts::APPLICATION_NAME_VALID (const, 1826 LOC)
pub fn ws21_KernelCoConsts_APPLICATIONNAMEVALID(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "kernel",
        module_path: "kernel::co::consts",
        item_kind: "const",
        symbol_name: "APPLICATION_NAME_VALID",
        upstream_file_loc: 1826,
    };
}

// crates.io/winsafe@0.0.29 kernel::co::consts::SOURCE_IS_ASSEMBLYREF (const, 1826 LOC)
pub fn ws21_KernelCoConsts_SOURCEISASSEMBLYREF(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "kernel",
        module_path: "kernel::co::consts",
        item_kind: "const",
        symbol_name: "SOURCE_IS_ASSEMBLYREF",
        upstream_file_loc: 1826,
    };
}

// crates.io/winsafe@0.0.29 kernel::co::consts::HMODULE_VALID (const, 1826 LOC)
pub fn ws21_KernelCoConsts_HMODULEVALID(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "kernel",
        module_path: "kernel::co::consts",
        item_kind: "const",
        symbol_name: "HMODULE_VALID",
        upstream_file_loc: 1826,
    };
}

// crates.io/winsafe@0.0.29 kernel::co::consts::NON_INHERITABLE (const, 1826 LOC)
pub fn ws21_KernelCoConsts_NONINHERITABLE(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "kernel",
        module_path: "kernel::co::consts",
        item_kind: "const",
        symbol_name: "NON_INHERITABLE",
        upstream_file_loc: 1826,
    };
}

// crates.io/winsafe@0.0.29 kernel::co::consts::VALUE_CASE_SENSITIVE (const, 1826 LOC)
pub fn ws21_KernelCoConsts_VALUECASESENSITIVE(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "kernel",
        module_path: "kernel::co::consts",
        item_kind: "const",
        symbol_name: "VALUE_CASE_SENSITIVE",
        upstream_file_loc: 1826,
    };
}

// crates.io/winsafe@0.0.29 kernel::co::consts::USE_FOR_DENY_ONLY (const, 1826 LOC)
pub fn ws21_KernelCoConsts_USEFORDENYONLY(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "kernel",
        module_path: "kernel::co::consts",
        item_kind: "const",
        symbol_name: "USE_FOR_DENY_ONLY",
        upstream_file_loc: 1826,
    };
}

// crates.io/winsafe@0.0.29 kernel::co::consts::DISABLED_BY_DEFAULT (const, 1826 LOC)
pub fn ws21_KernelCoConsts_DISABLEDBYDEFAULT(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "kernel",
        module_path: "kernel::co::consts",
        item_kind: "const",
        symbol_name: "DISABLED_BY_DEFAULT",
        upstream_file_loc: 1826,
    };
}

// crates.io/winsafe@0.0.29 kernel::co::consts::DISABLED (const, 1826 LOC)
pub fn ws21_KernelCoConsts_DISABLED(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "kernel",
        module_path: "kernel::co::consts",
        item_kind: "const",
        symbol_name: "DISABLED",
        upstream_file_loc: 1826,
    };
}

// crates.io/winsafe@0.0.29 kernel::co::consts::MANDATORY (const, 1826 LOC)
pub fn ws21_KernelCoConsts_MANDATORY(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "kernel",
        module_path: "kernel::co::consts",
        item_kind: "const",
        symbol_name: "MANDATORY",
        upstream_file_loc: 1826,
    };
}

// crates.io/winsafe@0.0.29 kernel::co::consts::INT64 (const, 1826 LOC)
pub fn ws21_KernelCoConsts_INT64(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "kernel",
        module_path: "kernel::co::consts",
        item_kind: "const",
        symbol_name: "INT64",
        upstream_file_loc: 1826,
    };
}

// crates.io/winsafe@0.0.29 kernel::co::consts::UINT64 (const, 1826 LOC)
pub fn ws21_KernelCoConsts_UINT64(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "kernel",
        module_path: "kernel::co::consts",
        item_kind: "const",
        symbol_name: "UINT64",
        upstream_file_loc: 1826,
    };
}

// crates.io/winsafe@0.0.29 kernel::co::consts::STRING (const, 1826 LOC)
pub fn ws21_KernelCoConsts_STRING(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "kernel",
        module_path: "kernel::co::consts",
        item_kind: "const",
        symbol_name: "STRING",
        upstream_file_loc: 1826,
    };
}

// crates.io/winsafe@0.0.29 kernel::co::consts::FQBN (const, 1826 LOC)
pub fn ws21_KernelCoConsts_FQBN(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "kernel",
        module_path: "kernel::co::consts",
        item_kind: "const",
        symbol_name: "FQBN",
        upstream_file_loc: 1826,
    };
}

// crates.io/winsafe@0.0.29 kernel::co::consts::SID (const, 1826 LOC)
pub fn ws21_KernelCoConsts_SID(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "kernel",
        module_path: "kernel::co::consts",
        item_kind: "const",
        symbol_name: "SID",
        upstream_file_loc: 1826,
    };
}

// crates.io/winsafe@0.0.29 kernel::co::consts::BOOLEAN (const, 1826 LOC)
pub fn ws21_KernelCoConsts_BOOLEAN(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "kernel",
        module_path: "kernel::co::consts",
        item_kind: "const",
        symbol_name: "BOOLEAN",
        upstream_file_loc: 1826,
    };
}

// crates.io/winsafe@0.0.29 kernel::co::consts::OCTET_STRING (const, 1826 LOC)
pub fn ws21_KernelCoConsts_OCTETSTRING(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "kernel",
        module_path: "kernel::co::consts",
        item_kind: "const",
        symbol_name: "OCTET_STRING",
        upstream_file_loc: 1826,
    };
}

// crates.io/winsafe@0.0.29 kernel::co::consts::ENABLE_PROCESSED_INPUT (const, 1826 LOC)
pub fn ws21_KernelCoConsts_ENABLEPROCESSEDINPUT(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "kernel",
        module_path: "kernel::co::consts",
        item_kind: "const",
        symbol_name: "ENABLE_PROCESSED_INPUT",
        upstream_file_loc: 1826,
    };
}

// crates.io/winsafe@0.0.29 kernel::co::consts::ENABLE_LINE_INPUT (const, 1826 LOC)
pub fn ws21_KernelCoConsts_ENABLELINEINPUT(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "kernel",
        module_path: "kernel::co::consts",
        item_kind: "const",
        symbol_name: "ENABLE_LINE_INPUT",
        upstream_file_loc: 1826,
    };
}

// crates.io/winsafe@0.0.29 kernel::co::consts::ENABLE_ECHO_INPUT (const, 1826 LOC)
pub fn ws21_KernelCoConsts_ENABLEECHOINPUT(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "kernel",
        module_path: "kernel::co::consts",
        item_kind: "const",
        symbol_name: "ENABLE_ECHO_INPUT",
        upstream_file_loc: 1826,
    };
}

// crates.io/winsafe@0.0.29 kernel::co::consts::ENABLE_WINDOW_INPUT (const, 1826 LOC)
pub fn ws21_KernelCoConsts_ENABLEWINDOWINPUT(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "kernel",
        module_path: "kernel::co::consts",
        item_kind: "const",
        symbol_name: "ENABLE_WINDOW_INPUT",
        upstream_file_loc: 1826,
    };
}

pub const WINSAFE_SUB_21_COUNT: usize = 174;
