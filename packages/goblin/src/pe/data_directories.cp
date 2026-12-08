// goblin/src/pe/data_directories.cp — PE Optional Header Data Directories (16 standard slots)

import { GoblinError } from "../error.cp";
import { LE, greadU32 } from "../container.cp";

pub const NUM_DATA_DIRECTORIES: usize = 16;
pub const SIZEOF_DATA_DIRECTORY: usize = 8;

pub const DIR_EXPORT_TABLE: usize = 0;
pub const DIR_IMPORT_TABLE: usize = 1;
pub const DIR_RESOURCE_TABLE: usize = 2;
pub const DIR_EXCEPTION_TABLE: usize = 3;
pub const DIR_CERTIFICATE_TABLE: usize = 4;
pub const DIR_BASE_RELOCATION_TABLE: usize = 5;
pub const DIR_DEBUG_TABLE: usize = 6;
pub const DIR_ARCHITECTURE: usize = 7;
pub const DIR_GLOBAL_PTR: usize = 8;
pub const DIR_TLS_TABLE: usize = 9;
pub const DIR_LOAD_CONFIG_TABLE: usize = 10;
pub const DIR_BOUND_IMPORT_TABLE: usize = 11;
pub const DIR_IAT: usize = 12;
pub const DIR_DELAY_IMPORT_DESCRIPTOR: usize = 13;
pub const DIR_CLR_RUNTIME_HEADER: usize = 14;
pub const DIR_RESERVED: usize = 15;

pub struct DataDirectory {
    pub virtual_address: u32;
    pub size: u32;

    pub static fn parse(bytes: []const u8, offset: *usize): !DataDirectory {
        const va = try greadU32(bytes, offset, LE);
        const sz = try greadU32(bytes, offset, LE);
        return DataDirectory{ virtual_address: va, size: sz };
    }

    pub fn isEmpty(): bool {
        return _.virtual_address == 0 and _.size == 0;
    }
}

pub struct DataDirectories {
    pub data_directories: [NUM_DATA_DIRECTORIES](DataDirectory?);

    pub static fn empty(): DataDirectories {
        return DataDirectories{
            data_directories: [null; NUM_DATA_DIRECTORIES],
        };
    }

    pub static fn parse(bytes: []const u8, count: u32, offset: *usize): !DataDirectories {
        let out = DataDirectories.empty();
        const max_dirs: usize = if (@as(usize, count) > NUM_DATA_DIRECTORIES) NUM_DATA_DIRECTORIES else @as(usize, count);
        let i: usize = 0;
        while (i < max_dirs) {
            if (offset.* + SIZEOF_DATA_DIRECTORY > bytes.len) {
                break;
            }
            const dd = try DataDirectory.parse(bytes, offset);
            if (!dd.isEmpty()) {
                out.data_directories[i] = dd;
            }
            i += 1;
        }
        return out;
    }

    pub fn getExportTable(): DataDirectory? {
        return _.data_directories[DIR_EXPORT_TABLE];
    }

    pub fn getImportTable(): DataDirectory? {
        return _.data_directories[DIR_IMPORT_TABLE];
    }

    pub fn getResourceTable(): DataDirectory? {
        return _.data_directories[DIR_RESOURCE_TABLE];
    }

    pub fn getExceptionTable(): DataDirectory? {
        return _.data_directories[DIR_EXCEPTION_TABLE];
    }

    pub fn getCertificateTable(): DataDirectory? {
        return _.data_directories[DIR_CERTIFICATE_TABLE];
    }

    pub fn getBaseRelocationTable(): DataDirectory? {
        return _.data_directories[DIR_BASE_RELOCATION_TABLE];
    }

    pub fn getDebugTable(): DataDirectory? {
        return _.data_directories[DIR_DEBUG_TABLE];
    }

    pub fn getTlsTable(): DataDirectory? {
        return _.data_directories[DIR_TLS_TABLE];
    }

    pub fn getLoadConfigTable(): DataDirectory? {
        return _.data_directories[DIR_LOAD_CONFIG_TABLE];
    }

    pub fn getBoundImportTable(): DataDirectory? {
        return _.data_directories[DIR_BOUND_IMPORT_TABLE];
    }

    pub fn getImportAddressTable(): DataDirectory? {
        return _.data_directories[DIR_IAT];
    }

    pub fn getDelayImportDescriptor(): DataDirectory? {
        return _.data_directories[DIR_DELAY_IMPORT_DESCRIPTOR];
    }

    pub fn getClrRuntimeHeader(): DataDirectory? {
        return _.data_directories[DIR_CLR_RUNTIME_HEADER];
    }
}
