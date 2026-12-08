import * as fsevents from "../../packages/fsevents/src/index.cp";
import { print } from "cap:io";

const std = @import("std");

pub fn main() !void {
    const flags = fsevents.constants.ItemCreated | fsevents.constants.ItemIsFile | fsevents.constants.ItemXattrMod;
    const info = fsevents.getInfo("/tmp/a.txt", flags);
    if (!std.mem.eql(u8, info.event, "created")) return error.EventMismatch;
    if (!std.mem.eql(u8, info.item_type.?, "file")) return error.TypeMismatch;
    if (!info.changes.xattrs or info.changes.inode) return error.ChangesMismatch;

    const del_info = fsevents.getInfo("/tmp/dir", fsevents.constants.ItemRemoved | fsevents.constants.ItemIsDir);
    if (!std.mem.eql(u8, del_info.event, "deleted")) return error.DeleteMismatch;
    if (!std.mem.eql(u8, del_info.item_type.?, "directory")) return error.DirTypeMismatch;

    let h = try fsevents.watch("/tmp", fsevents.SINCE_NOW);
    if (!h.active) return error.WatchNotActive;
    h.stop();
    if (h.active) return error.WatchNotStopped;

    print("testPkgFsevents: ALL PASSED\n");
}
