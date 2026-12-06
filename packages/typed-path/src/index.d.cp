// Type definitions for CP

import { UNIX_SEPARATOR, UNIX_SEPARATOR_STR, WINDOWS_SEPARATOR, WINDOWS_SEPARATOR_STR, WINDOWS_ALT_SEPARATOR, WINDOWS_ALT_SEPARATOR_STR, PARENT_DIR_STR, CURRENT_DIR_STR, PATH_BUF_CAP, UNIX_DISALLOWED_BYTES, WINDOWS_DISALLOWED_BYTES, PathEncoding, StripPrefixError, CheckedPathError, checkedPathErrorMessage, CheckedPathResult, isValidUnixFilename, isValidWindowsFilename, isWindowsReservedDeviceName } from "./common.cp";
import { UnixComponentKind, UnixComponent, UnixComponents, UnixAncestors, UnixPath, UnixPathBuf } from "./unix.cp";
import { WindowsPrefixKind, WindowsPrefix, WindowsPrefixComponent, WindowsComponentKind, WindowsComponent, WindowsComponents, WindowsAncestors, WindowsPath, WindowsPathBuf } from "./windows.cp";
import { Utf8TypedComponent, Utf8TypedComponents, Utf8TypedPath, Utf8TypedPathBuf } from "./typed.cp";
