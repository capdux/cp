// cap/test/testPkgLoom.cp — Comprehensive tests for loom package
import { test, expect } from "cap:test";
import {
    VersionVec,
    Location,
    Ordering,
    Execution,
    AtomicBool,
    AtomicUsize,
    AtomicI32,
    LoomMutex,
    LoomRwLock,
    Condvar,
    Arc,
    WeakRef,
    mpscChannel,
    UnsafeCell,
    DataRaceReport,
    Track,
    LazyStatic,
    ModelBuilder,
    DporTrace,
    DporOpKind,
    Checkpoint,
    CooperativeScheduler,
    YieldNowFuture,
    BlockOnExecutor,
    ThreadBuilder,
    LocalKey,
    CoherenceChecker,
    Once,
    TreiberStack,
    BoundedRingQueue,
    Semaphore,
    CountDownLatch,
    SeqLock,
    runMessagePassingLitmus,
    runStoreBufferingLitmus,
    runLockOrderDeadlockLitmus,
    OneshotChannel,
    WatchChannel,
    WatchCursor,
    ChaseLevDeque,
    PhasedBarrier,
    Exchanger,
} from "loom";

test("loom: VersionVec causality, C11 Message Passing litmus (Release/Acquire vs Relaxed)", () => {
    let v1 = VersionVec.new();
    let v2 = VersionVec.new();
    * = v1.inc(0);
    * = v2.inc(1);
    expect(v1.isConcurrentWith(v2)).toBe(true);
    v2.join(v1);
    expect(v1.happensBefore(v2)).toBe(true);

    // Message Passing with Release/Acquire must be data-race-free
    let clean_rep = runMessagePassingLitmus(Ordering.Release, Ordering.Acquire);
    expect(clean_rep.permutations_explored > 0).toBe(true);
    expect(clean_rep.races_detected == 0).toBe(true);

    // Message Passing with Relaxed/Relaxed must detect a data race on UnsafeCell
    let race_rep = runMessagePassingLitmus(Ordering.Relaxed, Ordering.Relaxed);
    expect(race_rep.races_detected > 0).toBe(true);
});

test("loom: Store Buffering litmus, Lock-Order Deadlock detection, and DPOR conflict analysis", () => {
    let sb = runStoreBufferingLitmus(Ordering.SeqCst);
    defer sb.deinit();
    expect(sb.total_runs > 0).toBe(true);
    expect(sb.observed(0, 0)).toBe(false);

    let dl = runLockOrderDeadlockLitmus();
    expect(dl.deadlocks_detected > 0).toBe(true);

    let dpor = DporTrace.new();
    defer dpor.deinit();
    let va = VersionVec.new();
    * = va.inc(0);
    let vb = VersionVec.new();
    * = vb.inc(1);
    * = dpor.recordEvent(0, 1, DporOpKind.AtomicStore, va, Location.unknown());
    * = dpor.recordEvent(1, 1, DporOpKind.AtomicLoad, vb, Location.unknown());
    expect(dpor.analyzeConflicts() == 1).toBe(true);
    expect(dpor.totalPendingBacktracks() >= 1).toBe(true);
});

test("loom: Atomics, LoomMutex, LoomRwLock, Arc/Weak, MPSC, ChaseLevDeque, and Checkpoint roundtrip", () => {
    let mb = ModelBuilder.new();
    let exec = mb.createExecution();
    defer exec.deinit();

    let a_bool = AtomicBool.new(*exec, false);
    expect(a_bool.swap(*exec, true, Ordering.AcqRel)).toBe(false);
    expect(a_bool.load(*exec, Ordering.Acquire)).toBe(true);

    let a_i32 = AtomicI32.new(*exec, -10);
    expect(a_i32.fetchAdd(*exec, 15, Ordering.SeqCst) == -10).toBe(true);
    expect(a_i32.load(*exec, Ordering.SeqCst) == 5).toBe(true);

    // Arc + WeakRef
    let arc1 = Arc.new(*exec, 99);
    let weak = WeakRef.downgrade(*exec, arc1);
    expect(arc1.strongCount(exec) == 1).toBe(true);
    let upgraded = weak.upgrade(*exec);
    expect(upgraded != null).toBe(true);
    expect(arc1.strongCount(exec) == 2).toBe(true);
    expect(arc1.dropRef(*exec)).toBe(false);
    if (arc2 := upgraded) {
        expect(arc2.dropRef(*exec)).toBe(true);
    }
    expect(weak.upgrade(*exec) == null).toBe(true);
    weak.dropWeak(*exec);

    // MPSC channel
    let ch = mpscChannel(*exec);
    expect(ch.sender.sendValue(*exec, 777)).toBe(true);
    expect(ch.receiver.tryRecv(*exec) == 777).toBe(true);

    // TreiberStack & ChaseLevDeque
    let stack = TreiberStack.new(*exec);
    defer stack.deinit();
    expect(stack.push(*exec, 10)).toBe(true);
    expect(stack.push(*exec, 20)).toBe(true);
    expect(stack.pop(*exec) == 20).toBe(true);
    expect(stack.pop(*exec) == 10).toBe(true);

    let deque = ChaseLevDeque.new(*exec, 8);
    defer deque.deinit();
    expect(deque.push(*exec, 100)).toBe(true);
    expect(deque.push(*exec, 200)).toBe(true);
    let st = deque.steal(*exec);
    expect(st.value == 100).toBe(true);
    expect(deque.pop(*exec) == 200).toBe(true);

    // Once, Semaphore, SeqLock, Oneshot, Watch, Exchanger
    let once = Once.new(*exec);
    expect(once.beginInit(*exec)).toBe(true);
    once.finishInit(*exec);
    expect(once.isCompleted(*exec)).toBe(true);

    let sem = Semaphore.new(*exec, 2);
    expect(sem.tryAcquire(*exec, 2)).toBe(true);
    expect(sem.availablePermits(*exec) == 0).toBe(true);
    sem.release(*exec, 1);
    expect(sem.availablePermits(*exec) == 1).toBe(true);

    let sl = SeqLock.new(*exec, 1, 2);
    sl.write(*exec, 11, 22);
    let out_a: i64 = 0;
    let out_b: i64 = 0;
    expect(sl.tryRead(*exec, *out_a, *out_b)).toBe(true);
    expect(out_a == 11 && out_b == 22).toBe(true);

    let os = OneshotChannel.new(*exec);
    expect(os.sendValue(*exec, 555)).toBe(true);
    expect(os.tryRecv(*exec) == 555).toBe(true);

    let wc = WatchChannel.new(*exec, 1);
    let cur = WatchCursor.new(wc.currentVersion(*exec));
    expect(wc.sendValue(*exec, 42)).toBe(true);
    expect(cur.hasChanged(*exec, wc)).toBe(true);
    expect(cur.markAndRead(*exec, wc) == 42).toBe(true);

    // BlockOnExecutor + YieldNowFuture + Track leak check + Checkpoint
    let fut = YieldNowFuture.new();
    let driver = BlockOnExecutor.new(*exec, 10);
    expect(driver.driveYieldNow(*exec, *fut)).toBe(true);

    let tr = Track.new(*exec, 1, 123);
    expect(tr.dropTracked(*exec)).toBe(true);
    expect(exec.allocs.leakedCount() == 0).toBe(true);

    let cp = Checkpoint.capture(exec.path);
    defer cp.deinit();
    let encoded = cp.encodeToBytes();
    defer encoded.deinit();
    let decoded = Checkpoint.decodeFromBytes(encoded.data[0..encoded.len], 1000);
    defer decoded.deinit();
    expect(decoded.len() == cp.len()).toBe(true);

    // CoherenceChecker
    let cc = CoherenceChecker.new();
    defer cc.deinit();
    let c1 = VersionVec.new();
    * = c1.inc(0);
    let c2 = c1.clone();
    * = c2.inc(0);
    cc.recordWrite(0, 0, 1, Ordering.Release, c1);
    cc.recordRead(0, 0, 2, Ordering.Acquire, c2);
    expect(cc.verifyAll() == 0).toBe(true);
});
