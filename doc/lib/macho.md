# `cap:macho` — macOS/iOS Mach-O 32/64 与 Fat 通用二进制解析器

> 源码：[lib/macho/index.cp](file:///data/dev/cp/lib/macho/index.cp)  
> 定位：零堆分配、严格边界检查的 macOS / iOS Mach-O 32 位、64 位与 Universal Fat 二进制魔数、CPU 架构、文件类型及头部解析库（复用 Zig 0.17 `std.macho` 常量）。

## 核心导出

### 错误集与常量
- `MachoError`：输入截断、非法魔数或 Fat 切片索引越界错误集。
- 魔数常量：`MH_MAGIC`、`MH_CIGAM`、`MH_MAGIC_64`、`MH_CIGAM_64`、`FAT_MAGIC`、`FAT_CIGAM`、`FAT_MAGIC_64`、`FAT_CIGAM_64`。
- CPU 与文件类型：`CPU_TYPE_{X86,X86_64,ARM,ARM64}`、`MH_{OBJECT,EXECUTE,DYLIB,BUNDLE}`。
- 结构尺寸：`MACH_HEADER_32_SIZE` (`28`)、`MACH_HEADER_64_SIZE` (`32`)、`FAT_HEADER_SIZE` (`8`)、`FAT_ARCH_32_SIZE` (`20`)、`FAT_ARCH_64_SIZE` (`32`)。

### 数据结构与函数
- `MachoKind`：区分 32 位、64 位及 Fat 32/64 二进制种类。
- `FatArchInfo`：Universal Fat 单个架构切片的 CPU 类型、偏移与尺寸元数据。
- `MachoInfo`：解析后的 Mach-O 头部摘要，提供 `parseFatArch(bytes: []const u8, index: usize): FatArchInfo!`。
- 顶层函数：`parseMachoHeader(bytes: []const u8): MachoInfo!`、`isMacho(bytes: []const u8): bool`、`cpuTypeName(cpu_type: u32): []const u8`、`fileTypeName(file_type: u32): []const u8`。

## 最小示例

```typescript
import { isMacho, parseMachoHeader, cpuTypeName, fileTypeName } from "cap:macho";

pub fn inspectMacho(bytes: []const u8) {
    if (!isMacho(bytes)) return;
    if (info := parseMachoHeader(bytes) catch null) {
        @print("Mach-O cpu={s}, type={s}\n", cpuTypeName(info.cpu_type), fileTypeName(info.file_type));
    }
}
```
