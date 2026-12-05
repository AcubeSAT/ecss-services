# Filesystem Implementation {#filesystem}

@tableofcontents

ecss-services provides a filesystem interface that needs to be implemented for each platform. This interface allows services 
like Memory Management and File Management to work with files in a platform-independent way.

## Functions to implement

The following sections list and explain the functions that need to be implemented. Place the function implementations inside 
your platform-specific directory (e.g., `src/Platform/x86/Filesystem.cpp`).

### Basic File Operations

#### Create and Delete Files

```cpp
etl::optional<FileCreationError> createFile(const Path& path);
etl::optional<FileDeletionError> deleteFile(const Path& path);
```

These functions handle basic file creation and deletion. They should:
- Handle file paths according to your platform's filesystem
- Return appropriate errors if operations fail
- Return `etl::nullopt` on success

#### Read and Write Files

```cpp
etl::expected<void, FileReadError> readFile(const Path& path, FileOffset offset, etl::span<uint8_t> buffer);
etl::expected<void, FileWriteError> writeFile(const Path& path, FileOffset offset, etl::span<const uint8_t> data);
```

These functions handle file content operations. They should:
- Read `buffer.size()` bytes, or write `data.size()` bytes, starting at `offset`
- Grow the file when a write goes past its end
- Return an error if the read or the write fails
- Return an empty (valid) `etl::expected` on success

Before it calls them, the Memory Management service checks with `getFileAttributes()` that the file exists, that the
area starts inside the file, and that a file to write is not locked. It calls them on the task that executes the
TC[6,1] or TC[6,3] request. Each call moves at most one message of data.

#### Find Files

```cpp
etl::optional<FileSearchError> findFiles(const Path& repositoryPath, const ObjectPath& searchPattern, FoundFiles& foundFiles);
```

This function finds the files directly in a repository whose names match a search pattern. It should:
- Leave sub-directories out of the search
- Set `foundFiles.isTruncated` when more files match than `foundFiles.paths` can hold
- Return `etl::nullopt` on success

### Directory Operations

```cpp
etl::optional<DirectoryCreationError> createDirectory(const Path& path);
etl::optional<DirectoryDeletionError> deleteDirectory(const Path& path);
etl::expected<void, DirectoryRenameError> renameDirectory(const Path& oldPath, const Path& newPath);
etl::optional<ReportDirectorySummaryError> reportDirectorySummary(const Path& path, DirectoryContentSummary& summary);
```

These functions manage directories. They should:
- Create/delete directories as needed
- Handle nested paths appropriately
- Refuse to rename a directory that contains a locked file, at any depth
- List the objects directly in a directory, without the "." and ".." entries
- Return errors for invalid operations
- Return `etl::nullopt`, or an empty `etl::expected`, on success

### File Attributes and Status

```cpp
etl::optional<NodeType> getNodeType(const Path& path);
etl::result<Attributes, FileAttributeError> getFileAttributes(const Path& path);
```

These functions provide metadata about filesystem nodes. They should:
- Determine if a path points to a file or directory
- Provide file size and other attributes
- Handle non-existent paths appropriately


### File Locking

```cpp
etl::expected<void, FilePermissionModificationError> lockFile(const Path& path);
etl::expected<void, FilePermissionModificationError> unlockFile(const Path& path);
FileLockStatus getFileLockStatus(const Path& path);
```

These functions manage file access control. They should:
- Implement a locking mechanism suitable for your platform
- Prevent writes to locked files and their deletion
- Track lock status for each file

### System Information

```cpp
uint32_t getUnallocatedMemory();
```

This function should:
- Return available filesystem space in bytes
- Be efficient enough for frequent calls
- Handle filesystem-specific space calculations

## Example Implementation

For a reference implementation, see the x86 platform implementation in 
`src/Platform/x86/Filesystem.cpp`.

## Error Handling

The filesystem interface uses several error enums:
- `FileCreationError` for file creation issues
- `FileDeletionError` for file deletion issues
- `FileReadError` for read operation failures
- `FileWriteError` for write operation failures
- `FileSearchError` for file search failures
- `FilePermissionModificationError` for lock/unlock failures
- `DirectoryCreationError` for directory creation issues
- `DirectoryDeletionError` for directory deletion issues
- `DirectoryRenameError` for directory rename failures
- `ReportDirectorySummaryError` for directory summary failures
- `FileAttributeError` for metadata access issues

Each operation should carefully consider possible error conditions and return appropriate error codes.
