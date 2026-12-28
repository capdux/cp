# CP 标准库：结构化并发原语与确定性虚拟时钟模拟 (`cap:conc`)

> 参考来源：`_ref/blood/docs/guide/concurrency.md` & `std/tasks`（MIT，anomalyco/blood）| 吸收日期：2026-12-28
> **模块路径**: `lib/conc/`
> **导入协议**: `import { CancelToken, CancelSource, TaskScope, RaceOutcome, racePair, withTimeoutMs, parForIndex, parForChunksI64, parMapI64, parReduceSumI64, SimEventKind, SimTimer, RaceSimVerdict, DeterministicClock, DeterministicScheduler } from "cap:conc";`

---

## 一、 架构总览

`cap:conc` 全部采用 100% Pure Safe CP（Strict-RAII 0 违规）实现，将底层 `spawn.cpu({ stack_size }) + task.join()` 升维为防线程泄漏的结构化并发与零抖动确定性仿真套件：

1. **层级取消令牌（`CancelSource` / `CancelToken`）**：基于原子 `u8` 标志的线程安全取消原语，支持父子级联取消与 `~init()` 自动释放。
2. **结构化任务作用域（`TaskScope`）**：支持并发上限 `max_concurrency` 与可配置线程栈 `stack_size`，`~init()` / `joinAll()` 退出时确定性等待全部子任务结束，杜绝孤儿线程。
3. **竞速与超时原语（`racePair` / `withTimeoutMs`）**：首胜者自动取消另一路并等待双方确定性 `join()` 回收资源，避免野指针或提前释放。
4. **并行分片数据计算（`parForIndex` / `parForChunksI64` / `parMapI64` / `parReduceSumI64`）**：基于原子工作窃取游标的无数据竞争分片并行（带 `chunk_len == 0` 防护与顺序保持）。
5. **确定性虚拟时钟与调度器（`DeterministicClock` / `DeterministicScheduler`）**：最小堆按 `(fire_at_ns, id)` 全序推进虚拟时间，测试超时/竞态/取消**零 OS `sleep`、微秒级完成、100% 确定性复现**。

---

## 二、 快速示例

```typescript
import { CancelSource, TaskScope, parMapI64, DeterministicScheduler } from "cap:conc";

pub fn demoConc()! {
    // 1. 零 sleep 确定性仿真 10 秒超时与竞速（实测 < 50us）
    let sched = DeterministicScheduler.init();
    const verdict = sched.simulateRace(2_000_000_000, 5_000_000_000, 10_000_000_000);
    // verdict.winner_index == 0, verdict.timed_out == false

    // 2. 并行保序映射
    const data: [4]i64 = [1, 2, 3, 4];
    let out = parMapI64(&data, 2, 2, fn(x: i64): i64 { return x * 10; })?;
    // out.items == [10, 20, 30, 40]
}
```
