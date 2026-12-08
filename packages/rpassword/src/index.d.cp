// Type definitions for CP

import { RpasswordError, SafeBuffer, isControlChar, fixLineIssues } from "./utf8.cp";
import { Config, ConfigBuilder, OutputTargetKind, PasswordFeedback } from "./config.cp";
import { FeedbackState } from "./feedback.cp";
import { RawModeInput, writeAllFd } from "./unix.cp";
export fn readPasswordLoop(alloc: std.mem.Allocator, raw: &mut RawModeInput, password_feedback: PasswordFeedback): ![]u8;
export fn readPasswordWithConfig(alloc: std.mem.Allocator, config: Config): ![]u8;
export fn readPassword(alloc: std.mem.Allocator): ![]u8;
export fn promptPasswordWithConfig(alloc: std.mem.Allocator, prompt: &[]u8, config: Config): ![]u8;
export fn promptPassword(alloc: std.mem.Allocator, prompt: &[]u8): ![]u8;
export fn readPasswordFromBufRead(alloc: std.mem.Allocator, input: &[]u8, cursor: &mut usize): ![]u8;
export fn promptPasswordFromBufRead(alloc: std.mem.Allocator, input: &[]u8, cursor: &mut usize, writer: &mut SafeBuffer, prompt: &[]u8): ![]u8;
