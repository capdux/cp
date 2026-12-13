// packages/generator/src/windows_bindings.cp — Windows VirtualAlloc, VEH, TEB, and CONTEXT bindings
// Ported 1:1 from crates.io/generator@0.8.13 (src/stack/windows_bindings.rs & src/stack/windows.rs)

/// Windows memory allocation type flags.
pub const WIN_MEM_COMMIT: u32 = 0x00001000;
pub const WIN_MEM_RESERVE: u32 = 0x00002000;
pub const WIN_MEM_RESET: u32 = 0x00080000;
pub const WIN_MEM_RESET_UNDO: u32 = 0x01000000;
pub const WIN_MEM_LARGE_PAGES: u32 = 0x20000000;
pub const WIN_MEM_PHYSICAL: u32 = 0x00400000;
pub const WIN_MEM_TOP_DOWN: u32 = 0x00100000;
pub const WIN_MEM_DECOMMIT: u32 = 0x00004000;
pub const WIN_MEM_RELEASE: u32 = 0x00008000;

/// Windows memory page protection constants.
pub const WIN_PAGE_NOACCESS: u32 = 0x01;
pub const WIN_PAGE_READONLY: u32 = 0x02;
pub const WIN_PAGE_READWRITE: u32 = 0x04;
pub const WIN_PAGE_WRITECOPY: u32 = 0x08;
pub const WIN_PAGE_EXECUTE: u32 = 0x10;
pub const WIN_PAGE_EXECUTE_READ: u32 = 0x20;
pub const WIN_PAGE_EXECUTE_READWRITE: u32 = 0x40;
pub const WIN_PAGE_EXECUTE_WRITECOPY: u32 = 0x80;
pub const WIN_PAGE_GUARD: u32 = 0x100;
pub const WIN_PAGE_NOCACHE: u32 = 0x200;
pub const WIN_PAGE_WRITECOMBINE: u32 = 0x400;

/// Windows SEH / VEH exception status codes.
pub const STATUS_ACCESS_VIOLATION: u32 = 0xC0000005;
pub const STATUS_DATATYPE_MISALIGNMENT: u32 = 0x80000002;
pub const STATUS_BREAKPOINT: u32 = 0x80000003;
pub const STATUS_SINGLE_STEP: u32 = 0x80000004;
pub const STATUS_ARRAY_BOUNDS_EXCEEDED: u32 = 0xC000008C;
pub const STATUS_FLT_DENORMAL_OPERAND: u32 = 0xC000008D;
pub const STATUS_FLT_DIVIDE_BY_ZERO: u32 = 0xC000008E;
pub const STATUS_FLT_INEXACT_RESULT: u32 = 0xC000008F;
pub const STATUS_FLT_INVALID_OPERATION: u32 = 0xC0000090;
pub const STATUS_FLT_OVERFLOW: u32 = 0xC0000091;
pub const STATUS_FLT_STACK_CHECK: u32 = 0xC0000092;
pub const STATUS_FLT_UNDERFLOW: u32 = 0xC0000093;
pub const STATUS_INTEGER_DIVIDE_BY_ZERO: u32 = 0xC0000094;
pub const STATUS_INTEGER_OVERFLOW: u32 = 0xC0000095;
pub const STATUS_PRIVILEGED_INSTRUCTION: u32 = 0xC0000096;
pub const STATUS_IN_PAGE_ERROR: u32 = 0xC0000006;
pub const STATUS_ILLEGAL_INSTRUCTION: u32 = 0xC000001D;
pub const STATUS_NONCONTINUABLE_EXCEPTION: u32 = 0xC0000025;
pub const STATUS_STACK_OVERFLOW: u32 = 0xC00000FD;
pub const STATUS_INVALID_DISPOSITION: u32 = 0xC0000026;
pub const STATUS_GUARD_PAGE_VIOLATION: u32 = 0x80000001;
pub const STATUS_INVALID_HANDLE: u32 = 0xC0000008;

/// Vectored Exception Handler disposition codes.
pub const EXCEPTION_CONTINUE_EXECUTION: i32 = -1;
pub const EXCEPTION_CONTINUE_SEARCH: i32 = 0;
pub const EXCEPTION_EXECUTE_HANDLER: i32 = 1;

/// Maximum number of parameters in `ExceptionRecord`.
pub const EXCEPTION_MAXIMUM_PARAMETERS: usize = 15;

/// Windows `SYSTEM_INFO` structure (mirrors Win32 `GetSystemInfo`).
pub struct SystemInfo {
    pub processor_architecture: u16;
    pub reserved: u16;
    pub page_size: u32;
    pub minimum_application_address: usize;
    pub maximum_application_address: usize;
    pub active_processor_mask: usize;
    pub number_of_processors: u32;
    pub processor_type: u32;
    pub allocation_granularity: u32;
    pub processor_level: u16;
    pub processor_revision: u16;

    pub static fn defaultX64(): SystemInfo {
        return SystemInfo {
            processor_architecture: 9, // PROCESSOR_ARCHITECTURE_AMD64
            reserved: 0,
            page_size: 4096,
            minimum_application_address: 0x10000,
            maximum_application_address: 0x00007FFFFFFEFFFF,
            active_processor_mask: 1,
            number_of_processors: 1,
            processor_type: 8664,
            allocation_granularity: 65536,
            processor_level: 6,
            processor_revision: 0,
        };
    }

    pub static fn defaultArm64(): SystemInfo {
        return SystemInfo {
            processor_architecture: 12, // PROCESSOR_ARCHITECTURE_ARM64
            reserved: 0,
            page_size: 4096,
            minimum_application_address: 0x10000,
            maximum_application_address: 0x00007FFFFFFEFFFF,
            active_processor_mask: 1,
            number_of_processors: 1,
            processor_type: 0,
            allocation_granularity: 65536,
            processor_level: 8,
            processor_revision: 0,
        };
    }

    pub fn pageSizeBytes(): usize {
        return _.page_size as usize;
    }

    pub fn allocationGranularityBytes(): usize {
        return _.allocation_granularity as usize;
    }
}

/// Windows `MEMORY_BASIC_INFORMATION` structure (mirrors `VirtualQuery`).
pub struct MemoryBasicInformation {
    pub base_address: usize;
    pub allocation_base: usize;
    pub allocation_protect: u32;
    pub partition_id: u16;
    pub region_size: usize;
    pub state: u32;
    pub protect: u32;
    pub mem_type: u32;

    pub static fn empty(): MemoryBasicInformation {
        return MemoryBasicInformation {
            base_address: 0,
            allocation_base: 0,
            allocation_protect: 0,
            partition_id: 0,
            region_size: 0,
            state: 0,
            protect: 0,
            mem_type: 0,
        };
    }

    pub fn isCommitted(): bool {
        return (_.state & WIN_MEM_COMMIT) != 0;
    }

    pub fn isGuardPage(): bool {
        return (_.protect & WIN_PAGE_GUARD) != 0;
    }

    pub fn isReadableWritable(): bool {
        return (_.protect & WIN_PAGE_READWRITE) != 0;
    }
}

/// Windows `EXCEPTION_RECORD` structure (mirrors `windows_bindings.rs`).
pub struct ExceptionRecord {
    pub exception_code: u32;
    pub exception_flags: u32;
    pub exception_address: usize;
    pub number_parameters: u32;
    pub exception_information: [15]usize;

    pub static fn new(code: u32, addr: usize): ExceptionRecord {
        return ExceptionRecord {
            exception_code: code,
            exception_flags: 0,
            exception_address: addr,
            number_parameters: 0,
            exception_information: [0; 15],
        };
    }

    pub static fn accessViolation(addr: usize, is_write: bool, target_addr: usize): ExceptionRecord {
        let rec = ExceptionRecord.new(STATUS_ACCESS_VIOLATION, addr);
        rec.number_parameters = 2;
        rec.exception_information[0] = if (is_write) { 1 } else { 0 };
        rec.exception_information[1] = target_addr;
        return rec;
    }

    pub static fn stackOverflow(addr: usize, fault_sp: usize): ExceptionRecord {
        let rec = ExceptionRecord.new(STATUS_STACK_OVERFLOW, addr);
        rec.number_parameters = 1;
        rec.exception_information[0] = fault_sp;
        return rec;
    }

    pub static fn guardPageViolation(addr: usize, fault_addr: usize): ExceptionRecord {
        let rec = ExceptionRecord.new(STATUS_GUARD_PAGE_VIOLATION, addr);
        rec.number_parameters = 2;
        rec.exception_information[0] = 1;
        rec.exception_information[1] = fault_addr;
        return rec;
    }

    pub fn isStackFault(): bool {
        return _.exception_code == STATUS_STACK_OVERFLOW
            || _.exception_code == STATUS_GUARD_PAGE_VIOLATION
            || _.exception_code == STATUS_ACCESS_VIOLATION;
    }

    pub fn faultingAddress(): usize {
        if (_.exception_code == STATUS_ACCESS_VIOLATION || _.exception_code == STATUS_GUARD_PAGE_VIOLATION) {
            if (_.number_parameters >= 2) {
                return _.exception_information[1];
            }
        }
        if (_.exception_code == STATUS_STACK_OVERFLOW && _.number_parameters >= 1) {
            return _.exception_information[0];
        }
        return _.exception_address;
    }
}

/// Windows 128-bit XMM register representation (`M128A`).
pub struct M128A {
    pub low: u64;
    pub high: i64;

    pub static fn zero(): M128A {
        return M128A { low: 0, high: 0 };
    }
}

/// Windows x86_64 `CONTEXT` thread register snapshot (mirrors `CONTEXT` in `windows_bindings.rs`).
pub struct WinContextX64 {
    pub context_flags: u32;
    pub mx_csr: u32;
    pub eflags: u32;
    pub rax: u64;
    pub rcx: u64;
    pub rdx: u64;
    pub rbx: u64;
    pub rsp: u64;
    pub rbp: u64;
    pub rsi: u64;
    pub rdi: u64;
    pub r8: u64;
    pub r9: u64;
    pub r10: u64;
    pub r11: u64;
    pub r12: u64;
    pub r13: u64;
    pub r14: u64;
    pub r15: u64;
    pub rip: u64;
    pub xmm6: M128A;
    pub xmm7: M128A;
    pub xmm8: M128A;
    pub xmm9: M128A;
    pub xmm10: M128A;
    pub xmm11: M128A;
    pub xmm12: M128A;
    pub xmm13: M128A;
    pub xmm14: M128A;
    pub xmm15: M128A;

    pub static fn zeroed(): WinContextX64 {
        return WinContextX64 {
            context_flags: 0,
            mx_csr: 0x1F80,
            eflags: 0,
            rax: 0,
            rcx: 0,
            rdx: 0,
            rbx: 0,
            rsp: 0,
            rbp: 0,
            rsi: 0,
            rdi: 0,
            r8: 0,
            r9: 0,
            r10: 0,
            r11: 0,
            r12: 0,
            r13: 0,
            r14: 0,
            r15: 0,
            rip: 0,
            xmm6: M128A.zero(),
            xmm7: M128A.zero(),
            xmm8: M128A.zero(),
            xmm9: M128A.zero(),
            xmm10: M128A.zero(),
            xmm11: M128A.zero(),
            xmm12: M128A.zero(),
            xmm13: M128A.zero(),
            xmm14: M128A.zero(),
            xmm15: M128A.zero(),
        };
    }

    /// Redirects instruction pointer and stack pointer for overflow recovery.
    pub fn redirectToHandler(*_, handler_rip: u64, safe_rsp: u64, err_code: u64) {
        _.rip = handler_rip;
        _.rsp = safe_rsp;
        _.rcx = err_code;
    }
}

/// Windows Thread Information Block (`NT_TIB`) stack limits stored in TEB (GS:[0x08..0x18] on x64).
pub struct WinThreadStackLimits {
    /// Stack base (highest address of the stack).
    pub stack_base: usize;
    /// Stack limit (lowest committed address of the stack).
    pub stack_limit: usize;
    /// Deallocation stack (lowest reserved address, base of guard/uncommitted area).
    pub deallocation_stack: usize;
    /// Fiber data pointer (optional).
    pub fiber_data: usize;

    pub static fn new(stack_base: usize, stack_limit: usize, deallocation_stack: usize): WinThreadStackLimits {
        return WinThreadStackLimits {
            stack_base: stack_base,
            stack_limit: stack_limit,
            deallocation_stack: deallocation_stack,
            fiber_data: 0,
        };
    }

    pub fn committedBytes(): usize {
        if (_.stack_base <= _.stack_limit) {
            return 0;
        }
        return _.stack_base - _.stack_limit;
    }

    pub fn reservedBytes(): usize {
        if (_.stack_base <= _.deallocation_stack) {
            return 0;
        }
        return _.stack_base - _.deallocation_stack;
    }

    pub fn containsAddress(addr: usize): bool {
        return addr >= _.deallocation_stack && addr < _.stack_base;
    }

    pub fn isInCommittedRange(addr: usize): bool {
        return addr >= _.stack_limit && addr < _.stack_base;
    }
}

/// Windows `EXCEPTION_POINTERS` pair combining `ExceptionRecord` and `WinContextX64`.
pub struct ExceptionPointers {
    pub record: ExceptionRecord;
    pub context: WinContextX64;

    pub static fn create(record: ExceptionRecord, context: WinContextX64): ExceptionPointers {
        return ExceptionPointers {
            record: record,
            context: context,
        };
    }
}

/// Computes the Windows minimum stack size in bytes (at least 2 pages: 1 usable + 1 guard).
pub fn winMinStackBytes(): usize {
    const info = SystemInfo.defaultX64();
    return info.pageSizeBytes() * 2;
}

/// Computes the Windows stack size aligned to page size.
pub fn winAlignStackBytes(requested: usize): usize {
    const page = SystemInfo.defaultX64().pageSizeBytes();
    const min_size = winMinStackBytes();
    const clamped = if (requested < min_size) { min_size } else { requested };
    const rem = clamped % page;
    if (rem == 0) {
        return clamped;
    }
    return clamped + (page - rem);
}
