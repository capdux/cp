// Source: crates.io/parquet@54.0.0 (Apache-2.0) | Native Rust cdylib (>50k LOC)
// @cap/parquet — Safe RAII CP wrapper over Apache Arrow Parquet

const std = @import("std");
import {
    cp_parquet_version,
    cp_parquet_inspect,
    cp_parquet_read_json,
    cp_parquet_write_sample,
    cp_parquet_free,
} from "./_parquet.cp";

pub err ParquetError {
    InspectFailed,
    ReadFailed,
    WriteFailed,
    OutOfMemory,
}

pub fn version(): []const u8 {
    let ptr: ([*]const u8)? = null;
    let len: usize = 0;
    unsafe { cp_parquet_version(&ptr, &len); }
    if (p := ptr) {
        return p[0..len];
    }
    return "parquet";
}

/// Inspect a Parquet file's footer metadata (version, num_rows, num_row_groups, schema_columns)
/// and return it as a JSON byte slice.
/// Caller owns the returned slice and must free it with `alloc.free(...)`.
pub fn inspectFile(
    alloc: std.mem.Allocator,
    path: []const u8,
): []u8! {
    let out_json_ptr: ([*]u8)? = null;
    let out_json_len: usize = 0;
    let out_err_ptr: ([*]u8)? = null;
    let out_err_len: usize = 0;

    let rc: i32 = 0;
    unsafe {
        rc = cp_parquet_inspect(
            path.ptr,
            path.len,
            &out_json_ptr,
            &out_json_len,
            &out_err_ptr,
            &out_err_len,
        );
    }
    defer {
        unsafe {
            cp_parquet_free(out_json_ptr, out_json_len);
            cp_parquet_free(out_err_ptr, out_err_len);
        }
    }

    if (rc != 0) {
        if (ep := out_err_ptr) {
            std.debug.print("[parquet inspect error] {s}: {s}\n", .{ path, ep[0..out_err_len] });
        }
        return ParquetError.InspectFailed;
    }

    if (jp := out_json_ptr) {
        return unsafe { alloc.dupe(u8, jp[0..out_json_len]) } catch return ParquetError.OutOfMemory;
    }
    return unsafe { alloc.dupe(u8, "{}") } catch return ParquetError.OutOfMemory;
}

/// Read rows from a Parquet file as a JSON array byte slice.
/// Pass `max_rows = 0` to read all rows, or a positive integer to cap the number of rows returned.
/// Caller owns the returned slice and must free it with `alloc.free(...)`.
pub fn readRowsJson(
    alloc: std.mem.Allocator,
    path: []const u8,
    max_rows: usize,
): []u8! {
    let out_json_ptr: ([*]u8)? = null;
    let out_json_len: usize = 0;
    let out_err_ptr: ([*]u8)? = null;
    let out_err_len: usize = 0;

    let rc: i32 = 0;
    unsafe {
        rc = cp_parquet_read_json(
            path.ptr,
            path.len,
            max_rows,
            &out_json_ptr,
            &out_json_len,
            &out_err_ptr,
            &out_err_len,
        );
    }
    defer {
        unsafe {
            cp_parquet_free(out_json_ptr, out_json_len);
            cp_parquet_free(out_err_ptr, out_err_len);
        }
    }

    if (rc != 0) {
        if (ep := out_err_ptr) {
            std.debug.print("[parquet read error] {s}: {s}\n", .{ path, ep[0..out_err_len] });
        }
        return ParquetError.ReadFailed;
    }

    if (jp := out_json_ptr) {
        return unsafe { alloc.dupe(u8, jp[0..out_json_len]) } catch return ParquetError.OutOfMemory;
    }
    return unsafe { alloc.dupe(u8, "[]") } catch return ParquetError.OutOfMemory;
}

/// Write a sample 3-row Parquet file (id: INT64, name: UTF8, score: DOUBLE) at `path`.
pub fn writeSampleFile(path: []const u8): void! {
    let out_err_ptr: ([*]u8)? = null;
    let out_err_len: usize = 0;

    let rc: i32 = 0;
    unsafe {
        rc = cp_parquet_write_sample(
            path.ptr,
            path.len,
            &out_err_ptr,
            &out_err_len,
        );
    }
    defer {
        unsafe {
            cp_parquet_free(out_err_ptr, out_err_len);
        }
    }

    if (rc != 0) {
        if (ep := out_err_ptr) {
            std.debug.print("[parquet write error] {s}: {s}\n", .{ path, ep[0..out_err_len] });
        }
        return ParquetError.WriteFailed;
    }
}
