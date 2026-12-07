[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# prometheus-client

> 版本：`0.26.0` | 许可证：`Apache-2.0 OR MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Official OpenMetrics & Prometheus client library: Counter, Gauge, Histogram, NativeHistogram, Info, StateSet, Summary, Exemplar, Family, Registry, OpenMetrics & Prometheus Text/Protobuf encoders — pure CP port of crates.io/prometheus-client

## 安装与导入

```bash
cap add prometheus-client
```

```cp
import { encode } from "prometheus-client";
```

## 核心导出 API

- `export fn encode(alloc: std.mem.Allocator, registry: &Registry): []u8 ! PrometheusError;`

<!-- cap-source-attribution -->
## 上游来源与许可证说明

- **上游生态**：`crates.io` (`prometheus-client@0.26.0`)，许可证：Apache-2.0 OR MIT
