# `cap:coff` — Windows PE/COFF 二进制头与节表解析器

> 源码：[lib/coff/index.cp](file:///data/dev/cp/lib/coff/index.cp)  
> 定位：零堆分配、严格越界校验的 Windows PE32 / PE32+ 与 COFF 目标文件头、节表和目标架构解析库（复用 Zig 0.17 `std.coff` 常量与枚举）。

## 核心导出

### 错误集与常量
- `CoffError`：解析越界、魔数错误或节索引越界等错误集。
- `DOS_MAGIC` (`0x5A4D`)、`PE_SIGNATURE`、`PE_POINTER_OFFSET`、`COFF_HEADER_SIZE` (`20`)、`SECTION_HEADER_SIZE` (`40`)、`OPT_MAGIC_PE32`、`OPT_MAGIC_PE32_PLUS`。
- 架构与子系统：`Machine`、`Subsystem`、`MACHINE_{UNKNOWN,I386,AMD64,ARM,ARM64,RISCV64}`、`SUBSYSTEM_{UNKNOWN,NATIVE,WINDOWS_GUI,WINDOWS_CUI,EFI_APPLICATION}`、`FLAG_{EXECUTABLE_IMAGE,LARGE_ADDRESS_AWARE,DLL}`。

### 数据结构与方法
- `CoffHeader`：`isExecutable()`、`isDll()`、`isLargeAddressAware()`。
- `SectionHeader`：`nameLen()`、`nameEquals(expected)`、`isCode()`、`isExecutable()`、`isReadable()`、`isWritable()`。
- `PeInfo`：`sectionCount()`、`parseSection(bytes, index): SectionHeader!`。

### 顶层解析函数
- `parseCoffHeader(bytes: []const u8): CoffHeader!`
- `parseSectionHeader(bytes: []const u8, offset: usize): SectionHeader!`
- `parsePeHeader(bytes: []const u8): PeInfo!`
- `isPe(bytes: []const u8): bool`
- `machineName(code: u16): []const u8`
- `subsystemName(code: u16): []const u8`

## 最小示例

```typescript
import { isPe, parsePeHeader, machineName } from "cap:coff";

pub fn inspectPe(bytes: []const u8) {
    if (!isPe(bytes)) return;
    if (info := parsePeHeader(bytes) catch null) {
        const arch = machineName(info.coff.machine);
        @print("PE arch={s}, sections={d}\n", arch, info.sectionCount());
    }
}
```
