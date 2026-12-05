#pragma once

#include "ECSS_Definitions.hpp"
#include "TypeDefinitions.hpp"
#include "etl/String.hpp"
#include "etl/expected.h"
#include "etl/result.h"
#include "etl/span.h"
#include "etl/vector.h"

namespace Filesystem {
	constexpr size_t FullPathSize = ECSSMaxStringSize;
	using Path = String<FullPathSize>;

	/**
	 * ObjectPathSize is half the maximum size, minus one character for the '/' delimiter between the
	 * repository and file paths.
	 */
	constexpr size_t ObjectPathSize = (FullPathSize / 2) - 1;
	using ObjectPath = String<ObjectPathSize>;

	/**
	 * The max size in bytes of a chunk of a file to be read or written by ST[06] object-memory transfers.
	 */
	inline constexpr uint16_t ChunkMaxFileSizeBytes = 4096;

	/**
	 * The available metadata for a file
	 */
	struct Attributes {
		size_t sizeInBytes;
		bool isLocked;
	};

	/**
	 * Maximum number of files that can be reported in a single TM[23,8] found files report.
	 */
	constexpr size_t MaxFoundFiles = 16;

	/**
	 * Holds the paths of files found by a TC[23,7] find-file search
	 */
	struct FoundFiles {
		etl::vector<Path, MaxFoundFiles> paths;
		/**
		 * Set when more files matched than paths can hold
		 */
		bool isTruncated = false;
	};

	/**
	 * The type of a node in the file system, with the object type values of ECSS Table 8-28
	 */
	enum class NodeType : uint8_t {
		File = 0,
		Directory = 1
	};

	/**
	 * An object of a repository, as a TM[23,13] repository content summary reports it
	 */
	struct DirectoryContentSummaryNotification {
		NodeType nodeType{};
		ObjectPath objectName;
	};

	/**
	 * Maximum number of file system nodes (files + directories) that can be reported in a single
	 * TM[23,13] repository content summary report.
	 */
	constexpr uint8_t MaxDirectoryNotifications = 32;

	/**
	 * The objects of a repository, which a TM[23,13] repository content summary reports
	 */
	struct DirectoryContentSummary {
		etl::vector<DirectoryContentSummaryNotification, MaxDirectoryNotifications> notifications;
		/**
		 * Set when the repository holds more objects than notifications can hold
		 */
		bool isTruncated = false;
	};

	/**
	 * Possible errors returned by the filesystem during file creation
	 */
	enum class FileCreationError : uint8_t {
		FileAlreadyExists = 0,
		UnknownError = 255
	};

	/**
	 * Possible errors returned by the filesystem during file deletion
	 */
	enum class FileDeletionError : uint8_t {
		FileDoesNotExist = 0,
		PathLeadsToDirectory = 1,
		FileIsLocked = 2,
		UnknownError = 255
	};

	/**
	 * Possible errors returned by the filesystem during file locking/unlocking
	 */
	enum class FilePermissionModificationError : uint8_t {
		FileDoesNotExist = 0,
		PathLeadsToDirectory = 1,
		FilePermissionModificationFailed = 2,
		UnknownError = 255
	};

	/**
	 * Possible errors returned by the filesystem during searching for files
	 */
	enum class FileSearchError : uint8_t {
		DirectoryDoesNotExist = 0,
		UnknownError = 255
	};

	/**
	 * Possible errors returned by the filesystem during directory creation
	 */
	enum class DirectoryCreationError : uint8_t {
		DirectoryAlreadyExists = 0,
		UnknownError = 255
	};

	/**
	 * Possible errors returned by the filesystem during directory deletion
	 */
	enum class DirectoryDeletionError : uint8_t {
		DirectoryDoesNotExist = 0,
		DirectoryIsNotEmpty = 1,
		UnknownError = 255
	};

	/**
	 * Possible errors returned by the filesystem during directory renaming
	 */
	enum class DirectoryRenameError : uint8_t {
		DirectoryDoesNotExist = 0,
		DirectoryContainsLockedFile = 1,
		UnknownError = 255
	};

	/**
	 * Possible errors returned by the filesystem during a repository content summary
	 */
	enum class ReportDirectorySummaryError : uint8_t {
		DirectoryDoesNotExist = 0,
		UnknownError = 255
	};

	/**
	 * The current file lock status
	 */
	enum class FileLockStatus : uint8_t {
		Unlocked = 0,
		Locked = 1,
	};

	/**
	 * Possible errors returned by the filesystem during a file attribute check
	 */
	enum class FileAttributeError : uint8_t {
		PathLeadsToDirectory = 0,
		FileDoesNotExist = 1
	};

	/**
	 * Possible errors returned by the filesystem during a file read operation
	 */
	enum class FileReadError : uint8_t {
		FileNotFound = 0,
		InvalidBufferSize = 1,
		InvalidOffset = 2,
		ReadError = 3,
		UnknownError = 255
	};

	/**
	 * Possible errors returned by the filesystem during a file write operation
	 */
	enum class FileWriteError : uint8_t {
		FileNotFound = 0,
		InvalidBufferSize = 1,
		InvalidOffset = 2,
		WriteError = 3,
		UnknownError = 255
	};

	/**
	 * Creates a file using platform specific filesystem functions
	 * @param path A String representing the path on the filesystem
	 * @return Optionally, a file creation error. If no errors occur, returns etl::nullopt
	 */
	etl::optional<FileCreationError> createFile(const Path& path);

	/**
	 * Deletes a file using platform specific filesystem functions
	 * @param path A String representing the path on the filesystem
	 * @return Optionally, a file deletion error. If no errors occur, returns etl::nullopt
	 */
	etl::optional<FileDeletionError> deleteFile(const Path& path);

	/**
	 * Finds the files directly in a repository whose names match a search pattern, as
	 * FilepathValidators::matchesSearchPattern() matches them, using platform specific filesystem functions. The
	 * search doesn't extend to sub-directories, as ECSS 6.23.4.4d asks to declare.
	 * @param repositoryPath The path of the repository to search in
	 * @param searchPattern The search pattern that the file names match
	 * @param foundFiles Receives the full paths of the found files
	 * @return Optionally, a file search error. If no errors occur, returns etl::nullopt
	 */
	etl::optional<FileSearchError> findFiles(const Path& repositoryPath, const ObjectPath& searchPattern, FoundFiles& foundFiles);

	/**
	 * Creates a directory using platform specific filesystem functions
	 * @param path A String representing the path on the filesystem
	 * @return Optionally, a directory creation error. If no errors occur, returns etl::nullopt
	 */
	etl::optional<DirectoryCreationError> createDirectory(const Path& path);

	/**
	 * Deletes a directory using platform specific filesystem functions
	 * @param path A String representing the path on the filesystem
	 * @return Optionally, a directory deletion error. If no errors occur, returns etl::nullopt
	 */
	etl::optional<DirectoryDeletionError> deleteDirectory(const Path& path);

	/**
	 * Renames a directory using platform specific filesystem functions.
	 * A locked file in the directory, or in any directory below it, prevents the rename (ECSS 6.23.4.5.3 note 2).
	 * @param oldPath A String representing the path on the filesystem
	 * @param newPath A String representing the new path of the directory, in the same repository
	 * @return The directory rename error, if the rename fails
	 */
	etl::expected<void, DirectoryRenameError> renameDirectory(const Path& oldPath, const Path& newPath);

	/**
	 * Lists the objects directly in a directory, with the name and the type (file or directory) of each, using platform
	 * specific filesystem functions. The "." and ".." entries aren't objects of the directory.
	 * If an object name is longer than ObjectPathSize, it returns UnknownError.
	 * @param path A String representing the path of the directory on the filesystem
	 * @param summary Receives the objects of the directory
	 * @return Optionally, a directory summary error. If no errors occur, returns etl::nullopt
	 */
	etl::optional<ReportDirectorySummaryError> reportDirectorySummary(const Path& path, DirectoryContentSummary& summary);

	/**
	 * Gets the file metadata
	 * @param path A String representing the path on the filesystem
	 * @return Either an Attributes struct if there were no errors, either a FileAttributeError.
	 */
	etl::result<Attributes, FileAttributeError> getFileAttributes(const Path& path);

	/**
	 * Gets the type of node in the filesystem
	 * @param path A String representing the path on the filesystem
	 * @return A NodeType value, or nothing if the file can't be accessed
	 */
	etl::optional<NodeType> getNodeType(const Path& path);

	/**
	 * An overloaded function providing support for getNodeType on repository objects.
	 * @param objectPath A String representing a path on the filesystem
	 * @return A NodeType value
	 */
	inline etl::optional<NodeType> getNodeType(const ObjectPath& objectPath) {
		const Path path = objectPath.data();
		return getNodeType(path);
	}

	/**
	 * Locks a file using the filesystem functions.
	 * @param path A String representing the path on the filesystem
	 */
	etl::expected<void, FilePermissionModificationError> lockFile(const Path& path);

	/**
	 * Unlocks a file using the filesystem functions.
	 * @param path A String representing the path on the filesystem
	 */
	etl::expected<void, FilePermissionModificationError> unlockFile(const Path& path);

	/**
	 * Reads a contiguous chunk of a file using platform specific filesystem functions
	 * @param path A String representing the path on the filesystem
	 * @param offset the starting byte to read from
	 * @param fileDataLength the number of bytes to read from the offset
	 * @param buffer The buffer that receives the read data. It must be able to hold at least @p fileDataLength
	 * bytes, otherwise a FileReadError::InvalidBufferSize error is returned
	 * @return Nothing on success, or the FileReadError that occurred. If the file contains fewer than
	 * @p offset + @p fileDataLength bytes, a FileReadError::InvalidOffset error is returned and nothing is read
	 */
	etl::expected<void, FileReadError> readFile(const Path& path, FileOffset offset, FileDataLength fileDataLength,
	                                            etl::span<uint8_t> buffer);

	/**
	 * Writes a contiguous chunk of data to an existing file using platform specific filesystem functions
	 * @param path A String representing the path on the filesystem
	 * @param offset the starting byte to write to. It must be within the current size of the file
	 * @param fileDataLength the number of bytes to write from the offset
	 * @param buffer A buffer holding the data to be written. It must hold at least @p fileDataLength bytes,
	 * otherwise a FileWriteError::InvalidBufferSize error is returned
	 * @return Nothing on success, or the FileWriteError that occurred
	 */
	etl::expected<void, FileWriteError> writeFile(const Path& path, FileOffset offset, FileDataLength fileDataLength,
	                                              etl::span<const uint8_t> buffer);

	/**
	 * Gets the current file lock status
	 * @param path A String representing the path on the filesystem
	 * @return The FileLockStatus value
	 */
	FileLockStatus getFileLockStatus(const Path& path);

	/**
	 * Get the Unallocated Memory
	 * @return The unallocated memory in bytes 
	 */
	uint32_t getUnallocatedMemory();

} // namespace Filesystem
