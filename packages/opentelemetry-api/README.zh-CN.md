[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# opentelemetry-api

> 版本：`0.20.0` | 许可证：`Apache-2.0` | 类型声明：[src/index.d.cp](./src/index.d.cp)

OpenTelemetry API in pure CP: Trace (TraceId, SpanId, TraceState, SpanContext, Span, Tracer), Metrics (Counter, UpDownCounter, Histogram, Gauge, Meter), Logs (Severity, LogRecord, Logger), Baggage, Context, W3C Propagation, OrderMap, and Global Registry — port of crates.io/opentelemetry_api

## 安装与导入

```bash
cap add opentelemetry-api
```

```cp
import { example } from "opentelemetry-api";
```

<!-- cap-source-attribution -->
## 上游来源与许可证说明

- **上游生态**：`crates.io` (`opentelemetry_api@0.20.0`)（https://github.com/open-telemetry/opentelemetry-rust），许可证：Apache-2.0
