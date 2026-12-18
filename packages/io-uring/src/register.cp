// packages/io-uring/src/register.cp — io_uring Probe, Restriction, FixedFileTable, and BufferRingTable
// Ported 1:1 from crates.io/io-uring@0.7.17 (src/register.rs)

import { CpVec } from "cap:col";
import { IoUringProbeOp, IoUringRestriction, IoUringBufReg } from "./sys_structs.cp";
import {
    IORING_REGISTER_FILES_SKIP,
    IORING_RESTRICTION_REGISTER_OP,
    IORING_RESTRICTION_SQE_OP,
    IORING_RESTRICTION_SQE_FLAGS_ALLOWED,
    IORING_RESTRICTION_SQE_FLAGS_REQUIRED,
    IO_URING_OP_SUPPORTED,
} from "./sys_consts.cp";

/// Sentinel fd value meaning "leave slot unchanged / skip" during `register_files_update`.
pub const SKIP_FILE: i32 = IORING_REGISTER_FILES_SKIP;

/// Maximum number of opcodes probed by `Probe` (`Probe::COUNT = 256`).
pub const PROBE_OP_COUNT: usize = 256;

/// Kernel opcode capability table (`io_uring::Probe`).
pub struct Probe {
    pub last_op: u8;
    pub ops_len: u8;
    pub supported: [256]bool;

    pub static fn new(): Probe {
        let p = Probe {
            last_op: 0,
            ops_len: 0,
            supported: [false; 256],
        };
        return p;
    }

    /// Marks opcode `op` as supported by the kernel.
    pub fn markSupported(*_, op: u8) {
        _.supported[op as usize] = true;
        if (op > _.last_op) {
            _.last_op = op;
        }
        if ((op as usize) + 1 > (_.ops_len as usize)) {
            _.ops_len = op;
        }
    }

    /// Populates standard Linux 6.x io_uring opcodes (0..62) as supported.
    pub fn populateDefaultKernelSupport(*_) {
        let op: u8 = 0;
        while (op <= 62) {
            _.markSupported(op);
            op += 1;
        }
    }

    /// Returns true if the kernel supports the given `IORING_OP_*` opcode.
    pub fn isSupported(op: u8): bool {
        return _.supported[op as usize];
    }

    pub fn supportedCount(): usize {
        let c: usize = 0;
        let i: usize = 0;
        while (i < 256) {
            if (_.supported[i]) { c += 1; }
            i += 1;
        }
        return c;
    }
}

/// Security restriction entry (`io_uring::Restriction`) registered via `IORING_REGISTER_RESTRICTIONS`.
pub struct Restriction {
    pub raw: IoUringRestriction;

    pub static fn registerOp(op: u8): Restriction {
        let r = IoUringRestriction.zeroed();
        r.opcode = IORING_RESTRICTION_REGISTER_OP as u16;
        r.op_or_flags = op;
        return Restriction { raw: r };
    }

    pub static fn sqeOp(op: u8): Restriction {
        let r = IoUringRestriction.zeroed();
        r.opcode = IORING_RESTRICTION_SQE_OP as u16;
        r.op_or_flags = op;
        return Restriction { raw: r };
    }

    pub static fn sqeFlagsAllowed(flags: u8): Restriction {
        let r = IoUringRestriction.zeroed();
        r.opcode = IORING_RESTRICTION_SQE_FLAGS_ALLOWED as u16;
        r.op_or_flags = flags;
        return Restriction { raw: r };
    }

    pub static fn sqeFlagsRequired(flags: u8): Restriction {
        let r = IoUringRestriction.zeroed();
        r.opcode = IORING_RESTRICTION_SQE_FLAGS_REQUIRED as u16;
        r.op_or_flags = flags;
        return Restriction { raw: r };
    }

    pub fn opcode(): u16 { return _.raw.opcode; }
    pub fn operand(): u8 { return _.raw.op_or_flags; }
}

/// Registered fixed file descriptor table managed by `Submitter::registerFiles*`.
pub struct FixedFileTable {
    pub fds: CpVec<i32>;

    pub static fn new(): FixedFileTable {
        return FixedFileTable { fds: CpVec<i32>.new() };
    }

    pub fn deinit(*_) {
        _.fds.deinit();
    }

    pub fn register(*_, initial_fds: []const i32) {
        _.fds.clear();
        let i: usize = 0;
        while (i < initial_fds.len) {
            _.fds.push(initial_fds[i]);
            i += 1;
        }
    }

    pub fn registerSparse(*_, nr: u32) {
        _.fds.clear();
        let i: u32 = 0;
        while (i < nr) {
            _.fds.push(-1);
            i += 1;
        }
    }

    pub fn update(*_, offset: u32, updates: []const i32): usize {
        let updated: usize = 0;
        let i: usize = 0;
        while (i < updates.len) {
            let slot = (offset as usize) + i;
            if (slot < _.fds.len && updates[i] != SKIP_FILE) {
                _.fds.data[slot] = updates[i];
                updated += 1;
            }
            i += 1;
        }
        return updated;
    }

    pub fn unregister(*_) {
        _.fds.clear();
    }

    pub fn get(idx: u32): i32? {
        if ((idx as usize) >= _.fds.len) {
            return null;
        }
        return _.fds.data[idx as usize];
    }

    pub fn len(): usize { return _.fds.len; }
}

/// Registered provided buffer ring entry tracked per buffer group ID (`bgid`).
pub struct RegisteredBufRing {
    pub bgid: u16;
    pub ring_addr: u64;
    pub ring_entries: u32;
    pub flags: u16;
}

/// Manages registered buffer rings (`IORING_REGISTER_PBUF_RING` / `UNREGISTER_PBUF_RING`).
pub struct BufferRingTable {
    pub rings: CpVec<RegisteredBufRing>;

    pub static fn new(): BufferRingTable {
        return BufferRingTable { rings: CpVec<RegisteredBufRing>.new() };
    }

    pub fn deinit(*_) {
        _.rings.deinit();
    }

    pub fn register(*_, ring_addr: u64, ring_entries: u32, bgid: u16, flags: u16): bool {
        let i: usize = 0;
        while (i < _.rings.len) {
            if (_.rings.data[i].bgid == bgid) {
                return false;
            }
            i += 1;
        }
        _.rings.push(RegisteredBufRing {
            bgid: bgid,
            ring_addr: ring_addr,
            ring_entries: ring_entries,
            flags: flags,
        });
        return true;
    }

    pub fn unregister(*_, bgid: u16): bool {
        let i: usize = 0;
        while (i < _.rings.len) {
            if (_.rings.data[i].bgid == bgid) {
                let k = i + 1;
                while (k < _.rings.len) {
                    _.rings.data[k - 1] = _.rings.data[k];
                    k += 1;
                }
                * = _.rings.pop();
                return true;
            }
            i += 1;
        }
        return false;
    }

    pub fn hasGroup(bgid: u16): bool {
        let i: usize = 0;
        while (i < _.rings.len) {
            if (_.rings.data[i].bgid == bgid) { return true; }
            i += 1;
        }
        return false;
    }

    pub fn len(): usize { return _.rings.len; }
}
