[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# pprof

> Version: `0.15.0` | License: `Apache-2.0` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

CPU profiler with set-associative HashCounter/Collector, UnresolvedFrames/Frames, PerfMap resolver, FramePointer unwinder, Timer, ReportBuilder, Flamegraph SVG/folded output, Criterion integration, and Google pprof protobuf export reusing packages/pprof-format — pure CP port of crates.io/pprof

## Install & Import

```bash
cap add pprof
```

```cp
import { example } from "pprof";
```

<!-- cap-source-attribution -->
## Upstream Source & License

- **Upstream**: `crates.io` (`pprof@0.15.0`) (https://github.com/tikv/pprof-rs), License: Apache-2.0
