// Type definitions for CP

import { ARG_NUMBER_MAX, CONDITION_MAX_LEN, BPF_MAX_LEN, SECCOMP_DATA_NR_OFFSET, SECCOMP_DATA_ARCH_OFFSET, SECCOMP_DATA_IP_OFFSET, SECCOMP_DATA_ARGS_OFFSET, SECCOMP_DATA_ARG_SIZE, BPF_LD, BPF_ALU, BPF_JMP, BPF_RET, BPF_W, BPF_ABS, BPF_AND, BPF_JA, BPF_JEQ, BPF_JGT, BPF_JGE, BPF_JSET, BPF_K, AUDIT_ARCH_X86_64, AUDIT_ARCH_AARCH64, AUDIT_ARCH_RISCV64, SECCOMP_RET_KILL_PROCESS, SECCOMP_RET_KILL_THREAD, SECCOMP_RET_TRAP, SECCOMP_RET_ERRNO, SECCOMP_RET_TRACE, SECCOMP_RET_LOG, SECCOMP_RET_ALLOW, SECCOMP_RET_DATA, SeccompErr, SockFilter, SeccompData, TargetArch, SeccompActionTag, SeccompAction, bpfStmt, bpfJump, buildArchValidation, evaluateBpf } from "./bpf.cp";
import { SeccompCmpArgLen, SeccompCmpOpTag, SeccompCmpOp, SeccompCondition } from "./condition.cp";
import { SeccompRule, SyscallRuleSet, SeccompFilter, BpfMapEntry, BpfMap } from "./filter.cp";
import { compileFromJson } from "./json.cp";
import { SyscallTable } from "./syscall_table.cp";
