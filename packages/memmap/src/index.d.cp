// Type definitions for CP

export fn pageSize(): usize;
export fn pageOffset(addr: usize): usize;
export fn alignDownToPage(addr: usize): usize;
export fn alignUpToPage(size: usize): usize;
export fn validateRange(total_len: usize, offset: usize, len: usize): !void;
export fn getFdSize(fd: RawFd): !u64;
export fn openReadOnly(path: &[]u8): !RawFd;
export fn openReadWrite(path: &[]u8): !RawFd;
export fn closeFd(fd: RawFd);
export fn toWindowsPageProtect(prot: Protection, mode: MapMode): u32;
export fn toWindowsFileMapAccess(prot: Protection, mode: MapMode): u32;
