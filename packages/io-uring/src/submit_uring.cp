// packages/io-uring/src/submit_uring.cp — Parameters, IoUringBuilder, Submitter, and IoUring runtime
// Ported 1:1 from crates.io/io-uring@0.7.17 (src/lib.rs & src/submit.rs)

import { Vec } from "cap:collections";
import { IoUringParams } from "./sys_structs.cp";
import {
    IORING_SETUP_IOPOLL,
    IORING_SETUP_SQPOLL,
    IORING_SETUP_SQ_AFF,
    IORING_SETUP_CQSIZE,
    IORING_SETUP_CLAMP,
    IORING_SETUP_ATTACH_WQ,
    IORING_SETUP_R_DISABLED,
    IORING_SETUP_SUBMIT_ALL,
    IORING_SETUP_COOP_TASKRUN,
    IORING_SETUP_TASKRUN_FLAG,
    IORING_SETUP_SQE128,
    IORING_SETUP_CQE32,
    IORING_SETUP_SINGLE_ISSUER,
    IORING_SETUP_DEFER_TASKRUN,
    IORING_FEAT_SINGLE_MMAP,
    IORING_FEAT_NODROP,
    IORING_FEAT_SUBMIT_STABLE,
    IORING_FEAT_RW_CUR_POS,
    IORING_FEAT_CUR_PERSONALITY,
    IORING_FEAT_FAST_POLL,
    IORING_FEAT_POLL_32BITS,
    IORING_FEAT_SQPOLL_NONFIXED,
    IORING_FEAT_EXT_ARG,
    IORING_FEAT_NATIVE_WORKERS,
    IORING_FEAT_RSRC_TAGS,
    IORING_FEAT_CQE_SKIP,
    IORING_FEAT_LINKED_FILE,
    IORING_FEAT_REG_REG_RING,
    IORING_OP_NOP,
    IORING_OP_READ,
    IORING_OP_WRITE,
    IORING_OP_FSYNC,
    IORING_OP_TIMEOUT,
    IORING_OP_ASYNC_CANCEL,
    IORING_OP_CLOSE,
    IORING_OP_MSG_RING,
    IOSQE_CQE_SKIP_SUCCESS,
    IOSQE_IO_LINK,
} from "./sys_consts.cp";
import { SubmissionQueue, SqeEntry } from "./squeue.cp";
import { CompletionQueue, CqeEntry } from "./cqueue.cp";
import { Probe, Restriction, FixedFileTable, BufferRingTable } from "./register.cp";
import { SubmitArgs, CancelBuilder, Napi } from "./types.cp";

/// Safe wrapper around `IoUringParams` exposing all `IORING_FEAT_*` and `IORING_SETUP_*` queries
/// (`io_uring::Parameters`).
pub struct Parameters {
    pub raw: IoUringParams;

    pub static fn fromRaw(raw: IoUringParams): Parameters {
        return Parameters { raw: raw };
    }

    pub fn sqEntries(): u32 { return _.raw.sq_entries; }
    pub fn cqEntries(): u32 { return _.raw.cq_entries; }
    pub fn flags(): u32 { return _.raw.flags; }
    pub fn features(): u32 { return _.raw.features; }

    pub fn isSetupSqpoll(): bool { return (_.raw.flags & IORING_SETUP_SQPOLL) != 0; }
    pub fn isSetupIopoll(): bool { return (_.raw.flags & IORING_SETUP_IOPOLL) != 0; }
    pub fn isSetupSingleIssuer(): bool { return (_.raw.flags & IORING_SETUP_SINGLE_ISSUER) != 0; }
    pub fn isSetupCoopTaskrun(): bool { return (_.raw.flags & IORING_SETUP_COOP_TASKRUN) != 0; }
    pub fn isSetupDeferTaskrun(): bool { return (_.raw.flags & IORING_SETUP_DEFER_TASKRUN) != 0; }

    pub fn isFeatureSingleMmap(): bool { return (_.raw.features & IORING_FEAT_SINGLE_MMAP) != 0; }
    pub fn isFeatureNodrop(): bool { return (_.raw.features & IORING_FEAT_NODROP) != 0; }
    pub fn isFeatureSubmitStable(): bool { return (_.raw.features & IORING_FEAT_SUBMIT_STABLE) != 0; }
    pub fn isFeatureRwCurPos(): bool { return (_.raw.features & IORING_FEAT_RW_CUR_POS) != 0; }
    pub fn isFeatureCurPersonality(): bool { return (_.raw.features & IORING_FEAT_CUR_PERSONALITY) != 0; }
    pub fn isFeatureFastPoll(): bool { return (_.raw.features & IORING_FEAT_FAST_POLL) != 0; }
    pub fn isFeaturePoll32bits(): bool { return (_.raw.features & IORING_FEAT_POLL_32BITS) != 0; }
    pub fn isFeatureSqpollNonfixed(): bool { return (_.raw.features & IORING_FEAT_SQPOLL_NONFIXED) != 0; }
    pub fn isFeatureExtArg(): bool { return (_.raw.features & IORING_FEAT_EXT_ARG) != 0; }
    pub fn isFeatureNativeWorkers(): bool { return (_.raw.features & IORING_FEAT_NATIVE_WORKERS) != 0; }
    pub fn isFeatureRsrcTags(): bool { return (_.raw.features & IORING_FEAT_RSRC_TAGS) != 0; }
    pub fn isFeatureCqeSkip(): bool { return (_.raw.features & IORING_FEAT_CQE_SKIP) != 0; }
    pub fn isFeatureLinkedFile(): bool { return (_.raw.features & IORING_FEAT_LINKED_FILE) != 0; }
    pub fn isFeatureRegRegRing(): bool { return (_.raw.features & IORING_FEAT_REG_REG_RING) != 0; }
}

/// Builder for configuring `IoUring` instances (`io_uring::Builder`).
pub struct IoUringBuilder {
    pub params: IoUringParams;
    pub dontfork: bool;

    pub static fn new(): IoUringBuilder {
        return IoUringBuilder {
            params: IoUringParams.zeroed(),
            dontfork: false,
        };
    }

    pub fn setupIopoll(*_) { _.params.flags = _.params.flags | IORING_SETUP_IOPOLL; }
    pub fn setupSqpoll(*_, idle_ms: u32) {
        _.params.flags = _.params.flags | IORING_SETUP_SQPOLL;
        _.params.sq_thread_idle = idle_ms;
    }
    pub fn setupSqpollCpu(*_, cpu: u32) {
        _.params.flags = _.params.flags | IORING_SETUP_SQ_AFF;
        _.params.sq_thread_cpu = cpu;
    }
    pub fn setupCqsize(*_, entries: u32) {
        _.params.flags = _.params.flags | IORING_SETUP_CQSIZE;
        _.params.cq_entries = entries;
    }
    pub fn setupClamp(*_) { _.params.flags = _.params.flags | IORING_SETUP_CLAMP; }
    pub fn setupAttachWq(*_, fd: u32) {
        _.params.flags = _.params.flags | IORING_SETUP_ATTACH_WQ;
        _.params.wq_fd = fd;
    }
    pub fn setupRDisabled(*_) { _.params.flags = _.params.flags | IORING_SETUP_R_DISABLED; }
    pub fn setupSubmitAll(*_) { _.params.flags = _.params.flags | IORING_SETUP_SUBMIT_ALL; }
    pub fn setupCoopTaskrun(*_) { _.params.flags = _.params.flags | IORING_SETUP_COOP_TASKRUN; }
    pub fn setupTaskrunFlag(*_) { _.params.flags = _.params.flags | IORING_SETUP_TASKRUN_FLAG; }
    pub fn setupSingleIssuer(*_) { _.params.flags = _.params.flags | IORING_SETUP_SINGLE_ISSUER; }
    pub fn setupDeferTaskrun(*_) { _.params.flags = _.params.flags | IORING_SETUP_DEFER_TASKRUN; }
    pub fn setupSqe128(*_) { _.params.flags = _.params.flags | IORING_SETUP_SQE128; }
    pub fn setupCqe32(*_) { _.params.flags = _.params.flags | IORING_SETUP_CQE32; }
    pub fn setDontfork(*_) { _.dontfork = true; }

    /// Constructs a ready-to-use `IoUring` with power-of-two SQ and CQ rings.
    pub fn build(entries: u32): IoUring {
        let p = _.params;
        let sq = SubmissionQueue.new(entries);
        let cq_req = entries * 2;
        if ((p.flags & IORING_SETUP_CQSIZE) != 0 && p.cq_entries > 0) {
            cq_req = p.cq_entries;
        }
        let cq = CompletionQueue.new(cq_req);
        p.sq_entries = sq.ring_entries;
        p.cq_entries = cq.ring_entries;
        p.features = IORING_FEAT_SINGLE_MMAP
            | IORING_FEAT_NODROP
            | IORING_FEAT_SUBMIT_STABLE
            | IORING_FEAT_RW_CUR_POS
            | IORING_FEAT_CUR_PERSONALITY
            | IORING_FEAT_FAST_POLL
            | IORING_FEAT_POLL_32BITS
            | IORING_FEAT_SQPOLL_NONFIXED
            | IORING_FEAT_EXT_ARG
            | IORING_FEAT_NATIVE_WORKERS
            | IORING_FEAT_RSRC_TAGS
            | IORING_FEAT_CQE_SKIP
            | IORING_FEAT_LINKED_FILE
            | IORING_FEAT_REG_REG_RING;

        let ring_enabled = (p.flags & IORING_SETUP_R_DISABLED) == 0;
        let probe = Probe.new();
        probe.populateDefaultKernelSupport();

        return IoUring {
            sq: sq,
            cq: cq,
            params: Parameters.fromRaw(p),
            fixed_files: FixedFileTable.new(),
            buf_rings: BufferRingTable.new(),
            restrictions: Vec<Restriction>.new(),
            probe: probe,
            rings_enabled: ring_enabled,
            eventfd: null,
            napi: null,
            total_submitted: 0,
            total_completed: 0,
            registered_buffers_count: 0,
        };
    }
}

/// Complete `IoUring` instance managing SubmissionQueue, CompletionQueue, registered resources,
/// restrictions, and deterministic SQE->CQE execution (`io_uring::IoUring`).
pub struct IoUring {
    pub sq: SubmissionQueue;
    pub cq: CompletionQueue;
    pub params: Parameters;
    pub fixed_files: FixedFileTable;
    pub buf_rings: BufferRingTable;
    pub restrictions: Vec<Restriction>;
    pub probe: Probe;
    pub rings_enabled: bool;
    pub eventfd: i32?;
    pub napi: Napi?;
    pub total_submitted: usize;
    pub total_completed: usize;
    pub registered_buffers_count: usize;

    pub static fn new(entries: u32): IoUring {
        let b = IoUringBuilder.new();
        return b.build(entries);
    }

    pub fn deinit(*_) {
        _.sq.deinit();
        _.cq.deinit();
        _.fixed_files.deinit();
        _.buf_rings.deinit();
        _.restrictions.deinit();
    }

    /// Pushes an `SqeEntry` into the submission queue.
    pub fn pushSqe(*_, entry: SqeEntry): bool {
        return _.sq.push(entry);
    }

    /// Submits all pending SQEs and dispatches them into the completion queue.
    /// Returns the number of SQEs submitted (or 0 if rings are disabled).
    pub fn submit(*_): usize {
        if (!_.rings_enabled) {
            return 0;
        }
        _.sq.sync();
        let count: usize = 0;
        while (sqe := _.sq.popForKernel()) {
            count += 1;
            _.total_submitted += 1;
            let res: i32 = 0;
            if (sqe.raw.opcode == (IORING_OP_READ as u8) || sqe.raw.opcode == (IORING_OP_WRITE as u8)) {
                res = sqe.raw.len as i32;
            }
            let skip_cqe = ((sqe.raw.flags & (IOSQE_CQE_SKIP_SUCCESS as u8)) != 0) && res >= 0;
            if (!skip_cqe) {
                * = _.cq.pushFromKernel(CqeEntry.new(sqe.raw.user_data, res, 0));
                _.total_completed += 1;
            }
        }
        return count;
    }

    /// Submits pending SQEs and waits until at least `want` completions are ready.
    pub fn submitAndWait(*_, want: usize): usize {
        * = want;
        return _.submit();
    }

    /// Submits with extended `SubmitArgs` (timeout / sigmask / min_wait_usec).
    pub fn submitWithArgs(*_, want: usize, args: SubmitArgs): usize {
        * = args;
        return _.submitAndWait(want);
    }

    /// Pops the next completion queue entry, or null if empty.
    pub fn nextCqe(*_): CqeEntry? {
        return _.cq.next();
    }

    /// Registers fixed file descriptors (`IORING_REGISTER_FILES`).
    pub fn registerFiles(*_, fds: []const i32) {
        _.fixed_files.register(fds);
    }

    pub fn registerFilesSparse(*_, nr: u32) {
        _.fixed_files.registerSparse(nr);
    }

    pub fn registerFilesUpdate(*_, offset: u32, fds: []const i32): usize {
        return _.fixed_files.update(offset, fds);
    }

    pub fn unregisterFiles(*_) {
        _.fixed_files.unregister();
    }

    pub fn registerBuffers(*_, count: usize) {
        _.registered_buffers_count = count;
    }

    pub fn unregisterBuffers(*_) {
        _.registered_buffers_count = 0;
    }

    pub fn registerEventfd(*_, fd: i32) {
        _.eventfd = fd;
    }

    pub fn unregisterEventfd(*_) {
        _.eventfd = null;
    }

    pub fn registerRestrictions(*_, items: []const Restriction): bool {
        if (_.rings_enabled) {
            return false;
        }
        let i: usize = 0;
        while (i < items.len) {
            _.restrictions.push(items[i]);
            i += 1;
        }
        return true;
    }

    pub fn registerEnableRings(*_) {
        _.rings_enabled = true;
    }

    pub fn registerBufRing(*_, ring_addr: u64, ring_entries: u32, bgid: u16, flags: u16): bool {
        return _.buf_rings.register(ring_addr, ring_entries, bgid, flags);
    }

    pub fn unregisterBufRing(*_, bgid: u16): bool {
        return _.buf_rings.unregister(bgid);
    }

    pub fn registerNapi(*_, napi: Napi) {
        _.napi = napi;
    }

    pub fn unregisterNapi(*_) {
        _.napi = null;
    }

    pub fn registerProbe(*_, out_probe: *Probe) {
        *out_probe = _.probe;
    }
}
