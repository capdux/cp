// packages/dotenv/src/errors.cp — Error types for dotenv (mirrors crates.io/dotenv::errors)

const std = @import("std");

pub enum DotenvErrorKind {
    None,
    LineParse,
    IoNotFound,
    IoPermissionDenied,
    IoOther,
    EnvVarNotPresent,
    EnvVarNotUnicode,
}

pub struct DotenvError {
    pub kind: DotenvErrorKind = DotenvErrorKind.None;
    pub line: string = "";
    pub error_index: usize = 0;
    pub detail: string = "";
    owned_line: bool = false;
    alloc: std.mem.Allocator = std.heap.page_allocator;

    pub static fn ok(): DotenvError { return DotenvError {}; }

    pub static fn lineParse(alloc: std.mem.Allocator, line: string, index: usize): DotenvError {
        const dup = unsafe { alloc.dupe(u8, line) } catch line;
        return DotenvError {
            kind: DotenvErrorKind.LineParse,
            line: dup,
            error_index: index,
            detail: "line parse error",
            owned_line: dup.ptr != line.ptr,
            alloc: alloc,
        };
    }

    pub static fn ioNotFound(msg: string): DotenvError { return DotenvError { kind: DotenvErrorKind.IoNotFound, detail: msg }; }
    pub static fn ioPermissionDenied(msg: string): DotenvError { return DotenvError { kind: DotenvErrorKind.IoPermissionDenied, detail: msg }; }
    pub static fn ioOther(msg: string): DotenvError { return DotenvError { kind: DotenvErrorKind.IoOther, detail: msg }; }
    pub static fn envVarNotPresent(): DotenvError { return DotenvError { kind: DotenvErrorKind.EnvVarNotPresent, detail: "environment variable not found" }; }
    pub static fn envVarNotUnicode(): DotenvError { return DotenvError { kind: DotenvErrorKind.EnvVarNotUnicode, detail: "environment variable was not valid unicode" }; }

    pub fn isOk(): bool { return _.kind == DotenvErrorKind.None; }
    pub fn notFound(): bool { return _.kind == DotenvErrorKind.IoNotFound; }

    pub fn display(alloc: std.mem.Allocator): string {
        return switch (_.kind) {
            .None => unsafe { alloc.dupe(u8, "") } catch "",
            .LineParse => std.fmt.allocPrint(alloc, "Error parsing line: '{s}', error at line index: {d}", .{ _.line, _.error_index }) catch "Error parsing line",
            .IoNotFound => unsafe { alloc.dupe(u8, if (_.detail.len > 0) _.detail else "entity not found") } catch "entity not found",
            .IoPermissionDenied => unsafe { alloc.dupe(u8, if (_.detail.len > 0) _.detail else "permission denied") } catch "permission denied",
            .IoOther => unsafe { alloc.dupe(u8, if (_.detail.len > 0) _.detail else "io error") } catch "io error",
            .EnvVarNotPresent => unsafe { alloc.dupe(u8, "environment variable not found") } catch "environment variable not found",
            .EnvVarNotUnicode => unsafe { alloc.dupe(u8, "environment variable was not valid unicode") } catch "environment variable was not valid unicode",
        };
    }

    pub fn deinit(*_) {
        if (_.owned_line and _.line.len > 0) {
            unsafe { _.alloc.free(_.line); }
            _.line = "";
            _.owned_line = false;
        }
    }
}
