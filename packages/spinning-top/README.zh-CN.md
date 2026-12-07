[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# spinning-top

> 版本：`0.4.0` | 许可证：`MIT OR Apache-2.0` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Simple atomic spinlocks (Mutex and RwLock with upgradable guards and exponential backoff) using std.atomic

## 安装与导入

```bash
cap add spinning-top
```

```cp
import { example } from "spinning-top";
```
