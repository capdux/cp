// con/test_stdlib.cp
import { print } from "std/io";
import { get_arena } from "std/mem";

fn main(): void? {
    // Testing standard library IO wrapper
    @print("Standard Library IO check: status={s}\n", "ok");

    // Testing memory management
    let arena = get_arena();
    let buf_ptr = arena.alloc(1024);
    
    __zig__ {
        std.debug.print("Allocated 1024 bytes at: {*}\n", .{buf_ptr});
    }

    arena.free();
}
