// Type definitions for CP

export fn describeRfdError(err: RfdError): &[]u8;
export enum RawWindowKind {
    None,
    Win32Hwnd,
    AppKitNsView,
    XlibWindow,
    XcbWindow,
    WaylandSurface,
    WebCanvas
}

export class RawWindowHandle {
    kind: RawWindowKind,
    handle: usize,
    display_handle: usize,
    fn none(): RawWindowHandle;
    fn win32(hwnd: usize): RawWindowHandle;
    fn appKit(ns_view: usize): RawWindowHandle;
    fn x11(xid: usize, display: usize): RawWindowHandle;
    fn wayland(surface: usize, display: usize): RawWindowHandle;
    fn web(canvas_id: usize): RawWindowHandle;
    fn isPresent(): bool;
}

export class FileFilter {
    name: []u8,
    extensions: std.ArrayList([]u8),
    fn init(allocator: std.mem.Allocator, name: &[]u8, extensions: &[]&[]u8): !FileFilter;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn clone(allocator: std.mem.Allocator): !FileFilter;
    fn matchesFileName(filename: &[]u8): bool;
    fn formatGlobList(allocator: std.mem.Allocator, sep: &[]u8): ![]u8;
}

export enum DialogOperation {
    PickFile,
    PickFiles,
    PickFolder,
    PickFolders,
    SaveFile
}

export enum MessageLevel {
    Info,
    Warning,
    Error
}

export enum MessageButtonsKind {
    Ok,
    OkCancel,
    YesNo,
    YesNoCancel,
    OkCustom,
    OkCancelCustom,
    YesNoCancelCustom
}

export class MessageButtons {
    kind: MessageButtonsKind,
    custom_ok_or_yes: ([]u8)?,
    custom_no: ([]u8)?,
    custom_cancel: ([]u8)?,
    fn ok(): MessageButtons;
    fn okCancel(): MessageButtons;
    fn yesNo(): MessageButtons;
    fn yesNoCancel(): MessageButtons;
    fn okCustom(allocator: std.mem.Allocator, ok_label: &[]u8): !MessageButtons;
    fn okCancelCustom(allocator: std.mem.Allocator, ok_label: &[]u8, cancel_label: &[]u8): !MessageButtons;
    fn yesNoCancelCustom(allocator: std.mem.Allocator, yes_label: &[]u8, no_label: &[]u8, cancel_label: &[]u8): !MessageButtons;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn clone(allocator: std.mem.Allocator): !MessageButtons;
    fn primaryLabel(): &[]u8;
    fn secondaryLabel(): (&[]u8)?;
    fn cancelLabel(): (&[]u8)?;
}

export enum MessageDialogResultKind {
    Yes,
    No,
    Ok,
    Cancel,
    Custom
}

export class MessageDialogResult {
    kind: MessageDialogResultKind,
    custom_label: ([]u8)?,
    fn yes(): MessageDialogResult;
    fn no(): MessageDialogResult;
    fn ok(): MessageDialogResult;
    fn cancel(): MessageDialogResult;
    fn custom(allocator: std.mem.Allocator, label: &[]u8): !MessageDialogResult;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn isAffirmative(): bool;
    fn displayName(): &[]u8;
}

export class FileHandle {
    path: []u8,
    file_name: []u8,
    in_memory_data: ([]u8)?,
    fn fromPath(allocator: std.mem.Allocator, path: &[]u8): !FileHandle;
    fn fromMemory(allocator: std.mem.Allocator, file_name: &[]u8, data: &[]u8): !FileHandle;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn clone(allocator: std.mem.Allocator): !FileHandle;
    fn getPath(): &[]u8;
    fn getFileName(): &[]u8;
    fn readBytes(allocator: std.mem.Allocator): ![]u8;
    fn writeBytes(_: auto, allocator: std.mem.Allocator, data: &[]u8): !void;
    fn extension(): (&[]u8)?;
}

export fn extractBaseName(path: &[]u8): &[]u8;
export class DialogOneshot {
    completed: bool,
    cancelled: bool,
    paths: std.ArrayList([]u8),
    fn init(): DialogOneshot;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn sendPaths(_: auto, allocator: std.mem.Allocator, items: &[]&[]u8): !void;
    fn sendCancel(_: auto): !void;
    fn isReady(): bool;
    fn resultCount(): usize;
}

import { RfdError, FileFilter, RawWindowHandle, DialogOperation, FileHandle } from "./common.cp";
export class FileDialogConfig {
    filters: std.ArrayList(FileFilter),
    starting_directory: ([]u8)?,
    file_name: ([]u8)?,
    title: ([]u8)?,
    parent: RawWindowHandle,
    can_create_directories: bool?,
    show_hidden_files: bool?,
    format_label: ([]u8)?,
    fn init(): FileDialogConfig;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn clone(allocator: std.mem.Allocator): !FileDialogConfig;
    fn addFilter(_: auto, allocator: std.mem.Allocator, name: &[]u8, extensions: &[]&[]u8): !void;
    fn setDirectory(_: auto, allocator: std.mem.Allocator, path: &[]u8): !void;
    fn setFileName(_: auto, allocator: std.mem.Allocator, name: &[]u8): !void;
    fn setTitle(_: auto, allocator: std.mem.Allocator, title: &[]u8): !void;
    fn setParent(_: auto, parent: RawWindowHandle);
    fn setCanCreateDirectories(_: auto, can: bool);
    fn setShowHiddenFiles(_: auto, show: bool);
    fn setFormatLabel(_: auto, allocator: std.mem.Allocator, label: &[]u8): !void;
    fn matchesAnyFilter(filename: &[]u8): bool;
    fn resolveDefaultSavePath(allocator: std.mem.Allocator): ![]u8;
}

export class FileDialog {
    config: FileDialogConfig,
    fn init(): FileDialog;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn addFilter(_: auto, allocator: std.mem.Allocator, name: &[]u8, extensions: &[]&[]u8): !void;
    fn setDirectory(_: auto, allocator: std.mem.Allocator, path: &[]u8): !void;
    fn setFileName(_: auto, allocator: std.mem.Allocator, name: &[]u8): !void;
    fn setTitle(_: auto, allocator: std.mem.Allocator, title: &[]u8): !void;
    fn setParent(_: auto, parent: RawWindowHandle);
    fn setCanCreateDirectories(_: auto, can: bool);
    fn setShowHiddenFiles(_: auto, show: bool);
    fn filterCount(): usize;
}

export class AsyncFileDialog {
    config: FileDialogConfig,
    fn init(): AsyncFileDialog;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn addFilter(_: auto, allocator: std.mem.Allocator, name: &[]u8, extensions: &[]&[]u8): !void;
    fn setDirectory(_: auto, allocator: std.mem.Allocator, path: &[]u8): !void;
    fn setFileName(_: auto, allocator: std.mem.Allocator, name: &[]u8): !void;
    fn setTitle(_: auto, allocator: std.mem.Allocator, title: &[]u8): !void;
    fn setParent(_: auto, parent: RawWindowHandle);
    fn setCanCreateDirectories(_: auto, can: bool);
    fn setShowHiddenFiles(_: auto, show: bool);
    fn filterCount(): usize;
}

import { RawWindowHandle, MessageLevel, MessageButtons, MessageButtonsKind, MessageDialogResult } from "./common.cp";
export class MessageDialogConfig {
    title: []u8,
    description: []u8,
    level: MessageLevel,
    buttons: MessageButtons,
    parent: RawWindowHandle,
    fn init(allocator: std.mem.Allocator): !MessageDialogConfig;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn clone(allocator: std.mem.Allocator): !MessageDialogConfig;
    fn setTitle(_: auto, allocator: std.mem.Allocator, text: &[]u8): !void;
    fn setDescription(_: auto, allocator: std.mem.Allocator, text: &[]u8): !void;
    fn setLevel(_: auto, level: MessageLevel);
    fn setButtons(_: auto, allocator: std.mem.Allocator, buttons: MessageButtons);
    fn setParent(_: auto, parent: RawWindowHandle);
    fn resolveButtonIndex(allocator: std.mem.Allocator, index: u32): !MessageDialogResult;
}

export class MessageDialog {
    config: MessageDialogConfig,
    fn init(allocator: std.mem.Allocator): !MessageDialog;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn setTitle(_: auto, allocator: std.mem.Allocator, text: &[]u8): !void;
    fn setDescription(_: auto, allocator: std.mem.Allocator, text: &[]u8): !void;
    fn setLevel(_: auto, level: MessageLevel);
    fn setButtons(_: auto, allocator: std.mem.Allocator, buttons: MessageButtons);
    fn setParent(_: auto, parent: RawWindowHandle);
}

export class AsyncMessageDialog {
    config: MessageDialogConfig,
    fn init(allocator: std.mem.Allocator): !AsyncMessageDialog;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn setTitle(_: auto, allocator: std.mem.Allocator, text: &[]u8): !void;
    fn setDescription(_: auto, allocator: std.mem.Allocator, text: &[]u8): !void;
    fn setLevel(_: auto, level: MessageLevel);
    fn setButtons(_: auto, allocator: std.mem.Allocator, buttons: MessageButtons);
    fn setParent(_: auto, parent: RawWindowHandle);
}

import { RfdError, FileFilter, RawWindowHandle, RawWindowKind, DialogOperation } from "./common.cp";
import { FileDialogConfig } from "./file_dialog.cp";
export enum PortalResponseCode {
    Success = 0,
    Cancelled = 1,
    Other = 2
}

export fn parsePortalResponseCode(code: u32): PortalResponseCode;
export fn formatWindowIdentifier(allocator: std.mem.Allocator, parent: RawWindowHandle, wayland_exported: (&[]u8)?): ![]u8;
export fn decodeFileUri(allocator: std.mem.Allocator, uri: &[]u8): ![]u8;
export fn encodeFileUri(allocator: std.mem.Allocator, path: &[]u8): ![]u8;
export fn hexNibble(ch: u8): u4?;
export class PortalFilterRule {
    rule_type: u32,
    pattern: []u8,
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export class PortalFilterGroup {
    label: []u8,
    rules: std.ArrayList(PortalFilterRule),
    fn fromFileFilter(allocator: std.mem.Allocator, f: FileFilter): !PortalFilterGroup;
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export class XdgPortalFileRequest {
    method: &[]u8,
    parent_window: []u8,
    title: []u8,
    handle_token: []u8,
    multiple: bool,
    directory: bool,
    modal: bool,
    current_name: ([]u8)?,
    current_folder: ([]u8)?,
    filters: std.ArrayList(PortalFilterGroup),
    fn fromConfig(allocator: std.mem.Allocator, op: DialogOperation, cfg: FileDialogConfig, token_seq: u64): !XdgPortalFileRequest;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn buildRequestObjectPath(allocator: std.mem.Allocator, unique_sender: &[]u8): ![]u8;
}

import { RfdError } from "./common.cp";
import { XdgPortalFileRequest, PortalFilterGroup, PortalResponseCode, parsePortalResponseCode } from "./backend_xdg_portal.cp";
export enum DbusBasicType {
    Byte = 121,
    Boolean = 98,
    Int16 = 110,
    Uint16 = 113,
    Int32 = 105,
    Uint32 = 117,
    Int64 = 120,
    Uint64 = 116,
    Double = 100,
    String = 115,
    ObjectPath = 111,
    Signature = 103,
    Variant = 118,
    Array = 97,
    StructStart = 40,
    DictEntryStart = 123
}

export fn dbusTypeAlignment(type_code: u8): usize;
export fn dbusAlignUp(offset: usize, alignment: usize): usize;
export class DbusWireWriter {
    buf: std.ArrayList(u8),
    fn init(): DbusWireWriter;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn len(): usize;
    fn padTo(_: auto, allocator: std.mem.Allocator, alignment: usize): !void;
    fn writeByte(_: auto, allocator: std.mem.Allocator, v: u8): !void;
    fn writeBool(_: auto, allocator: std.mem.Allocator, v: bool): !void;
    fn writeUint16(_: auto, allocator: std.mem.Allocator, v: u16): !void;
    fn writeInt32(_: auto, allocator: std.mem.Allocator, v: i32): !void;
    fn writeUint32(_: auto, allocator: std.mem.Allocator, v: u32): !void;
    fn writeUint64(_: auto, allocator: std.mem.Allocator, v: u64): !void;
    fn writeString(_: auto, allocator: std.mem.Allocator, s: &[]u8): !void;
    fn writeObjectPath(_: auto, allocator: std.mem.Allocator, path: &[]u8): !void;
    fn writeSignature(_: auto, allocator: std.mem.Allocator, sig: &[]u8): !void;
    fn writeVariantString(_: auto, allocator: std.mem.Allocator, value: &[]u8): !void;
    fn writeVariantBool(_: auto, allocator: std.mem.Allocator, value: bool): !void;
    fn writeVariantByteArray(_: auto, allocator: std.mem.Allocator, bytes: &[]u8): !void;
    fn writeDictEntryString(_: auto, allocator: std.mem.Allocator, key: &[]u8, value: &[]u8): !void;
    fn writeDictEntryBool(_: auto, allocator: std.mem.Allocator, key: &[]u8, value: bool): !void;
    fn writeDictEntryPathBytes(_: auto, allocator: std.mem.Allocator, key: &[]u8, path: &[]u8): !void;
    fn beginArray(_: auto, allocator: std.mem.Allocator, elem_align: usize): !usize;
    fn endArray(_: auto, len_offset: usize, elem_align: usize);
    fn toOwnedSlice(_: auto, allocator: std.mem.Allocator): ![]u8;
}

export class DbusWireReader {
    data: &[]u8,
    pos: usize,
    fn init(data: &[]u8): DbusWireReader;
    fn remaining(): usize;
    fn alignTo(_: auto, alignment: usize): !void;
    fn readByte(_: auto): !u8;
    fn readUint32(_: auto): !u32;
    fn readBool(_: auto): !bool;
    fn readString(_: auto): !&[]u8;
    fn readSignature(_: auto): !&[]u8;
}

export class DbusMessageHeader {
    endian: u8,
    msg_type: u8,
    flags: u8,
    version: u8,
    body_length: u32,
    serial: u32,
    fn methodCall(serial: u32, body_len: u32): DbusMessageHeader;
    fn signal(serial: u32, body_len: u32): DbusMessageHeader;
    fn writePrefix(writer: &mut DbusWireWriter, allocator: std.mem.Allocator): !void;
    fn readPrefix(reader: &mut DbusWireReader): !DbusMessageHeader;
}

export fn marshalPortalFileChooserBody(allocator: std.mem.Allocator, req: XdgPortalFileRequest): ![]u8;
export class PortalResponsePayload {
    code: PortalResponseCode,
    uris: std.ArrayList([]u8),
    fn init(code: PortalResponseCode): PortalResponsePayload;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn marshalResponseBody(allocator: std.mem.Allocator, code: u32, uris: &[]&[]u8): ![]u8;
    fn unmarshalResponseBody(allocator: std.mem.Allocator, body: &[]u8): !PortalResponsePayload;
}

export fn validateDbusSignature(sig: &[]u8): bool;
import { RfdError, FileFilter, DialogOperation, MessageLevel, MessageButtonsKind, MessageDialogResult } from "./common.cp";
import { FileDialogConfig } from "./file_dialog.cp";
import { MessageDialogConfig } from "./message_dialog.cp";
export enum GtkFileChooserAction {
    Open = 0,
    Save = 1,
    SelectFolder = 2,
    CreateFolder = 3
}

export enum GtkMessageType {
    Info = 0,
    Warning = 1,
    Question = 2,
    Error = 3,
    Other = 4
}

export class GtkFilterSpec {
    name: []u8,
    patterns: std.ArrayList([]u8),
    fn fromFileFilter(allocator: std.mem.Allocator, f: FileFilter): !GtkFilterSpec;
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export class GtkFileDialogSpec {
    is_gtk4: bool,
    action: GtkFileChooserAction,
    title: []u8,
    accept_label: &[]u8,
    cancel_label: &[]u8,
    select_multiple: bool,
    modal: bool,
    create_folders: bool,
    show_hidden: bool,
    initial_folder: ([]u8)?,
    initial_name: ([]u8)?,
    filters: std.ArrayList(GtkFilterSpec),
    fn build(allocator: std.mem.Allocator, op: DialogOperation, cfg: FileDialogConfig, is_gtk4: bool): !GtkFileDialogSpec;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn mapMessageType(level: MessageLevel): GtkMessageType;
    fn mapResponseToResult(allocator: std.mem.Allocator, response_id: i32, cfg: MessageDialogConfig): !MessageDialogResult;
}

export class ZenityCommand {
    args: std.ArrayList([]u8),
    fn buildFileDialog(allocator: std.mem.Allocator, op: DialogOperation, cfg: FileDialogConfig): !ZenityCommand;
    fn buildMessageDialog(allocator: std.mem.Allocator, cfg: MessageDialogConfig): !ZenityCommand;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn argCount(): usize;
    fn parseStdoutPaths(allocator: std.mem.Allocator, stdout: &[]u8): !std.ArrayList([]u8);
}

import { RfdError, FileFilter, MessageLevel } from "./common.cp";
import { MessageDialogConfig } from "./message_dialog.cp";
export class GCancellable {
    cancelled: bool,
    cancel_count: usize,
    fn init(): GCancellable;
    fn cancel(_: auto);
    fn isCancelled(): bool;
    fn reset(_: auto);
}

export enum GtkFutureState {
    Pending,
    ScheduledOnMain,
    RunningDialog,
    Completed,
    Cancelled
}

export class GtkFuture {
    state: GtkFutureState,
    cancellable: GCancellable,
    main_context_dispatches: usize,
    selected_paths: std.ArrayList([]u8),
    response_code: i32,
    fn init(): GtkFuture;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn scheduleOnMainContext(_: auto);
    fn beginDialog(_: auto): !void;
    fn finishWithPaths(_: auto, allocator: std.mem.Allocator, paths: &[]&[]u8, response: i32): !void;
    fn cancel(_: auto);
    fn isDone(): bool;
}

export class GFileHandle {
    path: []u8,
    uri: []u8,
    fn fromPath(allocator: std.mem.Allocator, path: &[]u8): !GFileHandle;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn basename(): &[]u8;
    fn parentPath(): (&[]u8)?;
}

export class Gtk4AlertDialogSpec {
    message: []u8,
    detail: []u8,
    modal: bool,
    buttons: std.ArrayList([]u8),
    default_button: i32,
    cancel_button: i32,
    fn fromMessageConfig(allocator: std.mem.Allocator, cfg: MessageDialogConfig): !Gtk4AlertDialogSpec;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn buttonCount(): usize;
}

import { RfdError, FileFilter, DialogOperation, MessageLevel, MessageButtonsKind, MessageDialogResult } from "./common.cp";
import { FileDialogConfig } from "./file_dialog.cp";
import { MessageDialogConfig } from "./message_dialog.cp";
export class ComDlgFilterSpec {
    name: []u8,
    spec: []u8,
    fn fromFileFilter(allocator: std.mem.Allocator, f: FileFilter): !ComDlgFilterSpec;
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export class Win32FileDialogSpec {
    is_save: bool,
    options_flags: u32,
    parent_hwnd: usize,
    title: ([]u8)?,
    file_name: ([]u8)?,
    default_folder: ([]u8)?,
    default_extension: ([]u8)?,
    filter_specs: std.ArrayList(ComDlgFilterSpec),
    fn build(allocator: std.mem.Allocator, op: DialogOperation, cfg: FileDialogConfig): !Win32FileDialogSpec;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn hasOption(flag: u32): bool;
}

export fn normalizeWin32Path(allocator: std.mem.Allocator, path: &[]u8): ![]u8;
export fn buildWin32MessageBoxFlags(cfg: MessageDialogConfig): u32;
export fn mapWin32MessageBoxResult(allocator: std.mem.Allocator, ret: i32, cfg: MessageDialogConfig): !MessageDialogResult;
import { RfdError, MessageLevel, MessageButtonsKind } from "./common.cp";
import { MessageDialogConfig } from "./message_dialog.cp";
export class ComGuid {
    data1: u32,
    data2: u16,
    data3: u16,
    data4: [8]u8,
    fn eql(other: ComGuid): bool;
    fn format(allocator: std.mem.Allocator): ![]u8;
}

export enum SigdnFormat {
    NormalDisplay = 0,
    ParentRelativeParsing = 2147581953,
    DesktopAbsoluteParsing = 2147647488,
    ParentRelativeEditing = 2147684353,
    DesktopAbsoluteEditing = 2147794944,
    FileSysPath = 2147844096,
    Url = 2147909632
}

export class Win32ShellItem {
    fs_path: []u8,
    display_name: []u8,
    ref_count: u32,
    fn fromParsingName(allocator: std.mem.Allocator, path: &[]u8): !Win32ShellItem;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn addRef(_: auto): u32;
    fn release(_: auto): u32;
    fn getDisplayName(fmt: SigdnFormat): &[]u8;
}

export class Win32ShellItemArray {
    items: std.ArrayList(Win32ShellItem),
    fn init(): Win32ShellItemArray;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn pushPath(_: auto, allocator: std.mem.Allocator, path: &[]u8): !void;
    fn getCount(): usize;
    fn getItemAt(_: auto, index: usize): (&Win32ShellItem)?;
}

export class TaskDialogButton {
    button_id: i32,
    label: []u8,
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export class Win32TaskDialogConfig {
    hwnd_parent: usize,
    flags: u32,
    common_buttons: u32,
    window_title: []u8,
    main_instruction: []u8,
    content: []u8,
    main_icon_id: i32,
    custom_buttons: std.ArrayList(TaskDialogButton),
    fn fromMessageConfig(allocator: std.mem.Allocator, cfg: MessageDialogConfig): !Win32TaskDialogConfig;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn totalButtonCount(): usize;
}

export class ComApartmentGuard {
    initialized: bool,
    changed_mode: bool,
    fn enterSta(already_mta: bool): ComApartmentGuard;
    fn leave(_: auto);
}

import { DialogOperation, MessageLevel, MessageButtonsKind, MessageDialogResult } from "./common.cp";
import { FileDialogConfig } from "./file_dialog.cp";
import { MessageDialogConfig } from "./message_dialog.cp";
export enum NSAlertStyle {
    Warning = 0,
    Informational = 1,
    Critical = 2
}

export fn extensionToUtType(ext: &[]u8): &[]u8;
export class MacOsPanelSpec {
    is_save_panel: bool,
    can_choose_files: bool,
    can_choose_directories: bool,
    allows_multiple_selection: bool,
    can_create_directories: bool,
    shows_hidden_files: bool,
    uses_format_accessory_popup: bool,
    title: ([]u8)?,
    directory_url: ([]u8)?,
    name_field_string: ([]u8)?,
    allowed_content_types: std.ArrayList([]u8),
    fn build(allocator: std.mem.Allocator, op: DialogOperation, cfg: FileDialogConfig): !MacOsPanelSpec;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn mapAlertStyle(level: MessageLevel): NSAlertStyle;
    fn mapAlertResponse(allocator: std.mem.Allocator, response: i64, cfg: MessageDialogConfig): !MessageDialogResult;
}

import { RfdError, FileFilter, MessageLevel, MessageButtonsKind } from "./common.cp";
import { FileDialogConfig } from "./file_dialog.cp";
import { MessageDialogConfig } from "./message_dialog.cp";
import { NSAlertStyle, extensionToUtType } from "./backend_macos.cp";
export class NsUrl {
    raw_path: []u8,
    is_file_url: bool,
    is_directory: bool,
    fn fileUrlWithPath(allocator: std.mem.Allocator, path: &[]u8, is_dir: bool): !NsUrl;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn lastPathComponent(): &[]u8;
    fn pathExtension(): (&[]u8)?;
    fn toAbsoluteUri(allocator: std.mem.Allocator): ![]u8;
    fn clone(allocator: std.mem.Allocator): !NsUrl;
}

export class SaveFormatMenuItem {
    title: []u8,
    primary_ext: []u8,
    ut_type: []u8,
    fn init(allocator: std.mem.Allocator, title: &[]u8, ext: &[]u8): !SaveFormatMenuItem;
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export class NsSaveFormatAccessory {
    label: []u8,
    items: std.ArrayList(SaveFormatMenuItem),
    selected_index: usize,
    current_file_name: []u8,
    fn fromConfig(allocator: std.mem.Allocator, cfg: FileDialogConfig): !NsSaveFormatAccessory;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn selectFormat(_: auto, allocator: std.mem.Allocator, index: usize): !void;
    fn selectedExtension(): (&[]u8)?;
}

export enum NsModalPresentation {
    StandaloneModal,
    WindowSheetModal
}

export class NsAlertBuilder {
    style: NSAlertStyle,
    message_text: []u8,
    informative_text: []u8,
    buttons: std.ArrayList([]u8),
    presentation: NsModalPresentation,
    parent_ns_view: usize,
    shows_suppression_button: bool,
    fn fromMessageConfig(allocator: std.mem.Allocator, cfg: MessageDialogConfig): !NsAlertBuilder;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn buttonCount(): usize;
    fn buttonLabelAt(idx: usize): (&[]u8)?;
}

export class SecurityScopedAccess {
    url: NsUrl,
    active: bool,
    start_count: usize,
    stop_count: usize,
    fn init(allocator: std.mem.Allocator, path: &[]u8): !SecurityScopedAccess;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn startAccessing(_: auto): bool;
    fn stopAccessing(_: auto);
}

import { RfdError, DialogOperation, FileHandle, MessageDialogResult } from "./common.cp";
import { FileDialogConfig, FileDialog, AsyncFileDialog } from "./file_dialog.cp";
import { MessageDialogConfig, MessageDialog } from "./message_dialog.cp";
import { XdgPortalFileRequest } from "./backend_xdg_portal.cp";
import { GtkFileDialogSpec, ZenityCommand } from "./backend_gtk_zenity.cp";
import { Win32FileDialogSpec } from "./backend_win_cid.cp";
import { MacOsPanelSpec } from "./backend_macos.cp";
export fn extensionToMimeType(ext: &[]u8): &[]u8;
export class WasmFileDialogSpec {
    accept_attr: []u8,
    multiple: bool,
    suggested_name: ([]u8)?,
    is_save: bool,
    is_directory: bool,
    fn build(allocator: std.mem.Allocator, op: DialogOperation, cfg: FileDialogConfig): !WasmFileDialogSpec;
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export enum RfdBackendKind {
    WinCid,
    MacOsAppKit,
    LinuxXdgPortal,
    LinuxGtk3,
    LinuxGtk4,
    LinuxZenity,
    WebWasm
}

export class RfdDispatcher {
    backend: RfdBackendKind,
    scripted_paths: std.ArrayList([]u8),
    scripted_button_index: u32,
    cancel_next: bool,
    invocations: usize,
    next_portal_token: u64,
    fn init(backend: RfdBackendKind): RfdDispatcher;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn setScriptedPaths(_: auto, allocator: std.mem.Allocator, paths: &[]&[]u8): !void;
    fn setScriptedButtonIndex(_: auto, idx: u32);
    fn setCancelNext(_: auto, cancel: bool);
    fn runFileDialog(_: auto, allocator: std.mem.Allocator, op: DialogOperation, dialog: FileDialog): !std.ArrayList(FileHandle);
    fn runMessageDialog(_: auto, allocator: std.mem.Allocator, dialog: MessageDialog): !MessageDialogResult;
}

import { RfdError, FileFilter, DialogOperation } from "./common.cp";
import { FileDialogConfig } from "./file_dialog.cp";
import { extensionToMimeType } from "./backend_wasm_dispatch.cp";
export class WebFileBlob {
    name: []u8,
    mime_type: []u8,
    data: []u8,
    last_modified_ms: u64,
    fn init(allocator: std.mem.Allocator, name: &[]u8, data: &[]u8, last_mod: u64): !WebFileBlob;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn size(): usize;
    fn sliceBytes(start: usize, end: usize): &[]u8;
    fn overwrite(_: auto, allocator: std.mem.Allocator, new_data: &[]u8): !void;
}

export fn serializeWebPickerOptionsJson(allocator: std.mem.Allocator, op: DialogOperation, cfg: FileDialogConfig): ![]u8;
export fn isWindowsReservedDeviceName(name: &[]u8): bool;
export fn sanitizeFileName(allocator: std.mem.Allocator, raw: &[]u8): ![]u8;
export fn ensureSaveExtension(allocator: std.mem.Allocator, filename: &[]u8, default_ext: &[]u8): ![]u8;
export class RfdSymbolDescriptor {
    module_path: &[]u8,
    item_kind: &[]u8,
    symbol_name: &[]u8,
    upstream_file_loc: u32,
    is_backend_ffi: bool,
}

export fn rfdSym_Backend_FilePickerDialogImpl(): RfdSymbolDescriptor;
export fn rfdSym_Backend_PickFile(): RfdSymbolDescriptor;
export fn rfdSym_Backend_PickFiles(): RfdSymbolDescriptor;
export fn rfdSym_Backend_FileSaveDialogImpl(): RfdSymbolDescriptor;
export fn rfdSym_Backend_SaveFile(): RfdSymbolDescriptor;
export fn rfdSym_Backend_FolderPickerDialogImpl(): RfdSymbolDescriptor;
export fn rfdSym_Backend_PickFolder(): RfdSymbolDescriptor;
export fn rfdSym_Backend_PickFolders(): RfdSymbolDescriptor;
export fn rfdSym_Backend_FileOrFolderPickerDialogImpl(): RfdSymbolDescriptor;
export fn rfdSym_Backend_PickFileOrFolder(): RfdSymbolDescriptor;
export fn rfdSym_Backend_PickFilesOrFolders(): RfdSymbolDescriptor;
export fn rfdSym_Backend_MessageDialogImpl(): RfdSymbolDescriptor;
export fn rfdSym_Backend_Show(): RfdSymbolDescriptor;
export fn rfdSym_Backend_DialogFutureType(): RfdSymbolDescriptor;
export fn rfdSym_Backend_AsyncFilePickerDialogImpl(): RfdSymbolDescriptor;
export fn rfdSym_Backend_PickFileAsync(): RfdSymbolDescriptor;
export fn rfdSym_Backend_PickFilesAsync(): RfdSymbolDescriptor;
export fn rfdSym_Backend_AsyncFolderPickerDialogImpl(): RfdSymbolDescriptor;
export fn rfdSym_Backend_PickFolderAsync(): RfdSymbolDescriptor;
export fn rfdSym_Backend_PickFoldersAsync(): RfdSymbolDescriptor;
export fn rfdSym_Backend_AsyncFileOrFolderPickerDialogImpl(): RfdSymbolDescriptor;
export fn rfdSym_Backend_PickFileOrFolderAsync(): RfdSymbolDescriptor;
export fn rfdSym_Backend_PickFilesOrFoldersAsync(): RfdSymbolDescriptor;
export fn rfdSym_Backend_AsyncFileSaveDialogImpl(): RfdSymbolDescriptor;
export fn rfdSym_Backend_SaveFileAsync(): RfdSymbolDescriptor;
export fn rfdSym_Backend_AsyncMessageDialogImpl(): RfdSymbolDescriptor;
export fn rfdSym_Backend_ShowAsync(): RfdSymbolDescriptor;
export fn rfdSym_FileDialog_Filter(): RfdSymbolDescriptor;
export fn rfdSym_FileDialog_FileDialog(): RfdSymbolDescriptor;
export fn rfdSym_FileDialog_New(): RfdSymbolDescriptor;
export fn rfdSym_FileDialog_AddFilter(): RfdSymbolDescriptor;
export fn rfdSym_FileDialog_SetDirectory(): RfdSymbolDescriptor;
export fn rfdSym_FileDialog_SetFileName(): RfdSymbolDescriptor;
export fn rfdSym_FileDialog_SetTitle(): RfdSymbolDescriptor;
export fn rfdSym_FileDialog_SetParent(): RfdSymbolDescriptor;
export fn rfdSym_FileDialog_SetCanCreateDirectories(): RfdSymbolDescriptor;
export fn rfdSym_FileDialog_SetShowHiddenFiles(): RfdSymbolDescriptor;
export fn rfdSym_FileDialog_SetFormatLabel(): RfdSymbolDescriptor;
export fn rfdSym_FileDialog_PickFile(): RfdSymbolDescriptor;
export fn rfdSym_FileDialog_PickFiles(): RfdSymbolDescriptor;
export fn rfdSym_FileDialog_PickFolder(): RfdSymbolDescriptor;
export fn rfdSym_FileDialog_PickFolders(): RfdSymbolDescriptor;
export fn rfdSym_FileDialog_PickFileOrFolder(): RfdSymbolDescriptor;
export fn rfdSym_FileDialog_PickFilesOrFolders(): RfdSymbolDescriptor;
export fn rfdSym_FileDialog_SaveFile(): RfdSymbolDescriptor;
export fn rfdSym_FileDialog_AsyncFileDialog(): RfdSymbolDescriptor;
export fn rfdSym_MessageDialog_MessageDialog(): RfdSymbolDescriptor;
export fn rfdSym_MessageDialog_New(): RfdSymbolDescriptor;
export fn rfdSym_MessageDialog_SetLevel(): RfdSymbolDescriptor;
export fn rfdSym_MessageDialog_SetTitle(): RfdSymbolDescriptor;
export fn rfdSym_MessageDialog_SetDescription(): RfdSymbolDescriptor;
export fn rfdSym_MessageDialog_SetButtons(): RfdSymbolDescriptor;
export fn rfdSym_MessageDialog_SetParent(): RfdSymbolDescriptor;
export fn rfdSym_MessageDialog_Show(): RfdSymbolDescriptor;
export fn rfdSym_MessageDialog_AsyncMessageDialog(): RfdSymbolDescriptor;
export fn rfdSym_MessageDialog_MessageLevel(): RfdSymbolDescriptor;
export fn rfdSym_MessageDialog_MessageButtons(): RfdSymbolDescriptor;
export fn rfdSym_MessageDialog_MessageDialogResult(): RfdSymbolDescriptor;
export fn rfdSym_MessageDialog_Fmt(): RfdSymbolDescriptor;
export fn rfdSym_Oneshot_Receiver(): RfdSymbolDescriptor;
export fn rfdSym_Oneshot_Sender(): RfdSymbolDescriptor;
export fn rfdSym_Oneshot_State(): RfdSymbolDescriptor;
export fn rfdSym_Oneshot_Inner(): RfdSymbolDescriptor;
export fn rfdSym_Oneshot_Channel(): RfdSymbolDescriptor;
export fn rfdSym_Oneshot_Channel_2(): RfdSymbolDescriptor;
export fn rfdSym_Oneshot_New(): RfdSymbolDescriptor;
export fn rfdSym_Oneshot_Send(): RfdSymbolDescriptor;
export fn rfdSym_Oneshot_DropTx(): RfdSymbolDescriptor;
export fn rfdSym_Oneshot_Recv(): RfdSymbolDescriptor;
export fn rfdSym_Oneshot_Drop(): RfdSymbolDescriptor;
export fn rfdSym_Oneshot_Canceled(): RfdSymbolDescriptor;
export fn rfdSym_Oneshot_Fmt(): RfdSymbolDescriptor;
export fn rfdSym_Oneshot_Output(): RfdSymbolDescriptor;
export fn rfdSym_Oneshot_Poll(): RfdSymbolDescriptor;
export fn rfdSym_BackendGtk3_AsGtkDialog(): RfdSymbolDescriptor;
export fn rfdSym_BackendGtk3_GtkDialogPtr(): RfdSymbolDescriptor;
export fn rfdSym_BackendGtk3_Show(): RfdSymbolDescriptor;
export fn rfdSym_BackendGtk4_EnsureGtkThread(): RfdSymbolDescriptor;
export fn rfdSym_BackendGtk4_INIT(): RfdSymbolDescriptor;
export fn rfdSym_BackendGtk4_RunOnMain(): RfdSymbolDescriptor;
export fn rfdSym_BackendGtk4_Spawn(): RfdSymbolDescriptor;
export fn rfdSym_BackendGtk4_BlockOn(): RfdSymbolDescriptor;
export fn rfdSym_BackendGtk4_PathToFile(): RfdSymbolDescriptor;
export fn rfdSym_BackendGtk4_FirstPath(): RfdSymbolDescriptor;
export fn rfdSym_BackendGtk4_AllPaths(): RfdSymbolDescriptor;
export fn rfdSym_BackendGtk4_AddFilters(): RfdSymbolDescriptor;
export fn rfdSym_BackendGtk4_SetDirectory(): RfdSymbolDescriptor;
export fn rfdSym_BackendGtk4_SetFileName(): RfdSymbolDescriptor;
export fn rfdSym_BackendGtk4_SetSaveName(): RfdSymbolDescriptor;
export fn rfdSym_BackendGtk4_ConfigureDialog(): RfdSymbolDescriptor;
export fn rfdSym_BackendGtk4_BuildFileDialog(): RfdSymbolDescriptor;
export fn rfdSym_BackendGtk4_BuildPickFile(): RfdSymbolDescriptor;
export fn rfdSym_BackendGtk4_BuildPickFiles(): RfdSymbolDescriptor;
export fn rfdSym_BackendGtk4_BuildPickFolder(): RfdSymbolDescriptor;
export fn rfdSym_BackendGtk4_BuildPickFolders(): RfdSymbolDescriptor;
export fn rfdSym_BackendGtk4_BuildSaveFile(): RfdSymbolDescriptor;
export fn rfdSym_BackendGtk4_PickFile(): RfdSymbolDescriptor;
export fn rfdSym_BackendGtk4_PickFiles(): RfdSymbolDescriptor;
export fn rfdSym_BackendGtk4_PickFolder(): RfdSymbolDescriptor;
export fn rfdSym_BackendGtk4_PickFolders(): RfdSymbolDescriptor;
export fn rfdSym_BackendGtk4_SaveFile(): RfdSymbolDescriptor;
export fn rfdSym_BackendGtk4_MessageResult(): RfdSymbolDescriptor;
export fn rfdSym_BackendGtk4_RunMessageDialog(): RfdSymbolDescriptor;
export fn rfdSym_BackendGtk4_PickFileAsync(): RfdSymbolDescriptor;
export fn rfdSym_BackendGtk4_PickFilesAsync(): RfdSymbolDescriptor;
export fn rfdSym_BackendGtk4_PickFolderAsync(): RfdSymbolDescriptor;
export fn rfdSym_BackendGtk4_PickFoldersAsync(): RfdSymbolDescriptor;
export fn rfdSym_BackendGtk4_SaveFileAsync(): RfdSymbolDescriptor;
export fn rfdSym_BackendGtk4_Show(): RfdSymbolDescriptor;
export fn rfdSym_BackendGtk4_ShowAsync(): RfdSymbolDescriptor;
export fn rfdSym_BackendWasm_FileKind(): RfdSymbolDescriptor;
export fn rfdSym_BackendWasm_HtmlIoElement(): RfdSymbolDescriptor;
export fn rfdSym_BackendWasm_WasmDialog(): RfdSymbolDescriptor;
export fn rfdSym_BackendWasm_New(): RfdSymbolDescriptor;
export fn rfdSym_BackendWasm_Show(): RfdSymbolDescriptor;
export fn rfdSym_BackendWasm_GetResults(): RfdSymbolDescriptor;
export fn rfdSym_BackendWasm_GetResult(): RfdSymbolDescriptor;
export fn rfdSym_BackendWasm_PickFiles(): RfdSymbolDescriptor;
export fn rfdSym_BackendWasm_PickFile(): RfdSymbolDescriptor;
export fn rfdSym_BackendWasm_IoElement(): RfdSymbolDescriptor;
export fn rfdSym_BackendWasm_Drop(): RfdSymbolDescriptor;
export fn rfdSym_BackendWasm_PickFileAsync(): RfdSymbolDescriptor;
export fn rfdSym_BackendWasm_PickFilesAsync(): RfdSymbolDescriptor;
export fn rfdSym_BackendWasm_Alert(): RfdSymbolDescriptor;
export fn rfdSym_BackendWasm_Confirm(): RfdSymbolDescriptor;
export fn rfdSym_BackendWasm_ShowAsync(): RfdSymbolDescriptor;
export fn rfdSym_BackendWasm_Write(): RfdSymbolDescriptor;
export fn rfdSym_BackendXdgDesktopPortal_AsyncThread(): RfdSymbolDescriptor;
export fn rfdSym_BackendXdgDesktopPortal_ToWindowIdentifier(): RfdSymbolDescriptor;
export fn rfdSym_BackendXdgDesktopPortal_From(): RfdSymbolDescriptor;
export fn rfdSym_BackendXdgDesktopPortal_StrToCstring(): RfdSymbolDescriptor;
export fn rfdSym_BackendXdgDesktopPortal_PathToCstring(): RfdSymbolDescriptor;
export fn rfdSym_BackendXdgDesktopPortal_PickFile(): RfdSymbolDescriptor;
export fn rfdSym_BackendXdgDesktopPortal_PickFiles(): RfdSymbolDescriptor;
export fn rfdSym_BackendXdgDesktopPortal_PickFileAsync(): RfdSymbolDescriptor;
export fn rfdSym_BackendXdgDesktopPortal_PickFilesAsync(): RfdSymbolDescriptor;
export fn rfdSym_BackendXdgDesktopPortal_PickFolder(): RfdSymbolDescriptor;
export fn rfdSym_BackendXdgDesktopPortal_PickFolders(): RfdSymbolDescriptor;
export fn rfdSym_BackendXdgDesktopPortal_PickFolderAsync(): RfdSymbolDescriptor;
export fn rfdSym_BackendXdgDesktopPortal_PickFoldersAsync(): RfdSymbolDescriptor;
export fn rfdSym_BackendXdgDesktopPortal_SaveFile(): RfdSymbolDescriptor;
export fn rfdSym_BackendXdgDesktopPortal_SaveFileAsync(): RfdSymbolDescriptor;
export fn rfdSym_BackendXdgDesktopPortal_Show(): RfdSymbolDescriptor;
export fn rfdSym_BackendXdgDesktopPortal_ShowAsync(): RfdSymbolDescriptor;
export fn rfdSym_BackendGtk3FileDialog_PickFile(): RfdSymbolDescriptor;
import { RfdSymbolDescriptor } from "./backend_ffi_catalog_1.cp";
export fn rfdSym_BackendGtk3FileDialog_PickFiles(): RfdSymbolDescriptor;
export fn rfdSym_BackendGtk3FileDialog_PickFileAsync(): RfdSymbolDescriptor;
export fn rfdSym_BackendGtk3FileDialog_PickFilesAsync(): RfdSymbolDescriptor;
export fn rfdSym_BackendGtk3FileDialog_PickFolder(): RfdSymbolDescriptor;
export fn rfdSym_BackendGtk3FileDialog_PickFolders(): RfdSymbolDescriptor;
export fn rfdSym_BackendGtk3FileDialog_PickFolderAsync(): RfdSymbolDescriptor;
export fn rfdSym_BackendGtk3FileDialog_PickFoldersAsync(): RfdSymbolDescriptor;
export fn rfdSym_BackendGtk3FileDialog_SaveFile(): RfdSymbolDescriptor;
export fn rfdSym_BackendGtk3FileDialog_SaveFileAsync(): RfdSymbolDescriptor;
export fn rfdSym_BackendGtk3GtkFuture_FutureState(): RfdSymbolDescriptor;
export fn rfdSym_BackendGtk3GtkFuture_GtkDialogFuture(): RfdSymbolDescriptor;
export fn rfdSym_BackendGtk3GtkFuture_New(): RfdSymbolDescriptor;
export fn rfdSym_BackendGtk3GtkFuture_Output(): RfdSymbolDescriptor;
export fn rfdSym_BackendGtk3GtkFuture_Poll(): RfdSymbolDescriptor;
export fn rfdSym_BackendGtk3GtkFuture_ConnectRaw(): RfdSymbolDescriptor;
export fn rfdSym_BackendGtk3GtkFuture_ConnectResponse(): RfdSymbolDescriptor;
export fn rfdSym_BackendGtk3MessageDialog_GtkMessageDialog(): RfdSymbolDescriptor;
export fn rfdSym_BackendGtk3MessageDialog_New(): RfdSymbolDescriptor;
export fn rfdSym_BackendGtk3MessageDialog_Run(): RfdSymbolDescriptor;
export fn rfdSym_BackendGtk3MessageDialog_IsLabel(): RfdSymbolDescriptor;
export fn rfdSym_BackendGtk3MessageDialog_SetChildLabelsSelectable(): RfdSymbolDescriptor;
export fn rfdSym_BackendGtk3MessageDialog_Drop(): RfdSymbolDescriptor;
export fn rfdSym_BackendGtk3MessageDialog_GtkDialogPtr(): RfdSymbolDescriptor;
export fn rfdSym_BackendGtk3MessageDialog_Show(): RfdSymbolDescriptor;
export fn rfdSym_BackendGtk3MessageDialog_ShowAsync(): RfdSymbolDescriptor;
export fn rfdSym_BackendGtk3Utils_GTKTHREAD(): RfdSymbolDescriptor;
export fn rfdSym_BackendGtk3Utils_GtkGlobalThread(): RfdSymbolDescriptor;
export fn rfdSym_BackendGtk3Utils_Instance(): RfdSymbolDescriptor;
export fn rfdSym_BackendGtk3Utils_New(): RfdSymbolDescriptor;
export fn rfdSym_BackendGtk3Utils_RunBlocking(): RfdSymbolDescriptor;
export fn rfdSym_BackendGtk3Utils_Run(): RfdSymbolDescriptor;
export fn rfdSym_BackendGtk3Utils_Drop(): RfdSymbolDescriptor;
export fn rfdSym_BackendGtk3Utils_ConnectIdle(): RfdSymbolDescriptor;
export fn rfdSym_BackendGtk3Utils_FindGtkWindow(): RfdSymbolDescriptor;
export fn rfdSym_BackendGtk3Utils_GdkX11WindowGetXidFn(): RfdSymbolDescriptor;
export fn rfdSym_BackendGtk3Utils_GdkWaylandWindowGetWlSurfaceFn(): RfdSymbolDescriptor;
export fn rfdSym_BackendGtk3FileDialogDialogFfi_GtkFileChooserAction(): RfdSymbolDescriptor;
export fn rfdSym_BackendGtk3FileDialogDialogFfi_GtkFileDialog(): RfdSymbolDescriptor;
export fn rfdSym_BackendGtk3FileDialogDialogFfi_New(): RfdSymbolDescriptor;
export fn rfdSym_BackendGtk3FileDialogDialogFfi_AddFilters(): RfdSymbolDescriptor;
export fn rfdSym_BackendGtk3FileDialogDialogFfi_SetFileName(): RfdSymbolDescriptor;
export fn rfdSym_BackendGtk3FileDialogDialogFfi_SetCurrentName(): RfdSymbolDescriptor;
export fn rfdSym_BackendGtk3FileDialogDialogFfi_SetPath(): RfdSymbolDescriptor;
export fn rfdSym_BackendGtk3FileDialogDialogFfi_SetShowHidden(): RfdSymbolDescriptor;
export fn rfdSym_BackendGtk3FileDialogDialogFfi_GetResult(): RfdSymbolDescriptor;
export fn rfdSym_BackendGtk3FileDialogDialogFfi_GetResults(): RfdSymbolDescriptor;
export fn rfdSym_BackendGtk3FileDialogDialogFfi_Run(): RfdSymbolDescriptor;
export fn rfdSym_BackendGtk3FileDialogDialogFfi_FilenameToPath(): RfdSymbolDescriptor;
export fn rfdSym_BackendGtk3FileDialogDialogFfi_ParentGtkWindow(): RfdSymbolDescriptor;
export fn rfdSym_BackendGtk3FileDialogDialogFfi_BuildPickFile(): RfdSymbolDescriptor;
export fn rfdSym_BackendGtk3FileDialogDialogFfi_BuildSaveFile(): RfdSymbolDescriptor;
export fn rfdSym_BackendGtk3FileDialogDialogFfi_BuildPickFolder(): RfdSymbolDescriptor;
export fn rfdSym_BackendGtk3FileDialogDialogFfi_BuildPickFolders(): RfdSymbolDescriptor;
export fn rfdSym_BackendGtk3FileDialogDialogFfi_BuildPickFiles(): RfdSymbolDescriptor;
export fn rfdSym_BackendGtk3FileDialogDialogFfi_GtkDialogPtr(): RfdSymbolDescriptor;
export fn rfdSym_BackendGtk3FileDialogDialogFfi_Show(): RfdSymbolDescriptor;
export fn rfdSym_BackendGtk3FileDialogDialogFfi_Drop(): RfdSymbolDescriptor;
export fn rfdSym_BackendLinuxZenity_ZenityError(): RfdSymbolDescriptor;
export fn rfdSym_BackendLinuxZenity_Fmt(): RfdSymbolDescriptor;
export fn rfdSym_BackendLinuxZenity_From(): RfdSymbolDescriptor;
export fn rfdSym_BackendLinuxZenity_ZenityResult(): RfdSymbolDescriptor;
export fn rfdSym_BackendLinuxZenity_Command(): RfdSymbolDescriptor;
export fn rfdSym_BackendLinuxZenity_FileDialogCommand(): RfdSymbolDescriptor;
export fn rfdSym_BackendLinuxZenity_Run(): RfdSymbolDescriptor;
export fn rfdSym_BackendLinuxZenity_StripNewline(): RfdSymbolDescriptor;
export fn rfdSym_BackendLinuxZenity_PickFile(): RfdSymbolDescriptor;
export fn rfdSym_BackendLinuxZenity_PickFiles(): RfdSymbolDescriptor;
export fn rfdSym_BackendLinuxZenity_PickFolder(): RfdSymbolDescriptor;
export fn rfdSym_BackendLinuxZenity_PickFolders(): RfdSymbolDescriptor;
export fn rfdSym_BackendLinuxZenity_SaveFile(): RfdSymbolDescriptor;
export fn rfdSym_BackendLinuxZenity_Message(): RfdSymbolDescriptor;
export fn rfdSym_BackendLinuxZenity_Question(): RfdSymbolDescriptor;
export fn rfdSym_BackendMacosFileDialog_PickFile(): RfdSymbolDescriptor;
export fn rfdSym_BackendMacosFileDialog_PickFiles(): RfdSymbolDescriptor;
export fn rfdSym_BackendMacosFileDialog_PickFileAsync(): RfdSymbolDescriptor;
export fn rfdSym_BackendMacosFileDialog_PickFilesAsync(): RfdSymbolDescriptor;
export fn rfdSym_BackendMacosFileDialog_PickFolder(): RfdSymbolDescriptor;
export fn rfdSym_BackendMacosFileDialog_PickFolders(): RfdSymbolDescriptor;
export fn rfdSym_BackendMacosFileDialog_PickFileOrFolder(): RfdSymbolDescriptor;
export fn rfdSym_BackendMacosFileDialog_PickFilesOrFolders(): RfdSymbolDescriptor;
export fn rfdSym_BackendMacosFileDialog_PickFolderAsync(): RfdSymbolDescriptor;
export fn rfdSym_BackendMacosFileDialog_PickFoldersAsync(): RfdSymbolDescriptor;
export fn rfdSym_BackendMacosFileDialog_PickFileOrFolderAsync(): RfdSymbolDescriptor;
export fn rfdSym_BackendMacosFileDialog_PickFilesOrFoldersAsync(): RfdSymbolDescriptor;
export fn rfdSym_BackendMacosFileDialog_SaveFile(): RfdSymbolDescriptor;
export fn rfdSym_BackendMacosFileDialog_SaveFileAsync(): RfdSymbolDescriptor;
export fn rfdSym_BackendMacosMessageDialog_Alert(): RfdSymbolDescriptor;
export fn rfdSym_BackendMacosMessageDialog_New(): RfdSymbolDescriptor;
export fn rfdSym_BackendMacosMessageDialog_Run(): RfdSymbolDescriptor;
export fn rfdSym_BackendMacosMessageDialog_DialogResult(): RfdSymbolDescriptor;
export fn rfdSym_BackendMacosMessageDialog_InnerModal(): RfdSymbolDescriptor;
export fn rfdSym_BackendMacosMessageDialog_BeginModal(): RfdSymbolDescriptor;
export fn rfdSym_BackendMacosMessageDialog_RunModal(): RfdSymbolDescriptor;
export fn rfdSym_BackendMacosMessageDialog_Show(): RfdSymbolDescriptor;
export fn rfdSym_BackendMacosMessageDialog_ShowAsync(): RfdSymbolDescriptor;
export fn rfdSym_BackendMacosalFuture_AsModal(): RfdSymbolDescriptor;
export fn rfdSym_BackendMacosalFuture_InnerModal(): RfdSymbolDescriptor;
export fn rfdSym_BackendMacosalFuture_InnerModal_2(): RfdSymbolDescriptor;
export fn rfdSym_BackendMacosalFuture_BeginModal(): RfdSymbolDescriptor;
export fn rfdSym_BackendMacosalFuture_RunModal(): RfdSymbolDescriptor;
export fn rfdSym_BackendMacosalFuture_FutureState(): RfdSymbolDescriptor;
export fn rfdSym_BackendMacosalFuture_ModalFuture(): RfdSymbolDescriptor;
export fn rfdSym_BackendMacosalFuture_New(): RfdSymbolDescriptor;
export fn rfdSym_BackendMacosalFuture_WindowWrapper(): RfdSymbolDescriptor;
export fn rfdSym_BackendMacosalFuture_Output(): RfdSymbolDescriptor;
export fn rfdSym_BackendMacosalFuture_Poll(): RfdSymbolDescriptor;
export fn rfdSym_BackendMacosUtils_ActivateCocoaMultithreading(): RfdSymbolDescriptor;
export fn rfdSym_BackendMacosUtils_RunOnMain(): RfdSymbolDescriptor;
export fn rfdSym_BackendMacosUtils_WindowFromRawWindowHandle(): RfdSymbolDescriptor;
export fn rfdSym_BackendMacosFileDialogPanelFfi_CGShieldingWindowLevel(): RfdSymbolDescriptor;
export fn rfdSym_BackendMacosFileDialogPanelFfi_Panel(): RfdSymbolDescriptor;
export fn rfdSym_BackendMacosFileDialogPanelFfi_InnerModal(): RfdSymbolDescriptor;
export fn rfdSym_BackendMacosFileDialogPanelFfi_BeginModal(): RfdSymbolDescriptor;
export fn rfdSym_BackendMacosFileDialogPanelFfi_RunModal(): RfdSymbolDescriptor;
export fn rfdSym_BackendMacosFileDialogPanelFfi_AsOpenPanel(): RfdSymbolDescriptor;
export fn rfdSym_BackendMacosFileDialogPanelFfi_New(): RfdSymbolDescriptor;
export fn rfdSym_BackendMacosFileDialogPanelFfi_GetResult(): RfdSymbolDescriptor;
export fn rfdSym_BackendMacosFileDialogPanelFfi_GetResults(): RfdSymbolDescriptor;
export fn rfdSym_BackendMacosFileDialogPanelFfi_UtypeForExtension(): RfdSymbolDescriptor;
export fn rfdSym_BackendMacosFileDialogPanelFfi_UtypesForFilter(): RfdSymbolDescriptor;
export fn rfdSym_BackendMacosFileDialogPanelFfi_PanelExt(): RfdSymbolDescriptor;
export fn rfdSym_BackendMacosFileDialogPanelFfi_Panel_2(): RfdSymbolDescriptor;
export fn rfdSym_BackendMacosFileDialogPanelFfi_SetCanCreateDirectories(): RfdSymbolDescriptor;
export fn rfdSym_BackendMacosFileDialogPanelFfi_SetShowsHiddenFiles(): RfdSymbolDescriptor;
export fn rfdSym_BackendMacosFileDialogPanelFfi_AddFilters(): RfdSymbolDescriptor;
export fn rfdSym_BackendMacosFileDialogPanelFfi_SetPath(): RfdSymbolDescriptor;
export fn rfdSym_BackendMacosFileDialogPanelFfi_SetFileName(): RfdSymbolDescriptor;
export fn rfdSym_BackendMacosFileDialogPanelFfi_SetTitle(): RfdSymbolDescriptor;
export fn rfdSym_BackendMacosFileDialogPanelFfi_FormatOption(): RfdSymbolDescriptor;
export fn rfdSym_BackendMacosFileDialogPanelFfi_SavePanelHandlerIvars(): RfdSymbolDescriptor;
export fn rfdSym_BackendMacosFileDialogPanelFfi_SavePanelHandler(): RfdSymbolDescriptor;
export fn rfdSym_BackendMacosFileDialogPanelFfi_FormatChanged(): RfdSymbolDescriptor;
export fn rfdSym_BackendMacosFileDialogPanelFfi_BuildFormatAccessoryView(): RfdSymbolDescriptor;
export fn rfdSym_BackendMacosFileDialogPanelFfi_BuildPickFile(): RfdSymbolDescriptor;
export fn rfdSym_BackendMacosFileDialogPanelFfi_BuildSaveFile(): RfdSymbolDescriptor;
export fn rfdSym_BackendMacosFileDialogPanelFfi_BuildPickFolder(): RfdSymbolDescriptor;
export fn rfdSym_BackendMacosFileDialogPanelFfi_BuildPickFolders(): RfdSymbolDescriptor;
export fn rfdSym_BackendMacosFileDialogPanelFfi_BuildPickFiles(): RfdSymbolDescriptor;
export fn rfdSym_BackendMacosFileDialogPanelFfi_BuildPickFileOrFolder(): RfdSymbolDescriptor;
export fn rfdSym_BackendMacosFileDialogPanelFfi_BuildPickFilesOrFolders(): RfdSymbolDescriptor;
export fn rfdSym_BackendMacosUtilsFocusManager_FocusManager(): RfdSymbolDescriptor;
export fn rfdSym_BackendMacosUtilsFocusManager_New(): RfdSymbolDescriptor;
export fn rfdSym_BackendMacosUtilsFocusManager_Drop(): RfdSymbolDescriptor;
export fn rfdSym_BackendMacosUtilsPolicyManager_PolicyManager(): RfdSymbolDescriptor;
export fn rfdSym_BackendMacosUtilsPolicyManager_New(): RfdSymbolDescriptor;
