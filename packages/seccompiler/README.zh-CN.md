[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# seccompiler

> 版本：`0.5.0` | 许可证：`Apache-2.0 OR BSD-3-Clause` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Linux seccomp-BPF policy compiler supporting TargetArch (x86_64, aarch64, riscv64), full Linux 6.12 syscall tables, 32/64-bit SeccompCondition/SeccompRule/SeccompFilter cBPF codegen, JSON policy frontend, binary serialization, and cBPF VM evaluator — pure CP port of crates.io/seccompiler

## 安装与导入

```bash
cap add seccompiler
```

```cp
import { example } from "seccompiler";
```

<!-- cap-source-attribution -->
## 上游来源与许可证说明

- **上游生态**：`crates.io` (`seccompiler@0.5.0`)，许可证：Apache-2.0 OR BSD-3-Clause
