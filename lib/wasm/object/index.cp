// Source: crates.io/object (https://github.com/gimli-rs/object)
// Unified public exports for `object-0.37.3` binary format library in `cap:wasm`.

const FEATURE_OBJECT_INDEX: bool = true;

// Core architecture, binary format, endianness, POD & common types
export * from "./common.cp";
export * from "./pod.cp";
export * from "./endian.cp";
export * from "./archive.cp";
export * from "./pod_impls.cp";

// Binary format readers & unified Object traits
export * from "./read/mod.cp";
export * from "./read/traits.cp";
export * from "./read/gnu_compression.cp";
export * from "./read/archive.cp";
export * from "./read/wasm.cp";
export * from "./read/elf_file.cp";
export * from "./read/elf_section.cp";
export * from "./read/elf_symbol.cp";
export * from "./read/elf_version.cp";
export * from "./read/elf_reloc_x86_arm.cp";
export * from "./read/elf_reloc_riscv_mips.cp";
export * from "./read/elf_reloc_sparc_s390.cp";
export * from "./read/elf_reloc_embedded.cp";
export * from "./read/elf_reloc_other.cp";
export * from "./read/coff.cp";
export * from "./read/coff_reloc_tables.cp";
export * from "./read/pe_file.cp";
export * from "./read/pe_tables.cp";
export * from "./read/pe_extended.cp";
export * from "./read/macho_file.cp";
export * from "./read/macho_section.cp";
export * from "./read/macho_dyld.cp";
export * from "./read/macho_commands.cp";
export * from "./read/macho_chained.cp";
export * from "./read/xcoff.cp";
export * from "./read/xcoff_aux.cp";
export * from "./read/format_names.cp";
export * from "./read/any.cp";

// Binary format writers & ELF read-modify-write builder
export * from "./write/mod.cp";
export * from "./write/elf.cp";
export * from "./write/elf_object.cp";
export * from "./write/coff_pe.cp";
export * from "./write/coff_object.cp";
export * from "./write/pe_builder.cp";
export * from "./write/macho.cp";
export * from "./write/macho_object.cp";
export * from "./write/xcoff.cp";
export * from "./build/elf.cp";
export * from "./build/elf_ops.cp";

// Safe binary struct codecs
export * from "./codec_archive.cp";
export * from "./codec_elf.cp";
export * from "./codec_pe_1.cp";
export * from "./codec_pe_2.cp";
export * from "./codec_pe_3.cp";
export * from "./codec_pe_4.cp";
export * from "./codec_macho_1.cp";
export * from "./codec_macho_2.cp";
export * from "./codec_macho_3.cp";
export * from "./codec_xcoff_1.cp";
export * from "./codec_xcoff_2.cp";
