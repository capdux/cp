// Type definitions for CP

import { DETACHED_FAILURE_CHECK_TIMEOUT_MS, OpenError, OpenCommand, CommandList, PlatformKind, LauncherStatusKind } from "./command.cp";
import { unixCommands, unixCommandsEx, unixWithCommand } from "./unix.cp";
import { windowsCommands, windowsWithCommand, macosCommands, macosWithCommand, haikuCommands, haikuWithCommand, redoxCommands, redoxWithCommand, iosCommands } from "./windows.cp";
import { runCommandStatus, spawnDetached, tryLaunchers } from "./runner.cp";
export fn commandsForPlatform(alloc: std.mem.Allocator, platform: PlatformKind, path: &[]u8): !CommandList;
export fn commands(alloc: std.mem.Allocator, path: &[]u8): !CommandList;
export fn withCommandForPlatform(alloc: std.mem.Allocator, platform: PlatformKind, path: &[]u8, app: &[]u8): !OpenCommand;
export fn withCommand(alloc: std.mem.Allocator, path: &[]u8, app: &[]u8): !OpenCommand;
export fn that(alloc: std.mem.Allocator, path: &[]u8): !void;
export fn with(alloc: std.mem.Allocator, path: &[]u8, app: &[]u8): !void;
export fn thatDetachedWithTimeout(alloc: std.mem.Allocator, path: &[]u8, timeout_ms: u64): !void;
export fn thatDetached(alloc: std.mem.Allocator, path: &[]u8): !void;
export fn withDetached(alloc: std.mem.Allocator, path: &[]u8, app: &[]u8): !void;
