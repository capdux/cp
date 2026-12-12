[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# cranelift-frontend

> 版本：`0.138.1` | 许可证：`Apache-2.0 WITH LLVM-exception` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Cranelift IR frontend library: FunctionBuilder, Braun et al. SSA construction with block sealing, Switch lowering (binary search + jump tables), Variable, and GC safepoint liveness & spilling

## 安装与导入

```bash
cap add cranelift-frontend
```

```cp
import { example } from "cranelift-frontend";
```

<!-- cap-source-attribution -->
## 上游来源与许可证说明

- **上游生态**：`crates.io` (`cranelift-frontend@0.138.1`)，许可证：Apache-2.0 WITH LLVM-exception
