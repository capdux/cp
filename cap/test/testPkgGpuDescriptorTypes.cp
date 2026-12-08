import * as gdt from "../../packages/gpu-descriptor-types/src/index.cp";
import { print } from "cap:io";

pub fn main() !void {
    const f1 = gdt.DescriptorPoolCreateFlags.FREE_DESCRIPTOR_SET;
    const f2 = gdt.DescriptorPoolCreateFlags.UPDATE_AFTER_BIND;
    const both = f1.unionWith(f2);
    if (!both.contains(f1) or !both.contains(f2)) return error.FlagsUnionFailed;
    if (!both.intersect(f1).eql(f1)) return error.FlagsIntersectFailed;
    if (!gdt.DescriptorPoolCreateFlags.empty().isEmpty()) return error.EmptyFlagFailed;

    const c1 = gdt.DescriptorTotalCount{ .sampler = 4, .uniform_buffer = 8, .storage_buffer = 2 };
    const c2 = gdt.DescriptorTotalCount{ .sampled_image = 6, .uniform_buffer = 2 };
    if (c1.total() != 14) return error.TotalMismatch;
    const sum = c1.add(c2);
    if (sum.total() != 22 or sum.uniform_buffer != 10) return error.AddMismatch;

    const info = gdt.DescriptorPoolCreateInfo.init(sum, 16, both);
    if (info.max_sets != 16 or !info.flags.contains(f2)) return error.CreateInfoMismatch;

    print("testPkgGpuDescriptorTypes: ALL PASSED\n");
}
