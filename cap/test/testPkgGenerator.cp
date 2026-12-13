// cap/test/testPkgGenerator.cp — Comprehensive tests for generator package
import { test, expect } from "cap:test";
import {
    DEFAULT_STACK_SIZE,
    Generator,
    LocalGenerator,
    Gn,
    GeneratorState,
    GeneratorScheduler,
    Scope,
    ScopeStatus,
    Error,
    errorName,
    Context,
    ContextStack,
    isGenerator,
    getLocalData,
    RegContext,
    Stack,
    StackPool,
    TargetArch,
    UnixSigInfo,
    UnixOverflowGuard,
    WindowsOverflowGuard,
    ExceptionRecord,
    WinContextX64,
    ExceptionPointers,
    WinThreadStackLimits,
    coSetPara,
    coGetYield,
    coYieldWith,
    RangeGenerator,
    MapGenerator,
    FilterGenerator,
    ChainGenerator,
    ZipGenerator,
    EnumerateGenerator,
    GeneratorPipe,
    auditAllTargetAbis,
    inspectStackHealth,
    makeCounter5Generator,
} from "generator";

fn fibStep(s: *Scope<i64, i64>): bool {
    const step = s.nextStep();
    if (step == 0) {
        s.yieldWith(0);
        return true;
    }
    if (step == 1) {
        s.yieldWith(1);
        return true;
    }
    if (step == 2) {
        s.yieldWith(1);
        return true;
    }
    if (step == 3) {
        s.yieldWith(2);
        return true;
    }
    if (step == 4) {
        s.yieldWith(3);
        return true;
    }
    if (step == 5) {
        s.yieldWith(5);
        return false;
    }
    s.done();
    return false;
}

fn echoStep(s: *Scope<i64, i64>): bool {
    const step = s.nextStep();
    const incoming = s.getYield() ?? 0;
    s.yieldWith(incoming * 10 + (step as i64));
    return step < 2;
}

fn doubleVal(x: i64): i64 {
    return x * 2;
}

fn isEven(x: i64): bool {
    return (x % 2) == 0;
}

test("generator: Gn.newScoped basic yield, resume, next, and collect", () => {
    expect(DEFAULT_STACK_SIZE == 4096).toBe(true);
    expect(isGenerator()).toBe(false);

    let g = Gn.newScoped(fibStep);
    defer g.deinit();

    expect(g.isDone()).toBe(false);
    expect(g.next() == 0).toBe(true);
    expect(g.next() == 1).toBe(true);
    expect(g.next() == 1).toBe(true);
    expect(g.next() == 2).toBe(true);
    expect(g.next() == 3).toBe(true);
    expect(g.next() == 5).toBe(true);
    expect(g.isDone()).toBe(true);
    expect(g.next() == null).toBe(true);
});

test("generator: bidirectional send / rawSend / setPara and cancel", () => {
    let g = Gn.newScopedLocal(echoStep);
    defer g.deinit();

    expect(g.isLocal()).toBe(true);
    expect(g.send(7) == 70).toBe(true);
    g.setPara(4);
    expect(g.resumeGen() == 41).toBe(true);
    expect(g.isDone()).toBe(false);
    g.cancel();
    expect(g.isDone()).toBe(true);
    expect(g.next() == null).toBe(true);
});

test("generator: stack sentinel tracking, StackPool, and overflow guards", () => {
    // Odd stack size enables exact sentinel tracking
    let stk = Stack.new(1025);
    defer stk.deinit();
    expect(stk.isExactTracking()).toBe(true);
    expect(stk.checkIntegrity()).toBe(true);

    const slot = stk.allocTopWords(16);
    expect(slot != null).toBe(true);
    const usage = stk.usage();
    expect(usage.exact).toBe(true);
    expect(usage.used_words >= 16).toBe(true);

    const health = inspectStackHealth(stk);
    expect(health.healthy).toBe(true);

    let pool = StackPool.new(4, 1024);
    defer pool.deinit();
    let s1 = pool.acquire();
    expect(pool.misses == 1).toBe(true);
    pool.release(move s1);
    expect(pool.cachedCount() == 1).toBe(true);
    let s2 = pool.acquire();
    expect(pool.hits == 1).toBe(true);
    s2.deinit();

    // Unix & Windows overflow guards
    let ctx = Context.new(42);
    ctx.setStackGuard(0x1000, 0x2000);
    let unix_guard = UnixOverflowGuard.install();
    const sig = UnixSigInfo.segfault(0x1500);
    const ures = unix_guard.handleSignal(sig, *ctx);
    expect(ures.handled).toBe(true);
    expect(ctx.overflowed).toBe(true);

    let ctx2 = Context.new(43);
    ctx2.setStackGuard(0x3000, 0x4000);
    let win_guard = WindowsOverflowGuard.install();
    let ptrs = ExceptionPointers.create(
        ExceptionRecord.guardPageViolation(0x401000, 0x3500),
        WinContextX64.zeroed(),
    );
    const limits = WinThreadStackLimits.new(0x8000, 0x4000, 0x3000);
    const wres = win_guard.handleException(*ptrs, *ctx2, limits);
    expect(wres.handled).toBe(true);
    expect(ctx2.overflowed).toBe(true);
});

test("generator: ContextStack coroutine local_data, co_set_para, and 10-target ABI audit", () => {
    let cs = ContextStack.new();
    defer cs.deinit();

    expect(cs.isGenerator()).toBe(false);
    let c = Context.new(10);
    c.setLocalData(0xABCD);
    * = cs.pushContext(c);
    expect(cs.isGenerator()).toBe(true);
    expect(cs.getLocalData() == 0xABCD).toBe(true);
    expect(coSetPara(*cs, 99)).toBe(true);
    expect(coGetYield(*cs) == 99).toBe(true);
    expect(coYieldWith(*cs, 123) == null).toBe(true);
    * = cs.popContext();
    expect(cs.isGenerator()).toBe(false);

    const audit = auditAllTargetAbis();
    expect(audit.allPassed()).toBe(true);
    expect(audit.passed_targets == 10).toBe(true);
});

test("generator: combinators (Range, Map, Filter, Chain, Pipe, Scheduler)", () => {
    let rng = RangeGenerator.new(0, 10, 2);
    let rvals = rng.collect();
    defer rvals.deinit();
    expect(rvals.len() == 5).toBe(true);
    expect(rvals.get(4) == 8).toBe(true);

    let mg = MapGenerator<i64>.new(makeCounter5Generator(), doubleVal);
    defer mg.deinit();
    let mvals = mg.collect();
    defer mvals.deinit();
    expect(mvals.len() == 5).toBe(true);
    expect(mvals.get(3) == 6).toBe(true);

    let fg = FilterGenerator<i64>.new(makeCounter5Generator(), isEven);
    defer fg.deinit();
    let fvals = fg.collect();
    defer fvals.deinit();
    expect(fvals.len() == 3).toBe(true);

    let pipe = GeneratorPipe<i64>.new();
    defer pipe.deinit();
    expect(pipe.send(11)).toBe(true);
    expect(pipe.send(22)).toBe(true);
    expect(pipe.recv() == 11).toBe(true);
    pipe.close();
    expect(pipe.send(33)).toBe(false);

    let sched = GeneratorScheduler.new();
    defer sched.deinit();
    * = sched.spawn(makeCounter5Generator());
    * = sched.spawn(Gn.newScoped(fibStep));
    let out = sched.runAll();
    defer out.deinit();
    expect(out.len() == 11).toBe(true);
    expect(errorName(Error.StackErr) == "StackErr").toBe(true);
});
