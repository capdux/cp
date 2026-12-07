[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# gix-ignore

> 版本：`0.25.0` | 许可证：`MIT OR Apache-2.0` | 类型声明：[src/index.d.cp](./src/index.d.cp)

A crate of the gitoxide project dealing .gitignore files

## 安装与导入

```bash
cap add gix-ignore
```

```cp
import { bomLen } from "gix-ignore";
```

## 核心导出 API

- `export enum Kind`
- `export fn bomLen(buf: &[]u8): usize;`
- `export fn truncateNonEscapedTrailingSpaces(buf: &[]u8): &[]u8;`
- `export fn parse(bytes: &[]u8, support_precious: bool): Lines;`
- `export fn patternMatchingRelativePath(list: &SearchList<Kind>, relative_path: &[]u8, basename_pos: usize?, is_dir: bool?, case: Case): Match?;`
- `export fn matchListRelativePath(list: &SearchList<Kind>, relative_path: &[]u8, basename_pos: usize?, is_dir: bool?, case: Case): Match?;`
- `export fn patternIdxMatchingRelativePath(list: &SearchList<Kind>, relative_path: &[]u8, basename_pos: usize?, is_dir: bool?, case: Case): usize?;`
