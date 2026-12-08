// packages/wezterm-blob-leases/src/error.cp
import { ContentId } from "./content_id.cp";
const std = @import("std");

pub error BlobLeaseError {
    LeaseExpired,
    ContentNotFound,
    IoError,
    AlreadyInitializedStorage,
    StorageNotInit,
    StorageDirIoError,
    OutOfMemory,
}

pub enum ErrorKind {
    LeaseExpired,
    ContentNotFound,
    Io,
    AlreadyInitializedStorage,
    StorageNotInit,
    StorageDirIoError,
}

pub struct ErrorDetail {
    kind: ErrorKind,
    content_id: ContentId?,
    path: string,
    message: string,

    static fn leaseExpired(): ErrorDetail {
        return ErrorDetail { kind: ErrorKind.LeaseExpired, content_id: null, path: "", message: "Lease Expired, data is no longer accessible" };
    }

    static fn contentNotFound(id: ContentId): ErrorDetail {
        return ErrorDetail { kind: ErrorKind.ContentNotFound, content_id: id, path: "", message: "Content not found" };
    }

    static fn storageNotInit(): ErrorDetail {
        return ErrorDetail { kind: ErrorKind.StorageNotInit, content_id: null, path: "", message: "Storage has not been initialized" };
    }

    static fn alreadyInitialized(): ErrorDetail {
        return ErrorDetail { kind: ErrorKind.AlreadyInitializedStorage, content_id: null, path: "", message: "Storage has already been initialized" };
    }

    static fn storageDirIoError(path: string, msg: string): ErrorDetail {
        return ErrorDetail { kind: ErrorKind.StorageDirIoError, content_id: null, path: path, message: msg };
    }

    fn format(buf: []u8): []const u8 {
        return switch (_.kind) {
            ErrorKind.LeaseExpired => std.fmt.bufPrint(buf, "Lease Expired, data is no longer accessible", .{}) catch "",
            ErrorKind.ContentNotFound => blk: {
                if (cid := _.content_id) {
                    let cid_buf: [80]u8 = undefined;
                    break :blk std.fmt.bufPrint(buf, "Content with id {s} not found", .{cid.format(&cid_buf)}) catch "";
                }
                break :blk std.fmt.bufPrint(buf, "Content not found", .{}) catch "";
            },
            ErrorKind.Io => std.fmt.bufPrint(buf, "Io error in BlobLease: {s}", .{_.message}) catch "",
            ErrorKind.AlreadyInitializedStorage => std.fmt.bufPrint(buf, "Storage has already been initialized", .{}) catch "",
            ErrorKind.StorageNotInit => std.fmt.bufPrint(buf, "Storage has not been initialized", .{}) catch "",
            ErrorKind.StorageDirIoError => std.fmt.bufPrint(buf, "Storage location {s} may be corrupt: {s}", .{_.path, _.message}) catch "",
        };
    }
}
