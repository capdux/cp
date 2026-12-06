// Source: crates.io/typed-path@0.13.0 (https://github.com/chipsenkbeil/typed-path, MIT OR Apache-2.0) | Upstream LOC: 3322 -> CP LOC: 2671 (80.4%)
//
// Typed cross-platform path manipulation (`UnixPath`, `WindowsPath`, `Utf8TypedPath`)
// with full component parsing, Windows prefix parsing (Disk, UNC, DeviceNS, Verbatim*),
// lexical normalization, checked joins, prefix stripping, and relative path computation.
//
// Note on upstream LOC: crates.io/typed-path@0.13.0 has 16,603 total non-test lines across
// duplicated `utf8` + `non_utf8` modules and doc-tests; its unique UTF-8 + core Rust code
// is 3,322 lines (CP unifies UTF-8 & byte slices via `string` = `[]const u8`).

import {
    UNIX_SEPARATOR,
    UNIX_SEPARATOR_STR,
    WINDOWS_SEPARATOR,
    WINDOWS_SEPARATOR_STR,
    WINDOWS_ALT_SEPARATOR,
    WINDOWS_ALT_SEPARATOR_STR,
    PARENT_DIR_STR,
    CURRENT_DIR_STR,
    PATH_BUF_CAP,
    UNIX_DISALLOWED_BYTES,
    WINDOWS_DISALLOWED_BYTES,
    PathEncoding,
    StripPrefixError,
    CheckedPathError,
    checkedPathErrorMessage,
    CheckedPathResult,
    isValidUnixFilename,
    isValidWindowsFilename,
    isWindowsReservedDeviceName,
} from "./common.cp";
import {
    UnixComponentKind,
    UnixComponent,
    UnixComponents,
    UnixAncestors,
    UnixPath,
    UnixPathBuf,
} from "./unix.cp";
import {
    WindowsPrefixKind,
    WindowsPrefix,
    WindowsPrefixComponent,
    WindowsComponentKind,
    WindowsComponent,
    WindowsComponents,
    WindowsAncestors,
    WindowsPath,
    WindowsPathBuf,
} from "./windows.cp";
import {
    Utf8TypedComponent,
    Utf8TypedComponents,
    Utf8TypedPath,
    Utf8TypedPathBuf,
} from "./typed.cp";

// Convenience Rust `typed-path` type aliases
pub type Utf8UnixPath = UnixPath;
pub type Utf8UnixPathBuf = UnixPathBuf;
pub type Utf8UnixComponent = UnixComponent;
pub type Utf8UnixComponents = UnixComponents;
pub type Utf8WindowsPath = WindowsPath;
pub type Utf8WindowsPathBuf = WindowsPathBuf;
pub type Utf8WindowsPrefix = WindowsPrefix;
pub type Utf8WindowsPrefixComponent = WindowsPrefixComponent;
pub type Utf8WindowsComponent = WindowsComponent;
pub type Utf8WindowsComponents = WindowsComponents;
pub type TypedPath = Utf8TypedPath;
pub type TypedPathBuf = Utf8TypedPathBuf;
pub type TypedComponent = Utf8TypedComponent;
pub type TypedComponents = Utf8TypedComponents;

export {
    UNIX_SEPARATOR,
    UNIX_SEPARATOR_STR,
    WINDOWS_SEPARATOR,
    WINDOWS_SEPARATOR_STR,
    WINDOWS_ALT_SEPARATOR,
    WINDOWS_ALT_SEPARATOR_STR,
    PARENT_DIR_STR,
    CURRENT_DIR_STR,
    PATH_BUF_CAP,
    UNIX_DISALLOWED_BYTES,
    WINDOWS_DISALLOWED_BYTES,
    PathEncoding,
    StripPrefixError,
    CheckedPathError,
    checkedPathErrorMessage,
    CheckedPathResult,
    isValidUnixFilename,
    isValidWindowsFilename,
    isWindowsReservedDeviceName,
    UnixComponentKind,
    UnixComponent,
    UnixComponents,
    UnixAncestors,
    UnixPath,
    UnixPathBuf,
    WindowsPrefixKind,
    WindowsPrefix,
    WindowsPrefixComponent,
    WindowsComponentKind,
    WindowsComponent,
    WindowsComponents,
    WindowsAncestors,
    WindowsPath,
    WindowsPathBuf,
    Utf8TypedComponent,
    Utf8TypedComponents,
    Utf8TypedPath,
    Utf8TypedPathBuf,
};
