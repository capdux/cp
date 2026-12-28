# CP 标准库：形式化模型检测、并发线性一致性与差异测试 (`cap:verify`)

> 参考来源：`_ref/blood/pkg/verify`（MIT，anomalyco/blood）| 吸收日期：2026-12-28
> **模块路径**: `lib/verify/`
> **导入协议**: `import { ProofKind, FailureKind, StopReason, ExploreConfig, ExploreResult, exploreStateSpace, HistoryCall, LinearStepOut, LinearResult, checkLinearizable, DiffConfig, DiffReport, runDifferentialI64, runDifferentialBytes, BreakVerdict, assertBreaks, allMutantsCaught, ReachKind, ReachSite, ReachTracker, SwarmMask } from "cap:verify";`

---

## 一、 架构总览

`cap:verify` 全部采用 100% Pure Safe CP（Strict-RAII 0 违规）实现，与 `cap:test` 的属性测试/ShortLex 自动收缩（`ChoiceTape` / `shrinkChoices` / `cp1_` 复现 Token）无缝协同，覆盖系统编程中最高价值的四类自动化验证引擎：

1. **有限状态空间 BFS 模型检测（`exploreStateSpace`）**：有界深度/状态数 BFS 遍历状态机，自动检测安全不变量违规（`InvariantViolated`）与死锁（`Deadlock`），并重建最短反例动作序列 `witness_actions`。
2. **Wing–Gong 并发线性一致性检验（`checkLinearizable`）**：
   - 支持最多 64 次并发调用的历史记录（`HistoryCall`），含 `:info` 不确定返回调用（`is_indeterminate`）；
   - 自动检测畸形时间区间（`return_t < invoke_t` → `HistoryMalformed`），严格强制实时偏序与单客户端程序序，基于 `(done_mask, state)` 记忆化搜索求解合法顺序化路径或输出违规裁决。
3. **差异测试与失败优先变异门禁（`runDifferentialI64` / `runDifferentialBytes` / `assertBreaks` / `allMutantsCaught`）**：对比优化实现 `fast` 与参考真值 `oracle`，发现分歧后自动触发 ShortLex 最小化收缩并生成 `cp1_` 复现 Token；支持变异测试确认“注入的 bug 确实被门禁捕获”。
4. **Antithesis 风格可达性追踪与 Groce 群体掩码（`ReachTracker` / `SwarmMask`）**：支持 `expect`/`always`/`sometimes`/`reachable`/`hitUnreachable`/`maximize`/`minimize` 防空转假绿，配合 64-bit `SwarmMask` 驱动多样化模糊探索。

---

## 二、 快速示例

```typescript
import { ProofKind, HistoryCall, LinearStepOut, checkLinearizable, assertBreaks, BreakVerdict } from "cap:verify";

fn counterStep(state: i64, op: u32, arg: i64): LinearStepOut {
    if (op == 0) return LinearStepOut { valid: true, next_state: state + arg, expected_result: state + arg };
    return LinearStepOut { valid: true, next_state: state, expected_result: state };
}

pub fn demoVerify()! {
    const calls: [2]HistoryCall = [
        HistoryCall { id: 0, client_id: 1, op_kind: 0, arg: 1, result: 1, invoke_t: 0, return_t: 10, is_indeterminate: false },
        HistoryCall { id: 1, client_id: 2, op_kind: 1, arg: 0, result: 1, invoke_t: 5, return_t: 15, is_indeterminate: false },
    ];
    const res = checkLinearizable(&calls, 0, counterStep, 4096)?;
    // res.verdict == ProofKind.Proved
    const bv = assertBreaks("stale_read_mutant", ProofKind.Violated);
    // bv == BreakVerdict.Caught
}
```
