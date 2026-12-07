// Type definitions for CP

import { MietteDiagnostic } from "./diagnostic.cp";
import { GraphicalReportHandler } from "./graphical.cp";
import { NarratableReportHandler, JSONReportHandler, DebugReportHandler } from "./handlers.cp";
import { GraphicalTheme } from "./theme.cp";
export fn renderGraphical(alloc: std.mem.Allocator, diag: &MietteDiagnostic): ![]u8;
export fn renderGraphicalAscii(alloc: std.mem.Allocator, diag: &MietteDiagnostic): ![]u8;
export fn renderNarratable(alloc: std.mem.Allocator, diag: &MietteDiagnostic): ![]u8;
export fn renderJson(alloc: std.mem.Allocator, diag: &MietteDiagnostic): ![]u8;
export fn renderDebug(alloc: std.mem.Allocator, diag: &MietteDiagnostic): ![]u8;
