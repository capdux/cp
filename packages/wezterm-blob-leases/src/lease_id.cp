// packages/wezterm-blob-leases/src/lease_id.cp
import { Uuid } from "cap:uuid";
const std = @import("std");

fn currentPid(): u32 {
    return @intCast(std.os.linux.getpid());
}

/// Represents an individual lease with a unique UUID and owning process ID.
pub struct LeaseId {
    uuid_val: Uuid,
    pid_val: u32,

    static fn init(): LeaseId {
        return LeaseId { uuid_val: Uuid.v7(), pid_val: currentPid() };
    }

    static fn fromParts(u: Uuid, p: u32): LeaseId {
        return LeaseId { uuid_val: u, pid_val: p };
    }

    fn pid(): u32 {
        return _.pid_val;
    }

    fn uuid(): Uuid {
        return _.uuid_val;
    }

    fn eql(other: LeaseId): bool {
        return _.pid_val == other.pid_val && _.uuid_val.eql(other.uuid_val);
    }

    /// Formats as "lease:pid=<pid>,<hyphenated-uuid>"
    fn format(buf: []u8): []const u8 {
        let ubuf: [36]u8 = undefined;
        const ustr = _.uuid_val.format(&ubuf);
        return std.fmt.bufPrint(buf, "lease:pid={d},{s}", .{_.pid_val, ustr}) catch "";
    }
}
