# `cap:spirv` — Vulkan/WebGPU SPIR-V 二进制头与指令流解析器

> 源码：[lib/spirv/index.cp](file:///data/dev/cp/lib/spirv/index.cp)  
> 定位：纯 CP、零堆分配、严格字对齐与越界检查的 Vulkan / WebGPU SPIR-V 着色器二进制头部解析与指令流迭代器。

## 核心导出

### 错误集与常量
- `SpirvError`：魔数不匹配、未按 4 字节字对齐、指令越界或操作数索引越界错误集。
- 魔数与头部：`SPIRV_MAGIC` (`0x07230203`)、`SPIRV_MAGIC_SWAPPED` (`0x03022307`)、`HEADER_SIZE` (`20`)、`HEADER_WORDS` (`5`)。
- 常用操作码常量：`OP_NOP`、`OP_SOURCE`、`OP_NAME`、`OP_EXTENSION`、`OP_EXT_INST_IMPORT`、`OP_MEMORY_MODEL`、`OP_ENTRY_POINT`、`OP_EXECUTION_MODE`、`OP_CAPABILITY`、`OP_TYPE_{VOID,BOOL,INT,FLOAT,VECTOR,FUNCTION}`、`OP_CONSTANT`、`OP_FUNCTION`、`OP_FUNCTION_END`、`OP_VARIABLE`、`OP_DECORATE`、`OP_LABEL`、`OP_RETURN`、`OP_RETURN_VALUE`。

### 数据结构与函数
- `SpirvHeader`：提供 `generatorId(): u16`、`generatorVersion(): u16` 及版本/边界/字节序元数据。
- `SpirvInst`：单条 SPIR-V 指令视图，提供 `readOperand(bytes: []const u8, is_big_endian: bool, operand_idx: usize): u32!`。
- `SpirvInstIter`：零堆指令流遍历器，提供 `init(bytes: []const u8, header: SpirvHeader)`、`hasNext(): bool`、`next(*_): SpirvInst!`。
- 顶层函数：`parseSpirvHeader(bytes: []const u8): SpirvHeader!`、`isSpirv(bytes: []const u8): bool`、`opName(opcode: u16): []const u8`。

## 最小示例

```typescript
import { isSpirv, parseSpirvHeader, SpirvInstIter, opName } from "cap:spirv";

pub fn inspectSpirv(bytes: []const u8) !void {
    if (!isSpirv(bytes)) return;
    const hdr = parseSpirvHeader(bytes)?;
    let it = SpirvInstIter.init(bytes, hdr);
    while (it.hasNext()) {
        const inst = it.next()?;
        @print("op={s}\n", opName(inst.opcode));
    }
}
```
