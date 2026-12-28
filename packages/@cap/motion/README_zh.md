# @cap/motion

100% 纯 Safe CP、零 FFI、零 `unsafe`、Strict-RAII 动效物理基础库，面向 `@cap/ui`、`CapSurf`、`@cappage/ui`、`CapEDA`、`CapBIM` 与 `@cap/opentui` 提供跨端零 OS 依赖的统一动效原语。

完整 1:1 移植自 `anomalyco/blood`（`pkg/motion`，MIT，commit `302a713fa5f2`），满足 `caps: []`、`allow_ffi: false`、`allow_unsafe: false`。

## 模块清单

| 文件 | 核心能力 |
| :--- | :--- |
| `src/ease.cp` | 解析缓动曲线 `Ease`（Pow2–Pow5、Expo、Circ、Back、CSS/AE 三次贝塞尔）、预设（`Ease.snap()`、`whip()`、`glide()`、`crisp()`、`exit()`）、闭式值与一阶导数 `easeEval`、`easeAt` 及纳秒时间窗（`curveWindow`、`snapWindow`、`whipWindow`）。 |
| `src/spring.cp` | 设计师弹簧模型 `Spring` / `Token`、`TAU`、`omega`、`zeta`、`flat`、状态值 `Value`（`rest`、`retarget`、`moving`、`advance`），以及覆盖欠阻尼 / 临界阻尼 / 过阻尼全区间的闭式解析弹簧 `Segment`（`segment`、`pose`、`sample`、`retargetAt`、C2 五次平滑收敛包络、`settleWithin`、`settleAfter`、`settling`、`MAX_SETTLE`）。 |
| `src/tokens.cp` | 12 组内置设计师弹簧动效令牌（`INSTANT`、`SNAP`、`SETTLE`、`REFLOW`、`GLIDE`、`MORPH`、`POP`、`DRIFT`、`SWIFT`、`LEAD`、`TRAIL`、`CAMERA`）与按名查询辅助。 |
| `src/odometer.cp` | 连续十进制数字滚轮里程表 `Odometer`（`OdometerWheel`、`OdometerFaces`），支持稳态零堆分配推进、进位级联延迟、Hermite 制动与减弱动态模式瞬时落位。 |
| `src/flow.cp` | 弧长度量路径 `Reach`（`Knot`、`Mark`、弦长切线三次插值、同钟分叉路由）与可逆脉冲时间坐标变换 `Pulse`（`FlowError`）。 |
| `src/index.cp` | `@cap/motion` 统一公开出口门面。 |

## 快速示例

```cp
import { POP, rest, retarget, advance, snapWindow } from "@cap/motion";

let s = POP.enter;
let v = rest(0.0);
retarget(*v, 100.0);
let still_moving = advance(*v, s, 1.0 / 60.0, 0.5);
let u = snapWindow(t_ns, start_ns, dur_ns);
```

## 开源许可

MIT — 源自 `anomalyco/blood`（`pkg/motion`，commit `302a713fa5f2`）。
