// cap/test/testPkgIoUring.cp — Comprehensive tests for io-uring package
import { test, expect } from "cap:test";
import {
    IoUring,
    IoUringBuilder,
    Fd,
    Fixed,
    TargetFd,
    Timespec,
    OpenHow,
    SubmitArgs,
    DestinationSlot,
    CancelBuilder,
    Napi,
    NapiTracking,
    SqueueFlags,
    SqeEntry,
    CqeEntry,
    cqeBufferSelect,
    cqeMore,
    Probe,
    Restriction,
    SKIP_FILE,
    OpNop,
    OpRead,
    OpWrite,
    OpAccept,
    OpSend,
    OpRecv,
    OpOpenAt,
    OpTimeout,
    OpFutexWait,
    IORING_OP_READ,
    IORING_OP_WRITE,
    IORING_OP_NOP,
    decodeCqeErrno,
    opcodeNameById,
    LinkedChainBuilder,
    ProvidedBufferPool,
    FixedBufferPool,
    BatchSubmitter,
    RingAuditor,
    ReadTelemetry,
    lookupX8664Layout,
    verifyX8664Offset,
    X86_64TargetAbi,
    X86_64IoUringSqeAbi,
    X86_64MmapSizing,
    lookupX86_64RegisterOp,
} from "io-uring";

test("io-uring: IoUringBuilder, SQ/CQ ring operations, opcodes, and CQE skip flag", () => {
    let builder = IoUringBuilder.new();
    builder.setupSqpoll(2000);
    builder.setupSingleIssuer();
    builder.setupCoopTaskrun();
    builder.setupCqsize(32);

    let ring = builder.build(8);
    defer ring.deinit();

    expect(ring.params.sqEntries() == 8).toBe(true);
    expect(ring.params.cqEntries() == 32).toBe(true);
    expect(ring.params.isSetupSqpoll()).toBe(true);
    expect(ring.params.isSetupSingleIssuer()).toBe(true);
    expect(ring.params.isFeatureSingleMmap()).toBe(true);
    expect(ring.params.isFeatureCqeSkip()).toBe(true);

    // Build and push OpNop, OpRead, OpWrite
    let nop = OpNop.withFd(Fd.new(-1));
    nop.setUserData(1001);
    expect(ring.pushSqe(nop.build())).toBe(true);

    let rd = OpRead.withFd(Fd.new(3));
    rd.setAddr(0x1000);
    rd.setLen(4096);
    rd.setOffset(0);
    rd.setUserData(1002);
    expect(ring.pushSqe(rd.build())).toBe(true);

    let wr = OpWrite.withFixed(Fixed.new(0));
    wr.setAddr(0x2000);
    wr.setLen(512);
    wr.setUserData(1003);
    wr.setFlags(SqueueFlags.skipSuccess());
    expect(ring.pushSqe(wr.build())).toBe(true);

    let submitted = ring.submit();
    expect(submitted == 3).toBe(true);

    // OpWrite had IOSQE_CQE_SKIP_SUCCESS, so only 2 CQEs should be emitted
    expect(ring.cq.len() == 2).toBe(true);
    if (c1 := ring.nextCqe()) {
        expect(c1.userData() == 1001).toBe(true);
        expect(c1.result() == 0).toBe(true);
    }
    if (c2 := ring.nextCqe()) {
        expect(c2.userData() == 1002).toBe(true);
        expect(c2.result() == 4096).toBe(true);
    }
    expect(ring.nextCqe() == null).toBe(true);
});

test("io-uring: Probe, Restrictions, FixedFileTable, ProvidedBufferPool, and LinkedChainBuilder", () => {
    let b = IoUringBuilder.new();
    b.setupRDisabled();
    let ring = b.build(16);
    defer ring.deinit();

    // Restrictions allowed while ring is disabled
    let rests: [2]Restriction = [
        Restriction.sqeOp(IORING_OP_NOP as u8),
        Restriction.sqeOp(IORING_OP_READ as u8),
    ];
    expect(ring.registerRestrictions(rests[0..2])).toBe(true);
    expect(ring.submit() == 0).toBe(true); // disabled
    ring.registerEnableRings();

    // Probe kernel support
    let probe = Probe.new();
    ring.registerProbe(*probe);
    expect(probe.isSupported(IORING_OP_READ as u8)).toBe(true);
    expect(probe.isSupported(IORING_OP_WRITE as u8)).toBe(true);

    // Fixed files registration and sparse update
    let init_fds: [3]i32 = [10, 11, 12];
    ring.registerFiles(init_fds[0..3]);
    expect(ring.fixed_files.len() == 3).toBe(true);
    let upd: [2]i32 = [SKIP_FILE, 22];
    expect(ring.registerFilesUpdate(0, upd[0..2]) == 1).toBe(true);
    expect(ring.fixed_files.get(0) == 10).toBe(true);
    expect(ring.fixed_files.get(1) == 22).toBe(true);

    // ProvidedBufferPool & CQE buffer select decoding
    let bpool = ProvidedBufferPool.new(7, 4);
    defer bpool.deinit();
    expect(bpool.addBuffer(0x4000, 1024, 42)).toBe(true);
    if (buf := bpool.acquireBuffer()) {
        expect(buf.bid() == 42).toBe(true);
        let cflags = ProvidedBufferPool.encodeCqeBufferFlags(buf.bid(), true);
        expect(cqeBufferSelect(cflags) == 42).toBe(true);
        expect(cqeMore(cflags)).toBe(true);
    }

    // LinkedChainBuilder
    let chain = LinkedChainBuilder.new(false);
    defer chain.deinit();
    let op1 = OpOpenAt.withFd(Fd.new(-100));
    op1.setUserData(1);
    let op2 = OpRead.withFd(Fd.new(3));
    op2.setLen(64);
    op2.setUserData(2);
    chain.push(op1.build());
    chain.push(op2.build());
    expect(chain.submitInto(*ring)).toBe(true);
    expect(ring.submit() == 2).toBe(true);

    // BatchSubmitter & FixedBufferPool
    let fbp = FixedBufferPool.new(4, 4096);
    defer fbp.deinit();
    let slot = fbp.checkout();
    expect(slot != null).toBe(true);
    expect(fbp.activeCount() == 1).toBe(true);
    if (s := slot) {
        expect(fbp.release(s)).toBe(true);
    }
    expect(fbp.activeCount() == 0).toBe(true);

    let batch = BatchSubmitter.new(2);
    defer batch.deinit();
    let n1 = OpNop.withFd(Fd.new(-1));
    expect(batch.enqueue(*ring, n1.build()) == 0).toBe(true);
    expect(batch.enqueue(*ring, n1.build()) == 2).toBe(true);
});

test("io-uring: multi-arch ABI layouts, errno decoding, telemetry, and types", () => {
    let abi = X86_64TargetAbi.current();
    expect(abi.nr_setup == 425).toBe(true);
    expect(abi.nr_enter == 426).toBe(true);
    expect(abi.nr_register == 427).toBe(true);
    expect(X86_64IoUringSqeAbi.sizeBytes() == 64).toBe(true);
    expect(X86_64IoUringSqeAbi.offsetOf("user_data") == 32).toBe(true);
    expect(verifyX8664Offset("io_uring_sqe", "user_data", 32)).toBe(true);
    expect(lookupX8664Layout("io_uring_cqe") != null).toBe(true);
    expect(lookupX86_64RegisterOp(8) != null).toBe(true);

    let sizing = X86_64MmapSizing.compute(64, 128, false, false);
    expect(sizing.sqes_bytes == 4096).toBe(true);
    expect(sizing.total_pages >= 3).toBe(true);

    // Errno decoding & opcode names
    if (e := decodeCqeErrno(-125)) {
        expect(e.name == "ECANCELED").toBe(true);
    } else {
        expect(false).toBe(true);
    }
    expect(opcodeNameById(IORING_OP_READ as u8) == "IORING_OP_READ").toBe(true);

    // Types & telemetry
    let ts = Timespec.fromSecNsec(1, 500000000);
    expect(ts.seconds() == 1).toBe(true);
    let args = SubmitArgs.new();
    args.withTimespec(ts);
    args.withMinWaitUsec(100);
    expect(args.has_timespec).toBe(true);

    let cb = CancelBuilder.userData(999);
    cb.all();
    expect(cb.user_data == 999).toBe(true);

    let aud = RingAuditor.new();
    defer aud.deinit();
    let rd = OpRead.withFd(Fd.new(4));
    rd.setLen(128);
    aud.recordSqe(rd.build());
    aud.recordCqe(IORING_OP_READ as u8, CqeEntry.new(0, 128, 0));
    let rt = ReadTelemetry.fromAuditor(aud);
    expect(rt.submitted == 1 && rt.completed == 1 && rt.bytes == 128).toBe(true);
});
