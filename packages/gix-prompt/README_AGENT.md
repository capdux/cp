# gix-prompt@0.19.2 (Agent Quickref)

> Git-style terminal prompting with GIT_ASKPASS, SSH_ASKPASS, GIT_TERMINAL_PROMPT, and Unix TTY echo suppression | License: MIT OR Apache-2.0
> Import: `import { ... } from "gix-prompt";` | Full types: `src/index.d.cp`

## Functions
- `export fn pipe(fds: &mut [2]c_int): c_int;`
- `export fn fork(): c_int;`
- `export fn dup2(oldfd: c_int, newfd: c_int): c_int;`
- `export fn close(fd: c_int): c_int;`
- `export fn read(fd: c_int, buf: [*]u8!, count: usize): isize;`
- `export fn execvp(file: [*:0]&u8!, argv: [*]&[*:0]&u8!?!): c_int;`
- `export fn _exit(status: c_int): noreturn;`
- `export fn waitpid(pid: c_int, status: &mut c_int, options: c_int): c_int;`
- `export fn runAskpass(allocator: std.mem.Allocator, askpass: &[]u8, prompt: &[]u8): ([]u8)?;`
- `export fn ask(allocator: std.mem.Allocator, prompt: &[]u8, opts: Options): []u8 ! PromptError;`
- `export fn openly(allocator: std.mem.Allocator, prompt: &[]u8): []u8 ! PromptError;`
- `export fn securely(allocator: std.mem.Allocator, prompt: &[]u8): []u8 ! PromptError;`
