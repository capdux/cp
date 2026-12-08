// Type definitions for CP

import { Browser, ParseBrowserError, WebbrowserErrorKind, WebbrowserError, BrowserOptions, TargetType, TargetTypeResult } from "./types.cp";
import { openBrowserUnix } from "./unix.cp";
import { openBrowserMacos } from "./macos.cp";
import { openBrowserWindows } from "./windows.cp";
import { openBrowserAndroid, openBrowserIos, openBrowserWasm } from "./mobile_wasm.cp";
export fn open(alloc: std.mem.Allocator, url: &[]u8): WebbrowserError;
export fn openBrowser(alloc: std.mem.Allocator, browser: Browser, url: &[]u8): WebbrowserError;
export fn openBrowserWithOptions(alloc: std.mem.Allocator, browser: Browser, url: &[]u8, options: BrowserOptions): WebbrowserError;
export fn browserExists(alloc: std.mem.Allocator, browser: Browser): bool;
export fn isBrowserAvailable(alloc: std.mem.Allocator): bool;
