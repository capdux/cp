[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# tikv-jemalloc-ctl

> 版本：`0.8.0` | 许可证：`MIT/Apache-2.0` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Safe wrapper over jemalloc's control and introspection APIs: mallctl, MIBs, epoch, stats, stats_print, opt, arenas, profiling, and thread counters (ported from crates.io/tikv-jemalloc-ctl@0.8.0)

## 安装与导入

```bash
cap add tikv-jemalloc-ctl
```

```cp
import { example } from "tikv-jemalloc-ctl";
```
