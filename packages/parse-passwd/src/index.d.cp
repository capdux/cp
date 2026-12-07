// Type definitions for CP

export class PasswdEntry {
    username: &[]u8,
    password: (&[]u8)?,
    uid: (&[]u8)?,
    gid: (&[]u8)?,
    gecos: (&[]u8)?,
    homedir: (&[]u8)?,
    shell: (&[]u8)?,
}

export fn parseUserLine(line: &[]u8): PasswdEntry?;
export fn parsePasswd(alloc: std.mem.Allocator, content: &[]u8): ![]PasswdEntry;
