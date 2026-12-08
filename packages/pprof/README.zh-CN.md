[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# pprof

> 版本：`0.15.0` | 许可证：`Apache-2.0` | 类型声明：[src/index.d.cp](./src/index.d.cp)

CPU profiler with set-associative HashCounter/Collector, UnresolvedFrames/Frames, PerfMap resolver, FramePointer unwinder, Timer, ReportBuilder, Flamegraph SVG/folded output, Criterion integration, and Google pprof protobuf export reusing packages/pprof-format — pure CP port of crates.io/pprof

## 安装与导入

```bash
cap add pprof
```

```cp
import { example } from "pprof";
```

<!-- cap-source-attribution -->
## 上游来源与许可证说明

- **上游生态**：`crates.io` (`pprof@0.15.0`)，许可证：Apache-2.0
