# Filesystem Implementation {#filesystem}

@tableofcontents

ecss-services provides a filesystem interface that needs to be implemented for each platform. This interface allows services 
like Memory Management and File Management to work with files in a platform-independent way.

## Functions to implement

The following sections list and explain the functions that need to be implemented. Place the function implementations inside 
your platform-specific directory (e.g., `src/Platform/x86/Filesystem.cpp`).

The services pass full paths, which start with a `/` (slash), for example `/logs/file1`.

### Basic File Operations

#### Create and Delete Files

```cpp
etl::optional<Error> createFile(const Path& path);
etl::optional<Error> deleteFile(const Path& path);
```

These functions handle basic file creation and deletion. They should:
- Handle file paths according to your platform's filesystem
- Return appropriate errors if operations fail
- Return `etl::nullopt` on success

#### Read and Write Files

```cpp
etl::expected<void, Error> readFile(const Path& path, FileOffset offset, etl::span<uint8_t> buffer);
etl::expected<void, Error> writeFile(const Path& path, FileOffset offset, etl::span<const uint8_t> data);
```

These functions handle file content operations. They should:
- Read `buffer.size()` bytes, or write `data.size()` bytes, starting at `offset`
- Grow the file when a write goes past its end
- Return an error if the read or the write fails
- Return an empty (valid) `etl::expected` on success

Before it calls them, the Memory Management service checks with `getFileAttributes()` that the file exists, that the
area starts inside the file, and that a file to write is not locked. It calls them on the task that executes the
TC[6,1], TC[6,3] or TC[6,7] request. Each call moves at most one message of data.

#### Find Files

```cpp
etl::optional<Error> findFiles(const Path& repositoryPath, const ObjectPath& searchPattern, FoundFiles& foundFiles);
```

This function finds the files directly in a repository whose names match a search pattern. It should:
- Leave sub-directories out of the search
- Set `foundFiles.isTruncated` when more files match than `foundFiles.paths` can hold
- Return `etl::nullopt` on success

#### Copy and Move Files

```cpp
void startFileCopyOperation(FileCopyOperationId operationId);
bool copyOperationInvolvesLocalPath(const Path& source, const Path& destination);
```

These functions handle the file copy operations of TC[23,14] and TC[23,15]. They should:
- Copy or move the file of the operation, and report its progress and its end to the File Management service
- Tell whether a copy involves a local path. A copy between two remote repositories is rejected.

### Directory Operations

```cpp
etl::optional<Error> createDirectory(const Path& path);
etl::optional<Error> deleteDirectory(const Path& path);
etl::expected<void, Error> renameDirectory(const Path& oldPath, const Path& newPath);
etl::optional<Error> reportDirectorySummary(const Path& path, DirectoryContentSummary& summary);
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
etl::expected<Attributes, Error> getFileAttributes(const Path& path);
```

These functions provide metadata about filesystem nodes. They should:
- Determine if a path points to a file or directory
- Provide file size and other attributes
- Handle non-existent paths appropriately


### File Locking

```cpp
etl::expected<void, Error> lockFile(const Path& path);
etl::expected<void, Error> unlockFile(const Path& path);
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

The filesystem functions report their errors with one enum, `Filesystem::Error`. Each function returns the values that
fit its operation, for example `FileDoesNotExist`, `FileIsLocked` or `DirectoryIsNotEmpty`, and `UnknownError` for any
other failure.
