// Type definitions for CP

export fn describeTrayError(err: TrayIconError): &[]u8;
export class Counter {
    value: std.atomic.Value(u32),
    fn init(start: u32): Counter;
    fn next(_: auto): u32;
    fn current(): u32;
    fn reset(_: auto, v: u32);
}

export class TrayIconId {
    value: []u8,
    fn init(allocator: std.mem.Allocator, id: &[]u8): !TrayIconId;
    fn fromCounter(allocator: std.mem.Allocator, counter: &mut Counter): !TrayIconId;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn clone(allocator: std.mem.Allocator): !TrayIconId;
    fn asStr(): &[]u8;
    fn eql(other: TrayIconId): bool;
    fn eqlStr(other: &[]u8): bool;
    fn hash(): u64;
}

import { TrayIconError } from "./error.cp";
export class Pixel {
    r: u8,
    g: u8,
    b: u8,
    a: u8,
    fn rgba(r: u8, g: u8, b: u8, a: u8): Pixel;
    fn toBgra(): [4]u8;
    fn toArgb(): [4]u8;
    fn premultiply(): Pixel;
    fn luma(): u8;
}

export enum NativeIconKind {
    Add,
    Advanced,
    Bluetooth,
    Bookmarks,
    Caution,
    ColorPanel,
    ColumnView,
    Computer,
    EnterFullScreen,
    Everyone,
    ExitFullScreen,
    FlowView,
    Folder,
    FolderBurnable,
    FolderSmart,
    FollowLinkFreestanding,
    FontPanel,
    GoLeft,
    GoRight,
    Home,
    IChatTheater,
    IconView,
    Info,
    InvalidDataFreestanding,
    LeftFacingTriangle,
    ListView,
    LockLocked,
    LockUnlocked,
    MenuMixedState,
    MenuOnState,
    MobileMe,
    MultipleDocuments,
    Network,
    Path,
    PreferencesGeneral,
    QuickLook,
    RefreshFreestanding,
    Refresh,
    Remove,
    RevealFreestanding,
    RightFacingTriangle,
    Share,
    Slideshow,
    SmartBadge,
    StatusAvailable,
    StatusNone,
    StatusPartiallyAvailable,
    StatusUnavailable,
    StopProgressFreestanding,
    StopProgress,
    TrashEmpty,
    TrashFull,
    User,
    UserAccounts,
    UserGroup,
    UserGuest
}

export fn nativeIconName(kind: NativeIconKind): &[]u8;
export class RgbaIcon {
    rgba: []u8,
    width: u32,
    height: u32,
    fn fromRgba(allocator: std.mem.Allocator, rgba: &[]u8, width: u32, height: u32): !RgbaIcon;
    fn solid(allocator: std.mem.Allocator, width: u32, height: u32, px: Pixel): !RgbaIcon;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn clone(allocator: std.mem.Allocator): !RgbaIcon;
    fn pixelCount(): usize;
    fn pixelAt(x: u32, y: u32): Pixel?;
    fn toBgra(allocator: std.mem.Allocator, flip_vertical: bool): ![]u8;
    fn toArgb32BigEndian(allocator: std.mem.Allocator): ![]u8;
    fn buildWin32AndMask(allocator: std.mem.Allocator): ![]u8;
    fn resizeNearest(allocator: std.mem.Allocator, new_w: u32, new_h: u32): !RgbaIcon;
    fn contentHash(): u64;
    fn encodeIco(allocator: std.mem.Allocator): ![]u8;
}

export enum IconStorageKind {
    Rgba,
    FilePath,
    ResourceId,
    ResourceName,
    Native
}

export class Icon {
    kind: IconStorageKind,
    rgba_icon: RgbaIcon?,
    path_or_name: ([]u8)?,
    resource_id: u16,
    native_kind: NativeIconKind,
    desired_size: u32,
    fn fromRgba(allocator: std.mem.Allocator, rgba: &[]u8, width: u32, height: u32): !Icon;
    fn fromPath(allocator: std.mem.Allocator, path: &[]u8, size: u32): !Icon;
    fn fromResource(resource_id: u16, size: u32): Icon;
    fn fromResourceName(allocator: std.mem.Allocator, name: &[]u8, size: u32): !Icon;
    fn fromNative(native: NativeIconKind): Icon;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn clone(allocator: std.mem.Allocator): !Icon;
}

import { TrayIconError, TrayIconId } from "./error.cp";
export class PhysicalPosition {
    x: f64,
    y: f64,
    fn init(x: f64, y: f64): PhysicalPosition;
    fn distanceTo(other: PhysicalPosition): f64;
    fn toLogical(scale_factor: f64): PhysicalPosition;
}

export class PhysicalSize {
    width: u32,
    height: u32,
    fn init(width: u32, height: u32): PhysicalSize;
    fn area(): u64;
    fn isEmpty(): bool;
}

export class Rect {
    size: PhysicalSize,
    position: PhysicalPosition,
    fn init(x: f64, y: f64, width: u32, height: u32): Rect;
    fn contains(pt: PhysicalPosition): bool;
    fn center(): PhysicalPosition;
    fn intersects(other: Rect): bool;
}

export enum MouseButton {
    Left,
    Right,
    Middle
}

export enum MouseButtonState {
    Up,
    Down
}

export enum TrayIconEventKind {
    Click,
    DoubleClick,
    Enter,
    Move,
    Leave
}

export class TrayIconEvent {
    kind: TrayIconEventKind,
    id: TrayIconId,
    position: PhysicalPosition,
    rect: Rect,
    button: MouseButton,
    button_state: MouseButtonState,
    fn click(allocator: std.mem.Allocator, id: &[]u8, position: PhysicalPosition, rect: Rect, button: MouseButton, button_state: MouseButtonState): !TrayIconEvent;
    fn doubleClick(allocator: std.mem.Allocator, id: &[]u8, position: PhysicalPosition, rect: Rect, button: MouseButton): !TrayIconEvent;
    fn enter(allocator: std.mem.Allocator, id: &[]u8, position: PhysicalPosition, rect: Rect): !TrayIconEvent;
    fn move(allocator: std.mem.Allocator, id: &[]u8, position: PhysicalPosition, rect: Rect): !TrayIconEvent;
    fn leave(allocator: std.mem.Allocator, id: &[]u8, position: PhysicalPosition, rect: Rect): !TrayIconEvent;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn idStr(): &[]u8;
}

export class TrayIconEventChannel {
    queue: std.ArrayList(TrayIconEvent),
    handler: TrayEventHandlerFn?,
    handler_user_data: usize,
    total_emitted: usize,
    fn init(): TrayIconEventChannel;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn setEventHandler(_: auto, handler: TrayEventHandlerFn?, user_data: usize);
    fn send(_: auto, allocator: std.mem.Allocator, event: TrayIconEvent): !void;
    fn tryRecv(_: auto): TrayIconEvent?;
    fn pendingCount(): usize;
    fn clear(_: auto, allocator: std.mem.Allocator);
}

import { TrayIconError, TrayIconId } from "./error.cp";
import { Icon } from "./icon.cp";
import { PhysicalPosition, PhysicalSize, Rect, MouseButton, MouseButtonState, TrayIconEvent, TrayIconEventChannel } from "./events.cp";
export class Win32NotifyIconData {
    hwnd: usize,
    uid: u32,
    flags: u32,
    callback_message: u32,
    hicon: usize,
    tip: [128]u16,
    tip_len: usize,
    state: u32,
    state_mask: u32,
    version: u32,
    fn init(hwnd: usize, uid: u32): Win32NotifyIconData;
    fn setTooltipUtf8(_: auto, tooltip: &[]u8);
    fn setHidden(_: auto, hidden: bool);
    fn isHidden(): bool;
}

export class Win32TrayBackend {
    id: TrayIconId,
    data: Win32NotifyIconData,
    icon: Icon?,
    tooltip: ([]u8)?,
    rect: Rect,
    menu_on_left_click: bool,
    is_cursor_inside: bool,
    is_visible: bool,
    shell_add_count: usize,
    shell_modify_count: usize,
    shell_delete_count: usize,
    popup_menu_open_count: usize,
    taskbar_recreate_count: usize,
    fn create(allocator: std.mem.Allocator, id: &[]u8, uid: u32, hwnd: usize, menu_on_left_click: bool): !Win32TrayBackend;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn setIcon(_: auto, allocator: std.mem.Allocator, icon: Icon?): !void;
    fn setTooltip(_: auto, allocator: std.mem.Allocator, tooltip: (&[]u8)?): !void;
    fn setVisible(_: auto, visible: bool);
    fn setShowMenuOnLeftClick(_: auto, enable: bool);
    fn getRect(): Rect;
    fn setRect(_: auto, rect: Rect);
    fn onTaskbarCreated(_: auto);
    fn handleWindowMessage(_: auto, allocator: std.mem.Allocator, msg: u32, cursor_pos: PhysicalPosition, channel: &mut TrayIconEventChannel): !void;
}

import { TrayIconError } from "./error.cp";
import { RgbaIcon } from "./icon.cp";
import { Rect, PhysicalPosition, PhysicalSize } from "./events.cp";
export class BitmapV5Header {
    size: u32,
    width: i32,
    height: i32,
    planes: u16,
    bit_count: u16,
    compression: u32,
    size_image: u32,
    red_mask: u32,
    green_mask: u32,
    blue_mask: u32,
    alpha_mask: u32,
    cs_type: u32,
    intent: u32,
    fn forRgba32(width: u32, height: u32, top_down: bool): BitmapV5Header;
    fn absHeight(): u32;
    fn strideBytes(): usize;
    fn serialize(allocator: std.mem.Allocator): ![]u8;
}

export class IcoDirEntry {
    width: u32,
    height: u32,
    color_count: u8,
    planes: u16,
    bit_count: u16,
    bytes_in_res: u32,
    image_offset: u32,
    fn area(): u64;
    fn scoreForTarget(target_px: u32): i64;
}

export fn parseIcoDirectory(allocator: std.mem.Allocator, data: &[]u8): ![]IcoDirEntry;
export fn selectBestIcoEntry(entries: &[]IcoDirEntry, target_px: u32): IcoDirEntry?;
export class Win32HIcon {
    handle_id: usize,
    width: u32,
    height: u32,
    header: BitmapV5Header,
    color_bgra: []u8,
    and_mask: []u8,
    fn fromRgbaIcon(allocator: std.mem.Allocator, handle_id: usize, icon: RgbaIcon): !Win32HIcon;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn byteFootprint(): usize;
}

export class TaskbarMetrics {
    edge: u32,
    dpi: u32,
    screen_width: u32,
    screen_height: u32,
    taskbar_thickness: u32,
    fn standard1080p(dpi: u32): TaskbarMetrics;
    fn scaleFactor(): f64;
    fn smallIconSize(): u32;
    fn largeIconSize(): u32;
    fn computeTraySlotRect(slot_index: u32): Rect;
    fn computePopupAnchor(tray_rect: Rect, menu_w: u32, menu_h: u32): PhysicalPosition;
}

import { TrayIconError, TrayIconId } from "./error.cp";
import { Icon } from "./icon.cp";
import { PhysicalPosition, PhysicalSize, Rect, MouseButton, MouseButtonState, TrayIconEvent, TrayIconEventChannel } from "./events.cp";
export class MacOsStatusItem {
    id: TrayIconId,
    length: f64,
    title: ([]u8)?,
    tooltip: ([]u8)?,
    icon: Icon?,
    icon_is_template: bool,
    is_visible: bool,
    menu_on_left_click: bool,
    has_menu: bool,
    rect: Rect,
    scale_factor: f64,
    highlight_active: bool,
    popup_open_count: usize,
    is_tracking_mouse: bool,
    fn create(allocator: std.mem.Allocator, id: &[]u8, menu_on_left_click: bool): !MacOsStatusItem;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn setIcon(_: auto, allocator: std.mem.Allocator, icon: Icon?): !void;
    fn setIconWithTemplate(_: auto, allocator: std.mem.Allocator, icon: Icon?, is_template: bool): !void;
    fn setIconAsTemplate(_: auto, is_template: bool);
    fn setTitle(_: auto, allocator: std.mem.Allocator, title: (&[]u8)?): !void;
    fn setTooltip(_: auto, allocator: std.mem.Allocator, tooltip: (&[]u8)?): !void;
    fn setVisible(_: auto, visible: bool);
    fn setHasMenu(_: auto, has_menu: bool);
    fn setShowMenuOnLeftClick(_: auto, enable: bool);
    fn getRect(): Rect;
    fn handleMouseClick(_: auto, allocator: std.mem.Allocator, button: MouseButton, state: MouseButtonState, click_count: u32, pos: PhysicalPosition, channel: &mut TrayIconEventChannel): !void;
    fn handleMouseEntered(_: auto, allocator: std.mem.Allocator, pos: PhysicalPosition, channel: &mut TrayIconEventChannel): !void;
    fn handleMouseMoved(_: auto, allocator: std.mem.Allocator, pos: PhysicalPosition, channel: &mut TrayIconEventChannel): !void;
    fn handleMouseExited(_: auto, allocator: std.mem.Allocator, pos: PhysicalPosition, channel: &mut TrayIconEventChannel): !void;
}

import { TrayIconError } from "./error.cp";
import { Pixel, RgbaIcon } from "./icon.cp";
import { PhysicalPosition, PhysicalSize, Rect } from "./events.cp";
export class LogicalSize {
    width: f64,
    height: f64,
    fn init(width: f64, height: f64): LogicalSize;
    fn toPhysical(scale_factor: f64): PhysicalSize;
    fn aspectRatio(): f64;
}

export class NSBitmapImageRep {
    scale_factor: u8,
    pixels_wide: u32,
    pixels_high: u32,
    bits_per_sample: u8,
    samples_per_pixel: u8,
    has_alpha: bool,
    is_planar: bool,
    rgba: []u8,
    fn fromRgbaIcon(allocator: std.mem.Allocator, icon: RgbaIcon, scale_factor: u8): !NSBitmapImageRep;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn logicalSize(): LogicalSize;
    fn bytesPerRow(): usize;
}

export class NSImageContainer {
    point_size: LogicalSize,
    is_template: bool,
    reps: std.ArrayList(NSBitmapImageRep),
    fn init(point_width: f64, point_height: f64, is_template: bool): NSImageContainer;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn addRepresentation(_: auto, allocator: std.mem.Allocator, rep: NSBitmapImageRep): !void;
    fn representationCount(): usize;
    fn bestRepForScale(_: auto, target_scale: u8): (&NSBitmapImageRep)?;
    fn renderTemplateTint(allocator: std.mem.Allocator, icon: RgbaIcon, dark_menu_bar: bool): !RgbaIcon;
    fn fitToMenuBarPoints(src_w: u32, src_h: u32): LogicalSize;
}

export class CocoaScreenCoordConverter {
    primary_screen_height_pts: f64,
    backing_scale_factor: f64,
    fn init(primary_height_pts: f64, scale_factor: f64): CocoaScreenCoordConverter;
    fn cocoaPointToPhysical(cocoa_x: f64, cocoa_y: f64): PhysicalPosition;
    fn cocoaRectToPhysical(x: f64, y: f64, w: f64, h: f64): Rect;
}

import { TrayIconError, TrayIconId } from "./error.cp";
import { Icon, RgbaIcon } from "./icon.cp";
import { PhysicalPosition, Rect, MouseButton, MouseButtonState, TrayIconEvent, TrayIconEventChannel } from "./events.cp";
export enum AppIndicatorStatus {
    Passive = 0,
    Active = 1,
    Attention = 2
}

export enum AppIndicatorCategory {
    ApplicationStatus = 0,
    Communications = 1,
    SystemServices = 2,
    Hardware = 3,
    Other = 4
}

export class GtkAppIndicatorBackend {
    id: TrayIconId,
    title: ([]u8)?,
    temp_dir: ([]u8)?,
    active_icon_path: ([]u8)?,
    status: AppIndicatorStatus,
    category: AppIndicatorCategory,
    has_menu: bool,
    icon_write_count: usize,
    fn create(allocator: std.mem.Allocator, id: &[]u8, temp_dir: (&[]u8)?): !GtkAppIndicatorBackend;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn setTitle(_: auto, allocator: std.mem.Allocator, title: (&[]u8)?): !void;
    fn setVisible(_: auto, visible: bool);
    fn isVisible(): bool;
    fn updateIcon(_: auto, allocator: std.mem.Allocator, icon: Icon?): !void;
}

export class KsniIconPixmap {
    width: i32,
    height: i32,
    argb32: []u8,
    fn fromRgba(allocator: std.mem.Allocator, rgba: RgbaIcon): !KsniIconPixmap;
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export enum DbusMenuItemKind {
    Standard,
    Separator,
    Checkmark,
    Submenu
}

export class DbusMenuItem {
    id: i32,
    kind: DbusMenuItemKind,
    label: []u8,
    enabled: bool,
    visible: bool,
    checked: bool,
    icon_argb: ([]u8)?,
    children: std.ArrayList(DbusMenuItem),
    fn standard(allocator: std.mem.Allocator, id: i32, label: &[]u8, enabled: bool): !DbusMenuItem;
    fn separator(allocator: std.mem.Allocator, id: i32): !DbusMenuItem;
    fn checkmark(allocator: std.mem.Allocator, id: i32, label: &[]u8, enabled: bool, checked: bool): !DbusMenuItem;
    fn addChild(_: auto, allocator: std.mem.Allocator, child: DbusMenuItem): !void;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn totalNodeCount(): usize;
}

export class KsniTrayBackend {
    id: TrayIconId,
    title: ([]u8)?,
    tooltip: ([]u8)?,
    pixmap: KsniIconPixmap?,
    menu_root: std.ArrayList(DbusMenuItem),
    is_visible: bool,
    revision: u32,
    activate_count: usize,
    secondary_activate_count: usize,
    fn create(allocator: std.mem.Allocator, id: &[]u8): !KsniTrayBackend;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn setIcon(_: auto, allocator: std.mem.Allocator, icon: Icon?): !void;
    fn setTitle(_: auto, allocator: std.mem.Allocator, title: (&[]u8)?): !void;
    fn setTooltip(_: auto, allocator: std.mem.Allocator, tooltip: (&[]u8)?): !void;
    fn setVisible(_: auto, visible: bool);
    fn appendMenuItem(_: auto, allocator: std.mem.Allocator, item: DbusMenuItem): !void;
    fn onActivate(_: auto, allocator: std.mem.Allocator, x: i32, y: i32, channel: &mut TrayIconEventChannel): !void;
    fn onSecondaryActivate(_: auto, allocator: std.mem.Allocator, x: i32, y: i32, channel: &mut TrayIconEventChannel): !void;
}

import { TrayIconError } from "./error.cp";
import { DbusMenuItem, DbusMenuItemKind } from "./platform_linux.cp";
export enum KsniSignalKind {
    NewTitle,
    NewIcon,
    NewAttentionIcon,
    NewOverlayIcon,
    NewToolTip,
    NewStatus,
    LayoutUpdated,
    ItemsPropertiesUpdated
}

export enum KsniStatus {
    Passive,
    Active,
    NeedsAttention
}

export fn ksniStatusStr(status: KsniStatus): &[]u8;
export enum KsniCategory {
    ApplicationStatus,
    Communications,
    SystemServices,
    Hardware
}

export fn ksniCategoryStr(cat: KsniCategory): &[]u8;
export class KsniToolTip {
    icon_name: []u8,
    title: []u8,
    description: []u8,
    fn init(allocator: std.mem.Allocator, title: &[]u8, description: &[]u8): !KsniToolTip;
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export class KsniSignal {
    kind: KsniSignalKind,
    revision: u32,
    parent_id: i32,
    payload: []u8,
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export class DbusLayoutNode {
    id: i32,
    kind_str: &[]u8,
    label: []u8,
    enabled: bool,
    visible: bool,
    toggle_type: &[]u8,
    toggle_state: i32,
    depth: u32,
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export class KsniProtocolService {
    service_name: []u8,
    category: KsniCategory,
    status: KsniStatus,
    id_prop: []u8,
    title_prop: []u8,
    tooltip: KsniToolTip,
    menu_revision: u32,
    registered_with_watcher: bool,
    signals: std.ArrayList(KsniSignal),
    clicked_menu_ids: std.ArrayList(i32),
    fn init(allocator: std.mem.Allocator, pid: u32, index: u32, id: &[]u8): !KsniProtocolService;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn registerWithWatcher(_: auto, allocator: std.mem.Allocator): !void;
    fn emitSignal(_: auto, allocator: std.mem.Allocator, kind: KsniSignalKind, parent_id: i32, payload: &[]u8): !void;
    fn setStatus(_: auto, allocator: std.mem.Allocator, status: KsniStatus): !void;
    fn setTitle(_: auto, allocator: std.mem.Allocator, title: &[]u8): !void;
    fn setToolTip(_: auto, allocator: std.mem.Allocator, title: &[]u8, description: &[]u8): !void;
    fn notifyLayoutUpdated(_: auto, allocator: std.mem.Allocator, parent_id: i32): !void;
    fn handleMenuEvent(_: auto, allocator: std.mem.Allocator, item_id: i32, event_id: &[]u8): !bool;
    fn collectLayout(allocator: std.mem.Allocator, items: &[]DbusMenuItem, max_depth: u32): !std.ArrayList(DbusLayoutNode);
    fn signalCount(): usize;
}

export fn collectLayoutRecursive(allocator: std.mem.Allocator, items: &[]DbusMenuItem, depth: u32, max_depth: u32, out: &mut std.ArrayList(DbusLayoutNode)): !void;
import { TrayIconError, Counter, TrayIconId } from "./error.cp";
import { Icon } from "./icon.cp";
import { Rect, PhysicalPosition, MouseButton, MouseButtonState, TrayIconEventChannel } from "./events.cp";
import { Win32TrayBackend } from "./platform_windows.cp";
import { MacOsStatusItem } from "./platform_macos.cp";
import { GtkAppIndicatorBackend, KsniTrayBackend, DbusMenuItem } from "./platform_linux.cp";
export enum TrayPlatform {
    Windows,
    MacOs,
    LinuxGtk,
    LinuxKsni
}

export class TrayMenuEntry {
    id: []u8,
    label: []u8,
    enabled: bool,
    is_separator: bool,
    is_check: bool,
    checked: bool,
    fn item(allocator: std.mem.Allocator, id: &[]u8, label: &[]u8, enabled: bool): !TrayMenuEntry;
    fn separator(allocator: std.mem.Allocator, id: &[]u8): !TrayMenuEntry;
    fn checkItem(allocator: std.mem.Allocator, id: &[]u8, label: &[]u8, enabled: bool, checked: bool): !TrayMenuEntry;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn clone(allocator: std.mem.Allocator): !TrayMenuEntry;
}

export class TrayMenu {
    entries: std.ArrayList(TrayMenuEntry),
    fn init(): TrayMenu;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn append(_: auto, allocator: std.mem.Allocator, entry: TrayMenuEntry): !void;
    fn len(): usize;
    fn clone(allocator: std.mem.Allocator): !TrayMenu;
}

export class TrayIconAttributes {
    tooltip: ([]u8)?,
    icon: Icon?,
    title: ([]u8)?,
    menu: TrayMenu?,
    temp_dir_path: ([]u8)?,
    icon_is_template: bool,
    menu_on_left_click: bool,
    fn init(): TrayIconAttributes;
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export class TrayIcon {
    id: TrayIconId,
    platform: TrayPlatform,
    win32: Win32TrayBackend?,
    macos: MacOsStatusItem?,
    linux_gtk: GtkAppIndicatorBackend?,
    linux_ksni: KsniTrayBackend?,
    menu: TrayMenu?,
    is_visible: bool,
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn idStr(): &[]u8;
    fn setIcon(_: auto, allocator: std.mem.Allocator, icon: Icon?): !void;
    fn setTooltip(_: auto, allocator: std.mem.Allocator, tooltip: (&[]u8)?): !void;
    fn setTitle(_: auto, allocator: std.mem.Allocator, title: (&[]u8)?): !void;
    fn setMenu(_: auto, allocator: std.mem.Allocator, menu: TrayMenu?): !void;
    fn setVisible(_: auto, visible: bool);
    fn setIconAsTemplate(_: auto, is_template: bool);
    fn setShowMenuOnLeftClick(_: auto, enable: bool);
    fn rect(): Rect?;
}

export class TrayIconBuilder {
    id: TrayIconId?,
    attrs: TrayIconAttributes,
    platform: TrayPlatform,
    fn init(platform: TrayPlatform): TrayIconBuilder;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn withId(_: auto, allocator: std.mem.Allocator, id: &[]u8): !void;
    fn withTooltip(_: auto, allocator: std.mem.Allocator, tooltip: &[]u8): !void;
    fn withTitle(_: auto, allocator: std.mem.Allocator, title: &[]u8): !void;
    fn withIcon(_: auto, allocator: std.mem.Allocator, icon: Icon): !void;
    fn withMenu(_: auto, allocator: std.mem.Allocator, menu: TrayMenu): !void;
    fn withTempDirPath(_: auto, allocator: std.mem.Allocator, dir: &[]u8): !void;
    fn withIconAsTemplate(_: auto, is_template: bool);
    fn withMenuOnLeftClick(_: auto, enable: bool);
    fn build(_: auto, allocator: std.mem.Allocator): !TrayIcon;
}

import { TrayIconError, TrayIconId } from "./error.cp";
import { Icon } from "./icon.cp";
import { PhysicalPosition, Rect, MouseButton, MouseButtonState, TrayIconEvent, TrayIconEventKind, TrayIconEventChannel } from "./events.cp";
import { TrayIcon } from "./tray_icon.cp";
export enum BalloonIconKind {
    None = 0,
    Info = 1,
    Warning = 2,
    Error = 3,
    User = 4
}

export class BalloonNotification {
    title: []u8,
    body: []u8,
    icon_kind: BalloonIconKind,
    timeout_ms: u32,
    no_sound: bool,
    fn init(allocator: std.mem.Allocator, title: &[]u8, body: &[]u8, icon_kind: BalloonIconKind, timeout_ms: u32): !BalloonNotification;
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export class TrayIconAnimation {
    frames: std.ArrayList(Icon),
    frame_interval_ms: u64,
    current_frame: usize,
    elapsed_ms: u64,
    looping: bool,
    running: bool,
    fn init(frame_interval_ms: u64, looping: bool): TrayIconAnimation;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn addFrame(_: auto, allocator: std.mem.Allocator, icon: Icon): !void;
    fn start(_: auto);
    fn stop(_: auto);
    fn tick(_: auto, delta_ms: u64): bool;
    fn currentIcon(_: auto): (&Icon)?;
}

export class DoubleClickDetector {
    threshold_ms: u64,
    max_distance_px: f64,
    has_last: bool,
    last_time_ms: u64,
    last_button: MouseButton,
    last_pos: PhysicalPosition,
    fn init(threshold_ms: u64, max_distance_px: f64): DoubleClickDetector;
    fn recordClick(_: auto, button: MouseButton, pos: PhysicalPosition, timestamp_ms: u64): bool;
    fn reset(_: auto);
}

export class TrayIconManager {
    icons: std.ArrayList(TrayIcon),
    notifications: std.ArrayList(BalloonNotification),
    fn init(): TrayIconManager;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn register(_: auto, allocator: std.mem.Allocator, tray: TrayIcon): !void;
    fn findMut(_: auto, id: &[]u8): (&mut TrayIcon)?;
    fn remove(_: auto, allocator: std.mem.Allocator, id: &[]u8): bool;
    fn postBalloon(_: auto, allocator: std.mem.Allocator, notif: BalloonNotification): !void;
    fn count(): usize;
    fn visibleCount(): usize;
}

