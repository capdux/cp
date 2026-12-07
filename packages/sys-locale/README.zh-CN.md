[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# sys-locale

> 版本：`0.3.2` | 许可证：`MIT OR Apache-2.0` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Obtain the current system or application BCP 47 locale(s) across Unix, Apple, Windows, Android — 1:1 port of crates.io/sys-locale

## 安装与导入

```bash
cap add sys-locale
```

```cp
import { getLocales } from "sys-locale";
```

## 核心导出 API

- `export fn getLocales(): LocaleList;`
- `export fn getLocale(): LocaleString?;`
- `export fn getLocaleOr(fallback: &[]u8): LocaleString;`

<!-- cap-source-attribution -->
## 上游来源与许可证说明

- **上游生态**：`crates.io` (`sys-locale@0.3.2`)，许可证：MIT OR Apache-2.0
