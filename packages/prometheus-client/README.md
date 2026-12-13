[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# prometheus-client

> Version: `0.26.0` | License: `Apache-2.0 OR MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Official OpenMetrics & Prometheus client library: Counter, Gauge, Histogram, NativeHistogram, Info, StateSet, Summary, Exemplar, Family, Registry, OpenMetrics & Prometheus Text/Protobuf encoders — pure CP port of crates.io/prometheus-client

## Install & Import

```bash
cap add prometheus-client
```

```cp
import { encode } from "prometheus-client";
```

## Core Exported API

- `export fn encode(alloc: std.mem.Allocator, registry: &Registry): []u8 ! PrometheusError;`

<!-- cap-source-attribution -->
## Upstream Source & License

- **Upstream**: `crates.io` (`prometheus-client@0.26.0`) (https://github.com/prometheus/client_rust), License: Apache-2.0 OR MIT
