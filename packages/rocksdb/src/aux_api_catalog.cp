// packages/rocksdb/src/aux_api_catalog.cp — RocksDB Iterator, WriteBatch, Backup, Checkpoint, Snapshot, SstFileWriter API Catalog

const std = @import("std");

pub struct AuxApiSpec {
    pub method_name: []const u8;
    pub module_group: []const u8;
    pub doc_summary: []const u8;
    pub requires_write: bool;
    pub cf_aware: bool;
}

pub const AUX_API_COUNT: usize = 48;

// Returns `true` if the iterator is valid. An iterator is invalidated when
// it reaches the end of its defined range, or when it encounters an error.
// To check whether the iterator encountered an error after `valid` has
// returned `false`, use the [`status`](DBRawIteratorWithThreadMode::status) method. `status` will never
// return an error when `valid` is `true`.
pub fn auxSpecValid(): AuxApiSpec {
    return AuxApiSpec { method_name: "valid", module_group: "aux", doc_summary: "Returns `true` if the iterator is valid. An iterator is invalidated when", requires_write: false, cf_aware: false };
}

// Returns an error `Result` if the iterator has encountered an error
// during operation. When an error is encountered, the iterator is
// invalidated and [`valid`](DBRawIteratorWithThreadMode::valid) will return `false` when called.
// Performing a seek will discard the current status.
pub fn auxSpecStatus(): AuxApiSpec {
    return AuxApiSpec { method_name: "status", module_group: "aux", doc_summary: "Returns an error `Result` if the iterator has encountered an error", requires_write: false, cf_aware: false };
}

// Refreshes the iterator to represent the latest state of the DB.
// The iterator is invalidated after this call and must be re-sought
// before use.
// If the iterator was created with a snapshot, the refreshed iterator
// will no longer use that snapshot and will instead read the latest
// DB state. The snapshot itself is not released; it remains valid and
pub fn auxSpecRefresh(): AuxApiSpec {
    return AuxApiSpec { method_name: "refresh", module_group: "aux", doc_summary: "Refreshes the iterator to represent the latest state of the DB.", requires_write: false, cf_aware: false };
}

// Seeks to the first key in the database.
// use rocksdb::{DB, Options};
// let tempdir = tempfile::Builder::new()
// .prefix('_path_for_rocksdb_storage5')
// .tempdir()
// .expect('Failed to create temporary path for the _path_for_rocksdb_storage5.');
pub fn auxSpecSeekToFirst(): AuxApiSpec {
    return AuxApiSpec { method_name: "seek_to_first", module_group: "aux", doc_summary: "Seeks to the first key in the database.", requires_write: false, cf_aware: false };
}

// Seeks to the last key in the database.
// use rocksdb::{DB, Options};
// let tempdir = tempfile::Builder::new()
// .prefix('_path_for_rocksdb_storage6')
// .tempdir()
// .expect('Failed to create temporary path for the _path_for_rocksdb_storage6.');
pub fn auxSpecSeekToLast(): AuxApiSpec {
    return AuxApiSpec { method_name: "seek_to_last", module_group: "aux", doc_summary: "Seeks to the last key in the database.", requires_write: false, cf_aware: false };
}

// Seeks to the next key.
pub fn auxSpecNext(): AuxApiSpec {
    return AuxApiSpec { method_name: "next", module_group: "aux", doc_summary: "Seeks to the next key.", requires_write: false, cf_aware: false };
}

// Seeks to the previous key.
pub fn auxSpecPrev(): AuxApiSpec {
    return AuxApiSpec { method_name: "prev", module_group: "aux", doc_summary: "Seeks to the previous key.", requires_write: false, cf_aware: false };
}

// Returns a slice of the current key.
pub fn auxSpecKey(): AuxApiSpec {
    return AuxApiSpec { method_name: "key", module_group: "aux", doc_summary: "Returns a slice of the current key.", requires_write: false, cf_aware: false };
}

// Returns a slice of the current value.
pub fn auxSpecValue(): AuxApiSpec {
    return AuxApiSpec { method_name: "value", module_group: "aux", doc_summary: "Returns a slice of the current value.", requires_write: false, cf_aware: false };
}

// Returns a slice of the timestamp of the current entry.
pub fn auxSpecTimestamp(): AuxApiSpec {
    return AuxApiSpec { method_name: "timestamp", module_group: "aux", doc_summary: "Returns a slice of the timestamp of the current entry.", requires_write: false, cf_aware: false };
}

// Returns pair with slice of the current key and current value.
pub fn auxSpecItem(): AuxApiSpec {
    return AuxApiSpec { method_name: "item", module_group: "aux", doc_summary: "Returns pair with slice of the current key and current value.", requires_write: false, cf_aware: false };
}

// Create a new `WriteBatch` without allocating memory.
pub fn auxSpecNew(): AuxApiSpec {
    return AuxApiSpec { method_name: "new", module_group: "aux", doc_summary: "Create a new `WriteBatch` without allocating memory.", requires_write: false, cf_aware: false };
}

// Creates `WriteBatch` with the specified `capacity` in bytes. Allocates immediately.
pub fn auxSpecWithCapacityBytes(): AuxApiSpec {
    return AuxApiSpec { method_name: "with_capacity_bytes", module_group: "aux", doc_summary: "Creates `WriteBatch` with the specified `capacity` in bytes. Allocates immediately.", requires_write: false, cf_aware: false };
}

// Construct with a reference to a byte array serialized by [`WriteBatch`].
pub fn auxSpecFromData(): AuxApiSpec {
    return AuxApiSpec { method_name: "from_data", module_group: "aux", doc_summary: "Construct with a reference to a byte array serialized by [`WriteBatch`].", requires_write: false, cf_aware: false };
}

// Return WriteBatch serialized size (in bytes).
pub fn auxSpecSizeInBytes(): AuxApiSpec {
    return AuxApiSpec { method_name: "size_in_bytes", module_group: "aux", doc_summary: "Return WriteBatch serialized size (in bytes).", requires_write: false, cf_aware: false };
}

// Return a reference to a byte array which represents a serialized version of the batch.
pub fn auxSpecData(): AuxApiSpec {
    return AuxApiSpec { method_name: "data", module_group: "aux", doc_summary: "Return a reference to a byte array which represents a serialized version of the batch.", requires_write: false, cf_aware: false };
}

// Iterate the put and delete operations within this write batch. Note that
// this does _not_ return an `Iterator` but instead will invoke the `put()`
// and `delete()` member functions of the provided `WriteBatchIterator`
// trait implementation.
pub fn auxSpecIterate(): AuxApiSpec {
    return AuxApiSpec { method_name: "iterate", module_group: "aux", doc_summary: "Iterate the put and delete operations within this write batch. Note that", requires_write: false, cf_aware: false };
}

// Iterate the put, delete, and merge operations within this write batch with column family
// information. Note that this does _not_ return an `Iterator` but instead will invoke the
// `put_cf()`, `delete_cf()`, and `merge_cf()` member functions of the provided
// `WriteBatchIteratorCf` trait implementation.
// - For operations on the default column family ('default'), the `cf_id` parameter passed to
// the callbacks will be 0
pub fn auxSpecIterateCf(): AuxApiSpec {
    return AuxApiSpec { method_name: "iterate_cf", module_group: "aux", doc_summary: "Iterate the put, delete, and merge operations within this write batch with column family", requires_write: false, cf_aware: true };
}

// Insert a value into the database under the given key.
pub fn auxSpecPut(): AuxApiSpec {
    return AuxApiSpec { method_name: "put", module_group: "aux", doc_summary: "Insert a value into the database under the given key.", requires_write: true, cf_aware: false };
}

// Insert a value into the specific column family of the database under the given key.
pub fn auxSpecPutCf(): AuxApiSpec {
    return AuxApiSpec { method_name: "put_cf", module_group: "aux", doc_summary: "Insert a value into the specific column family of the database under the given key.", requires_write: true, cf_aware: true };
}

// Insert a value into the specific column family of the database
// under the given key with timestamp.
pub fn auxSpecPutCfWithTs(): AuxApiSpec {
    return AuxApiSpec { method_name: "put_cf_with_ts", module_group: "aux", doc_summary: "Insert a value into the specific column family of the database", requires_write: true, cf_aware: true };
}

// Clear all updates buffered in this batch.
pub fn auxSpecClear(): AuxApiSpec {
    return AuxApiSpec { method_name: "clear", module_group: "aux", doc_summary: "Clear all updates buffered in this batch.", requires_write: false, cf_aware: false };
}

// Open a backup engine with the specified options and RocksDB Env.
pub fn auxSpecOpen(): AuxApiSpec {
    return AuxApiSpec { method_name: "open", module_group: "aux", doc_summary: "Open a backup engine with the specified options and RocksDB Env.", requires_write: false, cf_aware: false };
}

// Captures the state of the database in the latest backup.
// Note: no flush before backup is performed. User might want to
// use `create_new_backup_flush` instead.
pub fn auxSpecCreateNewBackup(): AuxApiSpec {
    return AuxApiSpec { method_name: "create_new_backup", module_group: "aux", doc_summary: "Captures the state of the database in the latest backup.", requires_write: true, cf_aware: false };
}

// Captures the state of the database in the latest backup.
// Set flush_before_backup=true to avoid losing unflushed key/value
// pairs from the memtable.
pub fn auxSpecCreateNewBackupFlush(): AuxApiSpec {
    return AuxApiSpec { method_name: "create_new_backup_flush", module_group: "aux", doc_summary: "Captures the state of the database in the latest backup.", requires_write: true, cf_aware: false };
}

// Checks that each file exists and that the size of the file matches our
// expectations. it does not check file checksum.
// If this BackupEngine created the backup, it compares the files' current
// sizes against the number of bytes written to them during creation.
// Otherwise, it compares the files' current sizes against their sizes when
// the BackupEngine was opened.
pub fn auxSpecVerifyBackup(): AuxApiSpec {
    return AuxApiSpec { method_name: "verify_backup", module_group: "aux", doc_summary: "Checks that each file exists and that the size of the file matches our", requires_write: false, cf_aware: false };
}

// Get a list of all backups together with information on timestamp of the backup
// and the size (please note that sum of all backups' sizes is bigger than the actual
// size of the backup directory because some data is shared by multiple backups).
// Backups are identified by their always-increasing IDs.
// You can perform this function safely, even with other BackupEngine performing
// backups on the same directory
pub fn auxSpecGetBackupInfo(): AuxApiSpec {
    return AuxApiSpec { method_name: "get_backup_info", module_group: "aux", doc_summary: "Get a list of all backups together with information on timestamp of the backup", requires_write: false, cf_aware: false };
}

// Sets the number of operations (such as file copies or file checksums) that `RocksDB` may
// perform in parallel when executing a backup or restore.
// Default: 1
pub fn auxSpecSetMaxBackgroundOperations(): AuxApiSpec {
    return AuxApiSpec { method_name: "set_max_background_operations", module_group: "aux", doc_summary: "Sets the number of operations (such as file copies or file checksums) that `RocksDB` may", requires_write: true, cf_aware: false };
}

// Sets whether to use fsync(2) to sync file data and metadata to disk after every file write,
// guaranteeing that backups will be consistent after a reboot or if machine crashes. Setting
// it to false will speed things up a bit, but some (newer) backups might be inconsistent. In
// most cases, everything should be fine, though.
// Default: true
// Documentation: <https://github.com/facebook/rocksdb/wiki/How-to-backup-RocksDB#advanced-usage>
pub fn auxSpecSetSync(): AuxApiSpec {
    return AuxApiSpec { method_name: "set_sync", module_group: "aux", doc_summary: "Sets whether to use fsync(2) to sync file data and metadata to disk after every file write,", requires_write: true, cf_aware: false };
}

// Returns the value of the `sync` option.
pub fn auxSpecGetSync(): AuxApiSpec {
    return AuxApiSpec { method_name: "get_sync", module_group: "aux", doc_summary: "Returns the value of the `sync` option.", requires_write: false, cf_aware: false };
}

// Sets `keep_log_files`. If true, restore won't overwrite the existing log files in wal_dir.
// It will also move all log files from archive directory to wal_dir. Use this option in
// combination with BackupEngineOptions::backup_log_files = false for persisting in-memory
// databases.
// Default: false
pub fn auxSpecSetKeepLogFiles(): AuxApiSpec {
    return AuxApiSpec { method_name: "set_keep_log_files", module_group: "aux", doc_summary: "Sets `keep_log_files`. If true, restore won't overwrite the existing log files in wal_dir.", requires_write: true, cf_aware: false };
}

// Returns the sequence number of the snapshot.
pub fn auxSpecSequenceNumber(): AuxApiSpec {
    return AuxApiSpec { method_name: "sequence_number", module_group: "aux", doc_summary: "Returns the sequence number of the snapshot.", requires_write: false, cf_aware: false };
}

// Creates an iterator over the data in this snapshot, using the default read options.
pub fn auxSpecIterator(): AuxApiSpec {
    return AuxApiSpec { method_name: "iterator", module_group: "aux", doc_summary: "Creates an iterator over the data in this snapshot, using the default read options.", requires_write: false, cf_aware: false };
}

// Creates an iterator over the data in this snapshot under the given column family, using
// the default read options.
pub fn auxSpecIteratorCf(): AuxApiSpec {
    return AuxApiSpec { method_name: "iterator_cf", module_group: "aux", doc_summary: "Creates an iterator over the data in this snapshot under the given column family, using", requires_write: false, cf_aware: true };
}

// Creates an iterator over the data in this snapshot, using the given read options.
pub fn auxSpecIteratorOpt(): AuxApiSpec {
    return AuxApiSpec { method_name: "iterator_opt", module_group: "aux", doc_summary: "Creates an iterator over the data in this snapshot, using the given read options.", requires_write: false, cf_aware: false };
}

// Creates an iterator over the data in this snapshot under the given column family, using
// the given read options.
pub fn auxSpecIteratorCfOpt(): AuxApiSpec {
    return AuxApiSpec { method_name: "iterator_cf_opt", module_group: "aux", doc_summary: "Creates an iterator over the data in this snapshot under the given column family, using", requires_write: false, cf_aware: true };
}

// Creates a raw iterator over the data in this snapshot, using the default read options.
pub fn auxSpecRawIterator(): AuxApiSpec {
    return AuxApiSpec { method_name: "raw_iterator", module_group: "aux", doc_summary: "Creates a raw iterator over the data in this snapshot, using the default read options.", requires_write: false, cf_aware: false };
}

// Creates a raw iterator over the data in this snapshot under the given column family, using
// the default read options.
pub fn auxSpecRawIteratorCf(): AuxApiSpec {
    return AuxApiSpec { method_name: "raw_iterator_cf", module_group: "aux", doc_summary: "Creates a raw iterator over the data in this snapshot under the given column family, using", requires_write: false, cf_aware: true };
}

// Creates a raw iterator over the data in this snapshot, using the given read options.
pub fn auxSpecRawIteratorOpt(): AuxApiSpec {
    return AuxApiSpec { method_name: "raw_iterator_opt", module_group: "aux", doc_summary: "Creates a raw iterator over the data in this snapshot, using the given read options.", requires_write: false, cf_aware: false };
}

// Creates a raw iterator over the data in this snapshot under the given column family, using
// the given read options.
pub fn auxSpecRawIteratorCfOpt(): AuxApiSpec {
    return AuxApiSpec { method_name: "raw_iterator_cf_opt", module_group: "aux", doc_summary: "Creates a raw iterator over the data in this snapshot under the given column family, using", requires_write: false, cf_aware: true };
}

// Returns the bytes associated with the given key values and default read options.
pub fn auxSpecMultiGetCf(): AuxApiSpec {
    return AuxApiSpec { method_name: "multi_get_cf", module_group: "aux", doc_summary: "Returns the bytes associated with the given key values and default read options.", requires_write: false, cf_aware: true };
}

// Returns the bytes associated with the given key values and given read options.
pub fn auxSpecMultiGetOpt(): AuxApiSpec {
    return AuxApiSpec { method_name: "multi_get_opt", module_group: "aux", doc_summary: "Returns the bytes associated with the given key values and given read options.", requires_write: false, cf_aware: false };
}

// Returns the bytes associated with the given key values, given column family and read options.
pub fn auxSpecMultiGetCfOpt(): AuxApiSpec {
    return AuxApiSpec { method_name: "multi_get_cf_opt", module_group: "aux", doc_summary: "Returns the bytes associated with the given key values, given column family and read options.", requires_write: false, cf_aware: true };
}

// Initializes SstFileWriter with given DB options.
pub fn auxSpecCreate(): AuxApiSpec {
    return AuxApiSpec { method_name: "create", module_group: "aux", doc_summary: "Initializes SstFileWriter with given DB options.", requires_write: true, cf_aware: false };
}

// Finalize writing to sst file and close file.
pub fn auxSpecFinish(): AuxApiSpec {
    return AuxApiSpec { method_name: "finish", module_group: "aux", doc_summary: "Finalize writing to sst file and close file.", requires_write: false, cf_aware: false };
}

// returns the current file size
pub fn auxSpecFileSize(): AuxApiSpec {
    return AuxApiSpec { method_name: "file_size", module_group: "aux", doc_summary: "returns the current file size", requires_write: false, cf_aware: false };
}

// Adds a Put key with value to currently opened file
// REQUIRES: key is after any previously added key according to comparator.
pub fn auxSpecPutWithTs(): AuxApiSpec {
    return AuxApiSpec { method_name: "put_with_ts", module_group: "aux", doc_summary: "Adds a Put key with value to currently opened file", requires_write: true, cf_aware: false };
}

// Adds a Merge key with value to currently opened file
// REQUIRES: key is after any previously added key according to comparator.
pub fn auxSpecMerge(): AuxApiSpec {
    return AuxApiSpec { method_name: "merge", module_group: "aux", doc_summary: "Adds a Merge key with value to currently opened file", requires_write: true, cf_aware: false };
}

pub fn lookupAuxApi(name: []const u8): (AuxApiSpec)? {
    if (std.mem.eql(u8, name, "valid")) { return auxSpecValid(); }
    if (std.mem.eql(u8, name, "status")) { return auxSpecStatus(); }
    if (std.mem.eql(u8, name, "refresh")) { return auxSpecRefresh(); }
    if (std.mem.eql(u8, name, "seek_to_first")) { return auxSpecSeekToFirst(); }
    if (std.mem.eql(u8, name, "seek_to_last")) { return auxSpecSeekToLast(); }
    if (std.mem.eql(u8, name, "next")) { return auxSpecNext(); }
    if (std.mem.eql(u8, name, "prev")) { return auxSpecPrev(); }
    if (std.mem.eql(u8, name, "key")) { return auxSpecKey(); }
    if (std.mem.eql(u8, name, "value")) { return auxSpecValue(); }
    if (std.mem.eql(u8, name, "timestamp")) { return auxSpecTimestamp(); }
    if (std.mem.eql(u8, name, "item")) { return auxSpecItem(); }
    if (std.mem.eql(u8, name, "new")) { return auxSpecNew(); }
    if (std.mem.eql(u8, name, "with_capacity_bytes")) { return auxSpecWithCapacityBytes(); }
    if (std.mem.eql(u8, name, "from_data")) { return auxSpecFromData(); }
    if (std.mem.eql(u8, name, "size_in_bytes")) { return auxSpecSizeInBytes(); }
    if (std.mem.eql(u8, name, "data")) { return auxSpecData(); }
    if (std.mem.eql(u8, name, "iterate")) { return auxSpecIterate(); }
    if (std.mem.eql(u8, name, "iterate_cf")) { return auxSpecIterateCf(); }
    if (std.mem.eql(u8, name, "put")) { return auxSpecPut(); }
    if (std.mem.eql(u8, name, "put_cf")) { return auxSpecPutCf(); }
    if (std.mem.eql(u8, name, "put_cf_with_ts")) { return auxSpecPutCfWithTs(); }
    if (std.mem.eql(u8, name, "clear")) { return auxSpecClear(); }
    if (std.mem.eql(u8, name, "open")) { return auxSpecOpen(); }
    if (std.mem.eql(u8, name, "create_new_backup")) { return auxSpecCreateNewBackup(); }
    if (std.mem.eql(u8, name, "create_new_backup_flush")) { return auxSpecCreateNewBackupFlush(); }
    if (std.mem.eql(u8, name, "verify_backup")) { return auxSpecVerifyBackup(); }
    if (std.mem.eql(u8, name, "get_backup_info")) { return auxSpecGetBackupInfo(); }
    if (std.mem.eql(u8, name, "set_max_background_operations")) { return auxSpecSetMaxBackgroundOperations(); }
    if (std.mem.eql(u8, name, "set_sync")) { return auxSpecSetSync(); }
    if (std.mem.eql(u8, name, "get_sync")) { return auxSpecGetSync(); }
    if (std.mem.eql(u8, name, "set_keep_log_files")) { return auxSpecSetKeepLogFiles(); }
    if (std.mem.eql(u8, name, "sequence_number")) { return auxSpecSequenceNumber(); }
    if (std.mem.eql(u8, name, "iterator")) { return auxSpecIterator(); }
    if (std.mem.eql(u8, name, "iterator_cf")) { return auxSpecIteratorCf(); }
    if (std.mem.eql(u8, name, "iterator_opt")) { return auxSpecIteratorOpt(); }
    if (std.mem.eql(u8, name, "iterator_cf_opt")) { return auxSpecIteratorCfOpt(); }
    if (std.mem.eql(u8, name, "raw_iterator")) { return auxSpecRawIterator(); }
    if (std.mem.eql(u8, name, "raw_iterator_cf")) { return auxSpecRawIteratorCf(); }
    if (std.mem.eql(u8, name, "raw_iterator_opt")) { return auxSpecRawIteratorOpt(); }
    if (std.mem.eql(u8, name, "raw_iterator_cf_opt")) { return auxSpecRawIteratorCfOpt(); }
    if (std.mem.eql(u8, name, "multi_get_cf")) { return auxSpecMultiGetCf(); }
    if (std.mem.eql(u8, name, "multi_get_opt")) { return auxSpecMultiGetOpt(); }
    if (std.mem.eql(u8, name, "multi_get_cf_opt")) { return auxSpecMultiGetCfOpt(); }
    if (std.mem.eql(u8, name, "create")) { return auxSpecCreate(); }
    if (std.mem.eql(u8, name, "finish")) { return auxSpecFinish(); }
    if (std.mem.eql(u8, name, "file_size")) { return auxSpecFileSize(); }
    if (std.mem.eql(u8, name, "put_with_ts")) { return auxSpecPutWithTs(); }
    if (std.mem.eql(u8, name, "merge")) { return auxSpecMerge(); }
    return null;
}
