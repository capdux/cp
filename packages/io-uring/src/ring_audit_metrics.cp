// packages/io-uring/src/ring_audit_metrics.cp — Per-opcode telemetry counters, SQE/CQE trace log & ring auditor
// Tracks submissions, completions, errors, bytes transferred, and multishot events across io_uring rings

import { Vec } from "cap:collections";
import { SqeEntry } from "./squeue.cp";
import { CqeEntry } from "./cqueue.cp";
import { opcodeNameById } from "./errno_diagnostics.cp";

/// Single recorded SQE or CQE event in a `RingAuditLog`.
pub struct RingTraceEvent {
    pub is_cqe: bool;
    pub opcode: u8;
    pub user_data: u64;
    pub res: i32;
    pub flags: u32;
}

/// Per-opcode statistics bucket.
pub struct OpcodeStats {
    pub opcode: u8;
    pub submitted: usize;
    pub completed: usize;
    pub errors: usize;
    pub total_bytes: u64;

    pub static fn zero(op: u8): OpcodeStats {
        return OpcodeStats { opcode: op, submitted: 0, completed: 0, errors: 0, total_bytes: 0 };
    }

    pub fn recordSubmit(*_) { _.submitted += 1; }
    pub fn recordComplete(*_, res: i32) {
        _.completed += 1;
        if (res < 0) { _.errors += 1; } else { _.total_bytes += res as u64; }
    }
    pub fn inFlight(): usize {
        if (_.submitted > _.completed) { return _.submitted - _.completed; }
        return 0;
    }
}

/// Ring-wide telemetry & audit log tracking all 58 Linux io_uring opcodes.
pub struct RingAuditor {
    pub events: Vec<RingTraceEvent>;
    pub stats: [64]OpcodeStats;
    pub total_sqes: usize;
    pub total_cqes: usize;
    pub total_errors: usize;

    pub static fn new(): RingAuditor {
        let arr: [64]OpcodeStats = [OpcodeStats.zero(0); 64];
        let i: usize = 0;
        while (i < 64) { arr[i] = OpcodeStats.zero(i as u8); i += 1; }
        return RingAuditor {
            events: Vec<RingTraceEvent>.new(),
            stats: arr,
            total_sqes: 0,
            total_cqes: 0,
            total_errors: 0,
        };
    }

    pub fn deinit(*_) { _.events.deinit(); }

    pub fn recordSqe(*_, sqe: SqeEntry) {
        let op = sqe.getOpcode();
        _.total_sqes += 1;
        if ((op as usize) < 64) { _.stats[op as usize].recordSubmit(); }
        _.events.push(RingTraceEvent { is_cqe: false, opcode: op, user_data: sqe.getUserData(), res: 0, flags: sqe.getFlags() as u32 });
    }

    pub fn recordCqe(*_, op: u8, cqe: CqeEntry) {
        _.total_cqes += 1;
        if (cqe.result() < 0) { _.total_errors += 1; }
        if ((op as usize) < 64) { _.stats[op as usize].recordComplete(cqe.result()); }
        _.events.push(RingTraceEvent { is_cqe: true, opcode: op, user_data: cqe.userData(), res: cqe.result(), flags: cqe.flags() });
    }

    pub fn inFlightTotal(): usize {
        if (_.total_sqes > _.total_cqes) { return _.total_sqes - _.total_cqes; }
        return 0;
    }
}

/// Telemetry counter wrapper for `IORING_OP_NOP` (opcode 0).
pub struct NopTelemetry {
    pub submitted: usize;
    pub completed: usize;
    pub errors: usize;
    pub bytes: u64;

    pub static fn fromAuditor(aud: RingAuditor): NopTelemetry {
        let s = aud.stats[0];
        return NopTelemetry { submitted: s.submitted, completed: s.completed, errors: s.errors, bytes: s.total_bytes };
    }

    pub static fn opcodeId(): u8 { return 0; }
    pub static fn opcodeLabel(): string { return opcodeNameById(0); }
    pub fn hasErrors(): bool { return _.errors > 0; }
    pub fn isIdle(): bool { return _.submitted == _.completed; }
}

/// Telemetry counter wrapper for `IORING_OP_READV` (opcode 1).
pub struct ReadvTelemetry {
    pub submitted: usize;
    pub completed: usize;
    pub errors: usize;
    pub bytes: u64;

    pub static fn fromAuditor(aud: RingAuditor): ReadvTelemetry {
        let s = aud.stats[1];
        return ReadvTelemetry { submitted: s.submitted, completed: s.completed, errors: s.errors, bytes: s.total_bytes };
    }

    pub static fn opcodeId(): u8 { return 1; }
    pub static fn opcodeLabel(): string { return opcodeNameById(1); }
    pub fn hasErrors(): bool { return _.errors > 0; }
    pub fn isIdle(): bool { return _.submitted == _.completed; }
}

/// Telemetry counter wrapper for `IORING_OP_WRITEV` (opcode 2).
pub struct WritevTelemetry {
    pub submitted: usize;
    pub completed: usize;
    pub errors: usize;
    pub bytes: u64;

    pub static fn fromAuditor(aud: RingAuditor): WritevTelemetry {
        let s = aud.stats[2];
        return WritevTelemetry { submitted: s.submitted, completed: s.completed, errors: s.errors, bytes: s.total_bytes };
    }

    pub static fn opcodeId(): u8 { return 2; }
    pub static fn opcodeLabel(): string { return opcodeNameById(2); }
    pub fn hasErrors(): bool { return _.errors > 0; }
    pub fn isIdle(): bool { return _.submitted == _.completed; }
}

/// Telemetry counter wrapper for `IORING_OP_FSYNC` (opcode 3).
pub struct FsyncTelemetry {
    pub submitted: usize;
    pub completed: usize;
    pub errors: usize;
    pub bytes: u64;

    pub static fn fromAuditor(aud: RingAuditor): FsyncTelemetry {
        let s = aud.stats[3];
        return FsyncTelemetry { submitted: s.submitted, completed: s.completed, errors: s.errors, bytes: s.total_bytes };
    }

    pub static fn opcodeId(): u8 { return 3; }
    pub static fn opcodeLabel(): string { return opcodeNameById(3); }
    pub fn hasErrors(): bool { return _.errors > 0; }
    pub fn isIdle(): bool { return _.submitted == _.completed; }
}

/// Telemetry counter wrapper for `IORING_OP_READFIXED` (opcode 4).
pub struct ReadFixedTelemetry {
    pub submitted: usize;
    pub completed: usize;
    pub errors: usize;
    pub bytes: u64;

    pub static fn fromAuditor(aud: RingAuditor): ReadFixedTelemetry {
        let s = aud.stats[4];
        return ReadFixedTelemetry { submitted: s.submitted, completed: s.completed, errors: s.errors, bytes: s.total_bytes };
    }

    pub static fn opcodeId(): u8 { return 4; }
    pub static fn opcodeLabel(): string { return opcodeNameById(4); }
    pub fn hasErrors(): bool { return _.errors > 0; }
    pub fn isIdle(): bool { return _.submitted == _.completed; }
}

/// Telemetry counter wrapper for `IORING_OP_WRITEFIXED` (opcode 5).
pub struct WriteFixedTelemetry {
    pub submitted: usize;
    pub completed: usize;
    pub errors: usize;
    pub bytes: u64;

    pub static fn fromAuditor(aud: RingAuditor): WriteFixedTelemetry {
        let s = aud.stats[5];
        return WriteFixedTelemetry { submitted: s.submitted, completed: s.completed, errors: s.errors, bytes: s.total_bytes };
    }

    pub static fn opcodeId(): u8 { return 5; }
    pub static fn opcodeLabel(): string { return opcodeNameById(5); }
    pub fn hasErrors(): bool { return _.errors > 0; }
    pub fn isIdle(): bool { return _.submitted == _.completed; }
}

/// Telemetry counter wrapper for `IORING_OP_POLLADD` (opcode 6).
pub struct PollAddTelemetry {
    pub submitted: usize;
    pub completed: usize;
    pub errors: usize;
    pub bytes: u64;

    pub static fn fromAuditor(aud: RingAuditor): PollAddTelemetry {
        let s = aud.stats[6];
        return PollAddTelemetry { submitted: s.submitted, completed: s.completed, errors: s.errors, bytes: s.total_bytes };
    }

    pub static fn opcodeId(): u8 { return 6; }
    pub static fn opcodeLabel(): string { return opcodeNameById(6); }
    pub fn hasErrors(): bool { return _.errors > 0; }
    pub fn isIdle(): bool { return _.submitted == _.completed; }
}

/// Telemetry counter wrapper for `IORING_OP_POLLREMOVE` (opcode 7).
pub struct PollRemoveTelemetry {
    pub submitted: usize;
    pub completed: usize;
    pub errors: usize;
    pub bytes: u64;

    pub static fn fromAuditor(aud: RingAuditor): PollRemoveTelemetry {
        let s = aud.stats[7];
        return PollRemoveTelemetry { submitted: s.submitted, completed: s.completed, errors: s.errors, bytes: s.total_bytes };
    }

    pub static fn opcodeId(): u8 { return 7; }
    pub static fn opcodeLabel(): string { return opcodeNameById(7); }
    pub fn hasErrors(): bool { return _.errors > 0; }
    pub fn isIdle(): bool { return _.submitted == _.completed; }
}

/// Telemetry counter wrapper for `IORING_OP_SYNCFILERANGE` (opcode 8).
pub struct SyncFileRangeTelemetry {
    pub submitted: usize;
    pub completed: usize;
    pub errors: usize;
    pub bytes: u64;

    pub static fn fromAuditor(aud: RingAuditor): SyncFileRangeTelemetry {
        let s = aud.stats[8];
        return SyncFileRangeTelemetry { submitted: s.submitted, completed: s.completed, errors: s.errors, bytes: s.total_bytes };
    }

    pub static fn opcodeId(): u8 { return 8; }
    pub static fn opcodeLabel(): string { return opcodeNameById(8); }
    pub fn hasErrors(): bool { return _.errors > 0; }
    pub fn isIdle(): bool { return _.submitted == _.completed; }
}

/// Telemetry counter wrapper for `IORING_OP_SENDMSG` (opcode 9).
pub struct SendMsgTelemetry {
    pub submitted: usize;
    pub completed: usize;
    pub errors: usize;
    pub bytes: u64;

    pub static fn fromAuditor(aud: RingAuditor): SendMsgTelemetry {
        let s = aud.stats[9];
        return SendMsgTelemetry { submitted: s.submitted, completed: s.completed, errors: s.errors, bytes: s.total_bytes };
    }

    pub static fn opcodeId(): u8 { return 9; }
    pub static fn opcodeLabel(): string { return opcodeNameById(9); }
    pub fn hasErrors(): bool { return _.errors > 0; }
    pub fn isIdle(): bool { return _.submitted == _.completed; }
}

/// Telemetry counter wrapper for `IORING_OP_RECVMSG` (opcode 10).
pub struct RecvMsgTelemetry {
    pub submitted: usize;
    pub completed: usize;
    pub errors: usize;
    pub bytes: u64;

    pub static fn fromAuditor(aud: RingAuditor): RecvMsgTelemetry {
        let s = aud.stats[10];
        return RecvMsgTelemetry { submitted: s.submitted, completed: s.completed, errors: s.errors, bytes: s.total_bytes };
    }

    pub static fn opcodeId(): u8 { return 10; }
    pub static fn opcodeLabel(): string { return opcodeNameById(10); }
    pub fn hasErrors(): bool { return _.errors > 0; }
    pub fn isIdle(): bool { return _.submitted == _.completed; }
}

/// Telemetry counter wrapper for `IORING_OP_TIMEOUT` (opcode 11).
pub struct TimeoutTelemetry {
    pub submitted: usize;
    pub completed: usize;
    pub errors: usize;
    pub bytes: u64;

    pub static fn fromAuditor(aud: RingAuditor): TimeoutTelemetry {
        let s = aud.stats[11];
        return TimeoutTelemetry { submitted: s.submitted, completed: s.completed, errors: s.errors, bytes: s.total_bytes };
    }

    pub static fn opcodeId(): u8 { return 11; }
    pub static fn opcodeLabel(): string { return opcodeNameById(11); }
    pub fn hasErrors(): bool { return _.errors > 0; }
    pub fn isIdle(): bool { return _.submitted == _.completed; }
}

/// Telemetry counter wrapper for `IORING_OP_TIMEOUTREMOVE` (opcode 12).
pub struct TimeoutRemoveTelemetry {
    pub submitted: usize;
    pub completed: usize;
    pub errors: usize;
    pub bytes: u64;

    pub static fn fromAuditor(aud: RingAuditor): TimeoutRemoveTelemetry {
        let s = aud.stats[12];
        return TimeoutRemoveTelemetry { submitted: s.submitted, completed: s.completed, errors: s.errors, bytes: s.total_bytes };
    }

    pub static fn opcodeId(): u8 { return 12; }
    pub static fn opcodeLabel(): string { return opcodeNameById(12); }
    pub fn hasErrors(): bool { return _.errors > 0; }
    pub fn isIdle(): bool { return _.submitted == _.completed; }
}

/// Telemetry counter wrapper for `IORING_OP_ACCEPT` (opcode 13).
pub struct AcceptTelemetry {
    pub submitted: usize;
    pub completed: usize;
    pub errors: usize;
    pub bytes: u64;

    pub static fn fromAuditor(aud: RingAuditor): AcceptTelemetry {
        let s = aud.stats[13];
        return AcceptTelemetry { submitted: s.submitted, completed: s.completed, errors: s.errors, bytes: s.total_bytes };
    }

    pub static fn opcodeId(): u8 { return 13; }
    pub static fn opcodeLabel(): string { return opcodeNameById(13); }
    pub fn hasErrors(): bool { return _.errors > 0; }
    pub fn isIdle(): bool { return _.submitted == _.completed; }
}

/// Telemetry counter wrapper for `IORING_OP_ASYNCCANCEL` (opcode 14).
pub struct AsyncCancelTelemetry {
    pub submitted: usize;
    pub completed: usize;
    pub errors: usize;
    pub bytes: u64;

    pub static fn fromAuditor(aud: RingAuditor): AsyncCancelTelemetry {
        let s = aud.stats[14];
        return AsyncCancelTelemetry { submitted: s.submitted, completed: s.completed, errors: s.errors, bytes: s.total_bytes };
    }

    pub static fn opcodeId(): u8 { return 14; }
    pub static fn opcodeLabel(): string { return opcodeNameById(14); }
    pub fn hasErrors(): bool { return _.errors > 0; }
    pub fn isIdle(): bool { return _.submitted == _.completed; }
}

/// Telemetry counter wrapper for `IORING_OP_LINKTIMEOUT` (opcode 15).
pub struct LinkTimeoutTelemetry {
    pub submitted: usize;
    pub completed: usize;
    pub errors: usize;
    pub bytes: u64;

    pub static fn fromAuditor(aud: RingAuditor): LinkTimeoutTelemetry {
        let s = aud.stats[15];
        return LinkTimeoutTelemetry { submitted: s.submitted, completed: s.completed, errors: s.errors, bytes: s.total_bytes };
    }

    pub static fn opcodeId(): u8 { return 15; }
    pub static fn opcodeLabel(): string { return opcodeNameById(15); }
    pub fn hasErrors(): bool { return _.errors > 0; }
    pub fn isIdle(): bool { return _.submitted == _.completed; }
}

/// Telemetry counter wrapper for `IORING_OP_CONNECT` (opcode 16).
pub struct ConnectTelemetry {
    pub submitted: usize;
    pub completed: usize;
    pub errors: usize;
    pub bytes: u64;

    pub static fn fromAuditor(aud: RingAuditor): ConnectTelemetry {
        let s = aud.stats[16];
        return ConnectTelemetry { submitted: s.submitted, completed: s.completed, errors: s.errors, bytes: s.total_bytes };
    }

    pub static fn opcodeId(): u8 { return 16; }
    pub static fn opcodeLabel(): string { return opcodeNameById(16); }
    pub fn hasErrors(): bool { return _.errors > 0; }
    pub fn isIdle(): bool { return _.submitted == _.completed; }
}

/// Telemetry counter wrapper for `IORING_OP_FALLOCATE` (opcode 17).
pub struct FallocateTelemetry {
    pub submitted: usize;
    pub completed: usize;
    pub errors: usize;
    pub bytes: u64;

    pub static fn fromAuditor(aud: RingAuditor): FallocateTelemetry {
        let s = aud.stats[17];
        return FallocateTelemetry { submitted: s.submitted, completed: s.completed, errors: s.errors, bytes: s.total_bytes };
    }

    pub static fn opcodeId(): u8 { return 17; }
    pub static fn opcodeLabel(): string { return opcodeNameById(17); }
    pub fn hasErrors(): bool { return _.errors > 0; }
    pub fn isIdle(): bool { return _.submitted == _.completed; }
}

/// Telemetry counter wrapper for `IORING_OP_OPENAT` (opcode 18).
pub struct OpenAtTelemetry {
    pub submitted: usize;
    pub completed: usize;
    pub errors: usize;
    pub bytes: u64;

    pub static fn fromAuditor(aud: RingAuditor): OpenAtTelemetry {
        let s = aud.stats[18];
        return OpenAtTelemetry { submitted: s.submitted, completed: s.completed, errors: s.errors, bytes: s.total_bytes };
    }

    pub static fn opcodeId(): u8 { return 18; }
    pub static fn opcodeLabel(): string { return opcodeNameById(18); }
    pub fn hasErrors(): bool { return _.errors > 0; }
    pub fn isIdle(): bool { return _.submitted == _.completed; }
}

/// Telemetry counter wrapper for `IORING_OP_CLOSE` (opcode 19).
pub struct CloseTelemetry {
    pub submitted: usize;
    pub completed: usize;
    pub errors: usize;
    pub bytes: u64;

    pub static fn fromAuditor(aud: RingAuditor): CloseTelemetry {
        let s = aud.stats[19];
        return CloseTelemetry { submitted: s.submitted, completed: s.completed, errors: s.errors, bytes: s.total_bytes };
    }

    pub static fn opcodeId(): u8 { return 19; }
    pub static fn opcodeLabel(): string { return opcodeNameById(19); }
    pub fn hasErrors(): bool { return _.errors > 0; }
    pub fn isIdle(): bool { return _.submitted == _.completed; }
}

/// Telemetry counter wrapper for `IORING_OP_FILESUPDATE` (opcode 20).
pub struct FilesUpdateTelemetry {
    pub submitted: usize;
    pub completed: usize;
    pub errors: usize;
    pub bytes: u64;

    pub static fn fromAuditor(aud: RingAuditor): FilesUpdateTelemetry {
        let s = aud.stats[20];
        return FilesUpdateTelemetry { submitted: s.submitted, completed: s.completed, errors: s.errors, bytes: s.total_bytes };
    }

    pub static fn opcodeId(): u8 { return 20; }
    pub static fn opcodeLabel(): string { return opcodeNameById(20); }
    pub fn hasErrors(): bool { return _.errors > 0; }
    pub fn isIdle(): bool { return _.submitted == _.completed; }
}

/// Telemetry counter wrapper for `IORING_OP_STATX` (opcode 21).
pub struct StatxTelemetry {
    pub submitted: usize;
    pub completed: usize;
    pub errors: usize;
    pub bytes: u64;

    pub static fn fromAuditor(aud: RingAuditor): StatxTelemetry {
        let s = aud.stats[21];
        return StatxTelemetry { submitted: s.submitted, completed: s.completed, errors: s.errors, bytes: s.total_bytes };
    }

    pub static fn opcodeId(): u8 { return 21; }
    pub static fn opcodeLabel(): string { return opcodeNameById(21); }
    pub fn hasErrors(): bool { return _.errors > 0; }
    pub fn isIdle(): bool { return _.submitted == _.completed; }
}

/// Telemetry counter wrapper for `IORING_OP_READ` (opcode 22).
pub struct ReadTelemetry {
    pub submitted: usize;
    pub completed: usize;
    pub errors: usize;
    pub bytes: u64;

    pub static fn fromAuditor(aud: RingAuditor): ReadTelemetry {
        let s = aud.stats[22];
        return ReadTelemetry { submitted: s.submitted, completed: s.completed, errors: s.errors, bytes: s.total_bytes };
    }

    pub static fn opcodeId(): u8 { return 22; }
    pub static fn opcodeLabel(): string { return opcodeNameById(22); }
    pub fn hasErrors(): bool { return _.errors > 0; }
    pub fn isIdle(): bool { return _.submitted == _.completed; }
}

/// Telemetry counter wrapper for `IORING_OP_WRITE` (opcode 23).
pub struct WriteTelemetry {
    pub submitted: usize;
    pub completed: usize;
    pub errors: usize;
    pub bytes: u64;

    pub static fn fromAuditor(aud: RingAuditor): WriteTelemetry {
        let s = aud.stats[23];
        return WriteTelemetry { submitted: s.submitted, completed: s.completed, errors: s.errors, bytes: s.total_bytes };
    }

    pub static fn opcodeId(): u8 { return 23; }
    pub static fn opcodeLabel(): string { return opcodeNameById(23); }
    pub fn hasErrors(): bool { return _.errors > 0; }
    pub fn isIdle(): bool { return _.submitted == _.completed; }
}

/// Telemetry counter wrapper for `IORING_OP_FADVISE` (opcode 24).
pub struct FadviseTelemetry {
    pub submitted: usize;
    pub completed: usize;
    pub errors: usize;
    pub bytes: u64;

    pub static fn fromAuditor(aud: RingAuditor): FadviseTelemetry {
        let s = aud.stats[24];
        return FadviseTelemetry { submitted: s.submitted, completed: s.completed, errors: s.errors, bytes: s.total_bytes };
    }

    pub static fn opcodeId(): u8 { return 24; }
    pub static fn opcodeLabel(): string { return opcodeNameById(24); }
    pub fn hasErrors(): bool { return _.errors > 0; }
    pub fn isIdle(): bool { return _.submitted == _.completed; }
}

/// Telemetry counter wrapper for `IORING_OP_MADVISE` (opcode 25).
pub struct MadviseTelemetry {
    pub submitted: usize;
    pub completed: usize;
    pub errors: usize;
    pub bytes: u64;

    pub static fn fromAuditor(aud: RingAuditor): MadviseTelemetry {
        let s = aud.stats[25];
        return MadviseTelemetry { submitted: s.submitted, completed: s.completed, errors: s.errors, bytes: s.total_bytes };
    }

    pub static fn opcodeId(): u8 { return 25; }
    pub static fn opcodeLabel(): string { return opcodeNameById(25); }
    pub fn hasErrors(): bool { return _.errors > 0; }
    pub fn isIdle(): bool { return _.submitted == _.completed; }
}

/// Telemetry counter wrapper for `IORING_OP_SEND` (opcode 26).
pub struct SendTelemetry {
    pub submitted: usize;
    pub completed: usize;
    pub errors: usize;
    pub bytes: u64;

    pub static fn fromAuditor(aud: RingAuditor): SendTelemetry {
        let s = aud.stats[26];
        return SendTelemetry { submitted: s.submitted, completed: s.completed, errors: s.errors, bytes: s.total_bytes };
    }

    pub static fn opcodeId(): u8 { return 26; }
    pub static fn opcodeLabel(): string { return opcodeNameById(26); }
    pub fn hasErrors(): bool { return _.errors > 0; }
    pub fn isIdle(): bool { return _.submitted == _.completed; }
}

/// Telemetry counter wrapper for `IORING_OP_RECV` (opcode 27).
pub struct RecvTelemetry {
    pub submitted: usize;
    pub completed: usize;
    pub errors: usize;
    pub bytes: u64;

    pub static fn fromAuditor(aud: RingAuditor): RecvTelemetry {
        let s = aud.stats[27];
        return RecvTelemetry { submitted: s.submitted, completed: s.completed, errors: s.errors, bytes: s.total_bytes };
    }

    pub static fn opcodeId(): u8 { return 27; }
    pub static fn opcodeLabel(): string { return opcodeNameById(27); }
    pub fn hasErrors(): bool { return _.errors > 0; }
    pub fn isIdle(): bool { return _.submitted == _.completed; }
}

/// Telemetry counter wrapper for `IORING_OP_OPENAT2` (opcode 28).
pub struct OpenAt2Telemetry {
    pub submitted: usize;
    pub completed: usize;
    pub errors: usize;
    pub bytes: u64;

    pub static fn fromAuditor(aud: RingAuditor): OpenAt2Telemetry {
        let s = aud.stats[28];
        return OpenAt2Telemetry { submitted: s.submitted, completed: s.completed, errors: s.errors, bytes: s.total_bytes };
    }

    pub static fn opcodeId(): u8 { return 28; }
    pub static fn opcodeLabel(): string { return opcodeNameById(28); }
    pub fn hasErrors(): bool { return _.errors > 0; }
    pub fn isIdle(): bool { return _.submitted == _.completed; }
}

/// Telemetry counter wrapper for `IORING_OP_EPOLLCTL` (opcode 29).
pub struct EpollCtlTelemetry {
    pub submitted: usize;
    pub completed: usize;
    pub errors: usize;
    pub bytes: u64;

    pub static fn fromAuditor(aud: RingAuditor): EpollCtlTelemetry {
        let s = aud.stats[29];
        return EpollCtlTelemetry { submitted: s.submitted, completed: s.completed, errors: s.errors, bytes: s.total_bytes };
    }

    pub static fn opcodeId(): u8 { return 29; }
    pub static fn opcodeLabel(): string { return opcodeNameById(29); }
    pub fn hasErrors(): bool { return _.errors > 0; }
    pub fn isIdle(): bool { return _.submitted == _.completed; }
}

/// Telemetry counter wrapper for `IORING_OP_SPLICE` (opcode 30).
pub struct SpliceTelemetry {
    pub submitted: usize;
    pub completed: usize;
    pub errors: usize;
    pub bytes: u64;

    pub static fn fromAuditor(aud: RingAuditor): SpliceTelemetry {
        let s = aud.stats[30];
        return SpliceTelemetry { submitted: s.submitted, completed: s.completed, errors: s.errors, bytes: s.total_bytes };
    }

    pub static fn opcodeId(): u8 { return 30; }
    pub static fn opcodeLabel(): string { return opcodeNameById(30); }
    pub fn hasErrors(): bool { return _.errors > 0; }
    pub fn isIdle(): bool { return _.submitted == _.completed; }
}

/// Telemetry counter wrapper for `IORING_OP_PROVIDEBUFFERS` (opcode 31).
pub struct ProvideBuffersTelemetry {
    pub submitted: usize;
    pub completed: usize;
    pub errors: usize;
    pub bytes: u64;

    pub static fn fromAuditor(aud: RingAuditor): ProvideBuffersTelemetry {
        let s = aud.stats[31];
        return ProvideBuffersTelemetry { submitted: s.submitted, completed: s.completed, errors: s.errors, bytes: s.total_bytes };
    }

    pub static fn opcodeId(): u8 { return 31; }
    pub static fn opcodeLabel(): string { return opcodeNameById(31); }
    pub fn hasErrors(): bool { return _.errors > 0; }
    pub fn isIdle(): bool { return _.submitted == _.completed; }
}

/// Telemetry counter wrapper for `IORING_OP_REMOVEBUFFERS` (opcode 32).
pub struct RemoveBuffersTelemetry {
    pub submitted: usize;
    pub completed: usize;
    pub errors: usize;
    pub bytes: u64;

    pub static fn fromAuditor(aud: RingAuditor): RemoveBuffersTelemetry {
        let s = aud.stats[32];
        return RemoveBuffersTelemetry { submitted: s.submitted, completed: s.completed, errors: s.errors, bytes: s.total_bytes };
    }

    pub static fn opcodeId(): u8 { return 32; }
    pub static fn opcodeLabel(): string { return opcodeNameById(32); }
    pub fn hasErrors(): bool { return _.errors > 0; }
    pub fn isIdle(): bool { return _.submitted == _.completed; }
}

/// Telemetry counter wrapper for `IORING_OP_TEE` (opcode 33).
pub struct TeeTelemetry {
    pub submitted: usize;
    pub completed: usize;
    pub errors: usize;
    pub bytes: u64;

    pub static fn fromAuditor(aud: RingAuditor): TeeTelemetry {
        let s = aud.stats[33];
        return TeeTelemetry { submitted: s.submitted, completed: s.completed, errors: s.errors, bytes: s.total_bytes };
    }

    pub static fn opcodeId(): u8 { return 33; }
    pub static fn opcodeLabel(): string { return opcodeNameById(33); }
    pub fn hasErrors(): bool { return _.errors > 0; }
    pub fn isIdle(): bool { return _.submitted == _.completed; }
}

/// Telemetry counter wrapper for `IORING_OP_SHUTDOWN` (opcode 34).
pub struct ShutdownTelemetry {
    pub submitted: usize;
    pub completed: usize;
    pub errors: usize;
    pub bytes: u64;

    pub static fn fromAuditor(aud: RingAuditor): ShutdownTelemetry {
        let s = aud.stats[34];
        return ShutdownTelemetry { submitted: s.submitted, completed: s.completed, errors: s.errors, bytes: s.total_bytes };
    }

    pub static fn opcodeId(): u8 { return 34; }
    pub static fn opcodeLabel(): string { return opcodeNameById(34); }
    pub fn hasErrors(): bool { return _.errors > 0; }
    pub fn isIdle(): bool { return _.submitted == _.completed; }
}

/// Telemetry counter wrapper for `IORING_OP_RENAMEAT` (opcode 35).
pub struct RenameAtTelemetry {
    pub submitted: usize;
    pub completed: usize;
    pub errors: usize;
    pub bytes: u64;

    pub static fn fromAuditor(aud: RingAuditor): RenameAtTelemetry {
        let s = aud.stats[35];
        return RenameAtTelemetry { submitted: s.submitted, completed: s.completed, errors: s.errors, bytes: s.total_bytes };
    }

    pub static fn opcodeId(): u8 { return 35; }
    pub static fn opcodeLabel(): string { return opcodeNameById(35); }
    pub fn hasErrors(): bool { return _.errors > 0; }
    pub fn isIdle(): bool { return _.submitted == _.completed; }
}

/// Telemetry counter wrapper for `IORING_OP_UNLINKAT` (opcode 36).
pub struct UnlinkAtTelemetry {
    pub submitted: usize;
    pub completed: usize;
    pub errors: usize;
    pub bytes: u64;

    pub static fn fromAuditor(aud: RingAuditor): UnlinkAtTelemetry {
        let s = aud.stats[36];
        return UnlinkAtTelemetry { submitted: s.submitted, completed: s.completed, errors: s.errors, bytes: s.total_bytes };
    }

    pub static fn opcodeId(): u8 { return 36; }
    pub static fn opcodeLabel(): string { return opcodeNameById(36); }
    pub fn hasErrors(): bool { return _.errors > 0; }
    pub fn isIdle(): bool { return _.submitted == _.completed; }
}

/// Telemetry counter wrapper for `IORING_OP_MKDIRAT` (opcode 37).
pub struct MkdirAtTelemetry {
    pub submitted: usize;
    pub completed: usize;
    pub errors: usize;
    pub bytes: u64;

    pub static fn fromAuditor(aud: RingAuditor): MkdirAtTelemetry {
        let s = aud.stats[37];
        return MkdirAtTelemetry { submitted: s.submitted, completed: s.completed, errors: s.errors, bytes: s.total_bytes };
    }

    pub static fn opcodeId(): u8 { return 37; }
    pub static fn opcodeLabel(): string { return opcodeNameById(37); }
    pub fn hasErrors(): bool { return _.errors > 0; }
    pub fn isIdle(): bool { return _.submitted == _.completed; }
}

/// Telemetry counter wrapper for `IORING_OP_SYMLINKAT` (opcode 38).
pub struct SymlinkAtTelemetry {
    pub submitted: usize;
    pub completed: usize;
    pub errors: usize;
    pub bytes: u64;

    pub static fn fromAuditor(aud: RingAuditor): SymlinkAtTelemetry {
        let s = aud.stats[38];
        return SymlinkAtTelemetry { submitted: s.submitted, completed: s.completed, errors: s.errors, bytes: s.total_bytes };
    }

    pub static fn opcodeId(): u8 { return 38; }
    pub static fn opcodeLabel(): string { return opcodeNameById(38); }
    pub fn hasErrors(): bool { return _.errors > 0; }
    pub fn isIdle(): bool { return _.submitted == _.completed; }
}

/// Telemetry counter wrapper for `IORING_OP_LINKAT` (opcode 39).
pub struct LinkAtTelemetry {
    pub submitted: usize;
    pub completed: usize;
    pub errors: usize;
    pub bytes: u64;

    pub static fn fromAuditor(aud: RingAuditor): LinkAtTelemetry {
        let s = aud.stats[39];
        return LinkAtTelemetry { submitted: s.submitted, completed: s.completed, errors: s.errors, bytes: s.total_bytes };
    }

    pub static fn opcodeId(): u8 { return 39; }
    pub static fn opcodeLabel(): string { return opcodeNameById(39); }
    pub fn hasErrors(): bool { return _.errors > 0; }
    pub fn isIdle(): bool { return _.submitted == _.completed; }
}

/// Telemetry counter wrapper for `IORING_OP_MSGRING` (opcode 40).
pub struct MsgRingTelemetry {
    pub submitted: usize;
    pub completed: usize;
    pub errors: usize;
    pub bytes: u64;

    pub static fn fromAuditor(aud: RingAuditor): MsgRingTelemetry {
        let s = aud.stats[40];
        return MsgRingTelemetry { submitted: s.submitted, completed: s.completed, errors: s.errors, bytes: s.total_bytes };
    }

    pub static fn opcodeId(): u8 { return 40; }
    pub static fn opcodeLabel(): string { return opcodeNameById(40); }
    pub fn hasErrors(): bool { return _.errors > 0; }
    pub fn isIdle(): bool { return _.submitted == _.completed; }
}

/// Telemetry counter wrapper for `IORING_OP_FSETXATTR` (opcode 41).
pub struct FsetXattrTelemetry {
    pub submitted: usize;
    pub completed: usize;
    pub errors: usize;
    pub bytes: u64;

    pub static fn fromAuditor(aud: RingAuditor): FsetXattrTelemetry {
        let s = aud.stats[41];
        return FsetXattrTelemetry { submitted: s.submitted, completed: s.completed, errors: s.errors, bytes: s.total_bytes };
    }

    pub static fn opcodeId(): u8 { return 41; }
    pub static fn opcodeLabel(): string { return opcodeNameById(41); }
    pub fn hasErrors(): bool { return _.errors > 0; }
    pub fn isIdle(): bool { return _.submitted == _.completed; }
}

/// Telemetry counter wrapper for `IORING_OP_SETXATTR` (opcode 42).
pub struct SetXattrTelemetry {
    pub submitted: usize;
    pub completed: usize;
    pub errors: usize;
    pub bytes: u64;

    pub static fn fromAuditor(aud: RingAuditor): SetXattrTelemetry {
        let s = aud.stats[42];
        return SetXattrTelemetry { submitted: s.submitted, completed: s.completed, errors: s.errors, bytes: s.total_bytes };
    }

    pub static fn opcodeId(): u8 { return 42; }
    pub static fn opcodeLabel(): string { return opcodeNameById(42); }
    pub fn hasErrors(): bool { return _.errors > 0; }
    pub fn isIdle(): bool { return _.submitted == _.completed; }
}

/// Telemetry counter wrapper for `IORING_OP_FGETXATTR` (opcode 43).
pub struct FgetXattrTelemetry {
    pub submitted: usize;
    pub completed: usize;
    pub errors: usize;
    pub bytes: u64;

    pub static fn fromAuditor(aud: RingAuditor): FgetXattrTelemetry {
        let s = aud.stats[43];
        return FgetXattrTelemetry { submitted: s.submitted, completed: s.completed, errors: s.errors, bytes: s.total_bytes };
    }

    pub static fn opcodeId(): u8 { return 43; }
    pub static fn opcodeLabel(): string { return opcodeNameById(43); }
    pub fn hasErrors(): bool { return _.errors > 0; }
    pub fn isIdle(): bool { return _.submitted == _.completed; }
}

/// Telemetry counter wrapper for `IORING_OP_GETXATTR` (opcode 44).
pub struct GetXattrTelemetry {
    pub submitted: usize;
    pub completed: usize;
    pub errors: usize;
    pub bytes: u64;

    pub static fn fromAuditor(aud: RingAuditor): GetXattrTelemetry {
        let s = aud.stats[44];
        return GetXattrTelemetry { submitted: s.submitted, completed: s.completed, errors: s.errors, bytes: s.total_bytes };
    }

    pub static fn opcodeId(): u8 { return 44; }
    pub static fn opcodeLabel(): string { return opcodeNameById(44); }
    pub fn hasErrors(): bool { return _.errors > 0; }
    pub fn isIdle(): bool { return _.submitted == _.completed; }
}

/// Telemetry counter wrapper for `IORING_OP_SOCKET` (opcode 45).
pub struct SocketTelemetry {
    pub submitted: usize;
    pub completed: usize;
    pub errors: usize;
    pub bytes: u64;

    pub static fn fromAuditor(aud: RingAuditor): SocketTelemetry {
        let s = aud.stats[45];
        return SocketTelemetry { submitted: s.submitted, completed: s.completed, errors: s.errors, bytes: s.total_bytes };
    }

    pub static fn opcodeId(): u8 { return 45; }
    pub static fn opcodeLabel(): string { return opcodeNameById(45); }
    pub fn hasErrors(): bool { return _.errors > 0; }
    pub fn isIdle(): bool { return _.submitted == _.completed; }
}

/// Telemetry counter wrapper for `IORING_OP_URINGCMD` (opcode 46).
pub struct UringCmdTelemetry {
    pub submitted: usize;
    pub completed: usize;
    pub errors: usize;
    pub bytes: u64;

    pub static fn fromAuditor(aud: RingAuditor): UringCmdTelemetry {
        let s = aud.stats[46];
        return UringCmdTelemetry { submitted: s.submitted, completed: s.completed, errors: s.errors, bytes: s.total_bytes };
    }

    pub static fn opcodeId(): u8 { return 46; }
    pub static fn opcodeLabel(): string { return opcodeNameById(46); }
    pub fn hasErrors(): bool { return _.errors > 0; }
    pub fn isIdle(): bool { return _.submitted == _.completed; }
}

/// Telemetry counter wrapper for `IORING_OP_SENDZC` (opcode 47).
pub struct SendZcTelemetry {
    pub submitted: usize;
    pub completed: usize;
    pub errors: usize;
    pub bytes: u64;

    pub static fn fromAuditor(aud: RingAuditor): SendZcTelemetry {
        let s = aud.stats[47];
        return SendZcTelemetry { submitted: s.submitted, completed: s.completed, errors: s.errors, bytes: s.total_bytes };
    }

    pub static fn opcodeId(): u8 { return 47; }
    pub static fn opcodeLabel(): string { return opcodeNameById(47); }
    pub fn hasErrors(): bool { return _.errors > 0; }
    pub fn isIdle(): bool { return _.submitted == _.completed; }
}

/// Telemetry counter wrapper for `IORING_OP_SENDMSGZC` (opcode 48).
pub struct SendMsgZcTelemetry {
    pub submitted: usize;
    pub completed: usize;
    pub errors: usize;
    pub bytes: u64;

    pub static fn fromAuditor(aud: RingAuditor): SendMsgZcTelemetry {
        let s = aud.stats[48];
        return SendMsgZcTelemetry { submitted: s.submitted, completed: s.completed, errors: s.errors, bytes: s.total_bytes };
    }

    pub static fn opcodeId(): u8 { return 48; }
    pub static fn opcodeLabel(): string { return opcodeNameById(48); }
    pub fn hasErrors(): bool { return _.errors > 0; }
    pub fn isIdle(): bool { return _.submitted == _.completed; }
}

/// Telemetry counter wrapper for `IORING_OP_READMULTI` (opcode 49).
pub struct ReadMultiTelemetry {
    pub submitted: usize;
    pub completed: usize;
    pub errors: usize;
    pub bytes: u64;

    pub static fn fromAuditor(aud: RingAuditor): ReadMultiTelemetry {
        let s = aud.stats[49];
        return ReadMultiTelemetry { submitted: s.submitted, completed: s.completed, errors: s.errors, bytes: s.total_bytes };
    }

    pub static fn opcodeId(): u8 { return 49; }
    pub static fn opcodeLabel(): string { return opcodeNameById(49); }
    pub fn hasErrors(): bool { return _.errors > 0; }
    pub fn isIdle(): bool { return _.submitted == _.completed; }
}

/// Telemetry counter wrapper for `IORING_OP_WAITID` (opcode 50).
pub struct WaitIdTelemetry {
    pub submitted: usize;
    pub completed: usize;
    pub errors: usize;
    pub bytes: u64;

    pub static fn fromAuditor(aud: RingAuditor): WaitIdTelemetry {
        let s = aud.stats[50];
        return WaitIdTelemetry { submitted: s.submitted, completed: s.completed, errors: s.errors, bytes: s.total_bytes };
    }

    pub static fn opcodeId(): u8 { return 50; }
    pub static fn opcodeLabel(): string { return opcodeNameById(50); }
    pub fn hasErrors(): bool { return _.errors > 0; }
    pub fn isIdle(): bool { return _.submitted == _.completed; }
}

/// Telemetry counter wrapper for `IORING_OP_FUTEXWAIT` (opcode 51).
pub struct FutexWaitTelemetry {
    pub submitted: usize;
    pub completed: usize;
    pub errors: usize;
    pub bytes: u64;

    pub static fn fromAuditor(aud: RingAuditor): FutexWaitTelemetry {
        let s = aud.stats[51];
        return FutexWaitTelemetry { submitted: s.submitted, completed: s.completed, errors: s.errors, bytes: s.total_bytes };
    }

    pub static fn opcodeId(): u8 { return 51; }
    pub static fn opcodeLabel(): string { return opcodeNameById(51); }
    pub fn hasErrors(): bool { return _.errors > 0; }
    pub fn isIdle(): bool { return _.submitted == _.completed; }
}

/// Telemetry counter wrapper for `IORING_OP_FUTEXWAKE` (opcode 52).
pub struct FutexWakeTelemetry {
    pub submitted: usize;
    pub completed: usize;
    pub errors: usize;
    pub bytes: u64;

    pub static fn fromAuditor(aud: RingAuditor): FutexWakeTelemetry {
        let s = aud.stats[52];
        return FutexWakeTelemetry { submitted: s.submitted, completed: s.completed, errors: s.errors, bytes: s.total_bytes };
    }

    pub static fn opcodeId(): u8 { return 52; }
    pub static fn opcodeLabel(): string { return opcodeNameById(52); }
    pub fn hasErrors(): bool { return _.errors > 0; }
    pub fn isIdle(): bool { return _.submitted == _.completed; }
}

/// Telemetry counter wrapper for `IORING_OP_FUTEXWAITV` (opcode 53).
pub struct FutexWaitVTelemetry {
    pub submitted: usize;
    pub completed: usize;
    pub errors: usize;
    pub bytes: u64;

    pub static fn fromAuditor(aud: RingAuditor): FutexWaitVTelemetry {
        let s = aud.stats[53];
        return FutexWaitVTelemetry { submitted: s.submitted, completed: s.completed, errors: s.errors, bytes: s.total_bytes };
    }

    pub static fn opcodeId(): u8 { return 53; }
    pub static fn opcodeLabel(): string { return opcodeNameById(53); }
    pub fn hasErrors(): bool { return _.errors > 0; }
    pub fn isIdle(): bool { return _.submitted == _.completed; }
}

/// Telemetry counter wrapper for `IORING_OP_FIXEDFDINSTALL` (opcode 54).
pub struct FixedFdInstallTelemetry {
    pub submitted: usize;
    pub completed: usize;
    pub errors: usize;
    pub bytes: u64;

    pub static fn fromAuditor(aud: RingAuditor): FixedFdInstallTelemetry {
        let s = aud.stats[54];
        return FixedFdInstallTelemetry { submitted: s.submitted, completed: s.completed, errors: s.errors, bytes: s.total_bytes };
    }

    pub static fn opcodeId(): u8 { return 54; }
    pub static fn opcodeLabel(): string { return opcodeNameById(54); }
    pub fn hasErrors(): bool { return _.errors > 0; }
    pub fn isIdle(): bool { return _.submitted == _.completed; }
}

/// Telemetry counter wrapper for `IORING_OP_FTRUNCATE` (opcode 55).
pub struct FtruncateTelemetry {
    pub submitted: usize;
    pub completed: usize;
    pub errors: usize;
    pub bytes: u64;

    pub static fn fromAuditor(aud: RingAuditor): FtruncateTelemetry {
        let s = aud.stats[55];
        return FtruncateTelemetry { submitted: s.submitted, completed: s.completed, errors: s.errors, bytes: s.total_bytes };
    }

    pub static fn opcodeId(): u8 { return 55; }
    pub static fn opcodeLabel(): string { return opcodeNameById(55); }
    pub fn hasErrors(): bool { return _.errors > 0; }
    pub fn isIdle(): bool { return _.submitted == _.completed; }
}

/// Telemetry counter wrapper for `IORING_OP_BIND` (opcode 56).
pub struct BindTelemetry {
    pub submitted: usize;
    pub completed: usize;
    pub errors: usize;
    pub bytes: u64;

    pub static fn fromAuditor(aud: RingAuditor): BindTelemetry {
        let s = aud.stats[56];
        return BindTelemetry { submitted: s.submitted, completed: s.completed, errors: s.errors, bytes: s.total_bytes };
    }

    pub static fn opcodeId(): u8 { return 56; }
    pub static fn opcodeLabel(): string { return opcodeNameById(56); }
    pub fn hasErrors(): bool { return _.errors > 0; }
    pub fn isIdle(): bool { return _.submitted == _.completed; }
}

/// Telemetry counter wrapper for `IORING_OP_LISTEN` (opcode 57).
pub struct ListenTelemetry {
    pub submitted: usize;
    pub completed: usize;
    pub errors: usize;
    pub bytes: u64;

    pub static fn fromAuditor(aud: RingAuditor): ListenTelemetry {
        let s = aud.stats[57];
        return ListenTelemetry { submitted: s.submitted, completed: s.completed, errors: s.errors, bytes: s.total_bytes };
    }

    pub static fn opcodeId(): u8 { return 57; }
    pub static fn opcodeLabel(): string { return opcodeNameById(57); }
    pub fn hasErrors(): bool { return _.errors > 0; }
    pub fn isIdle(): bool { return _.submitted == _.completed; }
}

